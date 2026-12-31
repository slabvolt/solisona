"""End-to-end Solisona DSP chain, one instance per ear, plus binaural wrapper.

Per ear, matching docs/architecture.md & docs/clinical-dsp-pillars.md:

    front/rear mic -> ADC PGA headroom model (IM73A135V01 135 dB SPL AOP)
    -> 100 Hz high-pass -> beamformer (+ <1 kHz coherence wind fallback)
    -> PEM-AFC (with tonal freeze guard) / 8-band WDRC (with expansion flag)
    -> Bluetooth audio mixer -> hard MPO limiter

The raw-recording tap is taken after the high-pass, before beamforming.
"""

from __future__ import annotations

from dataclasses import dataclass, field

import numpy as np
from scipy import signal

from .audiogram import PRESETS, Audiogram, Fitting, fit_audiogram, fit_for_music
from .beamformer import Beamformer
from .feedback import FeedbackSuppressor
from .mpo import DEFAULT_MPO_DB_SPL, MAX_MPO_DB_SPL, MPOLimiter, peak_to_db_spl, spl_to_peak
from .nfxlms import NFXLMSCanceller
from .wdrc import WDRC
from .wind import WindNoiseDetector

SAMPLE_RATE = 48000
HIGHPASS_HZ = 100.0
IM73A135V01_AOP_DB_SPL = 135.0
DEFAULT_ADC_FULL_SCALE_SPL = 120.0


def highpass_sos(fs: int = SAMPLE_RATE, fc: float = HIGHPASS_HZ) -> np.ndarray:
    return signal.butter(2, fc, btype="highpass", fs=fs, output="sos")


@dataclass
class PipelineConfig:
    fs: int = SAMPLE_RATE
    preset_mode: str = "speech"  # "speech", "music_produced", or "music_live"
    beamformer_mode: str = "cardioid"
    feedback_enabled: bool = True
    # "notch" (adaptive notch after WDRC) or "nfxlms" / "pem_afc" (PEM-AFC before WDRC).
    feedback_mode: str = "notch"
    feedback_decorrelation_ms: float = 0.5
    feedback_ar_order: int = 4
    feedback_tonal_guard: bool = True
    feedback_freeze: bool = False
    wind_enabled: bool = False
    wind_coherence_threshold: float = 0.35
    wind_hpf_hz: float = 250.0
    dnr_enabled: bool = False
    expansion_enabled: bool = True
    expansion_ratio: float = 2.0
    max_expansion_attenuation_db: float = 8.0
    expansion_threshold_db_spl: float | None = None
    # Simulated analog front-end: IM73A135V01 (135 dB SPL AOP) + ADAU1787 ADC.
    # Negative values (e.g. -6 to -12 dB in Music mode) attenuate before ADC
    # clipping and restore digitally post-ADC.
    adc_pga_backoff_db: float = 0.0
    adc_full_scale_spl: float = DEFAULT_ADC_FULL_SCALE_SPL
    mic_aop_db_spl: float = IM73A135V01_AOP_DB_SPL
    mpo_db_spl: float = DEFAULT_MPO_DB_SPL
    attack_ms: float = 5.0
    release_ms: float = 80.0
    bt_gain_db: float = 0.0
    compensate_beamformer: bool = True
    audiogram: Audiogram = field(default_factory=lambda: PRESETS["mild-sloping-hf"])

    @classmethod
    def for_preset(
        cls,
        preset_mode: str,
        audiogram: Audiogram | None = None,
        **overrides,
    ) -> "PipelineConfig":
        """Build a validated PipelineConfig for speech, music_produced, or music_live."""
        if preset_mode not in ("speech", "music_produced", "music_live"):
            raise ValueError("preset_mode must be speech, music_produced, or music_live")
        aud = audiogram if audiogram is not None else PRESETS["mild-sloping-hf"]
        if preset_mode == "speech":
            kw = dict(preset_mode=preset_mode, audiogram=aud)
        elif preset_mode == "music_produced":
            kw = dict(
                preset_mode=preset_mode,
                audiogram=aud,
                beamformer_mode="omni",
                feedback_enabled=True,
                feedback_mode="pem_afc",
                feedback_freeze=True,
                wind_enabled=False,
                dnr_enabled=False,
                expansion_enabled=False,
                adc_pga_backoff_db=-9.0,
                attack_ms=20.0,
                release_ms=500.0,
                mpo_db_spl=MAX_MPO_DB_SPL,
            )
        else:  # music_live
            kw = dict(
                preset_mode=preset_mode,
                audiogram=aud,
                beamformer_mode="omni",
                feedback_enabled=True,
                feedback_mode="pem_afc",
                feedback_freeze=True,
                wind_enabled=False,
                dnr_enabled=False,
                expansion_enabled=False,
                adc_pga_backoff_db=-12.0,
                attack_ms=15.0,
                release_ms=400.0,
                mpo_db_spl=MAX_MPO_DB_SPL,
            )
        kw.update(overrides)
        return cls(**kw)


class EarDSP:
    """One ear."""

    def __init__(self, fitting: Fitting, config: PipelineConfig) -> None:
        if config.preset_mode in ("music_produced", "music_live"):
            fitting = fit_for_music(fitting, config.preset_mode)
        elif config.preset_mode != "speech":
            raise ValueError("preset_mode must be speech, music_produced, or music_live")
        self.fitting = fitting
        self.cfg = config
        self.fs = config.fs
        if config.adc_pga_backoff_db > 0.0:
            raise ValueError("adc_pga_backoff_db must be <= 0.0 dB")
        self.hp = highpass_sos(self.fs)
        self.beam = Beamformer(
            mode=config.beamformer_mode,
            fs=self.fs,
            compensate=config.compensate_beamformer,
        )
        self.wind = (
            WindNoiseDetector(
                fs=self.fs,
                coherence_threshold=config.wind_coherence_threshold,
                wind_hpf_hz=config.wind_hpf_hz,
            )
            if config.wind_enabled
            else None
        )
        self.wdrc = WDRC(
            fitting,
            fs=self.fs,
            attack_ms=config.attack_ms,
            release_ms=config.release_ms,
            expansion_ratio=config.expansion_ratio,
            expansion_enabled=config.expansion_enabled,
            max_expansion_attenuation_db=config.max_expansion_attenuation_db,
            expansion_threshold_db_spl=config.expansion_threshold_db_spl,
        )
        if config.feedback_mode not in ("notch", "nfxlms", "pem_afc"):
            raise ValueError('feedback_mode must be "notch", "nfxlms", or "pem_afc"')
        self._use_pem = config.feedback_mode in ('nfxlms', 'pem_afc')
        self.feedback = FeedbackSuppressor(fs=self.fs, enabled=config.feedback_enabled)
        self.canceller = (
            NFXLMSCanceller(
                fs=self.fs,
                ar_order=config.feedback_ar_order,
                tonal_guard=config.feedback_tonal_guard,
                freeze_adaptation=config.feedback_freeze,
            )
            if self._use_pem
            else None
        )
        self.decor_delay = (
            int(round(config.feedback_decorrelation_ms * 1e-3 * self.fs))
            if self._use_pem
            else 0
        )
        if config.preset_mode in ('music_produced', 'music_live'):
            ceiling = min(float(config.mpo_db_spl), MAX_MPO_DB_SPL)
        else:
            ceiling = min(float(config.mpo_db_spl), float(np.min(fitting.mpo)))
        self.limiter = MPOLimiter(ceiling)
        self.bt_gain = 10 ** (config.bt_gain_db / 20.0)
        self.adc_clipped_samples = 0

    def _frontend_adc(self, x: np.ndarray) -> np.ndarray:
        """Simulate IM73A135V01 AOP (135 dB SPL) and ADAU1787 ADC PGA backoff."""
        aop_peak = spl_to_peak(self.cfg.mic_aop_db_spl)
        x_mic = np.clip(x, -aop_peak, aop_peak)
        pga = 10.0 ** (self.cfg.adc_pga_backoff_db / 20.0)
        adc_peak = spl_to_peak(self.cfg.adc_full_scale_spl)
        pre_adc = x_mic * pga
        self.adc_clipped_samples += int(np.sum(np.abs(pre_adc) > adc_peak))
        post_adc = np.clip(pre_adc, -adc_peak, adc_peak)
        return post_adc / pga

    def process(
        self,
        front: np.ndarray,
        rear: np.ndarray | None = None,
        bluetooth: np.ndarray | None = None,
    ) -> dict[str, np.ndarray]:
        self.adc_clipped_samples = 0
        front_in = self._frontend_adc(np.asarray(front, dtype=float))
        rear_in = None if rear is None else self._frontend_adc(np.asarray(rear, dtype=float))
        front_hp = signal.sosfilt(self.hp, front_in)
        rear_hp = None if rear_in is None else signal.sosfilt(self.hp, rear_in)
        raw = front_hp.copy()
        beamed = self.beam.process(front_hp, rear_hp)
        if self.wind is not None and rear_hp is not None and self.cfg.beamformer_mode != "omni":
            beamed = self.wind.process(front_hp, rear_hp, beamed, self.beam.latency_samples())
        if self.canceller is not None and self.cfg.feedback_enabled:
            cleaned, mixed_extra = self._nfxlms_chain(beamed, bluetooth)
            limited = self.limiter.process(mixed_extra)
            return {
                "raw": raw,
                "beamformed": beamed,
                "wdrc": cleaned,
                "feedback": cleaned,
                "mixed": mixed_extra,
                "output": limited,
                "pre_limiter": mixed_extra,
            }
        compressed = self.wdrc.process(beamed)
        cleaned = self.feedback.process(compressed)
        mixed = cleaned.copy()
        if bluetooth is not None:
            mixed = mixed + self.bt_gain * np.asarray(bluetooth, dtype=float)
        limited = self.limiter.process(mixed)
        return {
            "raw": raw,
            "beamformed": beamed,
            "wdrc": compressed,
            "feedback": cleaned,
            "mixed": mixed,
            "output": limited,
            "pre_limiter": mixed,
        }

    def _nfxlms_chain(self, beamed: np.ndarray, bluetooth: np.ndarray | None) -> tuple[np.ndarray, np.ndarray]:
        """Cancel feedback before the WDRC, block by block, causally."""
        n = len(beamed)
        block = 32
        canc = self.canceller
        dec = self.decor_delay
        dec_buf = np.zeros(dec)
        err = np.empty(n)
        out = np.zeros(n)
        wdrc_out = np.empty(n)
        from .scenes import _StreamingFilterbank
        from .wdrc import LevelDetector, gain_for_level
        fb = _StreamingFilterbank(self.fs)
        dets = [LevelDetector(self.fs, self.wdrc.attack_ms, self.wdrc.release_ms)
                for _ in self.fitting.bands]
        bulk = int(round(0.001 * self.fs))
        for s in range(0, n, block):
            e = min(n, s + block)
            m = e - s
            idx = np.arange(s, e) - 1 - bulk
            u_blk = np.where(idx >= 0, out[np.maximum(idx, 0)], 0.0)
            err[s:e] = canc.cancel_block(beamed[s:e], u_blk)
            bands = fb.split(err[s:e])
            y = np.zeros(m)
            for b, band in enumerate(self.fitting.bands):
                rms = dets[b].process(bands[b])
                level = 20 * np.log10(np.maximum(rms * np.sqrt(2.0), 1e-12)) + self.wdrc.full_scale_spl
                g_db = gain_for_level(
                    level,
                    band,
                    expansion_ratio=self.wdrc.expansion_ratio,
                    expansion_enabled=self.wdrc.expansion_enabled,
                    max_expansion_attenuation_db=self.wdrc.max_expansion_attenuation_db,
                    expansion_threshold_db_spl=self.wdrc.expansion_threshold_db_spl,
                )
                y += bands[b] * 10 ** (g_db / 20.0)
            wdrc_out[s:e] = y
            mixed = y.copy()
            if bluetooth is not None:
                mixed = mixed + self.bt_gain * np.asarray(bluetooth, dtype=float)[s:e]
            if dec:
                yd = np.concatenate([dec_buf, mixed])
                mixed = yd[:m]
                dec_buf = yd[m:]
            out[s:e] = mixed
        return wdrc_out, out


class SolisonaDSP:
    """Binaural processor. Left and right ears are fitted separately."""

    def __init__(self, config: PipelineConfig | None = None) -> None:
        self.cfg = config or PipelineConfig()
        self.fittings = fit_audiogram(self.cfg.audiogram)
        self.left = EarDSP(self.fittings["left"], self.cfg)
        self.right = EarDSP(self.fittings["right"], self.cfg)

    def process(
        self,
        left_front: np.ndarray,
        left_rear: np.ndarray | None = None,
        right_front: np.ndarray | None = None,
        right_rear: np.ndarray | None = None,
        bluetooth_left: np.ndarray | None = None,
        bluetooth_right: np.ndarray | None = None,
    ) -> dict[str, dict[str, np.ndarray]]:
        if right_front is None:
            right_front = left_front
            right_rear = left_rear
        return {
            "left": self.left.process(left_front, left_rear, bluetooth_left),
            "right": self.right.process(right_front, right_rear, bluetooth_right),
        }

    def latency_report(self) -> dict[str, float]:
        """Algorithmic and group latency of the left-ear chain, in ms."""
        fs = self.cfg.fs
        n = 16384
        imp = np.zeros(n)
        imp[0] = 1.0
        x = signal.sosfilt(self.left.hp, imp)
        x = self.left.beam.process(x, x if self.cfg.beamformer_mode == "cardioid" else None)
        if self.cfg.beamformer_mode in ("cardioid", "adaptive_gsc"):
            x = signal.sosfilt(self.left.hp, imp)
            x = self.left.beam.process(x, np.zeros_like(x))
        y = self.left.wdrc.filterbank.split(x).sum(axis=0)
        H = np.fft.rfft(y)
        freqs = np.fft.rfftfreq(n, 1 / fs)
        phase = np.unwrap(np.angle(H))
        gd_ms = -np.gradient(phase, 2 * np.pi * freqs) * 1000.0
        out = {}
        for f in (250, 500, 1000, 2000, 4000, 8000):
            i = int(np.argmin(np.abs(freqs - f)))
            out[f"group_delay_{f}hz_ms"] = float(gd_ms[i])
        energy = y ** 2
        out["energy_centroid_ms"] = float(np.sum(np.arange(n) * energy) / np.sum(energy) / fs * 1000.0)
        out["algorithmic_block_latency_ms"] = 0.0
        out["limiter_latency_ms"] = 0.0
        return out


def output_peak_db_spl(y: np.ndarray) -> float:
    return peak_to_db_spl(float(np.max(np.abs(y))))
