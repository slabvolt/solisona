# Roadmap

The stages follow [docs/architecture.md](docs/architecture.md). Dates are not set. Nothing on the parts list has been ordered, and the starter firmware has not been run on hardware.

## Where things stand

- Architecture, decision records [ADR-001](docs/decisions/0001-dual-chip-dsp-and-ble-architecture.md) to [ADR-003](docs/decisions/0003-binaural-le-audio-and-raw-recording.md), the [South African parts list](docs/bom-sa.md), and the [power budget](docs/power-budget.md) are written.
- The [Teensy 4.1 starter sketch](firmware/teensy-bench/README.md) compiled with Teensy core 1.62.0 on 27 December 2026. It has not been run on hardware.
- The Teensy 4.1 bench firmware now implements the 8-band Linkwitz-Riley WDRC filterbank, 11 mm cardioid beamformer, adaptive feedback notch, hard MPO limiter (`<= 110 dB SPL`), Mic/Stream Blend (`0x0007`), Comfort DSP (`0x0008`), lock-free 3-channel microSD WAV logging, and Web Serial protocol (12/12 host C++17 tests passing and Teensy 4.1 compiled; awaiting bench hardware).

## Phase 0: PC only

- Get an audiogram. It is needed for the NAL-NL2 gain table and the individual MPO setting.
- Map the audiogram to NAL-NL2 gain targets.
- Try multi-band compression and EQ through wired earbuds.

## Stage 1: Teensy 4.1 bench

Hardware: Teensy 4.1, Audio Shield Rev D, 4x INMP441, 2x Knowles RAB-32257-000 receivers, IEC 711 coupler, and a USB audio interface.

- Order the buy-first parts. The parts list estimates R8,347.23 including bench tools, or R7,918.23 without the TS101 power supply if a USB-C PD laptop charger is available.
- Wire the bench as in the [pin and bus map](docs/architecture.md#stage-1-bench-pin-and-bus-map) and run the starter sketch on hardware.
- Calibrate the IEC 711 clone coupler against a known source, then measure the MPO ceiling before any in-ear use.
- Check whether the SGTL5000 headphone output drives the 48 ohm receivers cleanly at the levels needed.
- Measure the latency of the bench chain at the chosen block size. The target is under 6 to 8 ms from microphone to receiver.
- Add a fractional-delay filter so the beamformer delay matches the 30 to 35 us for a 10 to 12 mm microphone spacing. The current delay rounds to whole samples.
- Replace the 6-band filterbank scaffold, whose bands are not phase aligned.
- Add per-band WDRC and set the per-band gains from the NAL-NL2 targets.
- Add adaptive feedback cancellation. The Tympan_Library has hearing-aid blocks that can be used for the missing pieces.
- Keep each DSP block separate so the chain can move to the ADAU1787 later.

## Stage 1B: wireless on the bench

Hardware: Stage 1 plus 2x nRF5340 Audio DK. The parts list estimates R7,347.34 for the two boards, including estimated import charges.

- Test binaural synchronisation between left and right.
- Test calls and music mixing.
- Test raw PCM transport, and measure whether 512 kbps stereo PCM over BLE 2M PHY is reliable next to the head.
- Account for clock drift between the Teensy's two I2S ports if binaural processing compares the ears sample by sample.

## Stage 2: wearable

Hardware: a custom PCB with an ADAU1787 and an nRF5340 in a modular BTE/RIC shell.

- Port the DSP chain to the ADAU1787 in SigmaStudio, splitting blocks between the FastDSP engine and the 50 MIPS SigmaDSP core. The EVAL-ADAU1787Z evaluation board is an optional way to check the port on real silicon.
- Design the custom PCB. The ADAU1787 is a 42-ball WLCSP at 0.35 mm pitch, so the board needs assembly by a service such as JLCPCB, likely with HDI routing.
- Build the power tree: zinc-air through a boost converter, or the Li-ion sled through a buck, into a reverse-polarity-protected 2.1 V bus, then separate 1.8 V analog, 1.8 V digital and RF, and 0.9 V core rails.
- Build the shell as four screwed modules: the main PCB in a two-piece 3D-printed shell, a detachable RIC wire and receiver on a micro 2-pin connector, a swappable battery door or sled, and microphone ports with replaceable mesh or wax filters.
- Decide the shell material, which must be suitable for skin contact, the battery bay dimensions, and the RIC connector part.
- Place the nRF5340 antenna on the outer or top spine of the shell with a ground keep-out, because head tissue attenuates 2.4 GHz.
- Compare other Knowles receiver models for high-frequency response, since the RAB-32257-000 is listed at 20 Hz to 11 kHz.

### Power

- Start with a Size 13 zinc-air door, with a Size 675 option for longer runtime.
- Add the drop-in Li-ion sled later, either a Varta CP1254 A4 coin cell (70 mAh nominal / 77 mAh typical, 4.30 V charge) or a 100 to 130 mAh pouch. Design its dock or cable, which is not yet specified.
- Measure the ADAU1787 current in a mono 16 to 24 kHz configuration, the nRF5340 average current, zinc-air voltage under transmit bursts, and regulator efficiency. The optimised target is about 10 to 11 mW per ear in hearing-aid mode, which would give a Size 13 cell about 30 h.

### Wireless, recording, and fitting

- Run LE Audio on the nRF5340 with the nRF Connect SDK: HAP for hearing-aid control, TMAP for calls and music, and CSIP for binaural synchronisation. Phone support for LE Audio is still growing.
- Build the phone app for fitting, calls, music, and recording, including the second uncompressed stream for raw audio.
- Settle consent and storage rules for raw recordings before releasing that feature.
- Work toward self-fitting from the phone app, using the audiogram and the NAL-NL2 targets from Phase 0. At boot the nRF5340 loads the stored SigmaStudio register images into the ADAU1787, so profiles can be updated from the phone without opening the shell.


## Approved everyday-use requirements (29 December 2026)

Software items below are implemented in Stage 1 Teensy 4.1 firmware and the Companion App PWA (with the Stage 2 `nRF5340` Zephyr port ahead). Hardware changes remain scheduled for Rev A.3 / Rev B.

- **Mic / Stream Blend mixer (`0x0007`) — implemented in Stage 1 Teensy + PWA.** Ambient Only, Blend (live 0–100% balance with optional gentle auto-duck), and Stream Focus. Fast release of 100–500 ms (default 200 ms) with an exponential crossfade, and separate rules for calls, media, and short notifications (ignored by default). Specified in [docs/ble-gatt-spec.md](docs/ble-gatt-spec.md) (`0x0007`) and [docs/companion-app.md](docs/companion-app.md).
- **Sweat and humidity resilience (Rev A.3 / Rev B).** PCB conformal coating with ports, contacts, and test pads masked; user-replaceable ePTFE membranes in the `Ø2.6 mm` mic seats; the IP57-rated `IM73A135V01` microphones; hard-gold sled contacts; silicone seam gasket.
- **Sealed shell (Rev A.3 / Rev B).** Remove the open rocker and use IMU tap gestures. Check first whether the BMI270 can detect taps, because its datasheet does not list tap detection.
- **Wind-noise and own-voice handling (`0x0008`) — implemented in Stage 1 Teensy + PWA.** Dual-mic wind detector and `-6 dB` own-voice low-shelf; Stage 2 `ADAU1787` / `nRF5340` port ahead.
- **Overnight dry-and-charge dock (Stage 2)** with magnetic Li-ion charging and a silica-gel bay.
- **On-ear tinnitus / focus masker (`0x0008`) — implemented in Stage 1 Teensy + PWA.** Pre-MPO pink/brown noise masker clamped `<= 110 dB SPL`; Stage 2 `ADAU1787` port ahead.
- **Zero-cloud JSON profile backup and restore — shipped (`schema_version: 2`).** Offline JSON export/import in the Companion App PWA including audiogram, fitting, MPO, calibration, blend, and comfort rules (backwards-compatible with v1).
- **Diagnostic recording of the signal delivered to the receiver (`0x0006`) — implemented in Stage 1 Teensy + PWA.** Lock-free 3-channel microSD WAV logging (`[Raw Front | Raw Rear | Exact Post-MPO Speaker Feed]`) and PWA recording source switcher. See [docs/in-ear-signal-recording.md](docs/in-ear-signal-recording.md).

## Future options and investigation avenues

- **AirTag / Find My-style BLE locator (any build, zero extra hardware).** Firmware-only locator on `nRF5340` using low-power rotating encrypted BLE advertising (open Google Find My Device Network spec plus community Find My-compatible key rotation), paired with last-known disconnect GPS and live RSSI proximity finding in the Companion App. Optional safe locating chirp through the receiver only when the IMU confirms the aid is stationary and off the ear (hard-clamped under MPO).
- **Kid-friendly edition.** Screw-locked tamper-resistant battery sled (button/zinc-air cell ingestion safety), parent-locked Companion App controls, and high-visibility translucent shell options.
- **Optional investigation avenue — binaural dual-IMU fall and hard-impact alerts.** Use simultaneous free-fall, impact, orientation-change, and post-impact stillness readings across both left and right ear IMUs to filter out single-aid drops and optionally trigger a countdown alert to a parent or emergency contact via the Companion App. Note: wearable IMUs such as `BMI270` or `LSM6DSV16X` cap at `±16 g` behind soft ear tissue, so this is strictly an assistive fall/hard-knock alert investigation, not clinical concussion dosimetry.
