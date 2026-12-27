"""Verification tests for the Solisona DSP simulator."""

from __future__ import annotations

import sys
from pathlib import Path

import numpy as np
import pytest
from scipy import signal

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from solisona_dsp.audiogram import PRESETS, fit_audiogram
from solisona_dsp.beamformer import Beamformer, acoustic_delay_samples
from solisona_dsp.feedback import FeedbackSuppressor
from solisona_dsp.mpo import MPOLimiter, peak_to_db_spl, rms_to_db_spl, spl_to_peak
from solisona_dsp.pipeline import PipelineConfig, SolisonaDSP
from solisona_dsp.scenes import fractional_delay, make_demo_scene, mic_pair

FS = 48000


def _peak_spl(y: np.ndarray) -> float:
    return peak_to_db_spl(float(np.max(np.abs(y))))


@pytest.mark.parametrize("ceiling", [95.0, 100.0])
def test_mpo_full_scale_impulse_and_sweep(ceiling: float) -> None:
    cfg = PipelineConfig(mpo_db_spl=ceiling, beamformer_mode="cardioid")
    dsp = SolisonaDSP(cfg)
    limit = dsp.left.limiter.ceiling_db_spl
    assert limit <= ceiling

    n = FS
    impulse = np.zeros(n)
    impulse[100] = 1.0  # 0 dBFS
    impulse[400] = -1.0
    t = np.arange(n) / FS
    sweep = signal.chirp(t, 100, n / FS, 10000, method="logarithmic")  # 0 dBFS

    for name, x in (("impulse", impulse), ("sweep", sweep)):
        rear = np.roll(x, 2)
        out = dsp.process(x, rear, x, rear)
        for ear in ("left", "right"):
            peak = _peak_spl(out[ear]["output"])
            assert peak <= limit + 0.1, f"{name} {ear}: {peak:.3f} > {limit:.3f}"
            # The stimulus is loud enough that the ceiling is actually reached.
            assert peak >= limit - 0.1, f"{name} {ear}: ceiling not reached ({peak:.3f})"

    # Limiter alone, including NaN safety.
    lim = MPOLimiter(ceiling)
    y = lim.process(np.array([1.0, -1.0, 0.0, np.nan]))
    assert _peak_spl(y) <= ceiling + 0.1
    assert y[3] == 0.0


def test_mpo_rejects_unsafe_ceiling() -> None:
    with pytest.raises(ValueError):
        MPOLimiter(120.0)


def _speech_band_power(x: np.ndarray) -> float:
    sos = signal.butter(4, [300, 6000], btype="bandpass", fs=FS, output="sos")
    y = signal.sosfilt(sos, x)
    return float(np.mean(y[2000:-2000] ** 2))


def test_beamformer_rear_attenuation() -> None:
    rng = np.random.default_rng(0)
    src = rng.standard_normal(FS * 2)
    bf = Beamformer("cardioid", fs=FS)
    outs = {}
    for angle in (0.0, 180.0):
        front, rear = mic_pair(src, angle, FS)
        outs[angle] = bf.process(front, rear)
    front_p = _speech_band_power(outs[0.0])
    rear_p = _speech_band_power(outs[180.0])
    attenuation = 10 * np.log10(front_p / rear_p)
    print(f"rear attenuation speech band: {attenuation:.2f} dB")
    assert attenuation >= 10.0

    # Frequency response: rear null across the speech band.
    ratio = bf.front_to_rear_db(np.array([500.0, 1000.0, 2000.0, 4000.0]))
    assert np.all(ratio >= 10.0)

    omni = Beamformer("omni", fs=FS)
    front, rear = mic_pair(src, 180.0, FS)
    assert np.allclose(omni.process(front, rear), front)
    assert abs(acoustic_delay_samples() - 0.011 / 343 * FS) < 1e-9


def _tone_gain_db(freq: float, level_db_spl: float, ear_dsp) -> float:
    t = np.arange(FS) / FS
    x = spl_to_peak(level_db_spl) * np.sin(2 * np.pi * freq * t)
    y = ear_dsp.wdrc.process(x)
    sl = slice(FS // 2, None)
    return rms_to_db_spl(np.sqrt(np.mean(y[sl] ** 2))) - rms_to_db_spl(np.sqrt(np.mean(x[sl] ** 2)))


def test_wdrc_sloping_loss_compression() -> None:
    dsp = SolisonaDSP(PipelineConfig(audiogram=PRESETS["mild-sloping-hf"], beamformer_mode="omni"))
    g50 = _tone_gain_db(4000, 50, dsp.left)
    g80 = _tone_gain_db(4000, 80, dsp.left)
    print(f"4 kHz gain: 50 dB SPL -> {g50:.2f} dB, 80 dB SPL -> {g80:.2f} dB")
    assert g50 > g80 + 3.0

    fit = fit_audiogram(PRESETS["mild-sloping-hf"])["left"]
    band = fit.bands[5]
    assert band.centre_hz == 4000
    assert band.gain_soft_db > band.gain_conv_db > band.gain_loud_db
    assert band.compression_ratio > 1.5


def _band_level(sig: np.ndarray, freq: float, t0: float, t1: float) -> float:
    s = sig[int(t0 * FS):int(t1 * FS)]
    spec = np.abs(np.fft.rfft(s * np.hanning(len(s))))
    freqs = np.fft.rfftfreq(len(s), 1 / FS)
    i = int(np.argmin(np.abs(freqs - freq)))
    return float(20 * np.log10(spec[max(0, i - 3):i + 4].max() + 1e-15))


def test_feedback_notch_suppresses_howl() -> None:
    rng = np.random.default_rng(1)
    t = np.arange(FS * 2) / FS
    speech = sum(a * np.sin(2 * np.pi * f * t) for f, a in ((140, 0.3), (280, 0.2), (700, 0.15), (1220, 0.1), (2600, 0.05)))
    speech *= 0.5 + 0.5 * np.sin(2 * np.pi * 3 * t)
    speech *= 0.05
    speech += 0.0005 * rng.standard_normal(len(t))
    howl = 0.2 * np.sin(2 * np.pi * 3150 * t) * np.minimum(1.0, np.exp((t - 0.5) * 1.5))
    x = speech + howl

    sup = FeedbackSuppressor(fs=FS)
    y = sup.process(x)
    suppression = _band_level(x, 3150, 1.2, 1.9) - _band_level(y, 3150, 1.2, 1.9)
    print(f"howl suppression: {suppression:.2f} dB")
    assert suppression >= 15.0
    for f in (140, 700, 1220):
        change = abs(_band_level(y, f, 1.2, 1.9) - _band_level(x, f, 1.2, 1.9))
        assert change < 2.0, f"speech component {f} Hz changed by {change:.2f} dB"

    clean = FeedbackSuppressor(fs=FS)
    y_speech = clean.process(speech)
    assert len(clean.detected_freqs) == 0
    assert np.allclose(y_speech, speech)


def test_causal_latency_under_target() -> None:
    dsp = SolisonaDSP(PipelineConfig())
    report = dsp.latency_report()
    print("latency report:", {k: round(v, 3) for k, v in report.items()})
    assert report["algorithmic_block_latency_ms"] == 0.0
    assert report["group_delay_1000hz_ms"] < 5.0
    assert max(v for k, v in report.items() if k.startswith("group_delay")) < 8.0


def test_demo_scene_runs_and_respects_mpo() -> None:
    scene = make_demo_scene(5.0)
    dsp = SolisonaDSP()
    out = dsp.process(scene["left_front"], scene["left_rear"], scene["right_front"], scene["right_rear"])
    for ear in ("left", "right"):
        assert _peak_spl(out[ear]["output"]) <= dsp.left.limiter.ceiling_db_spl + 0.1
    assert len(dsp.left.feedback.detected_freqs) > 0
