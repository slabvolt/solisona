# Solisona nRF5340 Wearable Firmware (Stage 2 NCS Sysbuild Scaffold)

Zephyr / nRF Connect SDK (NCS 2.7+ sysbuild) firmware scaffold for the Stage 2 per-ear wearable: Nordic `nRF5340` dual-core SoC (`cpuapp` + `cpunet` LE Audio `ipc_radio`, HAP, CSIP binaural set, TMAP, custom Solisona Control Service) controlling the `ADAU1787` hearing-aid DSP, with `BMI270` DRDY-interrupt tap gestures for the sealed Rev A.3 shell and signed MCUboot A/B DFU.

It targets both:

- **Stage 1.5 wireless dev kit:** `nrf5340_audio_dk/nrf5340/cpuapp`, with an `ADAU1787` / `BMI270` breakout on the Arduino I²C header.
- **Stage 2 Rev A.3 wearable board:** `nRF5340-QKAA-R` + `ADAU1787` + `BMI270`. A custom board overlay template lives at `boards/solisona_wearable_revA3_nrf5340_cpuapp.overlay.template`.

The architecture follows Zephyr `samples/bluetooth/audio/hap_ha` (Apache-2.0) and NCS sysbuild multi-image conventions. No sample source is copied.

> **Ear safety.** Outputs **boot muted** on every reset. The DAC is muted at ADAU1787 reset (`DAC_CTRL2` = `0xC4`), and the output is only unmuted after an explicit Arm with a valid coupler calibration, a loaded fitting, no fault, and an applied MPO at or below the hard ceiling of **110.0 dB SPL** (default 100.0 dB SPL). Raising the ceiling needs the current confirmation token plus the confirmation flag. This is a research prototype, not a certified medical device. See [SAFETY.md](../../SAFETY.md).

## Status

**Host-tested C11 core + NCS/Zephyr-hardened sysbuild scaffold, ready for nRF5340 Audio DK bring-up. Note: the Zephyr / NCS SDK is not installed on this development box, so `west build --sysbuild` has not been executed yet; all 4 Zephyr C files are syntax-checked (`-Wall -Wextra -Werror`) against Zephyr API stubs in both I²C/release and SPI/bench configurations.**

| Part | State |
| --- | --- |
| `src/solisona_gatt_codec.{h,c}` | Portable C11. Encode/decode, CRC-16/CCITT-FALSE, range validation, `Write: 0` masking, MPO lock (`0x0001`–`0x0008`), device state machine, and bounded contiguous Long Write reassembly (`solisona_lw_*`). Host-tested. |
| `src/adau1787_loader.{h,c}` | Portable C11. I²C/SPI control-port framing, register-image loader with delay records, SafeMute ramp, post-MPO diagnostic tap routing. Host-tested against a fake bus. |
| `src/imu_gestures.{h,c}` | Portable C11 double/triple-tap detector, plus Zephyr BMI270 `INT1` DRDY GPIO ISR (`ISR -> k_work`, zero I²C/mutex in ISR) with fallback polling and `pm_device_runtime`. Detector & register constants host-tested; Zephyr path stub-checked. |
| `src/solisona_gatt_service.c`, `src/hap_binaural.c`, `src/main.c` | Zephyr glue: workqueue-offloaded NVS persistence & immediate output-gate updates, `BT_CONN_CB_DEFINE` disconnect/advertising lifecycle, Kconfig-gated dev passkey & SIRK, I²C + SPI DT bus support with `pm_device_runtime`, MCUboot confirmation, tickless idle. Stub syntax-checked (`-Werror`); **not yet compiled against a real NCS tree**. |
| `sysbuild.conf`, `sysbuild/*.conf`, `pm_static.yml`, `Kconfig` | NCS 2.7+ sysbuild config for `cpuapp` + `cpunet` (`ipc_radio`) + signed ECDSA-P256 MCUboot + pinned 1 MB internal flash partition map. |

## Layout

```
firmware/nrf5340-wearable/
  CMakeLists.txt
  Kconfig                                    Solisona ear side, dev passkey/SIRK & IMU DRDY gates
  prj.conf                                   cpuapp BLE LE Audio, SC-only SMP, 260 B MTU, PM, NVS, MCUboot
  sysbuild.conf                              multi-image sysbuild (MCUboot + cpunet ipc_radio)
  sysbuild/mcuboot.conf                      48 KB size-optimized ECDSA-P256 MCUboot config
  sysbuild/ipc_radio.conf                    cpunet BLE LE Audio ISO + 2M PHY + 251 B DLE controller
  pm_static.yml                              pinned 1 MB internal flash layout (A/B slots + 48 KB NVS)
  dev_bringup.conf                           BENCH ONLY overlay (fixed passkey + placeholder SIRK)
  Makefile                                   host C11 test build
  boards/nrf5340_audio_dk_nrf5340_cpuapp.overlay
  boards/solisona_wearable_revA3_nrf5340_cpuapp.overlay.template
  src/solisona_gatt_codec.{h,c}              portable protocol core + Long Write reassembly
  src/solisona_gatt_service.c                Zephyr GATT server, workqueue NVS/notify, conn lifecycle
  src/adau1787_loader.{h,c}                  portable ADAU1787 I²C/SPI framing & loader
  src/hap_binaural.c                         HAS presets + CSIP set member (BT_SECURITY_L4 SIRK)
  src/imu_gestures.{h,c}                     BMI270 software tap detector + INT1 DRDY ISR->k_work
  src/solisona_zephyr.h                      shared Zephyr-side declarations
  include/solisona_adau1787_regs.h           generated Q1.23/5.23 register map synced from sim/dsp
  src/main.c                                 boot sequence, I²C/SPI bus, MCUboot confirm, tickless idle
  tests/test_nrf5340_codecs.c                host C11 test suite (385 checks)
```

## Partition Layout (`pm_static.yml`)

Pinned for nRF5340 `cpuapp` **1024 KB (`0x100000`) internal flash** (Rev A.3 wearable has no external QSPI flash). Never resize or shift slots on shipped hardware without a migration plan.

| Partition | Address | Size | Region | Purpose |
| --- | --- | ---: | --- | --- |
| `mcuboot` | `0x00000000` | `0x0000C000` (48 KB) | `flash_primary` | Signed ECDSA-P256 bootloader (swap-using-move) |
| `mcuboot_pad` | `0x0000C000` | `0x00000200` (512 B) | `flash_primary` | MCUboot image header |
| `mcuboot_primary` (`app`) | `0x0000C000` (`0xC200`) | `0x00074000` (464 KB) | `flash_primary` | Active A-slot (`463.5 KB` app) |
| `mcuboot_secondary` | `0x00080000` | `0x00074000` (464 KB) | `flash_primary` | Staging B-slot (exact match to primary) |
| `settings_storage` | `0x000F4000` | `0x0000C000` (48 KB) | `flash_primary` | 12× 4 KB NVS pages (bonds, fitting, blend, comfort, MPO, SIRK) |

## Protocol & Security Hardening

- **Service & layouts:** `557397ea-0000-463c-8dcf-d3ef99a1577e`, characteristics `0x0001`–`0x0009` (`0x0009` exposes live Q1.23 DSP state + IEEE 802.3 CRC32) per [docs/ble-gatt-spec.md](../../docs/ble-gatt-spec.md) section 3 and `app/src/protocol/gatt.ts`.
- **Throughput & 256-byte fitting headroom:** `CONFIG_BT_L2CAP_TX_MTU=260`, `CONFIG_BT_BUF_ACL_RX/TX_SIZE=264`, `CONFIG_BT_AUTO_PHY_UPDATE=y` (2M PHY), `CONFIG_BT_AUTO_DATA_LEN_UPDATE=y` (`251 B` DLE on `cpunet`), plus bounded contiguous Long Write reassembly (`CONFIG_BT_ATT_PREPARE_COUNT=6`) cleared automatically on disconnect.
- **LE Secure Connections & no release secrets:** `CONFIG_BT_SMP_SC_ONLY=y`, `CONFIG_BT_SMP_MIN_ENC_KEY_SIZE=16`, `BT_GATT_PERM_WRITE_AUTHEN`, and CSIP SIRK reads require `BT_SECURITY_L4`. Release `prj.conf` does **not** enable `CONFIG_BT_FIXED_PASSKEY` or a placeholder SIRK; both are Kconfig-gated (`CONFIG_SOLISONA_DEV_FIXED_PASSKEY`, `CONFIG_SOLISONA_DEV_PLACEHOLDER_SIRK`) and only enabled when explicitly passing `dev_bringup.conf`.
- **Non-blocking callbacks & ISRs:** GATT writes and BMI270 `INT1` DRDY interrupts never perform flash, I²C, SPI, or mutex operations in BLE RX or ISR context — all hardware ramps, NVS saves, and GATT notifications are offloaded to `k_work` on the system workqueue.
- **Power management:** `CONFIG_PM=y`, `CONFIG_PM_DEVICE_RUNTIME=y`, `CONFIG_TICKLESS_KERNEL=y`, `pm_device_runtime_get/put` around every I²C/SPI transfer, and `k_sleep(K_FOREVER)` in `main()`.

## Build

### Host C11 tests (no Zephyr needed)

```bash
cd firmware/nrf5340-wearable
gcc -std=c11 -O2 -Wall -Wextra -Werror -Iinclude -Isrc tests/test_nrf5340_codecs.c \
  src/solisona_gatt_codec.c src/adau1787_loader.c src/imu_gestures.c -o test_nrf5340_codecs
./test_nrf5340_codecs
```

### nRF Connect SDK sysbuild (from an NCS 2.7+ workspace)

Left ear (release security, requires NVS-provisioned SIRK and your own ECDSA-P256 signing key):

```bash
west build -b nrf5340_audio_dk/nrf5340/cpuapp --sysbuild -p always firmware/nrf5340-wearable -- \
  -DSB_CONFIG_BOOT_SIGNATURE_KEY_FILE='"/path/to/solisona-ecdsa-p256.pem"'
```

Bench bring-up on nRF5340 Audio DK (opts into `dev_bringup.conf` fixed passkey `123456` & placeholder SIRK — **never for production**):

```bash
west build -b nrf5340_audio_dk/nrf5340/cpuapp --sysbuild -p always firmware/nrf5340-wearable -- \
  -DOVERLAY_CONFIG=dev_bringup.conf
```

Right ear (CSIP rank 2): add `-DCONFIG_SOLISONA_EAR_RIGHT=y`.

Inspect generated partitions and flash/RAM usage after building:

```bash
west build -t partition_manager_report
west build -t rom_report
west build -t ram_report
```

> **MCUboot signing key note:** Leaving `SB_CONFIG_BOOT_SIGNATURE_KEY_FILE` unset falls back to MCUboot's default development key (**not for production**). Never commit private `*.pem` keys to git. DFU artifacts are emitted at `build/dfu_application.zip` and `build/nrf5340-wearable/zephyr/zephyr.signed.bin`.

## Bring-up checklist

- Run a full `west build --sysbuild` on a host with an nRF Connect SDK 2.7+ toolchain installed (only portable C11 `-Werror` host tests and Zephyr stub/syntax checks have been run so far) and verify Kconfig symbols in `build/<image>/zephyr/.config` (app, `mcuboot`, `ipc_radio`).
- Confirm `DSP_PD_N` (`P0.06`) and `BMI270 INT1` (`P0.07`) wiring on the Audio DK breakout before enabling `adau1787` / `bmi270`.
- Provision per-pair random 16-byte CSIP SIRK into NVS (`solisona/sirk`) and supply a production ECDSA-P256 MCUboot key outside git.
- Replace the placeholder ADAU1787 boot image in `src/main.c` with the SigmaStudio `.dspproj` export for the Solisona DSP program, pin the SigmaDSP parameter RAM addresses (`0x0010`–`0x00FA`) in `sim/dsp/solisona_dsp/adau1787_export.py` to match the exported map, and re-run `scripts/sync-adau1787-regs.py --check`.
- Verify nRF5340 I²S TDM4 reception for the 3-channel diagnostic stream.
