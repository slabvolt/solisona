# Solisona nRF5340 Wearable Firmware (Stage 2 scaffold)

Zephyr / nRF Connect SDK scaffold for the Stage 2 per-ear wearable: Nordic `nRF5340` (LE Audio, HAP, CSIP binaural set, TMAP, custom Solisona Control Service) controlling the `ADAU1787` hearing-aid DSP, with `BMI270` software tap gestures for the sealed Rev A.3 shell.

It targets both:

- **Stage 1.5 wireless dev kit:** `nrf5340_audio_dk/nrf5340/cpuapp`, with an `ADAU1787` / `BMI270` breakout on the Arduino I²C header.
- **Stage 2 Rev A.3 wearable board:** `nRF5340-QKAA-R` + `ADAU1787` + `BMI270`. A dedicated board definition does not exist yet; the overlay documents the Rev A.3 pin mapping.

The architecture follows Zephyr `samples/bluetooth/audio/hap_ha` (Apache-2.0) and its `binaural.conf`. No sample source is copied.

> **Ear safety.** Outputs **boot muted** on every reset. The DAC is muted at ADAU1787 reset (`DAC_CTRL2` = `0xC4`), and the output is only unmuted after an explicit Arm with a valid coupler calibration, a loaded fitting, no fault, and an applied MPO at or below the hard ceiling of **110.0 dB SPL** (default 100.0 dB SPL). Raising the ceiling needs the current confirmation token plus the confirmation flag. This is a research prototype, not a certified medical device. See [SAFETY.md](../../SAFETY.md).

## Status

**Host-tested C11 core + Zephyr scaffold, ready for nRF5340 Audio DK bring-up. Not yet built with `west` and not yet run on hardware.**

| Part | State |
| --- | --- |
| `src/solisona_gatt_codec.c` | Portable C11. Encode/decode, CRC-16/CCITT-FALSE, range validation, `Write: 0` masking and the MPO lock for `0x0001`–`0x0008`, plus the device state machine (arm/SafeMute rules, fitting stage/commit, peer sync). Host-tested. |
| `src/adau1787_loader.c` | Portable C11. I²C/SPI control-port framing, register-image loader with delay records, SafeMute ramp, post-MPO diagnostic tap routing. Host-tested against a fake bus. |
| `src/imu_gestures.c` | Portable C11 double/triple-tap detector from accelerometer samples, plus Zephyr BMI270 polling. Detector host-tested. |
| `src/solisona_gatt_service.c`, `src/hap_binaural.c`, `src/main.c` | Zephyr glue: GATT service, NVS settings, HAS presets, CSIP set member, boot sequence. Syntax-checked only; **not compiled against a real Zephyr/NCS tree**. |

## Layout

```
firmware/nrf5340-wearable/
  CMakeLists.txt
  prj.conf
  Makefile                                   host test build
  boards/nrf5340_audio_dk_nrf5340_cpuapp.overlay
  src/solisona_gatt_codec.{h,c}              portable protocol core
  src/solisona_gatt_service.c                Zephyr BT_GATT_SERVICE_DEFINE + settings/NVS
  src/adau1787_loader.{h,c}                  portable ADAU1787 framing/loader
  src/hap_binaural.c                         HAS presets + CSIP binaural set
  src/imu_gestures.{h,c}                     BMI270 software tap detector
  src/solisona_zephyr.h                      shared Zephyr-side declarations
  src/main.c                                 boot sequence
  tests/test_nrf5340_codecs.c                host C11 test suite
```

## Protocol fidelity

Byte layouts follow [docs/ble-gatt-spec.md](../../docs/ble-gatt-spec.md) section 3 and `app/src/protocol/gatt.ts`:

- Service `557397ea-0000-463c-8dcf-d3ef99a1577e`; characteristics `0x0001`–`0x0008`.
- Little-endian integers; CRC-16/CCITT-FALSE (poly `0x1021`, init `0xFFFF`, check `0x29B1`) stored little-endian. `0x0002` has no CRC.
- `0x0007` (20 bytes): writes ignore flags bits 1–2, `active_type` (byte 14) and `applied_stream_pct` (byte 15).
- `0x0008` (12 bytes): writes ignore the `status` byte (byte 7).
- Volume trim `-20..+10 dB`; tone tilt `-6..+6 dB`.
- WDRC: gains `-20.00..+60.00 dB`, ratio `1.00..4.00`, attack `0.1..100.0 ms`, release `1..2000 ms`, band MPO `60.0..110.0 dB SPL`.
- MPO: default `100.0`, reject above `110.0` with `0x80`, below `60.0` with `0x84`, unconfirmed raise with `0x82`. Applied = min(user ceiling, lowest band MPO), hard-locked to `<= 110.0`.
- Application errors `0x80`–`0x87` are returned as ATT errors.

## ADAU1787 control port

From the ADAU1787 datasheet (Rev. A):

- I²C: `[0x28 << 1 | R/W] [subaddr 15:8] [subaddr 7:0] [data...]`.
- SPI: `[0000000 | R/W] [subaddr 15:8] [subaddr 7:0] [0x00 dummy] [data...]`.
- `DAC_ROUTE0` (`0xC03E`) uses 7-bit source codes and `SPT0_ROUTE0` (`0xC0B7`) uses 6-bit codes, so the loader translates the DAC0 source before routing the post-MPO speaker feed to a serial-port slot. Stereo diagnostic: slot 0 raw front, slot 1 post-MPO. TDM4: slot 0 raw front, slot 1 raw rear, slot 2 post-MPO.

The boot register image in `main.c` is a placeholder that keeps DAC0 muted until the SigmaStudio export for the Solisona DSP program exists.

## BMI270 taps

The BMI270 datasheet lists no tap detector, so `imu_gestures.c` classifies taps on the nRF5340 from accelerometer samples polled at 100 Hz (proposed). Double-tap cycles Ambient Only / Blend / Stream Focus; triple-tap follows `0x0008` `tap_triple` (SafeMute toggle by default). Thresholds are untuned starting points. SafeMute must stay reachable from the app.

## Build

Host tests (no Zephyr needed):

```bash
cd firmware/nrf5340-wearable
make test
# or
gcc -std=c11 -O2 -Wall -Wextra -Werror -Isrc tests/test_nrf5340_codecs.c \
  src/solisona_gatt_codec.c src/adau1787_loader.c src/imu_gestures.c -o test_nrf5340_codecs
./test_nrf5340_codecs
```

Zephyr / NCS build (from an nRF Connect SDK workspace):

```bash
west build -b nrf5340_audio_dk/nrf5340/cpuapp firmware/nrf5340-wearable
west flash
```

Right ear: add `-- -DSOLISONA_BUILD_EAR_RIGHT=1` so CSIP rank is 2.

## Bring-up checklist

- Build against the chosen NCS version and fix any renamed Kconfig symbols or API changes (`prj.conf` enables HAP, CSIP, TMAP, VCP, BAS, I²C, SPI, settings/NVS).
- Confirm the overlay GPIO for `DSP_PD_N` on the Audio DK wiring.
- Replace the placeholder CSIP SIRK and fixed passkey with per-device values.
- Replace the placeholder ADAU1787 boot image with the SigmaStudio export.
- Check whether the nRF5340 I²S peripheral accepts TDM4 for the 3-channel diagnostic stream.
