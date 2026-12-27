"""Hard brick-wall MPO limiter, the FastDSP safety stage.

Calibration
-----------
The simulator maps digital peak amplitude to sound pressure with one constant:

    0 dBFS peak (sample value +/-1.0) = 118 dB SPL

118 dB SPL is the listed maximum output of the Knowles RAB-32257-000 receiver.
The same constant is used for microphone signals, so a digital gain of G dB is
an insertion gain of G dB. On real hardware both constants come from IEC 711
coupler and microphone calibration, and they will differ.

    dB SPL = 20*log10(|sample|) + 118          (peak)
    ceiling_amplitude = 10 ** ((MPO_dB_SPL - 118) / 20)

The limiter clips every sample to +/- ceiling. It has no attack or release, so
it cannot be exceeded by any input, including a 0 dBFS impulse. Hard clipping
adds distortion, which is accepted for a safety ceiling that is only reached
on rare peaks.
"""

from __future__ import annotations

import numpy as np

RECEIVER_FULL_SCALE_SPL = 118.0
DEFAULT_MPO_DB_SPL = 100.0
# Absolute research maximum. A user setting above this is rejected.
MAX_MPO_DB_SPL = 110.0


def spl_to_peak(db_spl: float, full_scale_spl: float = RECEIVER_FULL_SCALE_SPL) -> float:
    """Peak sample amplitude of a sine whose peak corresponds to ``db_spl``."""
    return float(10.0 ** ((db_spl - full_scale_spl) / 20.0))


def peak_to_db_spl(peak: float, full_scale_spl: float = RECEIVER_FULL_SCALE_SPL) -> float:
    peak = float(abs(peak))
    if peak <= 0.0:
        return float("-inf")
    return float(20.0 * np.log10(peak) + full_scale_spl)


def rms_to_db_spl(rms: float, full_scale_spl: float = RECEIVER_FULL_SCALE_SPL) -> float:
    """RMS level in dB SPL, where a full-scale sine (RMS 1/sqrt(2)) reads full_scale_spl."""
    rms = float(rms)
    if rms <= 0.0:
        return float("-inf")
    return float(20.0 * np.log10(rms * np.sqrt(2.0)) + full_scale_spl)


def spl_to_rms(db_spl: float, full_scale_spl: float = RECEIVER_FULL_SCALE_SPL) -> float:
    return float(10.0 ** ((db_spl - full_scale_spl) / 20.0) / np.sqrt(2.0))


class MPOLimiter:
    """Sample-by-sample brick-wall ceiling."""

    def __init__(self, ceiling_db_spl: float = DEFAULT_MPO_DB_SPL,
                 full_scale_spl: float = RECEIVER_FULL_SCALE_SPL) -> None:
        self.full_scale_spl = float(full_scale_spl)
        self.ceiling_db_spl = float(ceiling_db_spl)
        self._check(self.ceiling_db_spl)

    @staticmethod
    def _check(ceiling_db_spl: float) -> None:
        if not np.isfinite(ceiling_db_spl):
            raise ValueError("MPO ceiling must be finite")
        if ceiling_db_spl > MAX_MPO_DB_SPL:
            raise ValueError(f"MPO ceiling {ceiling_db_spl} dB SPL is above the {MAX_MPO_DB_SPL} dB SPL research maximum")
        if ceiling_db_spl < 60.0:
            raise ValueError("MPO ceiling below 60 dB SPL is not a useful setting")

    @property
    def ceiling_amplitude(self) -> float:
        return spl_to_peak(self.ceiling_db_spl, self.full_scale_spl)

    def process(self, x: np.ndarray) -> np.ndarray:
        c = self.ceiling_amplitude
        y = np.clip(np.asarray(x, dtype=float), -c, c)
        # Guard against NaN from earlier stages: a non-finite sample is silenced.
        return np.where(np.isfinite(y), y, 0.0)

    @property
    def latency_samples(self) -> int:
        return 0
