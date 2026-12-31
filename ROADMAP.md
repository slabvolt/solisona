# Roadmap

The stages follow [docs/architecture.md](docs/architecture.md). Dates are not set. Nothing on the parts list has been ordered, and the Teensy firmware has not been run on hardware.

## Where things stand

- Architecture, decision records [ADR-001](docs/decisions/0001-dual-chip-dsp-and-ble-architecture.md) to [ADR-005](docs/decisions/0005-companion-app-and-ble-protocol.md), the [South African parts list](docs/bom-sa.md), and the [power budget](docs/power-budget.md) are written.
- The [Teensy 4.1 bench firmware](firmware/teensy-bench/README.md) implements a 3rd-order Lagrange fractional-delay beamformer, an 8-band Linkwitz-Riley WDRC filterbank, an adaptive feedback notch, a hard MPO limiter (`<= 110 dB SPL`, default `100 dB SPL`), Mic/Stream Blend (`0x0007`), Comfort DSP (`0x0008`), lock-free 3-channel microSD WAV logging, and the Web Serial protocol. Host C++17 tests exist. The firmware has not been run on hardware. A full ADAU1787 adaptive feedback canceller remains future work.
- The Stage 2 Rev A.3 PCB is 87.3% routed (`214/245` connections, `31` open, 0 DRC violations) and is not yet fab-ready. See [docs/hardware-wearable-revA.md](docs/hardware-wearable-revA.md).
- The Rev A.3 sealed shell and the overnight dry-and-charge dock are in [cad/README.md](cad/README.md). CAD now uses a J1 Option B wiping pocket and a relocated `H2`. The current PCB still has `SW1`, no BMI270, `J1` at `(104.8, 109.5)`, and `H2` at `(122.65, 109.65)`.
- The [nRF5340 wearable firmware](firmware/nrf5340-wearable/README.md) is a Zephyr / NCS 2.7+ scaffold. The portable C11 core is host-tested against stubs. It has not been built with a real NCS tree. The ADAU1787 boot image is still a placeholder.
- The [companion PWA](app/README.md) implements Blend, Comfort, diagnostic logging control, and offline JSON profile backup (`schema_version: 2`, with v1 import).

## Phase 0: PC only

- Get an audiogram. It is needed for the NAL-NL2 gain table and the individual MPO setting.
- Map the audiogram to NAL-NL2 gain targets.
- Try multi-band compression and EQ through wired earbuds.

## Stage 1: Teensy 4.1 bench

Hardware: Teensy 4.1, Audio Shield Rev D, 4x INMP441, 2x Knowles RAB-32257-000 receivers, IEC 711 coupler, and a USB audio interface.

- Order the buy-first parts. The parts list estimates R8,351.57 including bench tools, or R7,922.57 without the TS101 power supply if a USB-C PD laptop charger is available. Both stages together are R15,698.91.
- Wire the bench as in the [pin and bus map](docs/architecture.md#stage-1-bench-pin-and-bus-map) and run the Teensy firmware on hardware.
- Calibrate the IEC 711 clone coupler against a known source, then measure the MPO ceiling before any in-ear use.
- Check whether the SGTL5000 headphone output drives the 48 ohm receivers cleanly at the levels needed.
- Measure the latency of the bench chain at the chosen block size. The target is under 6 to 8 ms from microphone to receiver.
- The Teensy firmware already uses a 3rd-order Lagrange fractional delay for the 11 mm beamformer, an 8-band Linkwitz-Riley WDRC, and an adaptive feedback notch. Keep each DSP block separate so the chain can move to the ADAU1787 later.
- Port a full adaptive feedback canceller to the ADAU1787. The Teensy firmware currently uses an adaptive notch. The Tympan_Library and `sim/dsp` NFXLMS path are references for that later work.

## Stage 1B: wireless on the bench

Hardware: Stage 1 plus 2x nRF5340 Audio DK. The parts list estimates R7,347.34 for the two boards, including estimated import charges.

- Test binaural synchronisation between left and right.
- Test calls and music mixing.
- Test raw PCM transport, and measure whether 512 kbps stereo PCM over BLE 2M PHY is reliable next to the head.
- Account for clock drift between the Teensy's two I2S ports if binaural processing compares the ears sample by sample.

## Stage 2: wearable

Hardware: a custom PCB with an ADAU1787 and an nRF5340 in a modular BTE/RIC shell.

- Port the DSP chain to the ADAU1787 in SigmaStudio, splitting blocks between the FastDSP engine and the 50 MIPS SigmaDSP core. The EVAL-ADAU1787Z evaluation board is an optional way to check the port on real silicon.
- Finish routing the Rev A.3 PCB. The ADAU1787 is a 42-ball WLCSP at 0.35 mm pitch, so the board needs assembly by a service such as JLCPCB, likely with HDI routing. Routing is currently 87.3% complete with 31 connections still open, so the board is not yet fab-ready.
- Build the power tree: zinc-air through a boost converter, or the Li-ion sled through a buck, into a reverse-polarity-protected 2.1 V bus, then separate 1.8 V analog, 1.8 V digital and RF, and 0.9 V core rails.
- Build the shell as four screwed modules: the main PCB in a two-piece 3D-printed shell, a detachable RIC wire and receiver on a micro 2-pin connector, a swappable battery door or sled, and microphone ports with replaceable mesh or wax filters. The Rev A.3 sealed shell and dry-and-charge dock CAD are in [cad/README.md](cad/README.md). CAD uses a J1 Option B wiping pocket. The PCB on `main` still has the earlier `J1` and `H2` coordinates.
- Decide the shell material, which must be suitable for skin contact, the battery bay dimensions, and the RIC connector part.
- Place the nRF5340 antenna on the outer or top spine of the shell with a ground keep-out, because head tissue attenuates 2.4 GHz.
- Compare other Knowles receiver models for high-frequency response, since the RAB-32257-000 is listed at 20 Hz to 11 kHz.

### Power

- Start with a Size 13 zinc-air door, with a Size 675 option for longer runtime.
- Add the drop-in Li-ion sled later, either a Varta CP1254 A4 coin cell (70 mAh nominal / 77 mAh typical, 4.30 V charge) or a 100 to 130 mAh pouch. CAD for an overnight dry-and-charge dock is in [cad/README.md](cad/README.md). The dock has not been printed or electrically tested.
- Measure the ADAU1787 current in a mono 16 to 24 kHz configuration, the nRF5340 average current, zinc-air voltage under transmit bursts, and regulator efficiency. The optimised target is about 10 to 11 mW per ear in hearing-aid mode, which would give a Size 13 cell about 30 h.

### Wireless, recording, and fitting

- Run LE Audio on the nRF5340 with the nRF Connect SDK: HAP for hearing-aid control, TMAP for calls and music, and CSIP for binaural synchronisation. Phone support for LE Audio is still growing. A Zephyr / NCS 2.7+ scaffold is in [firmware/nrf5340-wearable/](firmware/nrf5340-wearable/README.md). It has not been built against a real NCS tree, and the ADAU1787 DSP program is still pending.
- Build the phone app for fitting, calls, music, and recording, including the second uncompressed stream for raw audio.
- Settle consent and storage rules for raw recordings before releasing that feature.
- Work toward self-fitting from the phone app, using the audiogram and the NAL-NL2 targets from Phase 0. At boot the nRF5340 loads the stored SigmaStudio register images into the ADAU1787, so profiles can be updated from the phone without opening the shell.


## Approved everyday-use requirements (29 December 2026)

Software items below are implemented in Stage 1 Teensy 4.1 firmware and the companion app PWA. The Stage 2 nRF5340 scaffold carries the matching GATT codecs. Hardware on `main` still has `SW1` and no BMI270.

- Mic / Stream Blend mixer (`0x0007`), implemented in Stage 1 Teensy and PWA. Ambient Only, Blend (live 0 to 100% balance with optional gentle auto-duck), and Stream Focus. Attack is 10 to 500 ms (default 50 ms). Release is 100 to 1000 ms (default 200 ms) with an exponential crossfade, and separate rules for calls, media, and short notifications (ignored by default). Specified in [docs/ble-gatt-spec.md](docs/ble-gatt-spec.md) (`0x0007`) and [docs/companion-app.md](docs/companion-app.md).
- Sweat and humidity resilience (Rev A.3 / Rev B). PCB conformal coating with ports, contacts, and test pads masked; user-replaceable ePTFE membranes in the `Ø2.6 mm` mic seats; the IP57-rated `IM73A135V01` microphones; hard-gold sled contacts; silicone seam gasket. No assembled ingress rating has been tested.
- Sealed shell (Rev A.3). CAD removes the open rocker and expects IMU tap gestures. The current PCB still has `SW1` and no BMI270. The nRF5340 scaffold includes a software BMI270 tap detector whose thresholds still need hardware tuning. The BMI270 datasheet does not list tap detection.
- Wind-noise and own-voice handling (`0x0008`), implemented in Stage 1 Teensy and PWA. Dual-mic wind detector and `-6 dB` own-voice low-shelf. The Stage 2 ADAU1787 / nRF5340 audio path is still ahead.
- Overnight dry-and-charge dock (Stage 2) with magnetic Li-ion charging and a silica-gel bay. CAD is in [cad/README.md](cad/README.md). The dock has not been printed or electrically tested.
- On-ear tinnitus / focus masker (`0x0008`), implemented in Stage 1 Teensy and PWA. Pre-MPO pink/brown noise masker clamped `<= 110 dB SPL`. The Stage 2 ADAU1787 port is still ahead.
- Zero-cloud JSON profile backup and restore (`schema_version: 2`). Offline JSON export/import in the companion app PWA including audiogram, fitting, MPO, calibration, blend, and comfort rules, with v1 import.
- Diagnostic recording of the signal delivered to the receiver (`0x0006`), implemented in Stage 1 Teensy and PWA. Lock-free 3-channel microSD WAV logging (`[Raw Front | Raw Rear | Exact Post-MPO Speaker Feed]`) and PWA recording source switcher. Wearable recording remains unverified. See [docs/in-ear-signal-recording.md](docs/in-ear-signal-recording.md).

## Proposed self-fitting and acclimatisation

These are engineering design proposals, not clinically validated settings. Test them in [sim/dsp/](sim/dsp/README.md) and on the bench before any user study. See [docs/acclimatisation-and-adaptation.md](docs/acclimatisation-and-adaptation.md) for the evidence and the mapping to the fitting code, GATT characteristics, ADAU1787 and nRF5340.

- Acclimatisation manager: start new users below the full target gain and increase gain according to logged wear hours, with Pause and Step back controls.
- Multichannel low-level expansion below about 35 to 40 dB SPL, to reduce microphone hiss and quiet ambient noise while preserving soft speech.
- LDL-capped MPO check during onboarding: set the MPO no higher than the measured loudness discomfort level where available and no higher than the existing locked ceiling. Keep the MPO independent of the gain ramp and verify it on an IEC 711 ear simulator.
- Open-fit latency: aim for about 5 ms or less from microphone to receiver, and measure the full path. In open fittings, direct sound mixes with delayed processed sound and causes comb-filtering.
- Amplification-first tinnitus support: fit and verify conventional gain before offering the optional pre-MPO `0x0008` ADAU1787 masker, which remains off by default; see [tinnitus research](docs/acclimatisation-and-adaptation.md#9-tinnitus-mechanisms-hearing-aid-evidence-and-dsp-design-for-solisona).

## Proposed clinical and DSP work for Rev A

[docs/clinical-dsp-pillars.md](docs/clinical-dsp-pillars.md) covers four areas of proposed work. These are engineering design proposals, not clinically validated settings.

- [Self-fitting](docs/clinical-dsp-pillars.md#1-self-fitting-and-in-situ-audiometry-without-clinical-rem): ambient-noise-gated in-situ audiometry with vent-leakage compensation, an LDL check, 2D Gain and Brightness adjustment, and check-ins at weeks 2 and 6.
- [Speech in noise](docs/clinical-dsp-pillars.md#2-speech-in-noise-spin-processing-with-low-power-and-low-latency): a time-domain differential beamformer and mild filterbank noise reduction on the ADAU1787, targeting under 5 ms end to end for open fittings. Defer beamforming with DNN processing to a future NPU or a closed-dome tethered mode.
- [Feedback and wind](docs/clinical-dsp-pillars.md#3-adaptive-feedback-cancellation-afc-entrainment-and-bte-wind-noise): PEM-AFC with a tonal-entrainment freeze guard, followed by switched PEM with soft-clipping after profiling, plus a coherence-based wind detector.
- [Music headroom](docs/clinical-dsp-pillars.md#4-music-fidelity-and-front-end-headroom): reduce the ADC PGA gain for music, with separate compression settings for produced and live music.

Complete the [verification checklist](docs/clinical-dsp-pillars.md#6-evidence-gaps-and-bench-verification-checklist): profile the combined chain in SigmaStudio against the 50 MIPS limit, measure end-to-end group delay, and measure ADC THD up to 125 dB SPL. IEC 711 coupler verification of MPO and RETSPL is mandatory before any in-ear use.

## Proposed safety, power and sealing work for Rev A.4

The [verification checklist](docs/standards-power-reliability.md#7-engineering-proposals-and-bench-tests) lists all proposed acoustic, power and mechanical tests.

- [ ] Add the eight FDA 21 CFR 800.30(c) red-flag prompts, an age >= 18 gate, and an experimental-tool disclaimer to app.solisona.com, with acknowledgement required before fitting controls unlock. See [proposed screening](docs/standards-power-reliability.md#35-proposed-screening-in-appsolisonacom).
- [ ] Add 100-220 µF low-ESR bulk capacitance on VBAT_RAW/VBUS_INT and size it with an oscilloscope test during BLE transmit bursts at 1.1 V zinc-air end of life. See [pulse sag](docs/standards-power-reliability.md#5-battery-chemistry-trade-offs-and-ble-pulse-sag).
- [ ] Cap BLE transmit power at 0 dBm and recommend the Varta CP1254 A4 Li-ion sled for continuous LE Audio streaming.
- [ ] Qualify a field-replaceable, PFAS-free IP68 microphone membrane ahead of future restrictions on ePTFE. See [protection layers](docs/standards-power-reliability.md#62-protection-layers).

## Proposed bench, wireless and accessory work for Rev A.4

- [ ] Target open Bluetooth SIG HAP v1.0.1 / HAS / TMAP with LC3 10 ms frames for native streaming on Android 15/16 and Windows 11 24H2+. iOS through 27.2.1 has no documented native LE Audio, HAP or Auracast; use standard BLE GATT for fitting and control there. See [platform support](docs/bench-ble-biocompatibility.md#5-bluetooth-hearing-protocols-and-platform-support-in-2026).
- [ ] Measure nRF5340 LC3 CIS unicast and BIS broadcast current draw with Nordic PPK2 during Rev A.4 bring-up, across 16 and 48 kHz, DCDC configurations, and TX power settings (capped at 0 dBm for zinc-air). See [open bring-up gaps](docs/bench-ble-biocompatibility.md#10-open-bring-up-gaps).
- [ ] Verify the bare Knowles RAB-32257-000 port OD against the Knowles mechanical outline, then design a nozzle adapter for a standard wax guard and a dome that passes a > 5 N pull test. See [domes, wax guards and RIC hardware](docs/bench-ble-biocompatibility.md#9-domes-wax-guards-and-repairable-ric-hardware).

## Future options and investigation avenues

- **AirTag / Find My-style BLE locator (any build, zero extra hardware).** Firmware-only locator on `nRF5340` using low-power rotating encrypted BLE advertising (open Google Find My Device Network spec plus community Find My-compatible key rotation), paired with last-known disconnect GPS and live RSSI proximity finding in the Companion App. Optional safe locating chirp through the receiver only when the IMU confirms the aid is stationary and off the ear (hard-clamped under MPO).
- **Kid-friendly edition.** Screw-locked tamper-resistant battery sled (button/zinc-air cell ingestion safety), parent-locked Companion App controls, and high-visibility translucent shell options.
- Optional investigation avenue: binaural dual-IMU fall and hard-impact alerts. Use simultaneous free-fall, impact, orientation-change, and post-impact stillness readings across both left and right ear IMUs to filter out single-aid drops and optionally trigger a countdown alert to a parent or emergency contact via the companion app. Wearable IMUs such as `BMI270` or `LSM6DSV16X` cap at `±16 g` behind soft ear tissue, so this is an assistive fall or hard-knock alert investigation. It is not clinical concussion dosimetry.
