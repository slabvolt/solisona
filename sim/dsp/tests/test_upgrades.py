"""Tests for the adaptive GSC beamformer, NFXLMS canceller and closed-loop feedback scene."""

from __future__ import annotations

import sys
import time
from pathlib import Path

import numpy as np
import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from solisona_dsp.audiogram import PRESETS, fit_audiogram  # noqa: E402
from solisona_dsp.beamformer import AdaptiveGSC, Beamformer  # noqa: E402
from solisona_dsp.mpo import peak_to_db_spl, spl_to_peak  # noqa: E402
from solisona_dsp.nfxlms import NFXLMSCanceller  # noqa: E402
from solisona_dsp.pipeline import PipelineConfig, SolisonaDSP  # noqa: E402
from solisona_dsp.scenes import (_pink, _speech_like, feedback_path_ir,  # noqa: E402
                                 make_demo_scene, mic_pair, simulate_feedback_loop)

FS = 48000


def _rms(x: np.ndarray) -> float:
    return float(np.sqrt(np.mean(x ** 2)))


def _scene(angle: float = 120.0, seconds: float = 3.0):
    rng = np.random.default_rng(3)
    n = int(seconds * FS)
    sp = _speech_like(n, FS, rng)
    nz = _pink(n, rng)
    nz *= _rms(sp) / _rms(nz)
    tf, tr = mic_pair(sp, 0.0)
    nf, nr = mic_pair(nz, angle)
    return tf, tr, nf, nr


def test_blocking_branch_nulls_front() -> None:
    tf, tr, nf, nr = _scene()
    g = AdaptiveGSC()
    _, u_t = g.branches(tf, tr)
    _, u_n = g.branches(nf, nr)
    sl = slice(FS // 2, None)
    target_leak = 20 * np.log10(_rms(u_t[sl]) / _rms(tf[sl]))
    print(f"blocking branch frontal leakage: {target_leak:.1f} dB")
    assert target_leak < -20.0
    assert _rms(u_n[sl]) > _rms(u_t[sl])


def test_adaptive_gsc_improves_off_axis_rejection() -> None:
    tf, tr, nf, nr = _scene(120.0, 4.0)
    sl = slice(FS, None)
    card = Beamformer("cardioid")
    base = 10 * np.log10(_rms(card.process(tf, tr)[sl]) ** 2 / _rms(card.process(nf, nr)[sl]) ** 2)
    g = AdaptiveGSC()
    t = time.time()
    y = Beamformer("adaptive_gsc").process(tf + nf, tr + nr)
    dt = time.time() - t
    g.process(tf + nf, tr + nr)
    yt = g.apply_block_weights(tf, tr)
    yn = g.apply_block_weights(nf, nr)
    up = 10 * np.log10(_rms(yt[sl]) ** 2 / _rms(yn[sl]) ** 2)
    alpha = np.dot(yt[sl], card.process(tf, tr)[sl]) / np.dot(card.process(tf, tr)[sl], card.process(tf, tr)[sl])
    ct = card.process(tf, tr)
    dist = 10 * np.log10(np.sum((yt[sl] - alpha * ct[sl]) ** 2) / np.sum((alpha * ct[sl]) ** 2))
    print(f"120 deg rejection: cardioid {base:.1f} dB, GSC {up:.1f} dB, target distortion {dist:.1f} dB, {dt:.2f} s")
    assert up > base + 6.0
    assert dist < -15.0
    assert dt < 0.5
    assert np.all(np.isfinite(y))


def test_feedback_path_delay() -> None:
    h = feedback_path_ir()
    first = int(np.argmax(np.abs(h) > 1e-9))
    assert abs(first - round(0.0015 * FS)) <= 1
    assert np.isclose(np.abs(np.fft.rfft(h, 4096)).max(), 1.0, atol=1e-6)


def _tail_db(o: np.ndarray) -> float:
    return 20 * np.log10(np.max(np.abs(o[int(3.55 * FS):])) + 1e-15) + 118.0


def test_nfxlms_adds_stable_gain() -> None:
    fit = fit_audiogram(PRESETS["mild-sloping-hf"])["left"]
    src = _speech_like(4 * FS, FS, np.random.default_rng(5)) * spl_to_peak(65)
    src[int(3.3 * FS):] = 0.0
    # A gain at which the uncompensated loop howls but NFXLMS stays stable.
    none = simulate_feedback_loop(src, fit, "none", 0, -15.0)["output"]
    loud = simulate_feedback_loop(src, fit, "none", 6, -15.0)["output"]
    nf = simulate_feedback_loop(src, fit, "nfxlms", 6, -15.0)["output"]
    print(f"tail dB SPL: none g0 {_tail_db(none):.1f}, none g6 {_tail_db(loud):.1f}, nfxlms g6 {_tail_db(nf):.1f}")
    assert _tail_db(none) < 45.0
    assert _tail_db(loud) > 45.0
    assert _tail_db(nf) < 45.0
    assert isinstance(NFXLMSCanceller().estimated_path, np.ndarray)


def test_upgraded_pipeline_respects_mpo() -> None:
    scene = make_demo_scene(5.0)
    dsp = SolisonaDSP(PipelineConfig(beamformer_mode="adaptive_gsc", feedback_mode="nfxlms"))
    out = dsp.process(scene["left_front"], scene["left_rear"], scene["right_front"], scene["right_rear"])
    for ear in ("left", "right"):
        peak = peak_to_db_spl(float(np.max(np.abs(out[ear]["output"]))))
        assert peak <= dsp.left.limiter.ceiling_db_spl + 0.1
    n = FS
    impulse = np.zeros(n)
    impulse[100] = 1.0
    out = dsp.process(impulse, np.roll(impulse, 2))
    assert peak_to_db_spl(float(np.max(np.abs(out["left"]["output"])))) <= dsp.left.limiter.ceiling_db_spl + 0.1
    with pytest.raises(ValueError):
        PipelineConfig(feedback_mode="bogus")
        SolisonaDSP(PipelineConfig(feedback_mode="bogus"))


def test_clarity_scorer_if_available() -> None:
    pytest.importorskip("clarity")
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
    import benchmark_clarity as bc
    rng = np.random.default_rng(0)
    ref = _speech_like(2 * FS, FS, rng) * spl_to_peak(68)
    aud = bc.clarity_audiogram("mild-sloping-hf")
    clean = bc.score(ref, ref * 3.0, aud)
    noisy = bc.score(ref, ref * 3.0 + 0.5 * _rms(ref) * 3.0 * rng.standard_normal(len(ref)), aud)
    print("clean", clean, "noisy", noisy)
    assert clean["haspi_v2"] > noisy["haspi_v2"]
    assert 0.0 <= clean["haaqi"] <= 1.0
