# Safety

> **Ear safety.** Do not put a receiver in an ear until the hard output ceiling (MPO) has been measured with the receiver in an IEC 711 ear simulator and shown to stay below the limit chosen for the fitting. This is a research project, not a certified medical device.

The bench firmware can drive the receivers to levels that can damage hearing. The rules below apply to every build, test, and contribution.

## Checking the output ceiling on an IEC 711 coupler

The MPO (maximum power output) is the hard ceiling on what the receiver plays into the ear. In the design it is typically around 100 to 110 dB SPL and is set for the individual fitting. The ceiling has to be measured, with the receiver in an IEC 711 ear simulator, before any in-ear use.

The [parts list](docs/bom-sa.md) includes an IEC 711 / 318-4 occluded ear simulator clone, a Behringer UMC22 USB audio interface to record the coupler microphone into a PC, and Room EQ Wizard (REW) for measuring frequency response and level. The clone is not a calibrated reference. Check its readings against a known source, or compare them with an audiologist's test box, before trusting the ceiling it shows. A 3.5 mm to 6.35 mm adapter may be needed for the UMC22 input.

The same coupler check should answer whether the SGTL5000 headphone output on the Audio Shield drives the 48 ohm Knowles RAB-32257-000 receivers cleanly at the levels needed. That is still an open question in [docs/architecture.md](docs/architecture.md).

Repeat the measurement after any change to gain, the limiter, the codec volume, the receiver, or the output wiring.

## Output limiting in firmware

The DSP chain ends in a hard MPO limiter, a brick-wall ceiling that is the last block before the receiver. Call and music audio from the nRF5340 is mixed in before the limiter, so streamed audio is capped at the same ceiling. A software fault or feedback spike should not be able to push the output past it.

In the Stage 1 starter sketch, the limiter is an `AudioEffectWaveshaper` with a flat ceiling at `LIMIT_CEILING`, set to 0.25 of digital full scale. That value is not a calibrated SPL figure. Set it from IEC 711 coupler measurements. The codec headphone volume, `CODEC_HEADPHONE_VOLUME`, starts at 0.3.

The sketch starts muted on every boot and stays muted until the serial `arm` command is sent. The firmware README describes `arm` as standing in for the coupler check, so send it only after that check. `mute` silences the output again. Once a second the sketch prints the output state, the left and right output peaks, and the limiter ceiling, which helps confirm the state before and during a test.

On the wearable, the planned SafeMute state silences the receiver output. It is entered if the limiter or output monitoring detects a fault, or if the battery falls below the cutoff voltage, where a regulator dropout could otherwise produce uncontrolled output.

## Feedback and gain on the bench

Acoustic feedback happens when sound from the receiver leaks back to the microphones and gets amplified again, which can turn into a loud whistle. The design counters it with an adaptive feedback canceller, and the shell keeps the microphone and receiver acoustic paths separate. The canceller is not in the starter sketch yet.

Until it is, keep the microphones and receivers apart on the bench, start with low gain, and keep a hand on the `mute` command. The placeholder per-band gains are 0 dB. Raise them only toward targets computed from a real audiogram, and measure the output on the coupler again afterwards.

The INMP441 bench microphones have a listed frequency response of 60 Hz to 15 kHz and an SNR of 61 dBA, below the IM73A135 microphones planned for Stage 2. The Knowles RAB-32257-000 has a listed bandwidth of 20 Hz to 11 kHz. Measurements on the bench will reflect those limits.

## Batteries

- Zinc-air cells are activated by removing a tab and take in air through holes in the cell, so the battery door needs an air path.
- Zinc-air voltage falls from about 1.45 V toward 0.9 V, and the cell's internal resistance causes voltage sag during radio bursts. The boost converter has to keep the rails regulated across that range and under load steps.
- Li-ion sleds need a charger, cell protection, and a low-battery cutoff that leads into SafeMute.
- The intermediate bus that both battery options feed is reverse-polarity protected.

## Recordings

Raw recordings of conversations are personal data. The consent and storage rules for recordings still need to be settled before that feature is released. Until then, treat any recording of other people as needing their consent, and keep recordings out of the repository. The `.gitignore` already excludes `*.wav` files outside `docs/`.

## Not a medical device

open-hearing is a research and open-hardware project. It is not a certified medical device, and nothing in this repository is a diagnosis, a prescription, or a substitute for an audiologist. The individual MPO setting and the NAL-NL2 gain table both depend on an audiogram, which is listed as an open question.
