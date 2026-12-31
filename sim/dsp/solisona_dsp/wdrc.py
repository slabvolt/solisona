"""Eight-band causal WDRC with configurable multichannel low-level expansion.

Filterbank
----------
Linkwitz-Riley 4th-order (LR4) crossovers, each made of two cascaded
2nd-order Butterworth sections. That is the kind of causal biquad cascade the
ADAU1787 SigmaDSP core runs. The bands are split as a tree from low to high,
and every lower band is passed through the all-pass sum (LP + HP) of each later
crossover, so the eight bands add back to a flat all-pass when all gains are
equal.

Band centres are the audiogram frequencies 250, 500, 1000, 2000, 3000, 4000,
6000 and 8000 Hz. Crossovers sit at the geometric mean of neighbouring centres.

Compressor & Low-Level Expansion
--------------------------------
Each band has an RMS level detector with separate attack and release times.
The gain curve, in dB, is piecewise linear:

* below the expansion threshold (35-40 dB SPL, default per band 40 dB SPL):
  configurable gentle downward expansion (default 1:2, max attenuation
  8 dB) to quiet mic hiss and ambient rustle without touching 50-55 dB SPL
  soft speech. Set expansion_enabled=False for ANSI S3.22 / IEC 60118-0
  Equivalent Input Noise (EIN) verification;
* from the expansion threshold to the kneepoint (50 dB SPL): linear, at the
  soft-speech gain;
* from 50 to 65 and 65 to 80 dB SPL: straight lines through the fitted
  soft, conversational and loud gains;
* above 80 dB SPL: the 65-to-80 dB slope continues, and the band output is
  held at or below that band's MPO.
"""

from __future__ import annotations

import numpy as np
from scipy import signal

from .audiogram import AUDIOGRAM_FREQS, BandFit, Fitting
from .mpo import RECEIVER_FULL_SCALE_SPL, rms_to_db_spl

BAND_CENTRES_HZ = AUDIOGRAM_FREQS.copy()
CROSSOVERS_HZ = np.sqrt(BAND_CENTRES_HZ[:-1] * BAND_CENTRES_HZ[1:])


def lr4(fc: float, kind: str, fs: int) -> np.ndarray:
    sos = signal.butter(2, fc, btype=kind, fs=fs, output="sos")
    return np.vstack([sos, sos])


class Filterbank:
    """Causal 8-band LR4 tree with all-pass compensation."""

    def __init__(self, fs: int = 48000) -> None:
        self.fs = fs
        self.crossovers = CROSSOVERS_HZ.copy()

    def split(self, x: np.ndarray) -> np.ndarray:
        x = np.asarray(x, dtype=float)
        rem = x
        bands = []
        for fc in self.crossovers:
            bands.append(signal.sosfilt(lr4(fc, "low", self.fs), rem))
            rem = signal.sosfilt(lr4(fc, "high", self.fs), rem)
        bands.append(rem)
        for k in range(len(self.crossovers)):
            for fc in self.crossovers[k + 1:]:
                bands[k] = (
                    signal.sosfilt(lr4(fc, "low", self.fs), bands[k])
                    + signal.sosfilt(lr4(fc, "high", self.fs), bands[k])
                )
        return np.vstack(bands)

    def response(self, n: int = 16384) -> tuple[np.ndarray, np.ndarray]:
        imp = np.zeros(n)
        imp[0] = 1.0
        y = self.split(imp).sum(axis=0)
        freqs = np.fft.rfftfreq(n, 1 / self.fs)
        return freqs, np.fft.rfft(y)


def gain_for_level(
    level_db_spl: np.ndarray | float,
    band: BandFit,
    expansion_ratio: float = 2.0,
    expansion_enabled: bool = True,
    max_expansion_attenuation_db: float | None = None,
    expansion_threshold_db_spl: float | None = None,
) -> np.ndarray:
    """Static insertion gain (dB) for an input level in dB SPL.

    When expansion_enabled is False (ANSI/IEC EIN test mode), gain below
    the kneepoint remains flat at band.gain_soft_db.
    """
    L = np.asarray(level_db_spl, dtype=float)
    g50, g65, g80 = band.gain_soft_db, band.gain_conv_db, band.gain_loud_db
    knee = band.kneepoint_db_spl
    exp_thr = band.expansion_threshold_db_spl if expansion_threshold_db_spl is None else float(expansion_threshold_db_spl)

    g = np.empty_like(L)
    if _njit is not None and L.ndim == 1 and L.dtype == np.float64 and L.flags.c_contiguous:
        return _gain_kernel(
            L, float(g50), float(g65), float(g80), float(knee), float(exp_thr), float(band.mpo_db_spl),
            float(expansion_ratio), bool(expansion_enabled),
            float("nan") if max_expansion_attenuation_db is None else float(max_expansion_attenuation_db),
        )
    below = L < exp_thr
    if expansion_enabled and expansion_ratio > 1.0:
        cut = (expansion_ratio - 1.0) * (exp_thr - L[below])
        if max_expansion_attenuation_db is not None:
            cut = np.minimum(cut, max(0.0, float(max_expansion_attenuation_db)))
        g[below] = g50 - cut
    else:
        g[below] = g50

    lin = (L >= exp_thr) & (L <= knee)
    g[lin] = g50
    mid = (L > knee) & (L <= 65.0)
    g[mid] = g50 + (g65 - g50) * (L[mid] - 50.0) / 15.0
    hi = L > 65.0
    g[hi] = g65 + (g80 - g65) * (L[hi] - 65.0) / 15.0

    out = L + g
    over = out > band.mpo_db_spl
    g[over] = band.mpo_db_spl - L[over]
    return g


try:  # numba is optional; the pure-Python path gives identical results.
    from numba import njit as _njit
except Exception:  # pragma: no cover
    _njit = None


def _detect_power(p: np.ndarray, s: float, a_att: float, a_rel: float) -> tuple[np.ndarray, float]:
    out = np.empty_like(p)
    for i in range(len(p)):
        a = a_att if p[i] > s else a_rel
        s = a * s + (1.0 - a) * p[i]
        out[i] = s
    return out, s


if _njit is not None:
    _detect_power = _njit(cache=False)(_detect_power)


if _njit is not None:
    @_njit(cache=False)
    def _gain_kernel(L, g50, g65, g80, knee, exp_thr, mpo, expansion_ratio,
                     expansion_enabled, max_atten):
        g = np.empty_like(L)
        for i in range(len(L)):
            v = L[i]
            if v < exp_thr:
                if expansion_enabled and expansion_ratio > 1.0:
                    cut = (expansion_ratio - 1.0) * (exp_thr - v)
                    if max_atten == max_atten:
                        cut = min(cut, max(0.0, max_atten))
                    val = g50 - cut
                else:
                    val = g50
            elif v >= exp_thr and v <= knee:
                val = g50
            elif v > knee and v <= 65.0:
                val = g50 + (g65 - g50) * (v - 50.0) / 15.0
            elif v > 65.0:
                val = g65 + (g80 - g65) * (v - 65.0) / 15.0
            else:
                val = np.nan
            if v + val > mpo:
                val = mpo - v
            g[i] = val
        return g


class LevelDetector:
    """One-pole asymmetric RMS envelope follower (rate-independent)."""

    def __init__(self, fs: int = 48000, attack_ms: float = 5.0, release_ms: float = 80.0) -> None:
        self.a_att = float(np.exp(-1.0 / (attack_ms * 1e-3 * fs)))
        self.a_rel = float(np.exp(-1.0 / (release_ms * 1e-3 * fs)))
        self.state = 0.0

    def process(self, x: np.ndarray) -> np.ndarray:
        p = np.ascontiguousarray(np.asarray(x, dtype=float) ** 2)
        if _njit is None:
            out = np.empty_like(p)
            s = self.state
            a_att, a_rel = self.a_att, self.a_rel
            for i in range(len(p)):
                a = a_att if p[i] > s else a_rel
                s = a * s + (1.0 - a) * p[i]
                out[i] = s
            self.state = s
            return np.sqrt(out)
        out, self.state = _detect_power(p, float(self.state), self.a_att, self.a_rel)
        return np.sqrt(out)


class WDRC:
    def __init__(
        self,
        fitting: Fitting,
        fs: int = 48000,
        attack_ms: float = 5.0,
        release_ms: float = 80.0,
        expansion_ratio: float = 2.0,
        expansion_enabled: bool = True,
        max_expansion_attenuation_db: float = 8.0,
        expansion_threshold_db_spl: float | None = None,
        full_scale_spl: float = RECEIVER_FULL_SCALE_SPL,
    ) -> None:
        self.fitting = fitting
        self.fs = int(fs)
        self.attack_ms = float(attack_ms)
        self.release_ms = float(release_ms)
        self.expansion_ratio = float(expansion_ratio)
        self.expansion_enabled = bool(expansion_enabled)
        self.max_expansion_attenuation_db = float(max_expansion_attenuation_db)
        self.expansion_threshold_db_spl = expansion_threshold_db_spl
        self.full_scale_spl = float(full_scale_spl)
        self.filterbank = Filterbank(self.fs)
        self.last_band_gain_db: np.ndarray | None = None

    def process(self, x: np.ndarray) -> np.ndarray:
        bands = self.filterbank.split(x)
        out = np.zeros_like(bands)
        gains_db = np.zeros_like(bands)
        for b, band in enumerate(self.fitting.bands):
            det = LevelDetector(self.fs, self.attack_ms, self.release_ms)
            rms = det.process(bands[b])
            level = 20.0 * np.log10(np.maximum(rms * np.sqrt(2.0), 1e-12)) + self.full_scale_spl
            g_db = gain_for_level(
                level,
                band,
                expansion_ratio=self.expansion_ratio,
                expansion_enabled=self.expansion_enabled,
                max_expansion_attenuation_db=self.max_expansion_attenuation_db,
                expansion_threshold_db_spl=self.expansion_threshold_db_spl,
            )
            gains_db[b] = g_db
            out[b] = bands[b] * 10.0 ** (g_db / 20.0)
        self.last_band_gain_db = gains_db
        return out.sum(axis=0)

    def static_output_db_spl(self, input_db_spl: np.ndarray, band_index: int) -> np.ndarray:
        """Steady-state output level of one band, ignoring filter overlap."""
        L = np.asarray(input_db_spl, dtype=float)
        return L + gain_for_level(
            L,
            self.fitting.bands[band_index],
            expansion_ratio=self.expansion_ratio,
            expansion_enabled=self.expansion_enabled,
            max_expansion_attenuation_db=self.max_expansion_attenuation_db,
            expansion_threshold_db_spl=self.expansion_threshold_db_spl,
        )
