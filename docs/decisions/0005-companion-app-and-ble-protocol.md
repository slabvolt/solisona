# ADR-005: Companion app platforms and Bluetooth protocol

## Status

Accepted

## Date

2026-12-28

## Context

The roadmap calls for a phone app for fitting, calls, music, and recording, including the second uncompressed stream for raw audio, and for self-fitting from the audiogram. [ADR-003](0003-binaural-le-audio-and-raw-recording.md) chose Bluetooth LE Audio for wireless audio and control: HAP for hearing-aid control, TMAP for calls and music, and CSIP for treating the left and right aids as one coordinated set, with a separate uncompressed raw path of 16-bit, 16 kHz PCM.

The app has to meet the project's goals: open source under AGPL-3.0-or-later, no paywall or clinic lock-in, and no dependence on a vendor cloud. It also has to respect the ear-safety rules in [SAFETY.md](../../SAFETY.md): the output starts muted, arming depends on an IEC 711 coupler check, and the MPO ceiling is limited.

The hardware available changes by stage:

- Stage 1 is a Teensy 4.1 bench controlled over USB serial with the commands `arm`, `mute`, `log`, `stop`, and `?`.
- Stage 1B adds nRF5340 Audio DK boards, which bring BLE.
- Stage 2 is the wearable pair with an nRF5340 and an ADAU1787 in each ear ([ADR-004](0004-wearable-pcb-stackup-and-board-partition.md)).

Platform limits matter. Safari on iOS and macOS does not support Web Bluetooth. Web Bluetooth exposes GATT but not L2CAP connection-oriented channels. Chrome on Android added Web Serial in version 138 only for Bluetooth RFCOMM serial ports, not wired USB. A daily-use phone app also needs bonding and background recording, which a web page cannot provide on iOS.

The software DSP simulator in [`sim/dsp/`](../../sim/dsp/) already defines the audiogram JSON format (eight frequencies from 250 to 8000 Hz, left and right dB HL), the fitting fields, a default MPO of 100 dB SPL, and a research maximum of 110 dB SPL. The app should use the same formats and limits.

## Decision

1. **Two-tier app.**
   - **Stage 1:** a TypeScript progressive web app using Web Serial to talk to the Teensy 4.1 bench on desktop Chrome or Edge, and Web Bluetooth to talk to the nRF5340 over GATT on desktop and Android Chrome. It also runs the fitting studio, which needs no radio.
   - **Stage 2:** a Flutter app for iOS and Android, with small native modules for L2CAP connection-oriented channels and background recording. It handles bonding, daily control, fitting, raw binaural recording, calibration, and OTA.
2. **Protocol split.** Use the standard LE Audio profiles and services (HAP/HAS, CSIP/CSIS, VCP/VCS, TMAP with CCP and MCP, CAP, BAS, DIS) so phone operating systems can handle preset, volume, calls, and media where they support them, plus the MCUboot SMP service for OTA. Add a custom Solisona Control Service (128-bit UUIDs based on `557397ea-XXXX-463c-8dcf-d3ef99a1577e`) for telemetry, SafeMute and arming, the MPO ceiling, the 8-band fitting table, binaural sync state, and raw stream control. Raw audio itself travels over an L2CAP connection-oriented channel.
3. **Safety in the protocol.** Custom characteristics require an encrypted, bonded link, and writes that change sound or safety require MITM protection. The firmware rejects an MPO ceiling above 110.0 dB SPL, requires a confirmation token to raise the ceiling, and refuses to arm without a valid coupler calibration record. The app reads back every MPO and fitting write.
4. **Offline-first local storage.** Profiles are versioned JSON files stored on the device, with export and import. The `audiogram` object inside a profile is exactly the `sim/dsp` audiogram format, and the `fitting` object uses the simulator's fitting fields. No account, no cloud, no telemetry.

The details are in [companion-app.md](../companion-app.md) and [ble-gatt-spec.md](../ble-gatt-spec.md).

## Alternatives considered

### Web-only PWA on every platform

- Pros: one codebase, no app store, easy to host and update.
- Cons: no Web Bluetooth in iOS Safari, no L2CAP channels in Web Bluetooth, no USB Web Serial on Android, and weak support for background recording.
- Rejected as the only app. Kept for Stage 1 on the bench and desktop, where those limits do not matter.

### Separate native Swift and Kotlin apps

- Pros: direct access to Core Bluetooth, Android Bluetooth, background modes, and OS audio APIs.
- Cons: two codebases to keep in step for a small project, and duplicated fitting logic that must match the simulator.
- Rejected in favour of Flutter with thin native modules where plugins fall short.

### Custom proprietary audio transport for raw recording

- Pros: could be tuned for throughput.
- Cons: needs its own receiver or dongle, and duplicates BLE. ADR-003 already rejected a proprietary 2.4 GHz link for this reason.
- Rejected. Raw audio uses L2CAP CoC over BLE 2M PHY, and LC3 is offered as a compressed option.

### Custom GATT only, without the standard LE Audio profiles

- Pros: full control over behaviour, no dependence on OS profile support.
- Cons: the phone's own hearing-aid, volume, call, and media handling would not work, and the pair would not appear as a coordinated set to standard clients.
- Rejected. The standard profiles and the custom service are both exposed.

## Consequences

- Two app codebases exist over time (TypeScript PWA and Flutter). The fitting logic is ported twice, so both ports should be checked against the simulator's preset audiograms and fitting output.
- Stage 2 needs native platform channels for L2CAP CoC on iOS and Android, and foreground or background Bluetooth modes for recording.
- The nRF5340 firmware needs the standard LE Audio services, the custom service, an L2CAP CoC server, MCUboot with SMP, and the safety checks above.
- On iPhone, Apple documents Made for iPhone hearing devices and does not document a public LE Audio hearing-aid path, so OS-native HAP control and streaming on iOS remain open. The custom GATT service works over ordinary BLE regardless.
- The ear has no display or keypad, so MITM pairing uses a printed per-device passkey and a pairing window opened by a deliberate button action.
- Raw 16 kHz PCM (256 kbps per ear) and 24 kHz PCM (384 kbps per ear) fit within an estimated LE 2M PHY capacity, but real throughput next to the head still has to be measured in Stage 1B.
- The `SLED_ID` resistor map and the `SW1` gestures are not defined in hardware yet; the protocol reserves fields for them.
