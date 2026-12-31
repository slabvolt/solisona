# Safety

> **Ear safety.** Do not put a receiver in an ear until the hard output ceiling (MPO) has been measured with the receiver in an IEC 711 ear simulator and shown to stay below the limit chosen for the fitting. This is a research project, not a certified medical device.

The bench firmware can drive the receivers to levels that can damage hearing. The rules below apply to every build, test, and contribution.

## Checking the output ceiling on an IEC 711 coupler

The MPO (maximum power output) is the hard ceiling on what the receiver plays into the ear. In the design it is typically around 100 to 110 dB SPL and is set for the individual fitting. The ceiling has to be measured, with the receiver in an IEC 711 ear simulator, before any in-ear use.

The [parts list](docs/bom-sa.md) includes an IEC 711 / 318-4 occluded ear simulator clone, a Behringer UMC22 USB audio interface to record the coupler microphone into a PC, and Room EQ Wizard (REW) for measuring frequency response and level. The clone is not a calibrated reference. Check its readings against a known source, or compare them with an audiologist's test box, before trusting the ceiling it shows. A 3.5 mm to 6.35 mm adapter may be needed for the UMC22 input.

Before trusting the 110.0 dB SPL hard ceiling, calibrate the IEC 60318-4 (711) coupler with a 94/114 dB 1 kHz acoustic calibrator. Published adult RECD values for the HA-1 2 cm³ coupler are +6.3 to +13.7 dB from 1 to 6 kHz, so a reading in a 2 cm³ coupler underestimates the SPL at the eardrum. See [coupler physics](docs/bench-ble-biocompatibility.md#2-coupler-physics-iec-60318-5-vs-iec-60318-4), the [calibrated IEC 711 bench procedure](docs/bench-ble-biocompatibility.md#3-maker-bench-rig-and-acoustic-test-procedures), and the [pre-ear safety checklist](docs/bench-ble-biocompatibility.md#4-pre-ear-safety-gate-checklist).

The same coupler check should answer whether the SGTL5000 headphone output on the Audio Shield drives the 48 ohm Knowles RAB-32257-000 receivers cleanly at the levels needed. That is still an open question in [docs/architecture.md](docs/architecture.md).

Repeat the measurement after any change to gain, the limiter, the codec volume, the receiver, or the output wiring.

## Output limiting in firmware

The DSP chain ends in a hard MPO limiter, a brick-wall ceiling that is the last block before the receiver. Call and music audio from the nRF5340 is mixed in before the limiter, so streamed audio is capped at the same ceiling. A software fault or feedback spike should not be able to push the output past it.

On the Stage 1 Teensy 4.1 firmware, the limiter is a calibrated MPO ceiling in dB SPL. The default is `100.0 dB SPL`. The firmware hard-caps the ceiling at `110.0 dB SPL`. Raising the ceiling needs a two-step confirmation (`MPO_REQ` then `MPO_CONFIRM`). Outputs boot muted on every reset. `ARM` is refused until an IEC 711 coupler calibration offset is confirmed with `CAL_SET`. `MUTE` silences the output again. The firmware emits a `STATUS` line once a second with the armed state, peaks, and ceiling.

The same coupler check still has to happen on the physical IEC 711 ear simulator before any in-ear use. A firmware default is not a measured ceiling.

The Knowles RAB-32257-000 is rated to 118 dB SPL maximum at 10% THD. FDA 21 CFR 800.30 caps OTC output at 111 dB SPL, or 117 dB SPL with active input-controlled compression. The wearable must have a non-bypassable MPO hard limiter in the ADAU1787 output stage. Verify OSPL90 on an IEC 60318-4 (711) or 2 cm³ coupler before any human ear testing. See [acoustic safety limits](docs/standards-power-reliability.md#1-electroacoustic-and-performance-standards).

On the wearable, the planned SafeMute state silences the receiver output. It is entered if the limiter or output monitoring detects a fault, or if the battery falls below the cutoff voltage, where a regulator dropout could otherwise produce uncontrolled output.

## Feedback and gain on the bench

Acoustic feedback happens when sound from the receiver leaks back to the microphones and gets amplified again, which can turn into a loud whistle. The Stage 1 Teensy firmware includes an adaptive 2nd-order feedback notch. A full adaptive feedback canceller for the ADAU1787 remains future work. The shell keeps the microphone and receiver acoustic paths separate.

Keep the microphones and receivers apart on the bench, start with low gain, and keep a hand on the `MUTE` command. Raise per-band gains only toward targets computed from a real audiogram, and measure the output on the coupler again afterwards.

The INMP441 bench microphones have a listed frequency response of 60 Hz to 15 kHz and an SNR of 61 dBA, below the IM73A135 microphones planned for Stage 2. The Knowles RAB-32257-000 has a listed bandwidth of 20 Hz to 11 kHz. Measurements on the bench will reflect those limits.

## Batteries

- Zinc-air cells are activated by removing a tab and take in air through holes in the cell, so the battery door needs an air path.
- Zinc-air voltage falls from about 1.45 V toward 0.9 V, and the cell's internal resistance causes voltage sag during radio bursts. The boost converter has to keep the rails regulated across that range and under load steps.
- Li-ion sleds need a charger, cell protection, and a low-battery cutoff that leads into SafeMute.
- The intermediate bus that both battery options feed is reverse-polarity protected.

## Skin-contact materials

For daily wear, use ISO 10993 tested SLA resins processed according to the manufacturer's instructions for use (Formlabs BioMed, DETAX Freeprint, Dreve FotoTec), or vapour-smoothed biocompatible-grade PA12 SLS. Prolonged contact with intact skin requires at minimum ISO 10993-5 (cytotoxicity), ISO 10993-10 (skin sensitisation), and ISO 10993-23 (skin irritation). Follow the manufacturer's washing and post-curing instructions exactly, and check each material's certification. Restrict uncoated hobby PLA/PETG and consumer SLA prints to bench fit-checks and mechanical mockups of less than 15 minutes. See [biocompatible shell materials](docs/bench-ble-biocompatibility.md#8-biocompatible-3d-printed-shells-and-coatings-iso-10993).

## Recordings

Raw recordings of conversations are personal data. The consent and storage rules for recordings still need to be settled before that feature is released. Until then, treat any recording of other people as needing their consent, and keep recordings out of the repository. The `.gitignore` already excludes `*.wav` files outside `docs/`.

## Not a medical device

Solisona is a research and open-hardware project. It is not a certified medical device, and nothing in this repository is a diagnosis, a prescription, or a substitute for an audiologist. The individual MPO setting and the NAL-NL2 gain table both depend on an audiogram, which is listed as an open question.

The proposed screening for self-fitting asks the eight FDA 21 CFR 800.30(c) red-flag questions and refers the user to an ENT or audiologist when any applies. It also requires the user to be at least 18. See [proposed screening prompts](docs/standards-power-reliability.md#35-proposed-screening-in-appsolisonacom).
