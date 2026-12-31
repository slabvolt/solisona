"""Unit and benchmark tests for Solisona four-pillar DSP upgrades and Q1.23 ADAU1787 exporter."""

from __future__ import annotations

import json
import shutil
import subprocess
import sys
from pathlib import Path

import numpy as np
import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from solisona_dsp import (
    PRESETS,
    PEMAFCCanceller,
    PipelineConfig,
    QuantizedWDRC,
    SolisonaDSP,
    WDRC,
    WindNoiseDetector,
    compare_float_vs_q23,
    export_adau1787_fitting,
    fit_audiogram,
    fit_for_music,
    float_to_q1_23,
    float_to_q5_23,
    peak_to_db_spl,
    q1_23_to_float,
    q5_23_to_float,
    render_c_header,
    sigmadsp_biquads_to_sos,
    sos_to_sigmadsp_biquads,
    spl_to_peak,
    write_adau1787_export,
)
from solisona_dsp.mpo import rms_to_db_spl
from solisona_dsp.scenes import (
    _pink,
    _speech_like,
    make_music_signal,
    make_wind_noise,
    mic_pair,
    simulate_feedback_loop,
)
from solisona_dsp.wdrc import gain_for_level, lr4

FS = 48000


def _rms(x: np.ndarray) -> float:
    return float(np.sqrt(np.mean(np.asarray(x, dtype=float) ** 2)))


def _tail_db_spl(y: np.ndarray, t_sec: float = 3.55) -> float:
    return float(20.0 * np.log10(np.max(np.abs(y[int(t_sec * FS):])) + 1e-15) + 118.0)


# ---------------------------------------------------------------------------
# 1. PEM-AFC with AR(2)-AR(4) whitening + tonal-entrainment freeze guard
# ---------------------------------------------------------------------------


def test_pem_afc_added_stable_gain_at_least_10_db() -> None:
    fit = fit_audiogram(PRESETS['mild-sloping-hf'])['left']
    src = _speech_like(4 * FS, FS, np.random.default_rng(5)) * spl_to_peak(65.0)
    src[int(3.3 * FS):] = 0.0

    # Uncompensated loop is stable at 0 dB and howls by +2 dB.
    none_g0 = simulate_feedback_loop(src, fit, 'none', forward_gain_db=0.0, path_gain_db=-15.0)['output']
    none_g2 = simulate_feedback_loop(src, fit, 'none', forward_gain_db=2.0, path_gain_db=-15.0)['output']
    assert _tail_db_spl(none_g0) < 45.0
    assert _tail_db_spl(none_g2) > 45.0

    # PEM-AFC (AR(4) + tonal freeze guard) remains stable at +10 dB (>= 10 dB ASG).
    pem_g10 = simulate_feedback_loop(src, fit, 'pem_afc', forward_gain_db=10.0, path_gain_db=-15.0, ar_order=4)
    tail_10 = _tail_db_spl(pem_g10['output'])
    assert tail_10 < 45.0, f'Expected PEM-AFC stable at +10 dB ASG, got tail {tail_10:.1f} dB SPL'
    # Verify AR(4) predictor actually learned non-trivial whitening coefficients.
    ar_c = pem_g10['canceller'].ar_coeffs
    assert ar_c.shape == (4,)
    assert float(np.linalg.norm(ar_c)) > 0.1
    assert np.all(np.isfinite(pem_g10['output']))


@pytest.mark.parametrize('tone_hz', [1000.0, 2000.0])
def test_pem_afc_tonal_freeze_guard_preserves_music_tones(tone_hz: float) -> None:
    fit = fit_audiogram(PRESETS['mild-sloping-hf'])['left']
    t = np.arange(2 * FS) / FS
    tone = spl_to_peak(70.0) * np.sin(2.0 * np.pi * tone_hz * t)

    ref = simulate_feedback_loop(tone, fit, 'pem_afc', forward_gain_db=0.0, path_gain_db=-22.0, freeze_adaptation=True)
    guarded = simulate_feedback_loop(tone, fit, 'pem_afc', forward_gain_db=0.0, path_gain_db=-22.0, tonal_guard=True)
    bare_nlms = simulate_feedback_loop(tone, fit, 'nlms', forward_gain_db=0.0, path_gain_db=-22.0, tonal_guard=False)

    sl = slice(FS, 2 * FS)
    lvl_ref = rms_to_db_spl(_rms(ref['output'][sl]))
    lvl_guard = rms_to_db_spl(_rms(guarded['output'][sl]))
    lvl_nlms = rms_to_db_spl(_rms(bare_nlms['output'][sl]))

    # Tonal freeze guard keeps adaptation frozen (>95%) with near-zero entrainment error.
    assert guarded['canceller'].frozen_fraction > 0.95
    assert abs(lvl_guard - lvl_ref) < 0.1
    assert float(np.linalg.norm(guarded['canceller'].estimated_path)) < 1e-3
    # Bare NLMS without whitening or tonal guard entrains and shifts the tone level.
    assert abs(lvl_nlms - lvl_ref) > 0.5
    assert isinstance(PEMAFCCanceller(), PEMAFCCanceller)


# ---------------------------------------------------------------------------
# 2. Front-Rear <1 kHz Coherence Wind-Noise Detector
# ---------------------------------------------------------------------------


def test_wind_coherence_detector_attenuates_wind_without_speech_false_triggers() -> None:
    wf, wr = make_wind_noise(2.5, FS, seed=11, level_db_spl=78.0, asymmetry_db=6.0)
    sp = _speech_like(int(2.5 * FS), FS, np.random.default_rng(7)) * spl_to_peak(65.0)
    sf, sr = mic_pair(sp, 0.0, FS)

    dsp_no_wind = SolisonaDSP(PipelineConfig(beamformer_mode='cardioid', wind_enabled=False))
    dsp_wind = SolisonaDSP(PipelineConfig(beamformer_mode='cardioid', wind_enabled=True))
    out_no = dsp_no_wind.left.process(wf, wr)['beamformed']
    out_yes = dsp_wind.left.process(wf, wr)['beamformed']

    assert dsp_wind.left.wind is not None
    assert dsp_wind.left.wind.mean_coherence < 0.35
    assert dsp_wind.left.wind.wind_active_fraction > 0.85
    atten_db = rms_to_db_spl(_rms(out_no[FS // 2:])) - rms_to_db_spl(_rms(out_yes[FS // 2:]))
    assert atten_db > 15.0, f'Expected strong wind attenuation, got {atten_db:.2f} dB'
    assert np.all(np.isfinite(out_yes))

    # Frontal speech in quiet must stay coherent (>0.85) with zero false wind triggers.
    dsp_speech = SolisonaDSP(PipelineConfig(beamformer_mode='cardioid', wind_enabled=True))
    out_sp = dsp_speech.left.process(sf, sr)['beamformed']
    assert dsp_speech.left.wind is not None
    assert dsp_speech.left.wind.mean_coherence > 0.85
    assert dsp_speech.left.wind.wind_active_fraction == 0.0
    assert np.all(np.isfinite(out_sp))


# ---------------------------------------------------------------------------
# 3. Multichannel Low-Level Expansion (<35-40 dB SPL) + EIN bypass flag
# ---------------------------------------------------------------------------


def test_low_level_expansion_quiets_hiss_preserves_55db_speech_and_supports_ein_bypass() -> None:
    fit = fit_audiogram(PRESETS['mild-sloping-hf'])['left']
    band = fit.bands[2]  # 1000 Hz

    # Static transfer curve checks: capped at max_expansion_attenuation_db (8 dB).
    g_20_on = float(gain_for_level(20.0, band, expansion_ratio=1.75, expansion_enabled=True, max_expansion_attenuation_db=8.0))
    g_20_off = float(gain_for_level(20.0, band, expansion_ratio=1.75, expansion_enabled=False, max_expansion_attenuation_db=8.0))
    g_55_on = float(gain_for_level(55.0, band, expansion_ratio=1.75, expansion_enabled=True, max_expansion_attenuation_db=8.0))
    g_55_off = float(gain_for_level(55.0, band, expansion_ratio=1.75, expansion_enabled=False, max_expansion_attenuation_db=8.0))

    assert np.isclose(g_20_off, band.gain_soft_db, atol=1e-9)
    assert np.isclose(g_20_off - g_20_on, 8.0, atol=1e-6)
    assert np.isclose(g_55_on, g_55_off, atol=1e-9)

    # End-to-end audio check: 28 dB SPL mic hiss drops ~8 dB; 55 dB SPL 1 kHz soft speech tone untouched.
    rng = np.random.default_rng(21)
    hiss = _pink(2 * FS, rng)
    hiss = hiss * (spl_to_peak(28.0) / np.sqrt(2.0) / _rms(hiss))
    t = np.arange(2 * FS) / FS
    soft_tone = spl_to_peak(55.0) * np.sin(2.0 * np.pi * 1000.0 * t)

    dsp_on = SolisonaDSP(PipelineConfig(beamformer_mode='omni', expansion_enabled=True, expansion_ratio=2.0, max_expansion_attenuation_db=8.0))
    dsp_off = SolisonaDSP(PipelineConfig(beamformer_mode='omni', expansion_enabled=False))

    hiss_drop = rms_to_db_spl(_rms(dsp_off.left.process(hiss)['output'][FS // 2:])) - rms_to_db_spl(_rms(dsp_on.left.process(hiss)['output'][FS // 2:]))
    tone_diff = abs(rms_to_db_spl(_rms(dsp_on.left.process(soft_tone)['output'][FS // 2:])) - rms_to_db_spl(_rms(dsp_off.left.process(soft_tone)['output'][FS // 2:])))

    assert 6.0 <= hiss_drop <= 8.5
    assert tone_diff < 0.15  # adjacent LR4 crossover skirts contribute <0.1 dB


# ---------------------------------------------------------------------------
# 4. Music Preset Headroom Mode (IM73A135V01 135 dB SPL AOP)
# ---------------------------------------------------------------------------


@pytest.mark.parametrize(
    'preset_mode,style,level_db_spl,expected_max_cr',
    [
        ('music_produced', 'produced', 105.0, 1.3),
        ('music_live', 'live', 110.0, 1.7),
    ],
)
def test_music_preset_headroom_low_thd_and_zero_adc_clips(
    preset_mode: str, style: str, level_db_spl: float, expected_max_cr: float
) -> None:
    cfg = PipelineConfig.for_preset(preset_mode, PRESETS['mild-sloping-hf'])
    assert cfg.beamformer_mode == 'omni'
    assert cfg.feedback_freeze is True
    assert cfg.dnr_enabled is False
    assert cfg.wind_enabled is False
    assert -12.0 <= cfg.adc_pga_backoff_db <= -6.0

    dsp = SolisonaDSP(cfg)
    assert max(b.compression_ratio for b in dsp.left.fitting.bands) <= expected_max_cr

    mus = make_music_signal(2.5, FS, seed=19, level_db_spl=level_db_spl, style=style)
    out = dsp.left.process(mus)['output']
    assert dsp.left.adc_clipped_samples == 0
    assert peak_to_db_spl(float(np.max(np.abs(out)))) <= 110.1
    assert np.all(np.isfinite(out))

    # Verify low THD (< 1%) on a loud 1 kHz sine at the same SPL.
    t = np.arange(FS) / FS
    sine = spl_to_peak(level_db_spl) * np.sin(2.0 * np.pi * 1000.0 * t)
    ys = SolisonaDSP(cfg).left.process(sine)['output'][FS // 2:]
    spec = np.abs(np.fft.rfft(ys * np.hanning(len(ys))))
    freqs = np.fft.rfftfreq(len(ys), 1.0 / FS)
    f1 = spec[int(np.argmin(np.abs(freqs - 1000.0)))]
    harm = float(np.sqrt(sum(spec[int(np.argmin(np.abs(freqs - k * 1000.0)))] ** 2 for k in (2, 3, 4, 5))))
    thd_pct = 100.0 * harm / (f1 + 1e-15)
    assert thd_pct < 1.0, f'{preset_mode} THD too high: {thd_pct:.3f}%'

    # If Clarity is installed in this interpreter, also verify high HAAQI.
    try:
        import benchmark_clarity as bc
        aud = bc.clarity_audiogram('mild-sloping-hf')
        sc = bc.score(mus, out, aud)
        assert sc['haaqi'] > 0.60, f'{preset_mode} HAAQI too low: {sc["haaqi"]:.4f}'
    except ImportError:
        pass


# ---------------------------------------------------------------------------
# 5. Q1.23 / 5.23 ADAU1787 Register Exporter & Float64 vs Q1.23 Verification
# ---------------------------------------------------------------------------


def test_q23_fixed_point_roundtrip_and_sigmadsp_sign_convention() -> None:
    for val in (-0.999, -0.5, 0.0, 0.25, 0.999999):
        assert abs(q1_23_to_float(float_to_q1_23(val)) - val) < 2e-7
    for val in (-15.5, -2.0, 0.0, 1.999, 15.5):
        assert abs(q5_23_to_float(float_to_q5_23(val)) - val) < 2e-7

    sos = lr4(1000.0, 'low', FS)
    recs = sos_to_sigmadsp_biquads(sos)
    # Explicitly verify SigmaDSP negated feedback sign convention (a1_sigma == -a1, a2_sigma == -a2).
    assert np.isclose(q5_23_to_float(recs[0]['q5_23']['a1_sigma']), -sos[0, 4], atol=2e-7)
    assert np.isclose(q5_23_to_float(recs[0]['q5_23']['a2_sigma']), -sos[0, 5], atol=2e-7)
    sos_rt = sigmadsp_biquads_to_sos(recs)
    assert np.allclose(sos_rt, sos, atol=2e-7)


def test_adau1787_export_json_and_c11_header(tmp_path: Path) -> None:
    fitting_path = Path(__file__).resolve().parents[1] / 'output' / 'fitting.json'
    out_json = tmp_path / 'adau1787_regs.json'
    out_hdr = tmp_path / 'solisona_adau1787_regs.h'

    payload = write_adau1787_export(fitting_path, json_path=out_json, header_path=out_hdr)
    assert out_json.exists() and out_hdr.exists()
    parsed = json.loads(out_json.read_text())
    assert len(parsed['filterbank_crossovers']) == 7
    assert set(parsed['ears'].keys()) == {'left', 'right'}
    assert len(parsed['ears']['left']['wdrc_bands']) == 8
    assert 'negated feedback' in parsed['metadata']['biquad_sign_convention'].lower()

    hdr_text = out_hdr.read_text()
    assert '#ifndef SOLISONA_ADAU1787_REGS_H' in hdr_text
    assert 'a1_sigma = -a1' in hdr_text
    assert 'solisona_adau1787_wdrc_left' in hdr_text
    assert 'solisona_adau1787_mpo_right' in hdr_text

    # Compile-check the generated C11 header with gcc if available.
    gcc = shutil.which('gcc')
    if gcc is not None:
        proc = subprocess.run(
            [gcc, '-std=c11', '-Wall', '-Wextra', '-Werror', '-x', 'c', '-fsyntax-only', str(out_hdr)],
            capture_output=True,
            text=True,
            check=False,
        )
        assert proc.returncode == 0, f'C11 header failed gcc check: {proc.stderr}'


def test_float64_vs_q23_quantization_fidelity() -> None:
    fit = fit_audiogram(PRESETS['mild-sloping-hf'])['left']
    sp = _speech_like(2 * FS, FS, np.random.default_rng(31)) * spl_to_peak(68.0)

    clarity_aud = None
    try:
        import benchmark_clarity as bc
        clarity_aud = bc.clarity_audiogram('mild-sloping-hf')
    except ImportError:
        pass

    res = compare_float_vs_q23(sp, fit, clarity_audiogram=clarity_aud)
    assert res['rms_error_db'] < -60.0
    assert res['peak_abs_error'] < 1e-4
    if clarity_aud is not None:
        assert res['haspi_delta'] < 0.01
        assert res['haaqi_delta'] < 0.01
