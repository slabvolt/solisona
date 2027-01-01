# Solisona companion app (Stage 1 PWA)

Stage 1 companion app for Solisona: a TypeScript, React and Vite progressive web app that controls, fits and records from a pair of Solisona hearing aids. It follows [docs/companion-app.md](../docs/companion-app.md) and speaks the protocol in [docs/ble-gatt-spec.md](../docs/ble-gatt-spec.md).

> **Ear safety.** Do not put a receiver in an ear until the hard output ceiling (MPO) has been measured with the receiver in an IEC 711 ear simulator and shown to stay below the limit chosen for the fitting. Solisona is a research project, not a certified medical device. See [SAFETY.md](../SAFETY.md).

## Run

```bash
cd app
npm install
npm run dev        # http://localhost:5173
```

Production build and preview:

```bash
npm run build      # type-checks, then builds to dist/ with the service worker precache list
npm run preview    # serves dist/ (service worker only registers in production builds)
```

Tests:

```bash
npm test           # vitest
```

Web Serial and Web Bluetooth need a secure context (HTTPS or localhost) and a user gesture to open the device picker. Both work in Chrome or Edge on desktop; Chrome on Android supports Web Bluetooth.

## Screens

| Screen | What it does |
| --- | --- |
| Daily control | Left and right status: battery %, cell voltage, sled type, output state, IEC 711 calibration state, sync sequence, live input and output meters. SafeMute, the four programs (Quiet, Restaurant, Music, Calls/Stream), volume trim with an L/R link toggle, bass/speech/treble tilt, Mic/Stream Blend (`0x0007`), Comfort (`0x0008`), and the recording panel with a consent checkbox and a 1/2/3-channel source switcher. |
| Audiogram and fitting | Draggable left/right audiogram at 250, 500, 1k, 2k, 3k, 4k, 6k and 8k Hz (-10 to 120 dB HL), keyboard editing, preset loader (mild-sloping-hf, moderate-cookie-bite, flat/normal), numeric entry, JSON import and export, A/B comparison, and staged commit of the fitting to both ears with readback. |
| WDRC and safety ceiling | Per-band gain at 50, 65 and 80 dB SPL, compression ratio, kneepoint and band MPO, with a live input-output curve. MPO safety ceiling slider hard-clamped to 60.0 to 110.0 dB SPL, with the IEC 711 calibration indicator and one or two confirmations depending on the change. |
| Device and link | Transport picker (demo, Teensy USB serial, BLE GATT), protocol log, service UUID reference, calibration state. |

The ear-safety notice is shown on first launch and stays in a strip under the top bar.

## Transports

All three live in `src/transport/` behind one `Transport` interface.

- **Demo simulator** (`demo.ts`), the default. A simulated binaural pair: left on a zinc-air Size 13 sled, right on a Li-ion sled. Every command is encoded into the real GATT byte layout with CRC-16 and decoded again by the simulated ear, so the codec runs end to end without hardware. Telemetry updates about 8 times a second. The Device screen has a demo-only button that simulates a passed IEC 711 calibration so arming can be tried.
- **Web Serial** (`serial.ts`) for the Stage 1 Teensy 4.1 bench at 115200 baud. Supports `STATUS`, `ARM`, `MUTE`, `PROG`, `BEAM`, `FB`, `VOL`, `TONE`, `FIT_STAGE`/`FIT_COMMIT`/`FIT_READ`, two-step `MPO_REQ`/`MPO_CONFIRM`, `CAL_SET`/`CAL_CLEAR`, `BLEND`, `COMFORT`, and `LOG [source]`/`STOP`.
- **Web Bluetooth** (`bluetooth.ts`) for the Solisona Control Service `557397ea-0000-463c-8dcf-d3ef99a1577e`, characteristics `0x0001` to `0x0008`. Subscribes to status, sync and raw-stream notifications, writes control, blend, and comfort commands (with `Write: 0` telemetry bits masked), and does the MPO read, write and readback with the confirmation token. Fitting tables go through stage, commit and readback. Connect the left ear first, then use "Connect other ear".

## Protocol codec

`src/protocol/crc16.ts` implements CRC-16/CCITT-FALSE (check value `0x29B1` for `123456789`). `src/protocol/gatt.ts` encodes and decodes:

- `0x0001` status, 20 bytes
- `0x0002` control command, 6 bytes
- `0x0003` MPO ceiling, 10-byte write and 12-byte read
- `0x0004` 8-band WDRC fitting table, 138 bytes (6-byte header, 8 x 16-byte band records, expansion threshold, CRC)
- `0x0005` binaural sync, 12 bytes
- `0x0006` raw stream control, 16 bytes (1/2/3-ch recording sources: `raw_front`, `post_mpo`, `front_post`, `diag_3ch`)
- `0x0007` stream blend, 20 bytes (Ambient / Blend 0 to 100% + auto-duck / Stream Focus, per-type rules, CRC-16)
- `0x0008` comfort features, 12 bytes (wind reduction, own-voice, pre-MPO pink/brown tinnitus masker, tap actions, CRC-16)

## Fitting and files

`src/dsp/fitting.ts` is a TypeScript port of the open NAL-NL2-inspired fitter in `sim/dsp/solisona_dsp/audiogram.py`. It is a research approximation, not licensed NAL-NL2. The unit tests check it against `sim/dsp/output/fitting.json` band by band.

JSON import accepts three kinds of file:

- a bare audiogram in the `sim/dsp/presets/*.json` format
- a full `solisona.profile` with `schema_version: 1` or `schema_version: 2`
- a bare `sim/dsp/output/fitting.json`

A v2 profile stores Blend (`stream_blend`) and Comfort (`comfort`) alongside audiogram, fitting, MPO, presets, and calibration. Import of a v1 profile fills safe defaults for the missing v2 keys.

Imports are validated (frequency list, ranges, schema version, no ceiling above 110.0 dB SPL), shown for review, and never sent to the ears automatically. Exports write Python-style floats (`15.0`), so an exported preset is byte-for-byte the same as the `sim/dsp` file. Unknown fields are kept through a round trip. The current profile is stored locally in IndexedDB.

## Safety rules in the app

- The MPO slider cannot go above 110.0 dB SPL or below 60.0 dB SPL, and a write outside that range is rejected before it is sent (`checkMpo`).
- Lowering the ceiling needs one confirmation. Raising it, or any value above 100.0 dB SPL, needs two, and the second repeats the IEC 711 re-measurement reminder.
- After a ceiling write the app reads the value back and reports a mismatch.
- Outputs boot muted. Arming is refused without a valid coupler calibration record.
- Band MPO values are capped at 110.0 dB SPL.

## PWA

`public/manifest.webmanifest`, icons from `brand/png/`, and `public/sw.js`. The build writes `dist/precache.json`, and the service worker precaches the app shell so the app loads offline after the first visit. Fonts (Jost, JetBrains Mono) are bundled. When the app is online, Vercel Web Analytics counts page visits. Hearing data, audio, and safety answers stay on the device. `app/vercel.json` sets cache headers for `/sw.js`, `/manifest.webmanifest`, and `/precache.json` so a hosted build revalidates those files.

## Brand

Colours come from `src/tokens.css`, copied from `brand/tokens.css`: translucent smoky-teal polycarbonate on deep matte charcoal (dark flagship, the default) and the Cool Porcelain light companion. The Porcelain/Charcoal switch in the top bar changes theme instantly and remembers the choice. `?theme=light|dark`, `?view=daily|fitting|wdrc|device` and `?consent=1` set the starting state, which is how the screenshots are taken.

## Screenshots

`npm run screenshots` captures the running preview server (`APP_URL`, default `http://localhost:4178/`) with headless Chrome into `screenshots/`.

## Licence

AGPL-3.0-or-later, like the rest of the repository.

## Audiogram, NAL-NL2 & Web Audio preview

- **Clinical audiogram**: 8 standard frequencies (250 Hz to 8 kHz), -10 to 120 dB HL, ANSI Blue X (Left) / Red O (Right) symbols, 6 clinical presets, PTA-4 + WHO degree-of-loss readout, AAA/ASHA asymmetry alert, and JSON + CSV import/export.
- **Live NAL-NL2 8-band calculator**: Bilateral (-3 dB binaural loudness summation) vs unilateral mode, experienced vs new-user acclimatization offset, strict MPO safety ceiling (`<= 110.0 dB SPL`), interactive 50 / 65 / 80 dB SPL insertion gain curve chart, and one-click **Apply to Fitting** (`0x0004`).
- **Offline Web Audio headphone preview**: Synthesized Speech, Café, Music, or local audio file audition through a real-time stereo 8-band WDRC filterbank + hard MPO limiter, click-free A/B Unaided/Fitted bypass, optional simulated hearing loss, and live Mic/Stream Blend & Tinnitus Masker controls (starts safely at `-18 dB` with a 300 ms ramp-in).

## Safety gate, wear-hour acclimatisation & 2D self-adjustment

- **Safety & eligibility check**: First-launch and always re-openable modal covering age >= 18 confirmation, the 8 FDA 21 CFR 800.30(c) medical red-flag conditions (with ENT/audiologist referral prompts), and experimental open-source hardware/software framing (mandatory IEC 711 / `2 cm³` coupler MPO verification before in-ear use). Stored offline in `localStorage` and v2 profile JSON backups.
- **Wear-hour acclimatisation manager** (*engineering design proposal — not clinically validated*): Computes the 100% NAL-NL2 target first, then ramps 75% to 100% in 5% steps gated on logged wear hours (default `60 h`/step, configurable `50–70 h`), with a Pause/Hold toggle, manual wear-hour logger and stage preview, a gentle `>2 kHz` high-shelf roll-off that flattens at 100%, an LDL/MPO comfort cap strictly clamped `<= 110 dB SPL`, and an own-voice/hollowness dome-venting tip.
- **2D Gain × Brightness pad**: Touch- and keyboard-accessible Goldilocks-style pad (Overall Gain `-6..+6 dB` on Y, Spectral Tilt `-6..+6 dB` across `250 Hz <-> 8 kHz` on X) updating the live insertion-gain chart, 8-band `0x0004` fitting, and Web Audio headphone preview in real time, with one-tap **Reset to NAL-NL2 Target** and v2 JSON persistence.
