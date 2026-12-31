"""Audiogram model and an open NAL-NL2-inspired prescriptive fitter.

The fitter is an open-source research approximation. It is NOT the licensed
NAL-NL2 software from the National Acoustic Laboratories, and it does not
reproduce NAL-NL2 tables. It borrows the published structure of the earlier
NAL-R linear rule (Byrne and Dillon, 1986) for the conversational (65 dB SPL)
insertion gain, then adds a level dependence, compression ratios and MPO
ceilings that follow the broad behaviour described for NAL-NL2: more gain for
soft speech, less gain for loud sound, and higher compression ratios where the
hearing loss is greater.

Use it to explore the DSP. Do not use it to fit a person.
"""

from __future__ import annotations

import json
from dataclasses import dataclass, field
from pathlib import Path

import numpy as np

AUDIOGRAM_FREQS = np.array([250, 500, 1000, 2000, 3000, 4000, 6000, 8000], dtype=float)

# NAL-R correction constants C(f), in dB (Byrne & Dillon, 1986).
# 8000 Hz is not in the original table; -2 dB is used, the same as 6000 Hz.
_NALR_C = {
    250: -17.0,
    500: -8.0,
    1000: 1.0,
    2000: -1.0,
    3000: -2.0,
    4000: -2.0,
    6000: -2.0,
    8000: -2.0,
}


@dataclass
class Audiogram:
    """Pure-tone thresholds in dB HL at the eight standard frequencies."""

    left: np.ndarray
    right: np.ndarray
    name: str = "custom"
    freqs: np.ndarray = field(default_factory=lambda: AUDIOGRAM_FREQS.copy())

    def __post_init__(self) -> None:
        self.left = np.asarray(self.left, dtype=float)
        self.right = np.asarray(self.right, dtype=float)
        self.freqs = np.asarray(self.freqs, dtype=float)
        if self.left.shape != self.freqs.shape or self.right.shape != self.freqs.shape:
            raise ValueError("left and right thresholds must have one value per frequency")

    def ear(self, side: str) -> np.ndarray:
        side = side.lower()
        if side in ("l", "left"):
            return self.left
        if side in ("r", "right"):
            return self.right
        raise ValueError("side must be 'left' or 'right'")

    def to_dict(self) -> dict:
        return {
            "name": self.name,
            "frequencies_hz": [int(f) for f in self.freqs],
            "left_db_hl": [float(v) for v in self.left],
            "right_db_hl": [float(v) for v in self.right],
        }


def load_audiogram(path: str | Path) -> Audiogram:
    """Load an audiogram JSON file.

    Expected keys: ``frequencies_hz`` (optional, must match the eight standard
    frequencies if given), ``left_db_hl``, ``right_db_hl``, and optional ``name``.
    """
    data = json.loads(Path(path).read_text())
    freqs = np.asarray(data.get("frequencies_hz", AUDIOGRAM_FREQS), dtype=float)
    if not np.array_equal(freqs, AUDIOGRAM_FREQS):
        raise ValueError(f"frequencies_hz must be {AUDIOGRAM_FREQS.astype(int).tolist()}")
    return Audiogram(
        left=data["left_db_hl"],
        right=data["right_db_hl"],
        name=data.get("name", Path(path).stem),
        freqs=freqs,
    )


def save_audiogram(audiogram: Audiogram, path: str | Path) -> None:
    Path(path).write_text(json.dumps(audiogram.to_dict(), indent=2) + "\n")


PRESETS: dict[str, Audiogram] = {
    # Typical age-related (presbycusis) sloping high-frequency loss.
    "mild-sloping-hf": Audiogram(
        left=[15, 20, 25, 35, 45, 55, 60, 65],
        right=[15, 20, 25, 40, 50, 55, 65, 70],
        name="mild-sloping-hf",
    ),
    # Moderate loss worst in the mid frequencies, better at the edges.
    "moderate-cookie-bite": Audiogram(
        left=[25, 40, 55, 60, 55, 45, 35, 30],
        right=[25, 45, 55, 60, 55, 40, 35, 30],
        name="moderate-cookie-bite",
    ),
}


@dataclass
class BandFit:
    centre_hz: float
    threshold_db_hl: float
    gain_soft_db: float  # insertion gain for 50 dB SPL input
    gain_conv_db: float  # insertion gain for 65 dB SPL input
    gain_loud_db: float  # insertion gain for 80 dB SPL input
    compression_ratio: float  # between 50 and 80 dB SPL
    kneepoint_db_spl: float
    expansion_threshold_db_spl: float
    mpo_db_spl: float


@dataclass
class Fitting:
    """Per-band prescription for one ear."""

    ear: str
    audiogram_name: str
    bands: list[BandFit]
    method: str = (
        "Open NAL-NL2-inspired research approximation "
        "(NAL-R base at 65 dB SPL plus level-dependent compression). "
        "Not licensed NAL-NL2."
    )

    def gains(self, level: str) -> np.ndarray:
        attr = {"soft": "gain_soft_db", "conv": "gain_conv_db", "loud": "gain_loud_db"}[level]
        return np.array([getattr(b, attr) for b in self.bands])

    @property
    def mpo(self) -> np.ndarray:
        return np.array([b.mpo_db_spl for b in self.bands])

    def to_dict(self) -> dict:
        return {
            "ear": self.ear,
            "audiogram": self.audiogram_name,
            "method": self.method,
            "bands": [b.__dict__ for b in self.bands],
        }


def nal_r_insertion_gain(thresholds_db_hl: np.ndarray, freqs: np.ndarray = AUDIOGRAM_FREQS) -> np.ndarray:
    """Published NAL-R real-ear insertion gain (Byrne & Dillon, 1986).

    IG(f) = 0.15 * PTA + 0.31 * HL(f) + C(f)
    PTA is the average of the 500, 1000 and 2000 Hz thresholds.
    """
    hl = np.asarray(thresholds_db_hl, dtype=float)
    freqs = np.asarray(freqs, dtype=float)
    idx = {int(f): i for i, f in enumerate(freqs)}
    pta = np.mean([hl[idx[500]], hl[idx[1000]], hl[idx[2000]]])
    c = np.array([_NALR_C[int(f)] for f in freqs])
    return 0.15 * pta + 0.31 * hl + c


def _compression_ratio(hl: float) -> float:
    """Higher loss gives a higher ratio: about 1.3 for mild loss, 2.5 for severe."""
    return float(np.clip(1.0 + max(hl, 0.0) / 45.0, 1.0, 3.2))


def _band_mpo(hl: float) -> float:
    """Research MPO estimate in dB SPL, rising gently with hearing loss.

    Stays inside the 100 to 110 dB SPL range mentioned in docs/architecture.md
    for losses up to about 80 dB HL, and is capped at 110 dB SPL.
    """
    return float(np.clip(100.0 + 0.12 * max(hl - 20.0, 0.0), 100.0, 110.0))


def fit_ear(thresholds_db_hl: np.ndarray, ear: str = "left", name: str = "custom") -> Fitting:
    hl = np.asarray(thresholds_db_hl, dtype=float)
    base = nal_r_insertion_gain(hl)
    # NAL-NL2 prescribes slightly less gain than NAL-R/NL1 for adults at
    # conversational level. A flat 2 dB reduction stands in for that trend.
    conv = np.maximum(base - 2.0, 0.0)

    bands: list[BandFit] = []
    for i, f in enumerate(AUDIOGRAM_FREQS):
        cr = _compression_ratio(hl[i])
        slope = 1.0 - 1.0 / cr  # gain reduction per dB of input increase
        g65 = float(conv[i])
        g50 = min(g65 + 15.0 * slope, 45.0)
        g80 = max(g65 - 15.0 * slope, 0.0)
        bands.append(
            BandFit(
                centre_hz=float(f),
                threshold_db_hl=float(hl[i]),
                gain_soft_db=round(g50, 2),
                gain_conv_db=round(g65, 2),
                gain_loud_db=round(g80, 2),
                compression_ratio=round(cr, 2),
                kneepoint_db_spl=50.0,
                expansion_threshold_db_spl=40.0,
                mpo_db_spl=round(_band_mpo(hl[i]), 1),
            )
        )
    return Fitting(ear=ear, audiogram_name=name, bands=bands)


def fit_audiogram(audiogram: Audiogram) -> dict[str, Fitting]:
    return {
        "left": fit_ear(audiogram.left, "left", audiogram.name),
        "right": fit_ear(audiogram.right, "right", audiogram.name),
    }

def fitting_from_dict(data: dict) -> Fitting:
    """Reconstruct a Fitting from a serialized fitting.json ear dictionary."""
    bands = [BandFit(**b) for b in data['bands']]
    return Fitting(
        ear=str(data.get('ear', 'left')),
        audiogram_name=str(data.get('audiogram', data.get('audiogram_name', 'custom'))),
        bands=bands,
        method=str(data.get('method', 'loaded')),
    )


def fit_for_music(fitting: Fitting, mode: str = 'music_produced') -> Fitting:
    """Adapt a speech fitting for produced or live acoustic music.

    Anchored to docs/clinical-dsp-pillars.md Section 4:
    - music_produced: near-linear compression (1.0-1.3:1, capped at 1.2:1)
      so studio-mastered music is not pumped.
    - music_live: slow low-ratio WDRC (<= 1.5-1.7:1, capped at 1.6:1)
      to preserve wide dynamic peaks in live acoustic/orchestral music.
    Per-band MPO ceilings stay strictly <= 110 dB SPL.
    """
    if mode not in ('music_produced', 'music_live'):
        raise ValueError("mode must be 'music_produced' or 'music_live'")
    max_cr = 1.20 if mode == 'music_produced' else 1.60
    # Slightly lower conversational gain by 2 dB in music mode to preserve
    # headroom for high-crest-factor musical transients without hitting MPO.
    gain_trim = 2.0 if mode == 'music_produced' else 1.5
    music_bands: list[BandFit] = []
    for b in fitting.bands:
        cr = min(b.compression_ratio, max_cr)
        slope = 1.0 - 1.0 / cr
        g65 = max(0.0, b.gain_conv_db - gain_trim)
        g50 = min(g65 + 15.0 * slope, 45.0)
        g80 = max(g65 - 15.0 * slope, 0.0)
        # Smooth WDRC RMS ceiling at 100 dB SPL leaves 10 dB crest-factor headroom
        # below the 110 dB SPL broadband brick-wall safety limiter so 105-115 dB SPL
        # music peaks stay clean with near-zero hard clipping.
        mpo = 100.0
        music_bands.append(
            BandFit(
                centre_hz=b.centre_hz,
                threshold_db_hl=b.threshold_db_hl,
                gain_soft_db=round(g50, 2),
                gain_conv_db=round(g65, 2),
                gain_loud_db=round(g80, 2),
                compression_ratio=round(cr, 2),
                kneepoint_db_spl=55.0,
                expansion_threshold_db_spl=35.0,
                mpo_db_spl=round(mpo, 1),
            )
        )
    return Fitting(
        ear=fitting.ear,
        audiogram_name=fitting.audiogram_name,
        bands=music_bands,
        method=f'{fitting.method} [{mode}]',
    )
