"""Fixed-point Q1.23 / 5.23 SigmaDSP register exporter for the ADAU1787.

Converts any 8-band Solisona fitting (Fitting object or fitting.json) into
ADAU1787 FastDSP (24-bit signed Q1.23) and SigmaDSP (28-bit signed 5.23,
stored as sign-extended 32-bit big-endian parameter RAM words) tables:

1. 100 Hz 2nd-order Butterworth high-pass biquad.
2. 8-band LR4 crossover filterbank (7 crossovers x LP + HP x 2 sections = 28 biquads).
3. 8-band WDRC threshold, ratio, gain, expansion and ballistic tables.
4. Broadband MPO ceiling linear peak register (Q1.23) and DAC_VOL0 code.

SigmaDSP Biquad Sign Convention (CRITICAL)
------------------------------------------
Standard Direct Form (scipy.signal.sosfilt, RBJ):
    y[n] = b0*x[n] + b1*x[n-1] + b2*x[n-2] - a1*y[n-1] - a2*y[n-2]

Analog Devices SigmaDSP (ADAU1787 / SigmaStudio General 2nd-Order IIR):
    y[n] = b0*x[n] + b1*x[n-1] + b2*x[n-2] + a1_sigma*y[n-1] + a2_sigma*y[n-2]
where a1_sigma = -a1 and a2_sigma = -a2 (negated feedback coefficients).
Both Q1.23 and 5.23 share the exact fractional scale factor 2^23 = 8,388,608.
"""

from __future__ import annotations

import json
from pathlib import Path
from typing import Any

import numpy as np
from scipy import signal

import math
import zlib

from .audiogram import BandFit, Fitting, fit_for_music, fitting_from_dict
from .mpo import DEFAULT_MPO_DB_SPL, MAX_MPO_DB_SPL, RECEIVER_FULL_SCALE_SPL, MPOLimiter, spl_to_peak
from .pipeline import HIGHPASS_HZ, SAMPLE_RATE, highpass_sos
from .wdrc import CROSSOVERS_HZ, WDRC, _detect_power, gain_for_level, lr4

Q23_SCALE = 1 << 23  # 8,388,608 (2^23)
Q1_23_MIN = -(1 << 23)
Q1_23_MAX = (1 << 23) - 1
Q5_23_MIN = -(1 << 27)
Q5_23_MAX = (1 << 27) - 1

# Normalization full-scale constants for dB parameters stored in Q1.23.
GAIN_DB_FULL_SCALE = 64.0
LEVEL_DB_SPL_FULL_SCALE = 128.0

# ADAU1787 hardware register constants (matching firmware/nrf5340-wearable/src/adau1787_loader.h).
ADAU1787_REG_DAC_VOL0 = 0xC03C
ADAU1787_DAC_VOL_0DB = 0x40

# Canonical register-map version and ADAU1787_RevA.pdf verified safeload addresses.
SOLISONA_ADAU1787_REG_MAP_VERSION = 1
SOLISONA_ADAU1787_NUM_PRESETS = 4
SOLISONA_ADAU1787_MPO_MIN_DSPL = 600
SOLISONA_ADAU1787_MPO_MAX_DSPL = 1100

# ADAU1787 Rev. A Table 18 (p. 45): SigmaDSP Software Safeload Parameter RAM slots.
ADAU1787_SDSP_SL_DATA0 = 0x0001
ADAU1787_SDSP_SL_DATA4 = 0x0005
ADAU1787_SDSP_SL_TARGET = 0x0006      # Target address with offset of -1
ADAU1787_SDSP_SL_NUM_WORDS = 0x0007   # 1..5 words; triggers safeload on next frame

# ADAU1787 Rev. A pp. 42, 169-174: FastDSP Hardware Safeload registers.
ADAU1787_FDSP_SL_ADDR = 0xC06A        # Bits[5:0] instruction index 0..63
ADAU1787_FDSP_SL_P0_3 = 0xC06B        # B0..A2 (20 bytes, 5 x 32-bit BE 5.23)
ADAU1787_FDSP_SL_UPDATE = 0xC07F      # Write 0x01 to trigger atomic frame update

# Canonical Solisona SigmaDSP Parameter RAM map (above 0x0000..0x0007 safeload slots).
SOLISONA_ADAU1787_PARAM_HPF_BASE = 0x0010       # 5 words (1 biquad)
SOLISONA_ADAU1787_PARAM_LR4_LP_BASE = 0x0015    # 70 words (7 x 2 x 5)
SOLISONA_ADAU1787_PARAM_LR4_HP_BASE = 0x005B    # 70 words (7 x 2 x 5)
SOLISONA_ADAU1787_PARAM_WDRC_BASE = 0x00A1      # 88 words (8 bands x 11 words)
SOLISONA_ADAU1787_PARAM_WDRC_STRIDE = 11
SOLISONA_ADAU1787_PARAM_MPO_PEAK = 0x00F9       # 1 word (broadband Q1.23 MPO peak)
SOLISONA_ADAU1787_PARAM_PRESET_FLAGS = 0x00FA   # 1 word (preset id, flags, PGA backoff)

# Preset bitflags matching firmware/nrf5340-wearable/src/adau1787_loader.h.
SOLISONA_PRESET_FLAG_BEAM_CARDIOID = 1 << 0
SOLISONA_PRESET_FLAG_EXPANSION = 1 << 1
SOLISONA_PRESET_FLAG_FEEDBACK_FREEZE = 1 << 2
SOLISONA_PRESET_FLAG_MUSIC_HEADROOM = 1 << 3

# 8-band audiogram centre frequencies (Hz) for 2D Gain x Brightness tilt weights.
BAND_CENTRES_HZ = (250.0, 500.0, 1000.0, 2000.0, 3000.0, 4000.0, 6000.0, 8000.0)


def compute_tilt_weights_q1_23() -> list[int]:
    """2D Gain x Brightness spectral tilt weights in Q1.23 matching app/src/dsp/acclimatisation.ts."""
    log_min = math.log2(BAND_CENTRES_HZ[0])
    log_max = math.log2(BAND_CENTRES_HZ[-1])
    span = log_max - log_min
    return [float_to_q1_23((2.0 * (math.log2(f) - log_min)) / span - 1.0) for f in BAND_CENTRES_HZ]


def compute_mpo_peak_lut_q1_23() -> list[int]:
    """Q1.23 linear peak amplitude LUT for integer MPO 60..110 dB SPL (51 entries)."""
    return [
        float_to_q1_23(spl_to_peak(float(spl), RECEIVER_FULL_SCALE_SPL))
        for spl in range(60, int(MAX_MPO_DB_SPL) + 1)
    ]


def _preset_flags_word(preset_id: int, flags: int, pga_backoff_db_x10: int) -> int:
    """Pack preset id, flags, and signed PGA backoff (0.1 dB) into a 32-bit word."""
    return (
        ((preset_id & 0xFF) << 24)
        | ((flags & 0xFF) << 16)
        | (pga_backoff_db_x10 & 0xFFFF)
    )


def compute_bank_crc32(
    wdrc_bands: list[dict[str, Any]],
    mpo_linear_peak_q1_23: int,
    preset_id: int,
    flags: int,
    pga_backoff_db_x10: int,
) -> int:
    """Canonical IEEE 802.3 CRC32 over the exact big-endian 32-bit ADAU1787 parameter words."""
    buf = bytearray()
    for b in wdrc_bands:
        for key in (
            "gain_soft_db_norm_q1_23",
            "gain_conv_db_norm_q1_23",
            "gain_loud_db_norm_q1_23",
            "kneepoint_norm_q1_23",
            "expansion_threshold_norm_q1_23",
            "compression_ratio_q5_23",
            "expansion_ratio_q5_23",
            "max_expansion_attenuation_norm_q1_23",
            "mpo_linear_q1_23",
            "alpha_attack_q1_23",
            "alpha_release_q1_23",
        ):
            buf.extend(int32_to_be_bytes(int(b[key])))
    buf.extend(int32_to_be_bytes(int(mpo_linear_peak_q1_23)))
    buf.extend(int32_to_be_bytes(_preset_flags_word(preset_id, flags, pga_backoff_db_x10)))
    return zlib.crc32(buf) & 0xFFFFFFFF


def _export_presets(
    base_fitting: Fitting,
    fs: int,
    default_mpo_db_spl: float,
) -> list[dict[str, Any]]:
    """Export all 4 HAP/Solisona presets (0=Quiet, 1=Restaurant, 2=Music, 3=Calls/Stream)."""
    music_fitting = fit_for_music(base_fitting, "music_produced")
    specs = [
        (0, "quiet", base_fitting, 5.0, 80.0, True, 0.0, default_mpo_db_spl,
         SOLISONA_PRESET_FLAG_EXPANSION),
        (1, "restaurant", base_fitting, 5.0, 80.0, True, 0.0, default_mpo_db_spl,
         SOLISONA_PRESET_FLAG_BEAM_CARDIOID | SOLISONA_PRESET_FLAG_EXPANSION),
        (2, "music", music_fitting, 20.0, 500.0, False, -9.0, MAX_MPO_DB_SPL,
         SOLISONA_PRESET_FLAG_FEEDBACK_FREEZE | SOLISONA_PRESET_FLAG_MUSIC_HEADROOM),
        (3, "calls_stream", base_fitting, 5.0, 80.0, True, 0.0, default_mpo_db_spl,
         SOLISONA_PRESET_FLAG_BEAM_CARDIOID | SOLISONA_PRESET_FLAG_EXPANSION),
    ]
    out: list[dict[str, Any]] = []
    for pid, name, fit, att_ms, rel_ms, exp_en, pga_db, mpo_spl, flags in specs:
        ear_exp = _export_ear(
            fit,
            fs=fs,
            attack_ms=att_ms,
            release_ms=rel_ms,
            expansion_ratio=2.0,
            max_expansion_attenuation_db=8.0,
            expansion_enabled=exp_en,
            mpo_db_spl=min(float(mpo_spl), MAX_MPO_DB_SPL),
        )
        pga_x10 = int(round(pga_db * 10.0))
        mpo_peak_q23 = int(ear_exp["mpo_ceiling"]["mpo_linear_peak_q1_23"])
        crc = compute_bank_crc32(ear_exp["wdrc_bands"], mpo_peak_q23, pid, flags, pga_x10)
        out.append({
            "preset_id": pid,
            "name": name,
            "flags": flags,
            "adc_pga_backoff_db_x10": pga_x10,
            "attack_ms": att_ms,
            "release_ms": rel_ms,
            "alpha_attack_q1_23": float_to_q1_23(float(np.exp(-1.0 / (att_ms * 1e-3 * fs)))),
            "alpha_release_q1_23": float_to_q1_23(float(np.exp(-1.0 / (rel_ms * 1e-3 * fs)))),
            "mpo_ceiling": ear_exp["mpo_ceiling"],
            "wdrc_bands": ear_exp["wdrc_bands"],
            "bank_crc32": crc,
        })
    return out


def float_to_q1_23(value: float) -> int:
    """Quantize a float in [-1.0, 1.0 - 2^-23] to signed 24-bit Q1.23."""
    q = int(np.round(float(value) * Q23_SCALE))
    return int(np.clip(q, Q1_23_MIN, Q1_23_MAX))


def q1_23_to_float(q: int) -> float:
    """Dequantize a signed 24-bit Q1.23 integer back to float64."""
    return float(int(q)) / float(Q23_SCALE)


def float_to_q5_23(value: float) -> int:
    """Quantize a float in [-16.0, 16.0 - 2^-23] to signed 28-bit 5.23 (SigmaDSP)."""
    q = int(np.round(float(value) * Q23_SCALE))
    return int(np.clip(q, Q5_23_MIN, Q5_23_MAX))


def q5_23_to_float(q: int) -> float:
    """Dequantize a signed 28-bit 5.23 SigmaDSP integer back to float64."""
    return float(int(q)) / float(Q23_SCALE)


def int32_to_be_bytes(q: int) -> list[int]:
    """Pack a signed 32-bit two's-complement integer into 4 big-endian bytes."""
    u = int(q) & 0xFFFFFFFF
    return [(u >> 24) & 0xFF, (u >> 16) & 0xFF, (u >> 8) & 0xFF, u & 0xFF]


def sos_to_sigmadsp_biquads(sos: np.ndarray) -> list[dict[str, Any]]:
    """Convert scipy SOS [b0, b1, b2, a0, a1, a2] to SigmaDSP 5.23 biquad records.

    Normalizes by a0 and NEGATES a1, a2 (a1_sigma = -a1/a0, a2_sigma = -a2/a0)
    to match Analog Devices SigmaDSP positive-feedback MAC convention.
    """
    sos = np.asarray(sos, dtype=float)
    if sos.ndim == 1:
        sos = sos.reshape(1, 6)
    records: list[dict[str, Any]] = []
    for idx, row in enumerate(sos):
        b0, b1, b2, a0, a1, a2 = [float(v) for v in row]
        b0, b1, b2 = b0 / a0, b1 / a0, b2 / a0
        a1_sigma = -(a1 / a0)
        a2_sigma = -(a2 / a0)
        coeffs = {
            "b0": float_to_q5_23(b0),
            "b1": float_to_q5_23(b1),
            "b2": float_to_q5_23(b2),
            "a1_sigma": float_to_q5_23(a1_sigma),
            "a2_sigma": float_to_q5_23(a2_sigma),
        }
        records.append({
            "section": idx,
            "q5_23": coeffs,
            "be_bytes": {k: int32_to_be_bytes(v) for k, v in coeffs.items()},
            "float_ref": {"b0": b0, "b1": b1, "b2": b2, "a1_sigma": a1_sigma, "a2_sigma": a2_sigma},
        })
    return records


def sigmadsp_biquads_to_sos(records: list[dict[str, Any]]) -> np.ndarray:
    """Reconstruct quantized scipy SOS from exported SigmaDSP 5.23 records."""
    rows = []
    for rec in records:
        q = rec["q5_23"]
        b0 = q5_23_to_float(q['b0'])
        b1 = q5_23_to_float(q['b1'])
        b2 = q5_23_to_float(q['b2'])
        # Undo SigmaDSP negated feedback sign convention for scipy sosfilt.
        a1 = -q5_23_to_float(q['a1_sigma'])
        a2 = -q5_23_to_float(q['a2_sigma'])
        rows.append([b0, b1, b2, 1.0, a1, a2])
    return np.asarray(rows, dtype=float)


def _export_ear(
    fitting: Fitting,
    fs: int,
    attack_ms: float,
    release_ms: float,
    expansion_ratio: float,
    max_expansion_attenuation_db: float,
    expansion_enabled: bool,
    mpo_db_spl: float,
) -> dict[str, Any]:
    a_att = float(np.exp(-1.0 / (attack_ms * 1e-3 * fs)))
    a_rel = float(np.exp(-1.0 / (release_ms * 1e-3 * fs)))
    ceiling = min(float(mpo_db_spl), float(np.min(fitting.mpo)), MAX_MPO_DB_SPL)
    mpo_peak = spl_to_peak(ceiling, RECEIVER_FULL_SCALE_SPL)

    wdrc_bands = []
    for idx, b in enumerate(fitting.bands):
        band_mpo = min(float(b.mpo_db_spl), MAX_MPO_DB_SPL)
        wdrc_bands.append({
            "band": idx,
            "centre_hz": float(b.centre_hz),
            "gain_soft_db": float(b.gain_soft_db),
            "gain_conv_db": float(b.gain_conv_db),
            "gain_loud_db": float(b.gain_loud_db),
            "gain_soft_db_norm_q1_23": float_to_q1_23(b.gain_soft_db / GAIN_DB_FULL_SCALE),
            "gain_conv_db_norm_q1_23": float_to_q1_23(b.gain_conv_db / GAIN_DB_FULL_SCALE),
            "gain_loud_db_norm_q1_23": float_to_q1_23(b.gain_loud_db / GAIN_DB_FULL_SCALE),
            "kneepoint_db_spl": float(b.kneepoint_db_spl),
            "kneepoint_norm_q1_23": float_to_q1_23(b.kneepoint_db_spl / LEVEL_DB_SPL_FULL_SCALE),
            "expansion_threshold_db_spl": float(b.expansion_threshold_db_spl),
            "expansion_threshold_norm_q1_23": float_to_q1_23(b.expansion_threshold_db_spl / LEVEL_DB_SPL_FULL_SCALE),
            "compression_ratio": float(b.compression_ratio),
            "compression_ratio_q5_23": float_to_q5_23(b.compression_ratio),
            "expansion_ratio": float(expansion_ratio),
            "expansion_ratio_q5_23": float_to_q5_23(expansion_ratio),
            "max_expansion_attenuation_db": float(max_expansion_attenuation_db),
            "max_expansion_attenuation_norm_q1_23": float_to_q1_23(max_expansion_attenuation_db / GAIN_DB_FULL_SCALE),
            "expansion_enabled": bool(expansion_enabled),
            "mpo_db_spl": band_mpo,
            "mpo_linear_q1_23": float_to_q1_23(spl_to_peak(band_mpo, RECEIVER_FULL_SCALE_SPL)),
            "alpha_attack_q1_23": float_to_q1_23(a_att),
            "alpha_release_q1_23": float_to_q1_23(a_rel),
        })

    return {
        "ear": fitting.ear,
        "audiogram": fitting.audiogram_name,
        "method": fitting.method,
        "wdrc_bands": wdrc_bands,
        "mpo_ceiling": {
            "mpo_db_spl": ceiling,
            "mpo_linear_peak": mpo_peak,
            "mpo_linear_peak_q1_23": float_to_q1_23(mpo_peak),
            "mpo_linear_peak_be_bytes": int32_to_be_bytes(float_to_q1_23(mpo_peak)),
            "dac_vol0_reg": ADAU1787_REG_DAC_VOL0,
            "dac_vol0_code": ADAU1787_DAC_VOL_0DB,
        },
    }


def load_fittings(source: Fitting | dict[str, Any] | str | Path) -> dict[str, Fitting]:
    """Normalize a Fitting, dict, or fitting.json path into {ear: Fitting}."""
    if isinstance(source, Fitting):
        return {source.ear: source}
    if isinstance(source, (str, Path)):
        data = json.loads(Path(source).read_text())
    elif isinstance(source, dict):
        data = source
    else:
        raise TypeError("source must be a Fitting, dict, or path to fitting.json")
    if 'bands' in data:
        f = fitting_from_dict(data)
        return {f.ear: f}
    out: dict[str, Fitting] = {}
    for ear in ('left', 'right'):
        if ear in data:
            v = data[ear]
            out[ear] = v if isinstance(v, Fitting) else fitting_from_dict(v)
    if not out:
        raise ValueError("No fitting data found (expected bands or left/right keys)")
    return out


def export_adau1787_fitting(
    source: Fitting | dict[str, Any] | str | Path,
    fs: int = SAMPLE_RATE,
    attack_ms: float = 5.0,
    release_ms: float = 80.0,
    expansion_ratio: float = 2.0,
    max_expansion_attenuation_db: float = 8.0,
    expansion_enabled: bool = True,
    mpo_db_spl: float = DEFAULT_MPO_DB_SPL,
) -> dict[str, Any]:
    """Export Solisona 8-band fitting + filterbank to ADAU1787 Q1.23 / 5.23 register payload."""
    fittings = load_fittings(source)
    hp_biquads = sos_to_sigmadsp_biquads(highpass_sos(fs, HIGHPASS_HZ))
    crossovers = []
    for idx, fc in enumerate(CROSSOVERS_HZ):
        crossovers.append({
            "index": idx,
            "crossover_hz": float(fc),
            "lowpass": sos_to_sigmadsp_biquads(lr4(float(fc), "low", fs)),
            "highpass": sos_to_sigmadsp_biquads(lr4(float(fc), "high", fs)),
        })

    ears = {
        ear: _export_ear(
            fit,
            fs=fs,
            attack_ms=attack_ms,
            release_ms=release_ms,
            expansion_ratio=expansion_ratio,
            max_expansion_attenuation_db=max_expansion_attenuation_db,
            expansion_enabled=expansion_enabled,
            mpo_db_spl=mpo_db_spl,
        )
        for ear, fit in fittings.items()
    }

    base_fit = fittings.get("left") or next(iter(fittings.values()))
    presets = _export_presets(base_fit, fs=fs, default_mpo_db_spl=min(float(mpo_db_spl), MAX_MPO_DB_SPL))
    mpo_lut = compute_mpo_peak_lut_q1_23()
    tilt_weights = compute_tilt_weights_q1_23()

    return {
        "metadata": {
            "target": "ADAU1787",
            "reg_map_version": SOLISONA_ADAU1787_REG_MAP_VERSION,
            "sample_rate_hz": int(fs),
            "q23_scale": Q23_SCALE,
            "biquad_format": "SigmaDSP 5.23 (signed 28-bit in 32-bit BE word, LSB = 2^-23)",
            "param_format": "FastDSP/SigmaDSP Q1.23 (signed 24-bit, LSB = 2^-23)",
            "biquad_sign_convention": "a1_sigma = -a1, a2_sigma = -a2 (negated feedback vs scipy sosfilt / RBJ)",
            "gain_db_full_scale": GAIN_DB_FULL_SCALE,
            "level_db_spl_full_scale": LEVEL_DB_SPL_FULL_SCALE,
            "receiver_full_scale_spl": RECEIVER_FULL_SCALE_SPL,
            "mpo_max_db_spl": MAX_MPO_DB_SPL,
            "attack_ms": float(attack_ms),
            "release_ms": float(release_ms),
        },
        "highpass_100hz": hp_biquads,
        "filterbank_crossovers": crossovers,
        "ears": ears,
        "presets": presets,
        "mpo_peak_lut_q1_23": mpo_lut,
        "tilt_weight_q1_23": tilt_weights,
    }


def render_c_header(payload: dict[str, Any]) -> str:
    """Render portable C11 header solisona_adau1787_regs.h for firmware/nrf5340-wearable/."""
    meta = payload["metadata"]
    hp = payload["highpass_100hz"]
    crossovers = payload["filterbank_crossovers"]
    ears = payload["ears"]
    presets = payload.get("presets", [])
    mpo_lut = payload.get("mpo_peak_lut_q1_23", compute_mpo_peak_lut_q1_23())
    tilt_weights = payload.get("tilt_weight_q1_23", compute_tilt_weights_q1_23())
    mpo_max_linear = float_to_q1_23(spl_to_peak(MAX_MPO_DB_SPL, RECEIVER_FULL_SCALE_SPL))
    default_crc = int(presets[0]["bank_crc32"]) if presets else 0

    lines = [
        '/*',
        ' * Solisona ADAU1787 Q1.23 / 5.23 SigmaDSP fixed-point register tables.',
        ' * Generated by scripts/sync-adau1787-regs.py from sim/dsp/solisona_dsp/adau1787_export.py.',
        ' * DO NOT EDIT BY HAND — run scripts/sync-adau1787-regs.py to regenerate.',
        ' * Portable C11, stdint.h / stdbool.h only, zero Zephyr dependency.',
        ' * SPDX-License-Identifier: AGPL-3.0-or-later',
        ' *',
        ' * Fixed-point formats (both share fractional LSB = 2^-23 = 1 / 8388608):',
        ' *   Q1.23 : signed 24-bit [-1.0, +1.0 - 2^-23] for normalized params & MPO ceiling',
        ' *   Q5.23 : signed 28-bit [-16.0, +16.0 - 2^-23] in 32-bit BE SigmaDSP param RAM',
        ' *',
        ' * SigmaDSP biquad feedback sign convention (NEGATED vs scipy/RBJ, ADAU1787 Rev. A):',
        ' *   y[n] = b0*x[n] + b1*x[n-1] + b2*x[n-2] + a1_sigma*y[n-1] + a2_sigma*y[n-2]',
        ' *   where a1_sigma = -a1 and a2_sigma = -a2.',
        ' */',
        '#ifndef SOLISONA_ADAU1787_REGS_H',
        '#define SOLISONA_ADAU1787_REGS_H',
        '',
        '#include <stdbool.h>',
        '#include <stdint.h>',
        '',
        '#ifdef __cplusplus',
        'extern "C" {',
        '#endif',
        '',
        '#if defined(__GNUC__) || defined(__clang__)',
        '#define SOLISONA_ADAU_UNUSED __attribute__((unused))',
        '#else',
        '#define SOLISONA_ADAU_UNUSED',
        '#endif',
        '',
        f'#define SOLISONA_ADAU1787_REG_MAP_VERSION {int(meta.get("reg_map_version", SOLISONA_ADAU1787_REG_MAP_VERSION))}u',
        f'#define SOLISONA_ADAU1787_FS_HZ {int(meta["sample_rate_hz"])}u',
        f'#define SOLISONA_ADAU1787_Q23_SCALE {Q23_SCALE}L',
        f'#define SOLISONA_ADAU1787_Q1_23_MIN ({Q1_23_MIN}L)',
        f'#define SOLISONA_ADAU1787_Q1_23_MAX ({Q1_23_MAX}L)',
        f'#define SOLISONA_ADAU1787_Q5_23_MIN ({Q5_23_MIN}L)',
        f'#define SOLISONA_ADAU1787_Q5_23_MAX ({Q5_23_MAX}L)',
        '#define SOLISONA_ADAU1787_NUM_BANDS 8u',
        f'#define SOLISONA_ADAU1787_NUM_CROSSOVERS {len(crossovers)}u',
        f'#define SOLISONA_ADAU1787_NUM_PRESETS {len(presets) if presets else SOLISONA_ADAU1787_NUM_PRESETS}u',
        f'#define SOLISONA_ADAU1787_GAIN_DB_FS {int(GAIN_DB_FULL_SCALE)}u',
        f'#define SOLISONA_ADAU1787_LEVEL_SPL_FS {int(LEVEL_DB_SPL_FULL_SCALE)}u',
        f'#define SOLISONA_ADAU1787_MPO_MIN_DSPL {SOLISONA_ADAU1787_MPO_MIN_DSPL}u',
        f'#define SOLISONA_ADAU1787_MPO_MAX_DSPL {SOLISONA_ADAU1787_MPO_MAX_DSPL}u',
        f'#define SOLISONA_ADAU1787_MPO_MAX_LINEAR_Q1_23 {mpo_max_linear}L',
        f'#define SOLISONA_ADAU1787_DEFAULT_BANK_CRC32 0x{default_crc:08X}u',
        '',
        '/* ADAU1787 Rev. A Table 18 (p. 45): SigmaDSP Software Safeload Parameter RAM slots. */',
        f'#define ADAU1787_SDSP_SL_DATA0 0x{ADAU1787_SDSP_SL_DATA0:04X}u',
        f'#define ADAU1787_SDSP_SL_DATA4 0x{ADAU1787_SDSP_SL_DATA4:04X}u',
        f'#define ADAU1787_SDSP_SL_TARGET 0x{ADAU1787_SDSP_SL_TARGET:04X}u',
        f'#define ADAU1787_SDSP_SL_NUM_WORDS 0x{ADAU1787_SDSP_SL_NUM_WORDS:04X}u',
        '',
        '/* ADAU1787 Rev. A pp. 42, 169-174: FastDSP Hardware Safeload registers. */',
        f'#define ADAU1787_FDSP_SL_ADDR 0x{ADAU1787_FDSP_SL_ADDR:04X}u',
        f'#define ADAU1787_FDSP_SL_P0_3 0x{ADAU1787_FDSP_SL_P0_3:04X}u',
        f'#define ADAU1787_FDSP_SL_UPDATE 0x{ADAU1787_FDSP_SL_UPDATE:04X}u',
        '',
        '/* Canonical Solisona SigmaDSP Parameter RAM layout (above 0x0000..0x0007). */',
        f'#define SOLISONA_ADAU1787_PARAM_HPF_BASE 0x{SOLISONA_ADAU1787_PARAM_HPF_BASE:04X}u',
        f'#define SOLISONA_ADAU1787_PARAM_LR4_LP_BASE 0x{SOLISONA_ADAU1787_PARAM_LR4_LP_BASE:04X}u',
        f'#define SOLISONA_ADAU1787_PARAM_LR4_HP_BASE 0x{SOLISONA_ADAU1787_PARAM_LR4_HP_BASE:04X}u',
        f'#define SOLISONA_ADAU1787_PARAM_WDRC_BASE 0x{SOLISONA_ADAU1787_PARAM_WDRC_BASE:04X}u',
        f'#define SOLISONA_ADAU1787_PARAM_WDRC_STRIDE {SOLISONA_ADAU1787_PARAM_WDRC_STRIDE}u',
        f'#define SOLISONA_ADAU1787_PARAM_MPO_PEAK 0x{SOLISONA_ADAU1787_PARAM_MPO_PEAK:04X}u',
        f'#define SOLISONA_ADAU1787_PARAM_PRESET_FLAGS 0x{SOLISONA_ADAU1787_PARAM_PRESET_FLAGS:04X}u',
        '',
        f'#define SOLISONA_PRESET_FLAG_BEAM_CARDIOID (1u << 0)',
        f'#define SOLISONA_PRESET_FLAG_EXPANSION (1u << 1)',
        f'#define SOLISONA_PRESET_FLAG_FEEDBACK_FREEZE (1u << 2)',
        f'#define SOLISONA_PRESET_FLAG_MUSIC_HEADROOM (1u << 3)',
        '',
        'struct solisona_adau1787_biquad_q5_23 {',
        '    int32_t b0;',
        '    int32_t b1;',
        '    int32_t b2;',
        '    int32_t a1_sigma; /* -a1 (SigmaDSP positive-feedback MAC convention) */',
        '    int32_t a2_sigma; /* -a2 (SigmaDSP positive-feedback MAC convention) */',
        '};',
        '',
        'struct solisona_adau1787_wdrc_band_q23 {',
        '    uint16_t centre_hz;',
        '    int32_t gain_soft_db_norm_q1_23;         /* gain_soft_db / 64.0 */',
        '    int32_t gain_conv_db_norm_q1_23;         /* gain_conv_db / 64.0 */',
        '    int32_t gain_loud_db_norm_q1_23;         /* gain_loud_db / 64.0 */',
        '    int32_t kneepoint_norm_q1_23;            /* kneepoint_db_spl / 128.0 */',
        '    int32_t expansion_threshold_norm_q1_23;  /* exp_thr_db_spl / 128.0 */',
        '    int32_t compression_ratio_q5_23;         /* CR in 5.23 */',
        '    int32_t expansion_ratio_q5_23;           /* ER in 5.23 */',
        '    int32_t max_exp_atten_norm_q1_23;        /* max_exp_atten_db / 64.0 */',
        '    int32_t mpo_linear_q1_23;                /* peak amplitude rel. 118 dB SPL */',
        '    int32_t alpha_attack_q1_23;              /* exp(-1 / (tau_att * fs)) */',
        '    int32_t alpha_release_q1_23;             /* exp(-1 / (tau_rel * fs)) */',
        '    bool expansion_enabled;',
        '};',
        '',
        'struct solisona_adau1787_mpo_cfg {',
        '    uint16_t mpo_db_spl_x10;',
        '    int32_t mpo_linear_peak_q1_23;',
        '    uint16_t dac_vol0_reg;',
        '    uint8_t dac_vol0_code;',
        '};',
        '',
        'struct solisona_adau1787_preset_q23 {',
        '    uint8_t preset_id;',
        '    uint8_t flags;',
        '    int16_t adc_pga_backoff_db_x10;',
        '    int32_t alpha_attack_q1_23;',
        '    int32_t alpha_release_q1_23;',
        '    struct solisona_adau1787_mpo_cfg mpo;',
        '    struct solisona_adau1787_wdrc_band_q23 bands[SOLISONA_ADAU1787_NUM_BANDS];',
        '    uint32_t bank_crc32;',
        '};',
        '',
        '/* 100 Hz 2nd-order Butterworth high-pass filter (SigmaDSP 5.23). */',
        'static const struct solisona_adau1787_biquad_q5_23 SOLISONA_ADAU_UNUSED solisona_adau1787_hpf_100hz[1] = {',
    ]
    q = hp[0]['q5_23']
    lines.append(f"    {{ {q['b0']}L, {q['b1']}L, {q['b2']}L, {q['a1_sigma']}L, {q['a2_sigma']}L }},")
    lines.append('};')
    lines.append('')
    lines.append('/* 7 LR4 crossover pairs (each pair: 2 LP biquads + 2 HP biquads = 28 biquads). */')
    lines.append('static const struct solisona_adau1787_biquad_q5_23 SOLISONA_ADAU_UNUSED solisona_adau1787_lr4_lp[SOLISONA_ADAU1787_NUM_CROSSOVERS][2] = {')
    for c in crossovers:
        q0, q1 = c['lowpass'][0]['q5_23'], c['lowpass'][1]['q5_23']
        lines.append(f"    /* {c['crossover_hz']:.1f} Hz LP */ {{")
        lines.append(f"        {{ {q0['b0']}L, {q0['b1']}L, {q0['b2']}L, {q0['a1_sigma']}L, {q0['a2_sigma']}L }},")
        lines.append(f"        {{ {q1['b0']}L, {q1['b1']}L, {q1['b2']}L, {q1['a1_sigma']}L, {q1['a2_sigma']}L }},")
        lines.append('    },')
    lines.append('};')
    lines.append('')
    lines.append('static const struct solisona_adau1787_biquad_q5_23 SOLISONA_ADAU_UNUSED solisona_adau1787_lr4_hp[SOLISONA_ADAU1787_NUM_CROSSOVERS][2] = {')
    for c in crossovers:
        q0, q1 = c['highpass'][0]['q5_23'], c['highpass'][1]['q5_23']
        lines.append(f"    /* {c['crossover_hz']:.1f} Hz HP */ {{")
        lines.append(f"        {{ {q0['b0']}L, {q0['b1']}L, {q0['b2']}L, {q0['a1_sigma']}L, {q0['a2_sigma']}L }},")
        lines.append(f"        {{ {q1['b0']}L, {q1['b1']}L, {q1['b2']}L, {q1['a1_sigma']}L, {q1['a2_sigma']}L }},")
        lines.append('    },')
    lines.append('};')
    lines.append('')

    lines.append('/* 2D Gain x Brightness log-frequency spectral tilt weights in Q1.23 (250 Hz..8 kHz). */')
    lines.append('static const int32_t SOLISONA_ADAU_UNUSED solisona_adau1787_tilt_weight_q1_23[SOLISONA_ADAU1787_NUM_BANDS] = {')
    lines.append('    ' + ', '.join(f'{w}L' for w in tilt_weights) + ',')
    lines.append('};')
    lines.append('')

    lines.append('/* Linear peak amplitude LUT in Q1.23 for MPO 60..110 dB SPL (rel. 118 dB SPL FS). */')
    lines.append('#define SOLISONA_ADAU1787_MPO_LUT_LEN 51u')
    lines.append('static const int32_t SOLISONA_ADAU_UNUSED solisona_adau1787_mpo_peak_lut_q1_23[SOLISONA_ADAU1787_MPO_LUT_LEN] = {')
    for i in range(0, len(mpo_lut), 6):
        chunk = mpo_lut[i:i + 6]
        lines.append('    ' + ', '.join(f'{v}L' for v in chunk) + ',')
    lines.append('};')
    lines.append('')

    for ear_name, ear_data in ears.items():
        safe = ear_name.lower()
        lines.append(f'/* WDRC 8-band table ({safe} ear, audiogram: {ear_data["audiogram"]}). */')
        lines.append(f'static const struct solisona_adau1787_wdrc_band_q23 SOLISONA_ADAU_UNUSED solisona_adau1787_wdrc_{safe}[SOLISONA_ADAU1787_NUM_BANDS] = {{')
        for b in ear_data['wdrc_bands']:
            en = 'true' if b['expansion_enabled'] else 'false'
            lines.append(
                f"    {{ {int(b['centre_hz'])}u, {b['gain_soft_db_norm_q1_23']}L, {b['gain_conv_db_norm_q1_23']}L, "
                f"{b['gain_loud_db_norm_q1_23']}L, {b['kneepoint_norm_q1_23']}L, {b['expansion_threshold_norm_q1_23']}L, "
                f"{b['compression_ratio_q5_23']}L, {b['expansion_ratio_q5_23']}L, {b['max_expansion_attenuation_norm_q1_23']}L, "
                f"{b['mpo_linear_q1_23']}L, {b['alpha_attack_q1_23']}L, {b['alpha_release_q1_23']}L, {en} }},"
            )
        lines.append('};')
        mpo = ear_data['mpo_ceiling']
        lines.append(f'static const struct solisona_adau1787_mpo_cfg SOLISONA_ADAU_UNUSED solisona_adau1787_mpo_{safe} = {{')
        lines.append(f"    {int(round(mpo['mpo_db_spl'] * 10))}u, {mpo['mpo_linear_peak_q1_23']}L, 0x{mpo['dac_vol0_reg']:04X}u, 0x{mpo['dac_vol0_code']:02X}u")
        lines.append('};')
        lines.append('')

    if presets:
        lines.append('/* All 4 HAP/Solisona presets: 0=Quiet, 1=Restaurant, 2=Music, 3=Calls/Stream. */')
        lines.append('static const struct solisona_adau1787_preset_q23 SOLISONA_ADAU_UNUSED solisona_adau1787_presets[SOLISONA_ADAU1787_NUM_PRESETS] = {')
        for p in presets:
            mpo = p['mpo_ceiling']
            lines.append(f"    /* Preset {p['preset_id']}: {p['name']} */ {{")
            lines.append(
                f"        {p['preset_id']}u, 0x{p['flags']:02X}u, {int(p['adc_pga_backoff_db_x10'])}, "
                f"{p['alpha_attack_q1_23']}L, {p['alpha_release_q1_23']}L,"
            )
            lines.append(
                f"        {{ {int(round(mpo['mpo_db_spl'] * 10))}u, {mpo['mpo_linear_peak_q1_23']}L, "
                f"0x{mpo['dac_vol0_reg']:04X}u, 0x{mpo['dac_vol0_code']:02X}u }},"
            )
            lines.append('        {')
            for b in p['wdrc_bands']:
                en = 'true' if b['expansion_enabled'] else 'false'
                lines.append(
                    f"            {{ {int(b['centre_hz'])}u, {b['gain_soft_db_norm_q1_23']}L, {b['gain_conv_db_norm_q1_23']}L, "
                    f"{b['gain_loud_db_norm_q1_23']}L, {b['kneepoint_norm_q1_23']}L, {b['expansion_threshold_norm_q1_23']}L, "
                    f"{b['compression_ratio_q5_23']}L, {b['expansion_ratio_q5_23']}L, {b['max_expansion_attenuation_norm_q1_23']}L, "
                    f"{b['mpo_linear_q1_23']}L, {b['alpha_attack_q1_23']}L, {b['alpha_release_q1_23']}L, {en} }},"
                )
            lines.append('        },')
            lines.append(f"        0x{int(p['bank_crc32']):08X}u,")
            lines.append('    },')
        lines.append('};')
        lines.append('')

    lines.extend([
        '#ifdef __cplusplus',
        '}',
        '#endif',
        '',
        '#endif /* SOLISONA_ADAU1787_REGS_H */',
        '',
    ])
    return '\n'.join(lines)


def write_adau1787_export(
    source: Fitting | dict[str, Any] | str | Path,
    json_path: str | Path | None = None,
    header_path: str | Path | None = None,
    **kwargs: Any,
) -> dict[str, Any]:
    """Export payload and optionally write JSON and C header files."""
    payload = export_adau1787_fitting(source, **kwargs)
    if json_path is not None:
        p = Path(json_path)
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_text(json.dumps(payload, indent=2) + '\n')
    if header_path is not None:
        h = Path(header_path)
        h.parent.mkdir(parents=True, exist_ok=True)
        h.write_text(render_c_header(payload))
    return payload


class QuantizedWDRC:
    """Simulate the exact Q1.23 / 5.23 quantized HPF + 8-band LR4 WDRC + MPO chain."""

    def __init__(self, payload: dict[str, Any], ear: str = 'left') -> None:
        self.payload = payload
        self.ear = ear
        self.fs = int(payload['metadata']['sample_rate_hz'])
        self.hp_sos = sigmadsp_biquads_to_sos(payload['highpass_100hz'])
        self.crossovers = [
            (sigmadsp_biquads_to_sos(c['lowpass']), sigmadsp_biquads_to_sos(c['highpass']))
            for c in payload['filterbank_crossovers']
        ]
        ear_data = payload['ears'][ear]
        self.band_params = ear_data['wdrc_bands']
        self.mpo_peak = q1_23_to_float(ear_data['mpo_ceiling']['mpo_linear_peak_q1_23'])

    def _split_q23(self, x: np.ndarray) -> np.ndarray:
        rem = np.asarray(x, dtype=float)
        bands = []
        for lp_sos, hp_sos in self.crossovers:
            bands.append(signal.sosfilt(lp_sos, rem))
            rem = signal.sosfilt(hp_sos, rem)
        bands.append(rem)
        for k in range(len(self.crossovers)):
            for lp_sos, hp_sos in self.crossovers[k + 1:]:
                bands[k] = signal.sosfilt(lp_sos, bands[k]) + signal.sosfilt(hp_sos, bands[k])
        return np.vstack(bands)

    def process(self, x: np.ndarray) -> np.ndarray:
        # Quantize input to 24-bit Q1.23 ADC sample grid.
        xq = np.round(np.clip(np.asarray(x, dtype=float), -1.0, 1.0 - 1.0 / Q23_SCALE) * Q23_SCALE) / Q23_SCALE
        xhp = signal.sosfilt(self.hp_sos, xq)
        bands = self._split_q23(xhp)
        out = np.zeros_like(bands)
        for b_idx, bp in enumerate(self.band_params):
            a_att = q1_23_to_float(bp['alpha_attack_q1_23'])
            a_rel = q1_23_to_float(bp['alpha_release_q1_23'])
            p = np.ascontiguousarray(bands[b_idx] ** 2)
            env, _ = _detect_power(p, 0.0, float(a_att), float(a_rel))
            rms = np.sqrt(env)
            level = 20.0 * np.log10(np.maximum(rms * np.sqrt(2.0), 1e-12)) + RECEIVER_FULL_SCALE_SPL
            # Reconstruct BandFit from quantized Q1.23 / 5.23 values.
            q_band = BandFit(
                centre_hz=float(bp['centre_hz']),
                threshold_db_hl=0.0,
                gain_soft_db=q1_23_to_float(bp['gain_soft_db_norm_q1_23']) * GAIN_DB_FULL_SCALE,
                gain_conv_db=q1_23_to_float(bp['gain_conv_db_norm_q1_23']) * GAIN_DB_FULL_SCALE,
                gain_loud_db=q1_23_to_float(bp['gain_loud_db_norm_q1_23']) * GAIN_DB_FULL_SCALE,
                compression_ratio=q5_23_to_float(bp['compression_ratio_q5_23']),
                kneepoint_db_spl=q1_23_to_float(bp['kneepoint_norm_q1_23']) * LEVEL_DB_SPL_FULL_SCALE,
                expansion_threshold_db_spl=q1_23_to_float(bp['expansion_threshold_norm_q1_23']) * LEVEL_DB_SPL_FULL_SCALE,
                mpo_db_spl=20.0 * np.log10(max(q1_23_to_float(bp['mpo_linear_q1_23']), 1e-12)) + RECEIVER_FULL_SCALE_SPL,
            )
            er = q5_23_to_float(bp['expansion_ratio_q5_23'])
            max_att = q1_23_to_float(bp['max_expansion_attenuation_norm_q1_23']) * GAIN_DB_FULL_SCALE
            g_db = gain_for_level(
                level,
                q_band,
                expansion_ratio=er,
                expansion_enabled=bool(bp['expansion_enabled']),
                max_expansion_attenuation_db=max_att,
            )
            out[b_idx] = bands[b_idx] * (10.0 ** (g_db / 20.0))
        summed = out.sum(axis=0)
        limited = np.clip(summed, -self.mpo_peak, self.mpo_peak)
        # Quantize output to 24-bit Q1.23 DAC sample grid.
        return np.round(limited * Q23_SCALE) / Q23_SCALE


def compare_float_vs_q23(
    x: np.ndarray,
    fitting: Fitting,
    fs: int = SAMPLE_RATE,
    attack_ms: float = 5.0,
    release_ms: float = 80.0,
    expansion_ratio: float = 2.0,
    max_expansion_attenuation_db: float = 8.0,
    expansion_enabled: bool = True,
    mpo_db_spl: float = DEFAULT_MPO_DB_SPL,
    clarity_audiogram: Any | None = None,
) -> dict[str, Any]:
    """Compare float64 HPF+WDRC+MPO against Q1.23/5.23 quantized chain.

    Computes sample-level RMS/peak residual and, when clarity_audiogram is
    supplied (or pyclarity is installed), Clarity HASPI v2 & HAAQI deltas.
    """
    # Float64 reference chain
    hp_f = highpass_sos(fs, HIGHPASS_HZ)
    xhp_f = signal.sosfilt(hp_f, np.asarray(x, dtype=float))
    wdrc_f = WDRC(
        fitting,
        fs=fs,
        attack_ms=attack_ms,
        release_ms=release_ms,
        expansion_ratio=expansion_ratio,
        expansion_enabled=expansion_enabled,
        max_expansion_attenuation_db=max_expansion_attenuation_db,
    )
    ceiling = min(float(mpo_db_spl), float(np.min(fitting.mpo)), MAX_MPO_DB_SPL)
    y_float = MPOLimiter(ceiling).process(wdrc_f.process(xhp_f))

    # Q1.23 / 5.23 quantized chain
    payload = export_adau1787_fitting(
        fitting,
        fs=fs,
        attack_ms=attack_ms,
        release_ms=release_ms,
        expansion_ratio=expansion_ratio,
        max_expansion_attenuation_db=max_expansion_attenuation_db,
        expansion_enabled=expansion_enabled,
        mpo_db_spl=mpo_db_spl,
    )
    y_q23 = QuantizedWDRC(payload, ear=fitting.ear).process(x)

    diff = y_float - y_q23
    sig_rms = float(np.sqrt(np.mean(y_float ** 2))) + 1e-15
    err_rms = float(np.sqrt(np.mean(diff ** 2)))
    err_peak = float(np.max(np.abs(diff)))
    result: dict[str, Any] = {
        "rms_error_db": float(20.0 * np.log10(max(err_rms, 1e-15) / sig_rms)),
        "peak_abs_error": err_peak,
        "y_float": y_float,
        "y_q23": y_q23,
        "payload": payload,
    }

    if clarity_audiogram is not None:
        from clarity.evaluator.haaqi import compute_haaqi
        from clarity.evaluator.haspi import haspi_v2

        ref = np.asarray(x, dtype=float)
        ref_rms = float(np.sqrt(np.mean(ref ** 2))) + 1e-15
        level1 = 65.0
        scale = 1.0 / ref_rms
        ref_s = ref * scale
        yf_s = y_float * scale
        yq_s = y_q23 * scale
        haspi_f, _ = haspi_v2(ref_s, fs, yf_s, fs, clarity_audiogram, level1=level1)
        haspi_q, _ = haspi_v2(ref_s, fs, yq_s, fs, clarity_audiogram, level1=level1)
        haaqi_f = compute_haaqi(yf_s, ref_s, fs, fs, clarity_audiogram, equalisation=1, level1=level1)
        haaqi_q = compute_haaqi(yq_s, ref_s, fs, fs, clarity_audiogram, equalisation=1, level1=level1)
        result["haspi_float64"] = float(haspi_f)
        result["haspi_q23"] = float(haspi_q)
        result["haspi_delta"] = float(abs(haspi_f - haspi_q))
        result["haaqi_float64"] = float(haaqi_f)
        result["haaqi_q23"] = float(haaqi_q)
        result["haaqi_delta"] = float(abs(haaqi_f - haaqi_q))
    return result
