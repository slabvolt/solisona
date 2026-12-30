# Solisona companion app architecture

This document describes the app that controls, fits, and records from a pair of Solisona hearing aids: what it must and must not do, which platforms it targets at each stage, the four main screens, and the local profile format. The Bluetooth protocol it speaks is in [ble-gatt-spec.md](ble-gatt-spec.md), and the reasons for the platform and protocol choices are in [ADR-005](decisions/0005-companion-app-and-ble-protocol.md).

> **Ear safety.** Do not put a receiver in an ear until the hard output ceiling (MPO) has been measured with the receiver in an IEC 711 ear simulator and shown to stay below the limit chosen for the fitting. Solisona is a research project, not a certified medical device. See [SAFETY.md](../SAFETY.md).

The Stage 1 progressive web app is in [app/](../app/README.md). The Stage 2 Flutter mobile app is not built yet. This document describes both, and the Stage 1 PWA follows it.

## 1. Design principles

1. **Offline-first.** Every feature works with no internet connection. The app never needs a server to fit, control, record, or update the aids. Firmware and DSP images are loaded from a file the user already has.
2. **No cloud account.** There is no sign-up, login, or sync service. Profiles live on the device that runs the app.
3. **No telemetry.** The app sends no analytics, crash reports, or usage data anywhere. It makes no network requests except, optionally, when the user chooses to check for a new release, and that check is off by default.
4. **No paywall and no clinic lock-in.** Every control, the fitting studio, recording, calibration, and firmware update are available to the owner. Nothing is hidden behind a professional unlock code. The fitting is computed on the device from the audiogram the user enters.
5. **Open source, AGPL-3.0-or-later**, the same licence as the rest of the repository. A hosted build of the web app is still covered by the AGPL's network clause.
6. **Explicit safety boundary.** The app is a research tool. It shows the ear-safety notice on first launch and on the fitting and calibration screens. It cannot raise the MPO ceiling above the firmware limit, cannot arm an output that has no valid coupler calibration record, and never describes a fitting as a prescription or a diagnosis.
7. **The hearing path never depends on the app.** The ADAU1787 keeps running the hearing-aid chain when the phone is out of range, switched off, or the app is closed ([ADR-001](decisions/0001-dual-chip-dsp-and-ble-architecture.md)). The app changes settings; it is not in the audio path.

## 2. Platform strategy

| | Stage 1: bench and desktop (immediate) | Stage 2: daily mobile (iOS and Android) |
| --- | --- | --- |
| Form | Progressive web app (PWA) in TypeScript | Flutter app (Dart), with small native modules where needed |
| Talks to | Stage 1 Teensy 4.1 over USB serial; Stage 1B nRF5340 Audio DK and later the wearable over BLE GATT | Wearable nRF5340 over BLE GATT, plus an L2CAP connection-oriented channel for raw audio |
| Runs on | Chrome or Edge on desktop (Web Serial and Web Bluetooth); Chrome on Android (Web Bluetooth) | iOS and Android phones |
| Storage | IndexedDB, with JSON file export and import | App-private storage, with JSON export and import through the system share sheet |
| Why this one | No install, works next to the bench PC, and can reuse the simulator's fitting logic ported to TypeScript | iOS Safari has no Web Bluetooth, and a web page cannot open L2CAP channels, bond with MITM protection under app control, or record in the background |

### Stage 1: Web Serial and Web Bluetooth PWA

The Stage 1 Teensy firmware accepts line-based serial commands at 115200 baud, including `STATUS`, `ARM`, `MUTE`, `PROG`, `BEAM`, `FB`, `VOL`, `TONE`, `FIT_STAGE` / `FIT_COMMIT` / `FIT_READ`, `MPO_REQ` / `MPO_CONFIRM`, `CAL_SET` / `CAL_CLEAR`, `BLEND`, `COMFORT`, and `LOG [source]` / `STOP`. It prints a `STATUS` telemetry line once a second. See [firmware/teensy-bench/README.md](../firmware/teensy-bench/README.md). The PWA connects with Web Serial, sends those commands, and parses the status line into Daily Control.

Limits that shape Stage 1:

- **Web Serial on desktop only for USB.** Chrome and Edge on desktop support Web Serial for USB serial ports. Chrome for Android added Web Serial in version 138, but only for serial over Bluetooth RFCOMM, not wired USB, so a phone cannot drive the Teensy over its USB cable through the browser.
- **Web Bluetooth is GATT only.** It is available in Chrome and Edge on desktop and in Chrome on Android, and not in Safari on iOS or macOS. It exposes GATT reads, writes, and notifications, but no L2CAP connection-oriented channels, so the PWA can control the aids and read telemetry but cannot receive the lossless raw PCM stream. On Stage 1 the recording stays on the Teensy microSD card (`LOG` / `STOP`), including the 3-channel diagnostic WAV.
- **Browser permission prompts.** Both APIs need a user gesture and a device picker, and both need a secure context (HTTPS or `localhost`).

The PWA also carries the Audiogram & Self-Fitting Studio, because fitting is pure computation and does not need a radio. It can export the fitting table and the profile JSON for use with `sim/dsp/`.

### Stage 2: Flutter for iOS and Android

Flutter gives one codebase for both phones, which matters for a small open-hardware project. The parts Flutter plugins do not cover well are handled by thin native modules:

- **L2CAP connection-oriented channels** for raw PCM. iOS has supported this in Core Bluetooth since iOS 11 (`openL2CAPChannel`), and Android exposes it through `BluetoothDevice.createL2capChannel` (secure) on API 29 and later. The widely used Flutter BLE plugins are GATT-oriented, so plan a small platform channel on each OS.
- **Background raw recording.** On Android this needs a foreground service of type `connectedDevice`. On iOS it needs the `bluetooth-central` background mode, and iOS may still suspend the app, so the firmware buffers and numbers frames (see the GATT spec) and the app reports any gap rather than hiding it.
- **OS-level LE Audio.** Calls, media, and the phone's own hearing-aid controls are handled by the operating system through the standard profiles, not by the app. On Android, LE Audio support arrived in Android 13 and hearing-aid support over LE Audio has grown since. On iPhone, Apple's documented hearing-device path is Made for iPhone (MFi), which needs Apple's MFi programme; Apple's hearing-device documentation does not describe a public LE Audio hearing-aid path. So on iOS the app should rely on its own GATT controls, and OS-native HAP control and LE Audio streaming to an iPhone are an open question (see section 8).

## 3. Screens and navigation

```mermaid
flowchart TD
  START["First launch<br/>ear-safety notice + consent"] --> PAIR["Pair and bond<br/>L and R, CSIP set"]
  PAIR --> DAILY["1. Daily Control"]
  DAILY --> FIT["2. Audiogram and<br/>Self-Fitting Studio"]
  DAILY --> REC["3. Raw Binaural Recorder"]
  DAILY --> HW["4. Hardware, Calibration<br/>and OTA"]
  FIT --> MPO["MPO Safety Gate<br/>double-confirm above 100 dB SPL"]
  HW --> CAL["IEC 711 Coupler<br/>Calibration Wizard"]
  CAL -->|calibration record stored| DAILY
  FIT -->|profile JSON| STORE[("Local profile store<br/>versioned JSON")]
  STORE -->|export / import| FILES["JSON files<br/>compatible with sim/dsp presets"]
  REC -->|WAV / FLAC| AUDIO["Local audio files<br/>never uploaded"]
```

*Caption: The four main screens, reached from Daily Control, with the local profile store and file export.*

### Data flow

```mermaid
flowchart LR
  AG["Audiogram JSON<br/>8 frequencies, dB HL"] --> FITTER["Open prescriptive fitter<br/>NAL-NL2-inspired approximation"]
  FITTER --> TABLE["Per-ear 8-band WDRC table<br/>+ MPO ceiling"]
  TABLE -->|"GATT 0x0004 stage + commit"| NRF["nRF5340<br/>validates, stores in NVS"]
  NRF -->|"I2C, ADAU1787 at 0x28"| DSP["ADAU1787<br/>WDRC + hard MPO limiter"]
  NRF -->|"GATT 0x0001 notify"| APP["App status view"]
  DSP -->|"I2S raw tap after 100 Hz HPF"| NRF
  NRF -->|"L2CAP CoC, 16-bit PCM"| REC["Recorder"]
```

*Caption: Fitting data flows from the audiogram to the ADAU1787, and raw audio flows back from the DSP tap to the recorder.*

### 3.1 Daily Control

- **Pair status.** Left and right shown separately: connected, bonded, battery, and whether the two ears are in sync.
- **Battery.** Percentage, the measured cell voltage in millivolts, and the detected sled type. The voltage comes from `BATT_ADC` (`nRF5340` `P0.04/AIN0`), which sits behind a 1:3 divider (`R4` 2.00 MΩ, `R5` 1.00 MΩ), so the firmware reports cell voltage as 3 × the ADC pin voltage. The sled type comes from `SLED_ID` (`P0.05/AIN1`, through `R12` 10 kΩ from `J1` pin 2). The sled-side ID resistor values that distinguish zinc-air from Li-ion are not defined in Rev A.2, so the app shows "unknown" until firmware and sled design agree on them, and it does not try to tell Size 13 from Size 675 unless that map provides for it. One caveat to carry into firmware: the open Rev A question of whether the Li-ion sled presents the cell voltage or a regulated 2.10 V on `J1` changes what `BATT_ADC` means, so the percentage curve is chosen per sled type.
- **SafeMute.** A large button that is always visible on this screen. It mutes both ears. Unmuting is a separate, deliberate action and is refused if the ear is in a fault or low-battery mute, or has no valid coupler calibration.
- **Environment presets.** `Quiet` (omni, front microphone), `Restaurant` (11 mm end-fire cardioid beamformer), `Music`, and `Calls/Stream`. `Raw Record` appears as a tile too, but it switches recording on without changing the hearing preset.
- **Volume.** Linked left/right by default, with a switch to split them. Range is a user trim in dB, not a change to the fitting or the ceiling.
- **Tone tilt.** Three quick controls, bass, speech, and treble, each a small offset in dB applied on top of the fitting. The tilt never changes the MPO ceiling.

#### Mic / Stream Blend

A phone connection should not take over the hearing aids for longer than the streamed sound lasts. Daily Control gets a **Mic / Stream Blend** control, backed by GATT characteristic `0x0007` ([ble-gatt-spec.md](ble-gatt-spec.md), section 3.9):

- **Three modes**, shown as a segmented control: **Ambient Only** (microphones 100%, phone audio ignored), **Blend** (live balance), and **Stream Focus** (phone audio only, with one tap to return to the room).
- **Blend fader.** A single slider from "Room" (0% stream) to "Stream" (100% stream), live while dragging. It is the same value as the existing `bt_blend_pct` preset field and opcode `0x07`.
- **Gentle auto-duck** switch, with a duck depth of 0 to 12 dB (default 6 dB), used only in Blend.
- **Release time.** Adjustable from 100 to 1000 ms, default 200 ms, inside the ~150 to 300 ms target. The return to the room is an exponential crossfade. The screen explains that the mixer follows the streamed sound, not the Bluetooth connection, so a notification does not hold the room microphones down.
- **Per-type rules** for **Calls**, **Media**, and **Short notifications / UI sounds**. Each can follow the mode, force Ambient Only, Blend, or Stream Focus, or ignore the stream. Defaults: calls and media follow the mode; notifications are ignored.
- **Live state.** Shows whether stream audio is detected, which type it is, and the stream share the mixer is applying now (`active_type` and `applied_stream_pct`).
- The blend never changes the MPO ceiling, and changes are mirrored to both ears.

#### Comfort controls

Backed by GATT characteristic `0x0008` (section 3.10 of the GATT spec):

- **Wind-noise handling** on or off.
- **Own-voice compensation** on or off.
- **Tinnitus / focus masker**: off, pink noise, or brown noise, with a level slider. The masker is generated inside the ADAU1787, so it keeps playing with the phone away and uses no phone battery. It is mixed before the MPO limiter.
- **Tap gestures** (Rev A.3 / Rev B sealed shell): double-tap cycles Ambient Only, Blend, and Stream Focus; triple-tap is SafeMute or toggles diagnostic recording. The app lets the user choose the triple-tap action.

### 3.2 Audiogram & Self-Fitting Studio

1. Enter left and right thresholds at the eight frequencies used everywhere in the project: **250, 500, 1000, 2000, 3000, 4000, 6000, and 8000 Hz**, in dB HL. Or import a JSON file in the `sim/dsp/presets/*.json` format.
2. The app computes a per-ear fitting with the open prescriptive fitter, the same method as `sim/dsp/solisona_dsp/audiogram.py`: an NAL-R base (Byrne and Dillon, 1986) at conversational level, minus 2 dB, with level-dependent gains at 50, 65, and 80 dB SPL, a compression ratio that rises with hearing loss, a 50 dB SPL kneepoint, a 40 dB SPL expansion threshold, and a per-band MPO. The screen labels it as an open research approximation, not licensed NAL-NL2, and not a clinical fitting.
3. Show the eight bands per ear as a table and a curve. The user can fine-tune band gains within limits, and every change is previewed before it is sent.
4. **Live A/B comparison.** Keep the current fitting as A and the edited one as B, commit B to the aids for listening, and switch back to A with one tap. Both are held in the app so neither is lost.
5. **MPO Safety Gate.** The default ceiling is **100.0 dB SPL**. Lowering the ceiling needs one confirmation. Raising it above the current value, and any value above 100.0 dB SPL, needs two separate confirmations that state the new value and remind the user to re-measure on the IEC 711 coupler. The firmware rejects anything above **110.0 dB SPL** and anything below 60.0 dB SPL, matching `sim/dsp/solisona_dsp/mpo.py`. After every write the app reads the ceiling back and shows the value the firmware actually applied; if it differs from the request, the app reports the mismatch and does not treat the write as done.
6. Push the table to each ear with the staged, atomic commit described in the GATT spec, then read it back and compare.

The broadband ceiling actually applied is the lower of the user ceiling and the lowest per-band MPO, as `pipeline.py` does (`ceiling = min(config.mpo_db_spl, min(fitting.mpo))`). The readback reports that applied value.

### 3.3 Raw Binaural Recorder

- Live left and right level meters, taken from the stream itself.
- Format choice:
  - **Uncompressed 16-bit PCM over L2CAP CoC**, the raw path from [ADR-003](decisions/0003-binaural-le-audio-and-raw-recording.md). Default 16 kHz (256 kbps per ear, 512 kbps for both ears); optional 24 kHz (384 kbps per ear).
  - **High-bitrate LC3**, a smaller compressed recording mode for long sessions or weaker links.
- Source: the raw tap after the 100 Hz high-pass, before beamforming and compression, as ADR-003 specifies.
- Save locally as WAV (PCM) and optionally FLAC. Recordings never leave the device unless the user exports them.
- **Consent reminder.** Before recording starts, the app shows that recordings of conversations are personal data and that other people should consent, matching [SAFETY.md](../SAFETY.md). Recording is off by default.
- Gap reporting: each frame carries a sequence number, so lost frames show up as marked gaps in the file and in the summary, not as silently joined audio.
- The Stage 1 PWA cannot receive L2CAP streams, so on the bench it offers the Teensy `LOG` / `STOP` SD-card recording instead.

#### Diagnostic output recording

The recorder can also capture what Solisona sends to the receiver, as described in [in-ear-signal-recording.md](in-ear-signal-recording.md):

- **Source choice:** raw microphones (the existing tap), post-MPO speaker feed, or the **Golden Diagnostic Stream** with raw front mic, raw rear mic, and post-MPO speaker feed in one time-aligned file.
- **Compare view:** play or plot the raw input and the delivered output together, to see ducking, limiting, or blend behaviour.
- **Save what I just heard:** an optional rolling 30-second pre-trigger buffer. Saving it stores the previous 30 seconds plus what follows.
- **Start from the shell:** a triple-tap can start or stop recording on Rev A.3 / Rev B, and the status LED shows when recording is active.
- Files stay on the phone or the bench SD card. Nothing is uploaded. The consent reminder applies to these recordings too, because the delivered signal still contains room sound and other voices.
- On the Stage 1 bench, the PWA uses the Teensy microSD log. Multichannel diagnostic logging is implemented in `firmware/teensy-bench/src/solisona_wav_logger.h` as time-aligned 3-channel WAV (`diag_3ch`: raw front, raw rear, post-MPO speaker feed). Wearable recording remains unverified.

### 3.4 Hardware, Calibration & OTA

- Versions: nRF5340 firmware (application and network core), ADAU1787 DSP image, bootloader, and hardware revision.
- **BLE OTA** through the MCUboot SMP service. The app checks the battery first and refuses to start below a guard level (proposed: 30% on Li-ion, or a zinc-air cell already showing sag; the exact threshold is to be set from measurements). The output goes to SafeMute during an update. Images must be signed; the bootloader rejects unsigned images.
- **IEC 711 Coupler Calibration Wizard.** A guided sequence:
  1. Remind the user that the IEC 711 clone is not a calibrated reference and should be checked against a known source first ([SAFETY.md](../SAFETY.md)).
  2. Play the calibration tones with the receiver in the coupler and enter or import the measured level.
  3. Compute and store the coupler offset between the digital level and measured dB SPL, per ear.
  4. Drive a full-scale signal and confirm the measured peak stays at or below the chosen ceiling.
 5. Only after that check passes does the app store a calibration record and allow arming. On the Teensy this is `CAL_SET` followed by `ARM`. Any later change to gain, limiter, receiver, or output wiring marks the record as stale, and the ear stays muted at boot until the check is repeated. The physical IEC 711 coupler measurement is still required before any in-ear use.

## 4. Local storage and backup

Profiles are stored only on the device, as versioned JSON. The `audiogram` object is exactly the format `load_audiogram()` in `sim/dsp/solisona_dsp/audiogram.py` reads, so a profile's `audiogram` can be saved to a file and passed straight to `sim/dsp/run_demo.py`, and any file in `sim/dsp/presets/` can be imported as a profile's audiogram.

```json
{
  "schema": "solisona.profile",
  "schema_version": 2,
  "profile_name": "daily",
  "created": "2026-12-28T08:00:00+02:00",
  "audiogram": {
    "name": "mild-sloping-hf",
    "frequencies_hz": [250, 500, 1000, 2000, 3000, 4000, 6000, 8000],
    "left_db_hl": [15.0, 20.0, 25.0, 35.0, 45.0, 55.0, 60.0, 65.0],
    "right_db_hl": [15.0, 20.0, 25.0, 40.0, 50.0, 55.0, 65.0, 70.0]
  },
  "fitting": {
    "left": { "ear": "left", "audiogram": "mild-sloping-hf", "method": "Open NAL-NL2-inspired research approximation (NAL-R base at 65 dB SPL plus level-dependent compression). Not licensed NAL-NL2.", "bands": [] },
    "right": { "ear": "right", "audiogram": "mild-sloping-hf", "method": "Open NAL-NL2-inspired research approximation (NAL-R base at 65 dB SPL plus level-dependent compression). Not licensed NAL-NL2.", "bands": [] }
  },
  "mpo": {
    "left": { "user_ceiling_db_spl": 100.0, "applied_ceiling_db_spl": 100.0 },
    "right": { "user_ceiling_db_spl": 100.0, "applied_ceiling_db_spl": 100.0 }
  },
  "presets": [
    { "id": 0, "name": "Quiet", "beamformer": "omni", "feedback_suppressor": true, "bt_blend_pct": 0, "tilt_db": { "bass": 0, "speech": 0, "treble": 0 } },
    { "id": 1, "name": "Restaurant", "beamformer": "cardioid", "feedback_suppressor": true, "bt_blend_pct": 0, "tilt_db": { "bass": 0, "speech": 0, "treble": 0 } },
    { "id": 2, "name": "Music", "beamformer": "omni", "feedback_suppressor": true, "bt_blend_pct": 50, "tilt_db": { "bass": 0, "speech": 0, "treble": 0 } },
    { "id": 3, "name": "Calls/Stream", "beamformer": "omni", "feedback_suppressor": true, "bt_blend_pct": 70, "tilt_db": { "bass": 0, "speech": 0, "treble": 0 } }
  ],
  "calibration": {
    "left": { "coupler": "IEC 711 clone", "coupler_offset_db": null, "measured_peak_db_spl": null, "ceiling_checked_db_spl": null, "date": null, "valid": false },
    "right": { "coupler": "IEC 711 clone", "coupler_offset_db": null, "measured_peak_db_spl": null, "ceiling_checked_db_spl": null, "date": null, "valid": false }
}
}
```

Notes:

- `fitting.left` and `fitting.right` use the same keys as `Fitting.to_dict()` in the simulator, and each band uses the `BandFit` fields: `centre_hz`, `threshold_db_hl`, `gain_soft_db`, `gain_conv_db`, `gain_loud_db`, `compression_ratio`, `kneepoint_db_spl`, `expansion_threshold_db_spl`, `mpo_db_spl`. The `bands` arrays are shortened above; a real profile has eight bands per ear. This means `sim/dsp/output/fitting.json`, which holds `left` and `right`, can be imported as the `fitting` object.
- `frequencies_hz`, if present, must be exactly the eight standard frequencies, as the simulator requires.
- Import validates the schema version, the frequency list, value ranges, and that no ceiling exceeds 110.0 dB SPL. An imported profile is never pushed to the aids automatically; the user reviews it and confirms.
- Unknown fields are kept on export so newer profiles survive a round trip through an older app.
- One-tap **Export profile** writes the JSON file; **Import profile** reads one. Backup is the user's own file, not a cloud copy.

### Zero-cloud backup and restore

Export and import are the backup. There is no account and no cloud copy. The shipped profile format (`schema_version: 2`) stores the everyday blend and comfort settings alongside audiogram, fitting, MPO, and calibration, while `schema_version: 1` files and raw `sim/dsp` audiograms remain importable (filling safe defaults for missing v2 keys):

- `stream_blend`: `mode`, `blend_pct`, `auto_duck`, `duck_db`, `release_ms`, `attack_ms`, `short_sound_ms`, and the `rule_calls`, `rule_media`, and `rule_notifications` rules.
- `comfort`: `wind_mode`, `own_voice`, `masker_mode`, `masker_level`, `tap_double`, and `tap_triple`.

A restored profile holds the audiogram, the WDRC fitting, the MPO settings, presets, calibration, and these blend and comfort rules, so moving to a new phone or rebuilding an ear is a file import. Import still validates ranges, never pushes to the aids automatically, and never accepts a ceiling above 110.0 dB SPL.

## 5. Safety rules the app enforces

| Rule | Where enforced |
| --- | --- |
| Output boots muted and stays muted until armed | Firmware (`DSP_PD_N` held low by the `R13` 100 kΩ pull-down at boot); app only displays the state |
| Arm only with a valid coupler calibration record | Firmware refuses; app explains why |
| MPO above 110.0 dB SPL rejected | Firmware, with an ATT error; app also blocks it before sending |
| Raising MPO needs double confirmation | App, plus a confirmation token in the write |
| Readback after every MPO or fitting write | App |
| No unauthenticated writes to gain or MPO | BLE link encryption and bonding with MITM protection |
| SafeMute always reachable | Daily Control screen, and a long press on `SW1` on the current PCB. The Rev A.3 sealed shell drops the rocker, so the app control stays, and the shell needs a phone-free SafeMute path, such as the triple-tap, once a BMI270 is actually on the board |

## 6. Accessibility and everyday use

Large touch targets, support for system font scaling, labels for screen readers, and no information carried by colour alone. The SafeMute control is reachable without scrolling.

## 7. Relationship to the simulator

The fitting studio should produce the same numbers as `sim/dsp` for the same audiogram. The simplest way to guarantee that is a shared set of test vectors: the two preset audiograms and their `fitting.json` output, checked against the TypeScript (Stage 1) and Dart (Stage 2) ports.

## 8. Open questions

- Stefan's audiogram, still needed before any fitting is personal.
- Whether an iPhone will pair with and stream LE Audio to a non-MFi hearing aid, and whether iOS exposes HAP controls for it. Until that is known, iOS control goes through the custom GATT service.
- The sled ID resistor map for `SLED_ID`, and whether the Li-ion sled presents cell voltage or 2.10 V on `J1`.
- Battery guard thresholds for OTA.
- Consent and storage rules for recordings, which [SAFETY.md](../SAFETY.md) says must be settled before recording is released.
