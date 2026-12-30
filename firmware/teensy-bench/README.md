# Solisona Teensy 4.1 Bench Firmware (Stage 1)

Real-time open DSP bench firmware for the **Teensy 4.1 + Teensy Audio Shield Rev D (SGTL5000)** with 4x INMP441 I2S MEMS microphones (two per ear, 11 mm end-fire spacing) and 2x Knowles RAB-32257-000 receivers.

> **Ear safety warning:** This firmware can drive receivers to levels that can damage hearing. Outputs **boot muted** on every reset and **refuse `ARM`** until an IEC 711 coupler calibration offset is confirmed via `CAL_SET <offset_db>`. The hard output ceiling (MPO) is firmware-clamped to **`<= 110.0 dB SPL`** (default `100.0 dB SPL`), and raising it requires a two-step confirmation token (`MPO_REQ` -> `MPO_CONFIRM`). This is a research prototype, not a certified medical device.

---

## DSP Signal Chain (Per Ear)

Executed inside `SolisonaAudioNode::update()` on the Cortex-M7 FPU (float32, zero heap allocations):

```
front/rear mics (I2S1/I2S2)
  -> 100 Hz 2nd-order Butterworth high-pass
  -> 11 mm end-fire dual-mic cardioid beamformer (3rd-order Lagrange delay + low-shelf comp; toggleable per program)
  -> 8-band causal LR4 filterbank (250, 500, 1k, 2k, 3k, 4k, 6k, 8k Hz, exact AP2 all-pass compensation)
  -> 8-band WDRC (RMS attack/release envelope, piecewise-linear expansion/compression/per-band MPO + volume & 3-band tone)
  -> Zero-latency adaptive 2nd-order feedback notch (O(1) narrowband howling detector)
  -> Hard brick-wall MPO limiter (<= 110.0 dB SPL, NaN/Inf silence guard, boot-mute/SafeMute gate)
  -> SGTL5000 receiver output
```

---

## Lock-Free Real-Time Audio State Handoff

`src/solisona_handoff.h` implements wait-free, zero-allocation state handoff between the USB Serial control loop and the Teensy Audio ISR (inspired by `playback-publication-ownership`):

- **Pre-allocated pool & control-owned return slots:** All `DspSnapshot` instances and `ReturnSlot` envelopes live in static arrays. Before publishing, the control thread binds a `ReturnSlot`; the audio ISR swaps in the new snapshot and drops the displaced snapshot into that slot for off-ISR retirement (`reclaim_retired()`). **Zero `new`/`delete` or locks in the audio ISR.**
- **Coalescing vs. ordered barriers:**
  - Plain parameter tweaks (`VOL`, `TONE`, `FIT_COMMIT`) publish to a coalescing atomic mailbox. Rapid slider drags overwrite any unconsumed pending snapshot and reclaim it immediately on the control thread, preventing return-queue overflow.
  - Structural/safety transitions (`ARM`, `MUTE`, `PROG`, `BEAM`, `FB`, `MPO_REQ`/`MPO_CONFIRM`, `CAL_SET`/`CAL_CLEAR`) publish to a lock-free SPSC barrier ring so they are never coalesced away and execute in strict FIFO order.

---

## Live USB Web Serial Protocol (115200 baud)

Line-delimited (`\n`), case-insensitive command verbs. Every command returns `OK ...` or `ERR 0x<code_hex> <reason>` (matching `docs/ble-gatt-spec.md` error codes `0x80..0x87`). The firmware also emits a `STATUS` telemetry line at 1 Hz.

| Command | Description |
| --- | --- |
| `STATUS` or `?` | Emit full telemetry: `STATUS armed= mute= cal= cal_off= prog= beam= fb= volL= volR= mpoL= mpoR= rmsL= rmsR= peakL= peakR= ceilL= ceilR= clip= log= cpu= mem= underruns= gen=` |
| `CAL_SET <offset_db>` | Confirm IEC 711 coupler calibration offset (`-30..+30 dB`), enabling `ARM`. |
| `CAL_CLEAR` | Clear calibration record and force SafeMute. |
| `ARM` / `MUTE` | Arm output (refused with `ERR 0x83` if uncalibrated) / engage SafeMute. |
| `PROG <0..3>` | Select program: `0` Quiet (omni), `1` Restaurant (cardioid), `2` Music (omni, feedback notch off), `3` Calls/Stream (cardioid). |
| `BEAM <omni\|cardioid>` | Override beamformer mode directly. |
| `FB <0\|1>` | Toggle adaptive feedback notch. |
| `VOL [L\|R\|BOTH] <db>` | Set volume trim (`-20.0..+10.0 dB`). |
| `TONE <bass> <speech> <treble>` | Set 3-band tone tilt (`-6.0..+6.0 dB`). |
| `FIT_STAGE <276-hex>` | Stage a 138-byte GATT `0x0004` 8-band WDRC fitting packet with little-endian CRC-16/CCITT-FALSE verification. |
| `FIT_COMMIT <left\|right> <table_id>` | Atomically commit the staged fitting table to the DSP snapshot. |
| `FIT_READ <left\|right>` | Read back the active 138-byte GATT `0x0004` fitting packet as 276 hex chars with CRC-16. |
| `MPO_REQ [left\|right\|both] <db>` | Lower MPO immediately, or return `OK MPO_PENDING ... token=<HEX4>` when raising. Rejects `> 110.0 dB SPL` with `ERR 0x80`. |
| `MPO_CONFIRM <HEX4>` | Complete a pending two-step MPO raise using the issued 16-bit token. |
| `BLEND <mode> <pct> <duck> <duck_db> <rel_ms> <att_ms> <rc> <rm> <rn>` | Configure Mic/Stream Blend (`0x0007`): mode `0..2`, blend `0..100%`, auto-duck `0\|1`, duck `0..12 dB`, release `100..1000 ms`, attack `10..500 ms`, call/media/notification rules `0..4`. |
| `COMFORT <wind> <ov> <off\|pink\|brown> <mlev> <td> <tt>` | Configure Comfort DSP (`0x0008`): wind mode `0\|1`, own-voice `0\|1`, pre-MPO tinnitus masker, masker level `0..100`, double-tap `0..1`, triple-tap `0..3`. |
| `LOG [diag_3ch\|raw_front\|raw_rear\|post_mpo\|front_post]` / `STOP` | Start / stop lock-free 16-bit PCM WAV logging to microSD (default `diag_3ch`: time-aligned 3-ch `[Raw Front \| Raw Rear \| Exact Post-MPO Speaker Feed]`). |

---

## Build & Test

### Host C++17 unit tests (portable `src/` headers)
```bash
g++ -std=c++17 -O2 -Wall -Wextra -Werror \
  firmware/teensy-bench/tests/test_solisona_firmware.cpp \
  -o /tmp/test_solisona_firmware && /tmp/test_solisona_firmware
```

### Teensy 4.1 compilation (`arduino-cli`)
```bash
arduino-cli compile --fqbn teensy:avr:teensy41 firmware/teensy-bench
```

To flash a connected Teensy 4.1:
```bash
arduino-cli upload --fqbn teensy:avr:teensy41 -p <port> firmware/teensy-bench
```
