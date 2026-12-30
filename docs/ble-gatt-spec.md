# Solisona Bluetooth LE GATT and LE Audio protocol

This document specifies how a phone talks to a Solisona ear and how the two ears stay in sync: the standard Bluetooth LE Audio profiles, the custom Solisona Control Service with its binary layouts, security, the raw audio stream, and the binaural sync behaviour. The app that uses it is described in [companion-app.md](companion-app.md), and the decision behind the split is in [ADR-005](decisions/0005-companion-app-and-ble-protocol.md).

> **Ear safety.** Nothing built from this project may be placed in an ear until the hard output ceiling (MPO) has been measured on an IEC 711 ear simulator and shown to stay below the chosen limit. See [SAFETY.md](../SAFETY.md).

The Stage 1 Teensy firmware and the companion PWA implement the control, Blend (`0x0007`), and Comfort (`0x0008`) paths over USB serial and the matching GATT codecs. The nRF5340 scaffold in [firmware/nrf5340-wearable/](../firmware/nrf5340-wearable/README.md) encodes and decodes characteristics `0x0001` to `0x0008`. That scaffold is host-tested against stubs and has not been built against a real NCS tree. Values marked *proposed* are starting points to confirm on hardware.

Hardware references on `main` are to the current wearable PCB ([hardware-wearable-revA.md](hardware-wearable-revA.md)): `BATT_ADC` on `nRF5340` `P0.04/AIN0`, `SLED_ID` on `P0.05/AIN1`, `DSP_PD_N` SafeMute on `P0.06`, the `SW1` button on `P0.07` (`BTN_MODE_N`), I²C to the `ADAU1787` at 7-bit address `0x28` on `P1.02/P1.03`, and I²S to the `ADAU1787` on `P0.25..P0.28`. The PCB has no BMI270. The nRF5340 overlay template maps `P0.07` to `BMI270 INT1` for a sealed shell that is not yet reflected on the board.

## 1. Overview

```mermaid
flowchart LR
  PHONE["Phone<br/>OS LE Audio stack + Solisona app"]
  L["Left ear<br/>nRF5340 + ADAU1787"]
  R["Right ear<br/>nRF5340 + ADAU1787"]
  PHONE <-->|"LE Audio ISO: LC3 calls, media, HAP streaming"| L
  PHONE <-->|"LE Audio ISO: LC3 calls, media, HAP streaming"| R
  PHONE <-->|"GATT: standard services + Solisona Control Service"| L
  PHONE <-->|"GATT: standard services + Solisona Control Service"| R
  PHONE <-->|"L2CAP CoC: raw PCM / LC3 recording"| L
  PHONE <-->|"L2CAP CoC: raw PCM / LC3 recording"| R
  L <-.->|"Binaural sync (see section 6)"| R
```

*Caption: Each ear keeps its own links to the phone. Audio uses LE Audio; control uses GATT; raw recording uses an L2CAP channel.*

Two layers:

- **Standard Bluetooth SIG profiles** so the phone's own settings and audio stack can treat the pair as hearing aids and earphones.
- **Custom Solisona Control Service** for everything specific to this project: telemetry with sled type, SafeMute and arming, the MPO ceiling, the 8-band fitting table, binaural sync state, and raw recording control.

All multi-byte integers are **little-endian**. All CRC fields are **CRC-16/CCITT-FALSE** (polynomial `0x1021`, initial value `0xFFFF`, no reflection, no final XOR; check value for ASCII `123456789` is `0x29B1`), stored little-endian and computed over all preceding bytes of the characteristic value.

## 2. Standard Bluetooth SIG services and profiles

| Profile / service | UUID | Role on Solisona |
| --- | --- | --- |
| Hearing Access Profile (HAP), Hearing Access Service (HAS) | `0x1854` | OS-native hearing-aid preset switching. HAS preset records map to the Solisona presets: index 1 `Quiet`, 2 `Restaurant`, 3 `Music`, 4 `Calls/Stream`. |
| Coordinated Set Identification Profile (CSIP), CSIS | `0x1846` | Binds left and right into one coordinated set. Both ears share one SIRK. Rank **1 = left**, **2 = right**, set size 2. |
| Volume Control Profile (VCP), VCS | `0x1844` | OS-native volume and mute. A VCS mute maps to SafeMute on that ear and, through sync, on the other. |
| Telephony and Media Audio Profile (TMAP), with CCP and MCP | TMAS `0x1855` | Phone calls and media playback over LE Audio LC3. Decoded audio goes from the nRF5340 over I²S into the ADAU1787 mixer, before the hard MPO limiter, so streamed audio is capped at the same ceiling ([ADR-003](decisions/0003-binaural-le-audio-and-raw-recording.md)). |
| Common Audio Profile (CAP), Common Audio Service | `0x1853` | Required by CSIP-based coordinated sets for unicast audio; included so the set works with standard clients. |
| Battery Service (BAS) | `0x180F` | Battery percentage for OS battery widgets. One instance per ear. |
| Device Information Service (DIS) | `0x180A` | Manufacturer, model, hardware revision, firmware revision, software revision (DSP image version). No serial number that identifies the wearer. |
| MCUboot SMP service (Zephyr / MCUmgr) | `8D53DC1D-1DB7-4CD3-868B-8A527460AA84` | BLE OTA of the nRF5340 firmware and, through an image slot or a stored blob that the nRF5340 then loads over I²C, the ADAU1787 DSP image. Characteristic `8D53DC1D-1DB7-4CD3-868B-8A527460AA85`. |

Standard services follow their specifications for security. Where a standard service can change volume or mute, it requires an encrypted, bonded link like the custom service.

Platform note: Android documents LE Audio and hearing-aid support that has grown since Android 13. Apple documents Made for iPhone (MFi) hearing devices as its hearing-device path and does not document a public LE Audio hearing-aid path, so OS-native HAP behaviour on iPhone is not assumed here. The custom service works regardless, over ordinary GATT.

## 3. Custom Solisona Control Service

**UUID base:** `557397ea-XXXX-463c-8dcf-d3ef99a1577e`. The 16-bit field selects the service or characteristic.

| Item | UUID |
| --- | --- |
| Solisona Control Service | `557397ea-0000-463c-8dcf-d3ef99a1577e` |
| `0x0001` Device Status & Telemetry | `557397ea-0001-463c-8dcf-d3ef99a1577e` |
| `0x0002` Control & Mode Command | `557397ea-0002-463c-8dcf-d3ef99a1577e` |
| `0x0003` MPO Safety Ceiling | `557397ea-0003-463c-8dcf-d3ef99a1577e` |
| `0x0004` 8-Band WDRC Fitting Table | `557397ea-0004-463c-8dcf-d3ef99a1577e` |
| `0x0005` Binaural Sync Peer State | `557397ea-0005-463c-8dcf-d3ef99a1577e` |
| `0x0006` Raw Audio Stream Control | `557397ea-0006-463c-8dcf-d3ef99a1577e` |
| `0x0007` Mic/Stream Blend Mixer | `557397ea-0007-463c-8dcf-d3ef99a1577e` |
| `0x0008` Comfort Features | `557397ea-0008-463c-8dcf-d3ef99a1577e` |

The base was generated at random for this project and is not registered with the Bluetooth SIG, which is normal for vendor-specific 128-bit UUIDs.

### 3.1 Characteristic summary

| ID | Name | Properties | Security | Length |
| --- | --- | --- | --- | --- |
| `0x0001` | Device Status & Telemetry | Read, Notify | Encrypted, bonded | 20 bytes |
| `0x0002` | Control & Mode Command | Write with response | Encrypted, bonded, MITM | 6 bytes |
| `0x0003` | MPO Safety Ceiling | Read, Write with response | Encrypted, bonded, MITM | Read 12 bytes, write 10 bytes |
| `0x0004` | 8-Band WDRC Fitting Table | Read, Write with response | Encrypted, bonded, MITM | 138 bytes |
| `0x0005` | Binaural Sync Peer State | Read, Notify | Encrypted, bonded | 12 bytes |
| `0x0006` | Raw Audio Stream Control | Read, Write with response, Notify | Encrypted, bonded, MITM for writes | 16 bytes |
| `0x0007` | Mic/Stream Blend Mixer | Read, Write with response, Notify | Encrypted, bonded, MITM for writes | 20 bytes |
| `0x0008` | Comfort Features | Read, Write with response, Notify | Encrypted, bonded, MITM for writes | 12 bytes |

Every characteristic also has a Client Characteristic Configuration descriptor where it supports Notify.

### 3.2 `0x0001` Device Status & Telemetry (20 bytes)

| Offset | Size | Field | Type | Meaning |
| --- | --- | --- | --- | --- |
| 0 | 1 | `protocol_version` | uint8 | `1` |
| 1 | 1 | `ear_side` | uint8 | `0` unassigned, `1` left, `2` right |
| 2 | 1 | `output_state` | uint8 | `0` boot muted, `1` armed, `2` SafeMute by user or app, `3` SafeMute by fault, `4` SafeMute by low battery, `5` muted for OTA |
| 3 | 1 | `active_preset` | uint8 | `0` Quiet, `1` Restaurant, `2` Music, `3` Calls/Stream |
| 4 | 1 | `flags` | uint8 | bit 0 raw recording active; bit 1 beamformer cardioid (0 = omni); bit 2 feedback suppressor on; bit 3 coupler calibration valid; bit 4 peer ear in sync; bit 5 LE Audio stream active; bit 6 fitting table loaded; bit 7 reserved |
| 5 | 1 | `sled_type` | uint8 | `0` unknown, `1` zinc-air Size 13, `2` zinc-air Size 675, `3` Li-ion, `4` no sled / bench supply |
| 6 | 2 | `batt_mv` | uint16 | Cell voltage in mV, reconstructed as 3 × the `BATT_ADC` pin voltage (1:3 divider `R4` 2.00 MΩ / `R5` 1.00 MΩ) |
| 8 | 1 | `battery_pct` | uint8 | 0 to 100, `255` unknown |
| 9 | 2 | `runtime_min` | uint16 | Estimated minutes remaining, `0xFFFF` unknown |
| 11 | 2 | `dsp_fault_flags` | uint16 | bit 0 ADAU1787 did not ACK on I²C; bit 1 DSP image load failed; bit 2 limiter or output monitor fault; bit 3 rail fault; bit 4 calibration stale; bits 5 to 15 reserved |
| 13 | 2 | `mpo_applied` | uint16 | Applied broadband ceiling in 0.1 dB SPL (1000 = 100.0 dB SPL) |
| 15 | 1 | `volume_trim` | int8 | User volume trim in dB |
| 16 | 2 | `sync_seq` | uint16 | Binaural sync sequence counter (section 6) |
| 18 | 2 | `crc16` | uint16 | CRC-16 over bytes 0 to 17 |

`sled_type` depends on a sled-side ID resistor read on `SLED_ID`. Rev A.2 has `R12` 10 kΩ in series between `J1` pin 2 and the ADC pin, but the resistor values on the sleds are not defined yet, so firmware reports `0` (unknown) until that map is chosen. Size 13 and Size 675 may share one code if the sleds cannot distinguish them.

The status is notified on any change of state, preset, mute, fault, or sled, and at most once every few seconds for battery drift (*proposed* 10 s), so notifications do not keep the radio busy.

### 3.3 `0x0002` Control & Mode Command (6 bytes, write with response)

| Offset | Size | Field | Type | Meaning |
| --- | --- | --- | --- | --- |
| 0 | 1 | `opcode` | uint8 | See table below |
| 1 | 1 | `arg0` | uint8 | Opcode argument |
| 2 | 1 | `arg1` | int8 | Second argument where needed |
| 3 | 1 | `arg2` | int8 | Third argument where needed |
| 4 | 1 | `txn` | uint8 | Client transaction number, echoed in the following status notification |
| 5 | 1 | `reserved` | uint8 | `0` |

| Opcode | Command | Arguments |
| --- | --- | --- |
| `0x01` | SafeMute | `arg0`: `1` mute, `0` release user mute. Releasing a user mute returns to the previous state only if the ear was armed and no fault or low-battery mute is active. It never arms a boot-muted ear. |
| `0x02` | Arm | None. Accepted only if the coupler calibration record is valid and no fault is active. |
| `0x03` | Disarm | None. Returns to muted. |
| `0x04` | Set preset | `arg0`: preset `0` to `3` |
| `0x05` | Beamformer mode | `arg0`: `0` omni, `1` cardioid |
| `0x06` | Feedback suppressor | `arg0`: `0` off, `1` on |
| `0x07` | Bluetooth mixer blend | `arg0`: 0 to 100, share of streamed audio in the mix |
| `0x08` | Volume trim | `arg0`: int8 dB, *proposed* range −20 to +10 |
| `0x09` | Tone tilt | `arg0` bass, `arg1` speech, `arg2` treble, each int8 dB, *proposed* range −6 to +6 |

Commands that change the hearing program are mirrored to the other ear by the sync mechanism (section 6). The MPO ceiling is not reachable from this characteristic.

### 3.4 `0x0003` MPO Safety Ceiling

**Write (10 bytes):**

| Offset | Size | Field | Type | Meaning |
| --- | --- | --- | --- | --- |
| 0 | 1 | `version` | uint8 | `1` |
| 1 | 2 | `ceiling` | uint16 | Requested ceiling in 0.1 dB SPL |
| 3 | 2 | `coupler_offset` | int16 | Coupler calibration offset in 0.1 dB, from the calibration wizard |
| 5 | 2 | `confirm_token` | uint16 | Token from the last read, required when the write raises the ceiling |
| 7 | 1 | `flags` | uint8 | bit 0: user confirmed the increase; bit 1: store coupler offset |
| 8 | 2 | `crc16` | uint16 | CRC-16 over bytes 0 to 7 |

**Read (12 bytes):**

| Offset | Size | Field | Type | Meaning |
| --- | --- | --- | --- | --- |
| 0 | 1 | `version` | uint8 | `1` |
| 1 | 2 | `ceiling_requested` | uint16 | Last accepted user ceiling, 0.1 dB SPL |
| 3 | 2 | `ceiling_applied` | uint16 | Ceiling actually in the limiter, 0.1 dB SPL: the lower of the user ceiling and the lowest per-band MPO |
| 5 | 2 | `coupler_offset` | int16 | Stored offset, 0.1 dB |
| 7 | 1 | `status` | uint8 | bit 0 calibration valid; bit 1 last write rejected; bits 2 to 7 reserved |
| 8 | 2 | `confirm_token` | uint16 | Fresh token for the next raising write |
| 10 | 2 | `crc16` | uint16 | CRC-16 over bytes 0 to 9 |

Rules in firmware:

- Default ceiling **100.0 dB SPL**.
- Reject `ceiling` **above 110.0 dB SPL** (above `1100`) with application error `0x80`. Reject below 60.0 dB SPL (below `600`) with `0x84`. These match `DEFAULT_MPO_DB_SPL`, `MAX_MPO_DB_SPL`, and the 60 dB SPL floor in `sim/dsp/solisona_dsp/mpo.py`.
- A write that raises the ceiling must carry the current `confirm_token` and flag bit 0. Otherwise it is rejected with `0x82`. The token changes after each accepted write, so an old write cannot be replayed.
- A rejected write leaves the previous ceiling unchanged.
- The applied ceiling is written to the ADAU1787 limiter over I²C and then read back from the DSP where the register map allows it. The GATT read always returns what the firmware believes is applied.
- Lowering the ceiling is always allowed on a bonded, MITM-authenticated link.

The app adds its own double confirmation before raising the ceiling, and an extra warning above 100.0 dB SPL, and always reads back afterwards.

### 3.5 `0x0004` 8-Band WDRC Fitting Table (138 bytes)

Eight bands at 250, 500, 1000, 2000, 3000, 4000, 6000, and 8000 Hz, in that order.

**Header (6 bytes):**

| Offset | Size | Field | Type | Meaning |
| --- | --- | --- | --- | --- |
| 0 | 1 | `version` | uint8 | `1` |
| 1 | 1 | `operation` | uint8 | Write: `1` stage in RAM, `2` commit staged table to ADAU1787, `3` commit and persist to nRF5340 NVS, `4` discard staged table. Read: `0` |
| 2 | 1 | `ear` | uint8 | `1` left, `2` right. Must match the ear's `ear_side`. |
| 3 | 1 | `band_count` | uint8 | `8` |
| 4 | 2 | `table_id` | uint16 | Client-chosen ID, returned on read so the app can tell which table is active |

**Band record (16 bytes, repeated 8 times, starting at offset 6):**

| Offset in record | Size | Field | Type | Unit / source field in `sim/dsp` |
| --- | --- | --- | --- | --- |
| 0 | 2 | `gain_50` | int16 | 0.01 dB, `gain_soft_db` |
| 2 | 2 | `gain_65` | int16 | 0.01 dB, `gain_conv_db` |
| 4 | 2 | `gain_80` | int16 | 0.01 dB, `gain_loud_db` |
| 6 | 2 | `kneepoint` | uint16 | 0.1 dB SPL, `kneepoint_db_spl` (50.0) |
| 8 | 2 | `ratio` | uint16 | 0.01, `compression_ratio` |
| 10 | 2 | `attack` | uint16 | 0.1 ms, WDRC detector attack (simulator default 5.0 ms) |
| 12 | 2 | `release` | uint16 | ms, WDRC detector release (simulator default 80 ms) |
| 14 | 2 | `band_mpo` | uint16 | 0.1 dB SPL, `mpo_db_spl` |

**Trailer (4 bytes, offset 134):**

| Offset | Size | Field | Type | Meaning |
| --- | --- | --- | --- | --- |
| 134 | 2 | `expansion_threshold` | uint16 | 0.1 dB SPL, `expansion_threshold_db_spl` (40.0), one value for the table |
| 136 | 2 | `crc16` | uint16 | CRC-16 over bytes 0 to 135 |

Total: 6 + 8 × 16 + 4 = **138 bytes**. This needs an ATT MTU of at least 141 bytes, which both Android and iOS negotiate well above. If a client has a smaller MTU, the firmware also accepts the table as a Long Write (prepare/execute), still staged and committed the same way.

Commit sequence:

1. App writes the table with `operation = 1` (stage). Firmware checks CRC, ear, band count, ranges, and that no `band_mpo` exceeds 110.0 dB SPL. A failure returns an error and leaves the staged copy empty.
2. App writes `operation = 2` or `3` with the same `table_id`. Firmware applies the staged table to the ADAU1787 over I²C in one pass, so the ear never runs a half-written table. If the I²C transfer fails, the previous table stays active and `dsp_fault_flags` reports it.
3. App reads `0x0004` and compares it with what it sent.

The expansion ratio (2.0 in the simulator) is fixed in firmware for protocol version 1.

Range checks (*proposed*): gains −20.00 to +60.00 dB, ratio 1.00 to 4.00, attack 0.1 to 100.0 ms, release 1 to 2000 ms.

### 3.6 `0x0005` Binaural Sync Peer State (12 bytes)

Used mainly between the ears and readable by the phone. The phone is notified when the synced state changes.

| Offset | Size | Field | Type | Meaning |
| --- | --- | --- | --- | --- |
| 0 | 2 | `sync_seq` | uint16 | Increments on every synced change |
| 2 | 1 | `origin` | uint8 | `1` left button, `2` right button, `3` phone app, `4` phone OS (HAS/VCS) |
| 3 | 1 | `preset` | uint8 | Synced preset |
| 4 | 1 | `volume_trim_l` | int8 | Left trim, dB |
| 5 | 1 | `volume_trim_r` | int8 | Right trim, dB |
| 6 | 1 | `mute_state` | uint8 | Same coding as `output_state` in `0x0001` |
| 7 | 1 | `flags` | uint8 | bit 0 linked volume; bits 1 to 7 reserved |
| 8 | 2 | `age_ms` | uint16 | Time since this state was applied, saturating |
| 10 | 2 | `crc16` | uint16 | CRC-16 over bytes 0 to 9 |

The newest `sync_seq` wins. A receiver ignores a state with an older or equal sequence number.

### 3.7 `0x0006` Raw Audio Stream Control (16 bytes) and L2CAP CoC

| Offset | Size | Field | Type | Meaning |
| --- | --- | --- | --- | --- |
| 0 | 1 | `version` | uint8 | `1` |
| 1 | 1 | `command` | uint8 | Write: `0` stop, `1` start, `2` query. Read/notify: `0` |
| 2 | 1 | `state` | uint8 | `0` idle, `1` streaming, `2` stopped by link loss, `3` refused (low battery or unsupported format) |
| 3 | 1 | `codec` | uint8 | `0` 16-bit PCM, `1` LC3 |
| 4 | 2 | `sample_rate_hz` | uint16 | PCM: `16000` or `24000`. LC3: `16000`, `24000`, or `48000` |
| 6 | 1 | `channels` | uint8 | `1` front mic raw tap (default), `2` front and rear raw taps of this ear |
| 7 | 1 | `source` | uint8 | `0` tap after the 100 Hz high-pass, before beamforming and compression |
| 8 | 2 | `lc3_bitrate_kbps` | uint16 | LC3 only |
| 10 | 2 | `psm` | uint16 | L2CAP CoC PSM to open. Dynamically assigned in the LE range `0x0080` to `0x00FF`; read it here rather than hard-coding it. |
| 12 | 2 | `dropped_frames` | uint16 | Frames dropped since start, saturating |
| 14 | 2 | `crc16` | uint16 | CRC-16 over bytes 0 to 13 |

**L2CAP frame format** on the CoC:

| Offset | Size | Field | Meaning |
| --- | --- | --- | --- |
| 0 | 1 | `frame_version` | `1` |
| 1 | 1 | `ear` | `1` left, `2` right |
| 2 | 2 | `seq` | Frame counter, wraps |
| 4 | 4 | `timestamp_us` | Ear's sample clock time of the first sample |
| 8 | 2 | `payload_len` | Bytes of audio following |
| 10 | n | payload | PCM samples (int16) or LC3 frame bytes |

*Proposed* frame length: 10 ms of audio. At 16 kHz that is 160 samples, 320 bytes per channel; at 24 kHz, 240 samples, 480 bytes.

The timestamp lets the app align left and right recordings, since the two ears run on separate clocks.


### 3.8 Application error codes

ATT application errors are in the range `0x80` to `0x9F`.

| Code | Meaning |
| --- | --- |
| `0x80` | MPO ceiling above 110.0 dB SPL |
| `0x81` | CRC mismatch |
| `0x82` | Confirmation token missing or wrong for a ceiling increase |
| `0x83` | Arm refused: no valid coupler calibration, or fault active |
| `0x84` | Value out of range (including MPO below 60.0 dB SPL) |
| `0x85` | Wrong ear, unsupported version, or bad length |
| `0x86` | Nothing staged, or `table_id` does not match the staged table |
| `0x87` | Busy (OTA in progress, or LE Audio stream prevents the request) |

Standard errors still apply: `0x05` Insufficient Authentication, `0x0C` Insufficient Encryption Key Size, `0x0F` Insufficient Encryption.

### 3.9 `0x0007` Mic/Stream Blend Mixer (20 bytes)

Commercial hearing aids can let a phone connection take over the audio and keep the room microphones ducked for longer than the streamed sound lasts. Solisona mixes the microphones and the decoded stream before the hard MPO limiter, so the mix is under the wearer's control. This characteristic holds that control. It is implemented in the Stage 1 Teensy firmware, the companion PWA, and the nRF5340 GATT codec. The ADAU1787 DSP program is still pending.

**Modes**

| `mode` | Name | Behaviour while a stream is active |
| --- | --- | --- |
| `0` | Ambient Only | Microphones at 100%. Phone audio is ignored and never ducks the microphones. |
| `1` | Blend | Live balance set by `blend_pct`, with optional gentle auto-ducking of the microphones while the stream carries sound. |
| `2` | Stream Focus | Stream only. One gesture or app tap returns to the room (the previous Ambient or Blend mode). |

**Fast release.** The mixer follows detected stream audio, not the mere existence of a Bluetooth link. When the stream goes quiet, the mixer waits `release_ms` and then crossfades back to the microphone mix along an exponential curve. `release_ms` is configurable from 100 to 1000 ms, and the default is 200 ms, inside the ~150 to 300 ms target. A notification must not hold the microphones down for seconds after it ends. Attack into a stream uses `attack_ms` (*proposed* default 50 ms) so the change is smooth rather than abrupt.

**Per-type rules.** Calls, media, and short notifications or UI sounds each have their own rule, so a ping can be ignored while a call is blended.

| Rule value | Meaning |
| --- | --- |
| `0` | Follow `mode` |
| `1` | Ambient Only for this type |
| `2` | Blend for this type |
| `3` | Stream Focus for this type |
| `4` | Ignore: treat as no stream, microphones unchanged |

*Proposed* defaults: calls `0` (follow mode), media `0` (follow mode), notifications `4` (ignore). The stream type comes from the phone's call state (CCP) and media state (MCP) where the LE Audio stack provides them. A burst shorter than `short_sound_ms` that is neither a call nor ongoing media is classed as a notification. If the stack gives no type, the ear uses the duration rule alone.

| Offset | Size | Field | Type | Meaning |
| --- | --- | --- | --- | --- |
| 0 | 1 | `version` | uint8 | `1` |
| 1 | 1 | `mode` | uint8 | `0` Ambient Only, `1` Blend, `2` Stream Focus |
| 2 | 1 | `blend_pct` | uint8 | 0 to 100, share of streamed audio in the mix while in Blend. `0` is microphones only, `100` is stream only. Same meaning as opcode `0x07`. |
| 3 | 1 | `flags` | uint8 | bit 0 auto-duck enabled in Blend; bit 1 stream audio currently detected; bit 2 microphones currently ducked or faded by the mixer; bits 3 to 7 reserved |
| 4 | 2 | `release_ms` | uint16 | Hold before the return crossfade starts, 100 to 1000 ms, default 200 |
| 6 | 2 | `attack_ms` | uint16 | Crossfade time into stream handling, 10 to 500 ms, default 50 |
| 8 | 1 | `duck_db` | uint8 | Microphone reduction while auto-duck is active, 0 to 12 dB, default 6 |
| 9 | 1 | `rule_calls` | uint8 | Rule for calls |
| 10 | 1 | `rule_media` | uint8 | Rule for media |
| 11 | 1 | `rule_notifications` | uint8 | Rule for short notifications and UI sounds |
| 12 | 2 | `short_sound_ms` | uint16 | Bursts shorter than this are classed as notifications, default 1500 |
| 14 | 1 | `active_type` | uint8 | Read/notify: `0` none, `1` call, `2` media, `3` notification. Write: `0` |
| 15 | 1 | `applied_stream_pct` | uint8 | Read/notify: stream share the mixer is applying now, 0 to 100. Write: `0` |
| 16 | 2 | `reserved` | uint16 | `0` |
| 18 | 2 | `crc16` | uint16 | CRC-16 over bytes 0 to 17 |

Rules:

- Opcode `0x07` (Bluetooth mixer blend) stays as defined in section 3.3. It sets `blend_pct`. If the ear is in Ambient Only or Stream Focus, writing `0x07` also selects Blend, so an older app can still set a balance.
- Out-of-range values are rejected with `0x84`, a bad CRC with `0x81`, and the previous settings stay in force.
- The mixer never changes the MPO ceiling. Whatever the mix, the hard limiter stays last in the chain.
- Mode and blend changes are mirrored to the other ear by binaural sync, so both ears blend the same way.
- The ear notifies `0x0007` when the mode changes or when `active_type` changes, not continuously during a crossfade.
- Settings are stored in nRF5340 NVS and included in the profile JSON as `stream_blend` ([companion-app.md](companion-app.md)).

### 3.10 `0x0008` Comfort Features (12 bytes)

Controls for wind-noise handling, own-voice compensation, the on-ear masker, and shell tap gestures. Wind, own-voice, and masker controls are implemented in the Stage 1 Teensy firmware and the companion PWA. Tap actions are encoded in the protocol and in the nRF5340 software BMI270 tap detector. The current wearable PCB has no BMI270, and the detector thresholds still need hardware tuning.

| Offset | Size | Field | Type | Meaning |
| --- | --- | --- | --- | --- |
| 0 | 1 | `version` | uint8 | `1` |
| 1 | 1 | `wind_mode` | uint8 | `0` off, `1` on: dual-microphone coherence detector with low-frequency rumble roll-off |
| 2 | 1 | `own_voice` | uint8 | `0` off, `1` gentle own-voice compensation |
| 3 | 1 | `masker_mode` | uint8 | `0` off, `1` pink noise, `2` brown noise, generated inside the ADAU1787 |
| 4 | 1 | `masker_level` | uint8 | 0 to 100, relative masker level. The masker is mixed before the MPO limiter and can never raise the ceiling. |
| 5 | 1 | `tap_double` | uint8 | Double-tap action: `0` disabled, `1` cycle Ambient Only / Blend / Stream Focus |
| 6 | 1 | `tap_triple` | uint8 | Triple-tap action: `0` disabled, `1` SafeMute toggle, `2` toggle diagnostic recording, `3` save the rolling pre-trigger buffer |
| 7 | 1 | `status` | uint8 | Read/notify: bit 0 wind detected; bit 1 own voice detected; bit 2 masker playing; bit 3 diagnostic recording active; bits 4 to 7 reserved. Write: `0` |
| 8 | 2 | `reserved` | uint16 | `0` |
| 10 | 2 | `crc16` | uint16 | CRC-16 over bytes 0 to 9 |

Tap actions are listed here so the app can show and change them. The current PCB on `main` has no IMU. The sealed Rev A.3 shell and the nRF5340 firmware expect a BMI270. The BMI270 datasheet does not list a tap detector, so [firmware/nrf5340-wearable/src/imu_gestures.c](../firmware/nrf5340-wearable/src/imu_gestures.c) classifies taps in software from accelerometer samples. Those thresholds are starting points and still need hardware tuning.

### 3.11 Diagnostic output capture

`0x0006` currently records the raw microphone tap (`source = 0`, after the 100 Hz high-pass and before beamforming and compression). Recording the signal delivered to the receiver is described in [in-ear-signal-recording.md](in-ear-signal-recording.md). The following additions are *proposed* and do not change the 16-byte layout:

| Field | Proposed additional values |
| --- | --- |
| `source` | `1` post-MPO DAC input only; `2` raw front mic plus post-MPO DAC input; `3` Golden Diagnostic Stream: raw front mic, raw rear mic, post-MPO DAC input |
| `codec` | `2` IMA-ADPCM, 4 bits per sample |
| `channels` | Must match `source`: `1` for sources 0 and 1 when mono, `2` for source 2, `3` for source 3. Existing value `2` for source 0 still means front and rear raw taps. |

A reader that does not know these values must treat them as unsupported, and the ear refuses the start with `state = 3`.

## 4. Raw audio throughput over BLE 2M PHY

Payload rates, 16-bit samples:

| Format | Per ear | Both ears (aggregate) |
| --- | --- | --- |
| 16 kHz, 16-bit PCM | 16,000 × 16 = **256 kbps** | **512 kbps** |
| 24 kHz, 16-bit PCM | 24,000 × 16 = **384 kbps** | **768 kbps** |
| 48 kHz, 16-bit PCM | 768 kbps | 1,536 kbps |
| LC3, high bitrate | about 96 to 160 kbps (*proposed* range) | about 192 to 320 kbps |

Each ear sends its own stream over its own connection to the phone, so the per-connection load is the per-ear figure. The 512 kbps binaural figure from ADR-003 is the total the phone receives.

Link capacity estimate on LE 2M PHY with Data Length Extension, encrypted:

- A full data packet carries a 251-byte link-layer payload. With the 2-byte 2M preamble, 4-byte access address, 2-byte header, 4-byte MIC, and 3-byte CRC, it is 266 bytes, or 1,064 µs on air.
- The receiving side answers with an empty packet (11 bytes without MIC, about 44 µs), and each direction is separated by the 150 µs inter-frame space.
- One packet plus its response therefore takes about 1,064 + 150 + 44 + 150 = **1,408 µs**.
- An L2CAP PDU carries a 4-byte header, so a full packet holds 247 bytes of stream data.
- If packets followed each other without gaps, that is about 710 packets per second, or about **1.40 Mbps** of stream data in one direction. This is an upper bound. Real links lose time to connection-event scheduling, retransmissions, and the phone's own limits, so for planning this spec assumes about **700 kbps** usable per connection, half the bound, until Stage 1B measures it.

Air time needed, as a share of that 1.40 Mbps bound:

| Stream on one connection | Share of upper bound |
| --- | --- |
| 16 kHz PCM, 256 kbps | about 18% |
| 24 kHz PCM, 384 kbps | about 27% |
| 48 kHz PCM, 768 kbps | about 55% |
| LC3 at 128 kbps | about 9% |

So 16 kHz and 24 kHz PCM per ear fit with margin even against the halved planning figure, and 48 kHz LC3 fits easily. 48 kHz PCM per ear (768 kbps) is above the planning figure and is not offered. Whether 512 kbps stereo PCM is reliable next to the head is still an open measurement from ADR-003 and the roadmap, to be done on the nRF5340 Audio DK in Stage 1B.

Raw streaming keeps the radio active and shortens runtime; the power budget recommends Li-ion rather than zinc-air for sustained streaming ([power-budget.md](power-budget.md)).

## 5. Security and bonding

- **LE Secure Connections only.** Legacy pairing is refused.
- **MITM protection for writes that change sound or safety:** `0x0002`, `0x0003`, `0x0004`, `0x0006`, `0x0007`, `0x0008`, and SMP OTA require a bonded link authenticated with MITM protection. Reads and notifications of status require an encrypted bonded link.
- **Pairing method.** The ear has no display and no keypad, only `SW1` and the status LED, so numeric comparison cannot be shown on the ear. The design uses **Passkey Entry with a per-device 6-digit passkey printed on a card supplied with the ear** (and optionally inside the battery sled). The ear acts as the display side with that fixed passkey, and the user types it on the phone. A pairing window opens only after a deliberate action, *proposed* as holding `SW1` while inserting the battery, and closes after a timeout.
- **No unauthenticated writes** to gain, fitting, or MPO. An unencrypted or unauthenticated write gets `0x0F` or `0x05`.
- **Bonds** are stored in nRF5340 settings. Removing a bond requires the same deliberate button action.
- **OTA images** must be signed. The SMP service requires the MITM-authenticated bonded link.
- The SIRK for the coordinated set is readable only over an encrypted link.

Fixed passkeys are weaker than a freshly displayed passkey, because the printed value can be read by someone holding the card. The pairing window limits when that matters. This is a trade-off to revisit if the shell gains a way to signal digits.

## 6. Binaural left/right sync

The two ears form one CSIP coordinated set, so the phone treats them as a pair. Sync also has to work when the phone is not connected, for example when the user taps `SW1` on one ear. How the ears talk to each other without the phone is not decided yet: either one ear keeps a low-duty LE link to the other, or changes are relayed through the phone when it is connected. Stage 1B should test both. The state machine below does not depend on which transport is chosen.

```mermaid
stateDiagram-v2
  [*] --> Unsynced
  Unsynced --> Synced: Peer found, states exchanged, newest sync_seq adopted
  Synced --> LocalChange: SW1 tap, app command, or OS HAS/VCS change
  LocalChange --> Synced: Peer acknowledges same sync_seq
  Synced --> PeerLost: Peer link or relay lost
  PeerLost --> Synced: Peer returns, newer sync_seq wins
  Synced --> SafeMuteBoth: SafeMute, fault, or low battery on either ear
  SafeMuteBoth --> Synced: Mute released and both ears armed
```

*Caption: Binaural sync states. Every synced change carries a sequence number, and the newest one wins.*

`SW1` gestures (*proposed*, since Rev A.2 labels the button "SafeMute / mode" without fixing gestures):

- Short press: next preset.
- Double press: SafeMute toggle.
- Long press (about 2 s): SafeMute.

Sequences:

**Tap `SW1` on the left ear (short press):**
1. Left increments `sync_seq`, moves to the next preset, and applies it to its ADAU1787 over I²C.
2. Left sends the new `0x0005` state with `origin = 1` to the right ear.
3. Right accepts it because the sequence number is newer, applies the same preset, and acknowledges.
4. If the phone is connected, both ears notify `0x0001`, and the ear that changed also notifies `0x0005`, so the app updates.

**Change volume in the app:**
1. The app writes `0x0002` opcode `0x08` to one ear, or to both if volume is split.
2. With linked volume, the receiving ear increments `sync_seq` and forwards the state to the other ear.
3. Both ears notify status. If the change came from the OS through VCS instead, the same sync path runs with `origin = 4`.

**Incoming phone call:**
1. The phone starts an LE Audio stream to both set members through CAP/TMAP.
2. Each ear's nRF5340 decodes LC3 and sends the audio over I²S to the ADAU1787 mixer.
3. Each ear switches to the `Calls/Stream` preset as a temporary state, increments `sync_seq`, and notifies the app. The MPO limiter stays last in the chain.
4. When the call ends, both ears return to the preset that was active before.

**SafeMute from either side:**
1. A SafeMute from `SW1`, the app, VCS mute, a fault, or low battery mutes that ear, first by ramping the ADAU1787 output down and, for faults, by driving `DSP_PD_N` low.
2. The ear sends the mute state to the other ear, which mutes too.
3. Fault and low-battery mutes cannot be released from the app.

## 7. Open questions

- Transport between the ears for sync when the phone is absent.
- `SLED_ID` resistor map.
- Measured 2M PHY throughput next to the head, with and without an active LE Audio stream.
- iPhone support for HAP and LE Audio with a non-MFi hearing aid.
- `SW1` gesture mapping.
- Whether the nRF5340 I²S peripheral can receive TDM4 from the ADAU1787 for the three-channel diagnostic stream.
- How reliably the LE Audio stack reports call and media state, which the per-type blend rules depend on.
- Which IMU, if not the BMI270, provides tap detection for the sealed shell.

## 8. Shell controls on Rev A.3 / Rev B

The current PCB on `main` still uses the `SW1` tactile button. The Rev A.2 shell has a captive rocker over it. The Rev A.3 sealed shell CAD drops the open rocker and expects tap gestures on an IMU. The PCB has no BMI270 yet, so shell, board, and firmware do not currently agree.

Proposed tap gestures, configurable through `0x0008`:

- Double-tap: cycle Ambient Only, Blend, and Stream Focus.
- Triple-tap: SafeMute toggle, or toggle diagnostic recording.

The BMI270 (LGA-14, 2.5 × 3.0 mm) lists motion, wrist, and activity detectors, but its datasheet does not list tap detection. The nRF5340 scaffold classifies taps in software from accelerometer samples. Thresholds still need hardware tuning. The current PCB still has `SW1` and no BMI270. SafeMute must stay reachable from the app, and a sealed shell must keep a way to SafeMute without the phone.
