"""Solisona software DSP simulator.

Research model of the per-ear hearing-aid chain in docs/architecture.md and
docs/clinical-dsp-pillars.md:

    ADC PGA headroom -> 100 Hz HPF -> dual-mic beamformer (+ <1 kHz wind coherence)
    -> PEM-AFC (with tonal freeze guard) / 8-band WDRC (configurable expansion)
    -> Bluetooth audio mixer -> hard MPO limiter

Sample rate is 48 kHz, the Stage 2 ADAU1787 design target.
Not a medical device. See SAFETY.md.
"""

SAMPLE_RATE = 48000

from .adau1787_export import (
    QuantizedWDRC,
    compare_float_vs_q23,
    export_adau1787_fitting,
    float_to_q1_23,
    float_to_q5_23,
    q1_23_to_float,
    q5_23_to_float,
    render_c_header,
    sigmadsp_biquads_to_sos,
    sos_to_sigmadsp_biquads,
    write_adau1787_export,
)
from .audiogram import (
    AUDIOGRAM_FREQS,
    PRESETS,
    Audiogram,
    Fitting,
    fit_audiogram,
    fit_for_music,
    fitting_from_dict,
    load_audiogram,
)
from .beamformer import MIC_SPACING_M, AdaptiveGSC, Beamformer
from .feedback import FeedbackSuppressor
from .mpo import RECEIVER_FULL_SCALE_SPL, MPOLimiter, peak_to_db_spl, spl_to_peak
from .nfxlms import NFXLMSCanceller, PEMAFCCanceller
from .pipeline import PipelineConfig, SolisonaDSP
from .wdrc import BAND_CENTRES_HZ, WDRC
from .wind import WindNoiseDetector

__all__ = [
    "SAMPLE_RATE",
    "AUDIOGRAM_FREQS",
    "Audiogram",
    "Fitting",
    "PRESETS",
    "fit_audiogram",
    "fit_for_music",
    "fitting_from_dict",
    "load_audiogram",
    "Beamformer",
    "MIC_SPACING_M",
    "FeedbackSuppressor",
    "NFXLMSCanceller",
    "PEMAFCCanceller",
    "AdaptiveGSC",
    "WindNoiseDetector",
    "MPOLimiter",
    "RECEIVER_FULL_SCALE_SPL",
    "peak_to_db_spl",
    "spl_to_peak",
    "PipelineConfig",
    "SolisonaDSP",
    "WDRC",
    "BAND_CENTRES_HZ",
    "QuantizedWDRC",
    "compare_float_vs_q23",
    "export_adau1787_fitting",
    "write_adau1787_export",
    "render_c_header",
    "float_to_q1_23",
    "q1_23_to_float",
    "float_to_q5_23",
    "q5_23_to_float",
    "sos_to_sigmadsp_biquads",
    "sigmadsp_biquads_to_sos",
]
