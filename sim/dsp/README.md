# Solisona software DSP simulator

A Python model of the Solisona hearing-aid signal chain, so the processing can be tested, measured and listened to before any hardware is bought.

The chain follows [docs/architecture.md](../../docs/architecture.md), per ear, at 48 kHz:

```
front + rear mic -> 100 Hz high-pass -> dual-mic beamformer -> 8-band WDRC
                 -> feedback suppressor -> Bluetooth audio mixer -> hard MPO limiter
```

The raw-recording tap is taken after the 100 Hz high-pass, before the beamformer.

> **Not a medical device.** This is a research simulator. It is not a certified hearing aid, not a diagnosis, and not a fitting. The gain prescription is an open approximation, not licensed NAL-NL2. Nothing here replaces an audiologist, and no output of this simulator may be used to decide what goes in an ear. The hard output ceiling still has to be measured on an IEC 711 ear simulator before any in-ear use. See [SAFETY.md](../../SAFETY.md).

## Setup

```bash
cd sim/dsp
python3 -m venv .venv
. .venv/bin/activate
pip install numpy scipy matplotlib pytest
```

WAV files are read and written with the Python standard library, so `soundfile` is not required.

## Run the demo

```bash
python run_demo.py
```

With no input file, the demo builds a 5 second binaural scene: speech-like formant bursts from the front (0°), babble and pink noise from behind (180°), a 3150 Hz feedback whistle from 2.2 s to 3.1 s, and a near full-scale door slam at 3.8 s.

It writes, in `output/`:

| File | Contents |
| --- | --- |
| `demo_raw_noisy.wav` | Left front microphone, before processing |
| `demo_processed_solisona.wav` | Left receiver output, after the full chain and the MPO limiter |
| `solisona-dsp-dashboard.png` | Audiogram and gains, WDRC curve with the MPO ceiling, beamformer polar plot, limiter transient |
| `fitting.json` | Per-band gains, compression ratios, kneepoints and MPO for both ears |
| `demo_summary.json` | Peak levels before and after the limiter, and latency |

The two demo WAVs share one playback gain, so the level difference between them is the gain the DSP applied. The raw file is scaled to -1 dBFS.

### Your own audiogram and recordings

```bash
python run_demo.py --audiogram presets/moderate-cookie-bite.json
python run_demo.py --preset moderate-cookie-bite --mode omni --mpo 95
python run_demo.py --input my_recording.wav --audiogram my_audiogram.json
```

Audiogram JSON:

```json
{
  "name": "example",
  "frequencies_hz": [250, 500, 1000, 2000, 3000, 4000, 6000, 8000],
  "left_db_hl": [15, 20, 25, 35, 45, 55, 60, 65],
  "right_db_hl": [15, 20, 25, 40, 50, 55, 65, 70]
}
```

Input WAV channels:

| Channels | Meaning |
| --- | --- |
| 1 | Mono, used as the front microphone of both ears (omnidirectional path) |
| 2 | Left ear and right ear, front microphones only |
| 4 | Left front, left rear, right front, right rear |

Other sample rates are resampled to 48 kHz. `--mpo` is the user ceiling in dB SPL. The limiter uses the lower of that cap and the lowest per-band MPO from the fitting. Values above 110 dB SPL are rejected.

## Tests

```bash
python -m pytest -s tests
```

The tests check that a 0 dBFS impulse and a 0 dBFS sweep never exceed the MPO ceiling, that cardioid mode attenuates sound from behind, that a sloping high-frequency loss gets more gain for a quiet 4 kHz tone than for a loud one, that a howl is notched without moving nearby speech components, and that the group delay stays inside the latency target.

## What each block does

**Level calibration.** A digital peak of 1.0 (0 dBFS) is treated as 118 dB SPL, the listed maximum output of the Knowles RAB-32257-000 receiver. The same constant is used on the microphone side, so a digital gain in dB is an insertion gain in dB. Real hardware needs separate microphone and coupler calibrations.

**Fitting (`audiogram.py`).** Thresholds at 250 Hz to 8 kHz for each ear. The 65 dB SPL insertion gain starts from the published NAL-R formula (Byrne and Dillon, 1986), minus 2 dB to reflect that NAL-NL2 gives adults slightly less gain than the older rules. Gain at 50 dB SPL is higher and gain at 80 dB SPL is lower, with a compression ratio that rises with hearing loss. This is an open research approximation of NAL-NL2 behaviour, not the licensed NAL-NL2 procedure. Presets: `mild-sloping-hf` and `moderate-cookie-bite`.

**Beamformer (`beamformer.py`).** 11 mm end-fire pair. Cardioid mode delays the rear microphone by 32.1 µs (1.54 samples at 48 kHz) with a 3rd-order Lagrange fractional delay and subtracts it from the front microphone, as in the architecture notes and the Teensy bench firmware. A minimum-phase filter restores the frontal low-frequency response. Omni mode passes the front microphone only.

Adaptive GSC mode (`adaptive_gsc`) keeps the frontal cardioid as the upper branch and uses a blocking branch that nulls frontal speech. A short adaptive FIR subtracts the blocking signal from the upper branch, with adaptation frozen while frontal speech dominates.

**WDRC (`wdrc.py`).** Eight causal Linkwitz-Riley 4th-order bands, built from biquads, with all-pass compensation so equal gains sum flat. Band centres are the audiogram frequencies. Each band has an RMS detector (5 ms attack, 80 ms release by default) and a piecewise-linear gain curve: expansion below 40 dB SPL, linear gain up to the 50 dB SPL kneepoint, compression through 65 and 80 dB SPL, and a per-band MPO.

**Feedback suppressor (`feedback.py`).** A causal adaptive notch. It engages when one narrow peak above 1.5 kHz holds most of the energy, and releases afterwards. It stands in for the adaptive feedback canceller planned for the ADAU1787, which subtracts an estimate of the leakage path instead of notching the tone.

**NFXLMS (`nfxlms.py`).** Optional prediction-error adaptive feedback canceller. Set `feedback_mode="nfxlms"` to estimate the receiver-to-microphone leakage path and subtract that estimate before the WDRC. The default pipeline still uses the adaptive notch.

**Clarity benchmark (`benchmark_clarity.py`).** Compares the fixed cardioid plus notch chain with adaptive GSC plus NFXLMS, using Clarity HASPI v2 and HAAQI when `pyclarity` is installed. It writes `output/clarity_benchmark.json` and related WAV and PNG files.

**MPO limiter (`mpo.py`).** Sample-by-sample brick-wall clip, no attack, no lookahead, and the last block before the output. Default ceiling 100 dB SPL.

## Latency

There is no block buffering. The delay is the group delay of the causal filters: about 3.9 ms at 250 Hz, 1.4 ms at 1 kHz and under 0.5 ms at 4 kHz, inside the 6 to 8 ms target in the architecture notes.

## Sample rate note

The simulator runs at 48 kHz, the Stage 2 target. The Teensy Audio library on the Stage 1 bench runs at 44.1 kHz, so bench comparisons should resample or account for the difference. Both the simulator and the Teensy firmware use a 3rd-order Lagrange fractional delay for the rear microphone.
