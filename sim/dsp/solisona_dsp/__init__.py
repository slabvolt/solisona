"""Solisona software DSP simulator.

Research model of the per-ear hearing-aid chain in docs/architecture.md:

    100 Hz HPF -> dual-mic beamformer -> 8-band WDRC (NAL-NL2-inspired fit)
    -> feedback suppressor -> Bluetooth audio mixer -> hard MPO limiter

Sample rate is 48 kHz, the Stage 2 ADAU1787 design target.
Not a medical device. See SAFETY.md.
"""

SAMPLE_RATE = 48000

from .audiogram import AUDIOGRAM_FREQS, PRESETS, Audiogram, Fitting, fit_audiogram, load_audiogram
from .beamformer import MIC_SPACING_M, Beamformer
from .feedback import FeedbackSuppressor
from .nfxlms import NFXLMSCanceller
from .beamformer import AdaptiveGSC
from .mpo import RECEIVER_FULL_SCALE_SPL, MPOLimiter, peak_to_db_spl, spl_to_peak
from .pipeline import PipelineConfig, SolisonaDSP
from .wdrc import BAND_CENTRES_HZ, WDRC

__all__ = [
    "SAMPLE_RATE",
    "AUDIOGRAM_FREQS",
    "Audiogram",
    "Fitting",
    "PRESETS",
    "fit_audiogram",
    "load_audiogram",
    "Beamformer",
    "MIC_SPACING_M",
    "FeedbackSuppressor",
    "NFXLMSCanceller",
    "AdaptiveGSC",
    "MPOLimiter",
    "RECEIVER_FULL_SCALE_SPL",
    "peak_to_db_spl",
    "spl_to_peak",
    "PipelineConfig",
    "SolisonaDSP",
    "WDRC",
    "BAND_CENTRES_HZ",
]
