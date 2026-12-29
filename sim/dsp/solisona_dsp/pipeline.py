"""End-to-end Solisona DSP chain, one instance per ear, plus binaural wrapper.

Per ear, matching docs/architecture.md:

    front/rear mic -> 100 Hz high-pass -> beamformer -> 8-band WDRC
    -> feedback suppressor -> Bluetooth audio mixer -> hard MPO limiter

The raw-recording tap is taken after the high-pass, before beamforming.
"""

from __future__ import annotations

from dataclasses import dataclass, field

import numpy as np
from scipy import signal

from .audiogram import PRESETS, Audiogram, Fitting, fit_audiogram
from .beamformer import Beamformer
from .feedback import FeedbackSuppressor
from .nfxlms import NFXLMSCanceller
from .mpo import DEFAULT_MPO_DB_SPL, MPOLimiter, peak_to_db_spl
from .wdrc import WDRC

SAMPLE_RATE = 48000
HIGHPASS_HZ = 100.0


def highpass_sos(fs: int = SAMPLE_RATE, fc: float = HIGHPASS_HZ) -> np.ndarray:
    return signal.butter(2, fc, btype="highpass", fs=fs, output="sos")


@dataclass
class PipelineConfig:
    fs: int = SAMPLE_RATE
    beamformer_mode: str = "cardioid"
    feedback_enabled: bool = True
    # "notch" (adaptive notch after the WDRC) or "nfxlms" (prediction-error
    # feedback canceller before the WDRC, using the previous receiver output).
    feedback_mode: str = "notch"
    feedback_decorrelation_ms: float = 0.5
    mpo_db_spl: float = DEFAULT_MPO_DB_SPL
    attack_ms: float = 5.0
    release_ms: float = 80.0
    bt_gain_db: float = 0.0
    compensate_beamformer: bool = True
    audiogram: Audiogram = field(default_factory=lambda: PRESETS["mild-sloping-hf"])


class EarDSP:
    """One ear."""

    def __init__(self, fitting: Fitting, config: PipelineConfig) -> None:
        self.fitting = fitting
        self.cfg = config
        self.fs = config.fs
        self.hp = highpass_sos(self.fs)
        self.beam = Beamformer(
            mode=config.beamformer_mode,
            fs=self.fs,
            compensate=config.compensate_beamformer,
        )
        self.wdrc = WDRC(
            fitting,
            fs=self.fs,
            attack_ms=config.attack_ms,
            release_ms=config.release_ms,
        )
        if config.feedback_mode not in ("notch", "nfxlms"):
            raise ValueError('feedback_mode must be "notch" or "nfxlms"')
        self.feedback = FeedbackSuppressor(fs=self.fs, enabled=config.feedback_enabled)
        self.canceller = NFXLMSCanceller(fs=self.fs) if config.feedback_mode == "nfxlms" else None
        self.decor_delay = (int(round(config.feedback_decorrelation_ms * 1e-3 * self.fs))
                            if config.feedback_mode == "nfxlms" else 0)
        # The broadband ceiling is the stricter of the user cap and the lowest
        # per-band MPO from the fitting.
        ceiling = min(float(config.mpo_db_spl), float(np.min(fitting.mpo)))
        self.limiter = MPOLimiter(ceiling)
        self.bt_gain = 10 ** (config.bt_gain_db / 20.0)

    def process(self, front: np.ndarray, rear: np.ndarray | None = None,
                bluetooth: np.ndarray | None = None) -> dict[str, np.ndarray]:
        front = np.asarray(front, dtype=float)
        front_hp = signal.sosfilt(self.hp, front)
        rear_hp = None if rear is None else signal.sosfilt(self.hp, np.asarray(rear, dtype=float))
        raw = front_hp.copy()
        beamed = self.beam.process(front_hp, rear_hp)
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
        # Streaming WDRC and filters.
        from .scenes import _StreamingFilterbank
        from .wdrc import LevelDetector, gain_for_level
        fb = _StreamingFilterbank(self.fs)
        dets = [LevelDetector(self.fs, self.wdrc.attack_ms, self.wdrc.release_ms)
                for _ in self.fitting.bands]
        bulk = int(round(0.001 * self.fs))
        for s in range(0, n, block):
            e = min(n, s + block)
            m = e - s
            for i in range(m):
                idx = s + i
                u = out[idx - 1 - bulk] if idx - 1 - bulk >= 0 else 0.0
                err[idx] = canc.cancel(float(beamed[idx]), float(u))
            bands = fb.split(err[s:e])
            y = np.zeros(m)
            for b, band in enumerate(self.fitting.bands):
                rms = dets[b].process(bands[b])
                level = 20 * np.log10(np.maximum(rms * np.sqrt(2.0), 1e-12)) + self.wdrc.full_scale_spl
                y += bands[b] * 10 ** (gain_for_level(level, band, self.wdrc.expansion_ratio) / 20.0)
            wdrc_out[s:e] = y
            mixed = y.copy()
            if bluetooth is not None:
                mixed = mixed + self.bt_gain * np.asarray(bluetooth, dtype=float)[s:e]
            if dec:
                yd = np.concatenate([dec_buf, mixed])
                mixed = yd[:m]
                dec_buf = yd[m:]
            # Store the unlimited output as the canceller reference so the
            # reference stays linear in the leakage; the limiter is applied after.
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
        """Algorithmic and group latency of the left-ear chain, in ms.

        There is no block buffering: every stage is causal and sample-based.
        The reported latency is the group delay of the linear parts (high-pass,
        beamformer, filterbank reconstruction) measured from the impulse
        response at 1 kHz, plus the beamformer delay. WDRC gain smoothing and
        the limiter add no look-ahead.
        """
        fs = self.cfg.fs
        n = 16384
        imp = np.zeros(n)
        imp[0] = 1.0
        # Linear path with WDRC replaced by unity-gain filterbank, feedback off.
        x = signal.sosfilt(self.left.hp, imp)
        x = self.left.beam.process(x, x if self.cfg.beamformer_mode == "cardioid" else None)
        # For cardioid, rear impulse equals front impulse only for a coincident
        # source; latency of the filters themselves is what we want, so use the
        # front-only path through the compensation filter.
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
