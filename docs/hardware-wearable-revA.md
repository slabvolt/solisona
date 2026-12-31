# Solisona Stage 2 Wearable: Rev A.4 hardware design

This document specifies the Stage 2 per-ear wearable PCB schematic and layout (`hardware/wearable-revA/solisona-wearable.kicad_pro`), the companion 0.80 mm `J1` sled contact carrier PCB (`hardware/sled-carrier-revA/solisona-sled-carrier.kicad_pro`), modular board partition, verified power tree, pin allocations, BOM, 6-layer HDI stackup, and Gate 5 bring-up plan. Mechanical CAD for the sealed shell, battery sleds, and dry-and-charge dock is in [cad/README.md](../cad/README.md).

**Rev A.4 status (current):**
- **Wearable main PCB (`hardware/wearable-revA/`):** Adds Bosch `BMI270` IMU (`U7`, LGA-14, I²C `0x68`, `INT1` on `nRF5340` `P0.07`/`AD2` matching `boards/solisona_wearable_revA3_nrf5340_cpuapp.overlay.template`) + `C48` (`100 nF` 0201); keeps `SW1` (Omron `B3U-1000P`) as an **internal-only bench bring-up/pairing button** moved to `P0.08`/`AH2` (`BTN_MODE_N`) so the sealed shell has zero external rocker cutout while bench bring-up retains physical mode/pairing access; increases the upper-rear spine corner chamfer to **`1.50 mm` × 45°** to clear the shell spine overlap; aligns `J1` Option B flat `B.Cu` ENIG pads at `(100.95, 105.70)` rot 90° and `H2` at `(119.20, 101.60)`; populates **`105/105` individual MPNs** in schematics and `fab-preview/solisona-wearable-bom.csv`.
  - **Verification:** **0 ERC violations, 0 DRC errors, 0 DRC warnings**, `audit_release.py` **0 errors / 0 warnings**, solid `In1.Cu`/`In4.Cu` GND planes, clear `AE1` RF keepout, and routing at **`218/256` (`85.2%`, `38` open)** — strictly ahead of Rev A.3's post-alignment `200/245` (`81.6%`, `45` open) even with `BMI270` + `C48` added. Close the remaining 38 open nets before ordering fab.
- **Sled carrier PCB (`hardware/sled-carrier-revA/`):** `4.40 × 2.30 × 0.80 mm` 2-layer ENIG PCB carrying 3× **TE Connectivity `2336713-2`** SMT wiping-spring fingers at `1.27 mm` pitch on `F.Cu` (`1.45 mm` free height, `0.80–1.15 mm` working height → `1.80 mm` total stack-up matching CAD PR #2's `4.49 × 2.40 × 1.80 mm` sled pocket) wired to 3 rear `B.Cu` solder pads (`VBAT_RAW`, `ID_SENSE`, `GND`).
  - **Verification:** **100% routed (`3/3` nets, `0` open), 0 ERC violations, 0 DRC errors, 0 DRC warnings**, `audit_release.py` **0 errors / 0 warnings** (`6/6` BOM/CPL designators matched).

> **Ear safety & regulatory boundary.** Solisona is an open-source research hardware project under AGPL-3.0-or-later, **not** a certified medical device. It carries no FDA, CE MDR, SAHPRA, ICASA, or FCC approval. Nothing built from these files may be placed in a human ear until the hard Maximum Power Output (MPO) ceiling has been measured on an IEC 60318-4 (711) occluded ear simulator and confirmed below the fitting limit, and qualified human review has been completed for lithium-ion battery safety, RF exposure, and skin-contact shell materials. See [SAFETY.md](../SAFETY.md).

---

## 1. Assumptions & Open Questions

### Verified Facts (from official datasheets)
- **ADAU1787** (Analog Devices Rev. A, 42-ball 0.35 mm WLCSP, 2.695 × 2.320 mm): `AVDD = 1.8 V` (1.7 to 1.98 V), `IOVDD = 1.8 V` (1.1 to 1.98 V), `DVDD = 0.9 V` (0.85 to 0.99 V). Tying `REG_EN` (ball `E3`) to `GND` disables the internal LDO so external high-efficiency `0.9 V` buck power is used. `SW_EN/MP12` (ball `D3`) must be tied to `DGND` for I²C/SPI control. `PD` (ball `D4`) has an internal pull-down, so holding `DSP_PD_N` low provides a clean hardware power-down / SafeMute.
- **TI TPS62840 vs TPS62841** (TI SLVSEC6D, 6-ball WCSP `YBG`, 0.97 × 1.47 mm, 60 nA Iq): **Datasheet catch**, `TPS62840` only regulates `1.8 V - 3.3 V` (`VSET = GND` → `1.80 V`). It **cannot** produce `0.9 V`. The `0.90 V` core rail requires its low-voltage sibling **`TPS62841YBGR`** (`0.8 V - 1.55 V` range, `RSET = 1.74 kΩ` 1% E96 → `0.90 V`).
- **TI TPS61099** (TI SLVSD88M, 6-ball DSBGA `YFF`, 0.8 × 1.2 mm, 800 nA Iq): operates down to `0.7 V` input, `VREF = 1.00 V` (±2%). With `R1 = 1.10 MΩ` and `R2 = 1.00 MΩ` (1% E96), `VBUS_INT = 2.100 V` at `1.0 µA` divider current.
- **TI TPS7A2018PDQNR** (1.0 × 1.0 mm X2SON-4): `1.80 V` ultra-low-noise LDO (`6.5 µVrms`, `95 dB PSRR @ 1 kHz`, `6.5 µA` Iq), giving `300 mV` headroom from `VBUS_INT = 2.10 V`.
- **Infineon IM73A135V01** (PG-LLGA-5-2, 4.0 × 3.0 × 1.2 mm): analog **differential** output (`OUT+` pin 1, `OUT-` pin 3), `1.52-3.00 V` supply, `170 µA`, `73 dB(A)` SNR, `135 dB SPL` AOP. Because `ADAU1787` has 4 single-ended PGA/ADC inputs (`AIN0..3`) for 2 mics per ear, Rev A AC-couples both mics **pseudo-differentially** (`MK1 → AIN0/AIN1`, `MK2 → AIN2/AIN3`) for full 73 dB(A) SNR and common-mode RF burst rejection; firmware can power down `ADC1/ADC3` for lowest-power 2-ADC mode with zero hardware change.
- **Knowles RAB-32257-000** (balanced armature receiver): `50 Ω` impedance at 1 kHz, `105 dB SPL` @ 100 mVrms, `112 dB SPL` @ 1 mW, `118 dB SPL` max (10% THD). Driven differentially by `ADAU1787` `HPOUTP0/HPOUTN0` (rated to 16 to 32 Ω, 30 mW @ 32 Ω).
- **Nordic nRF5340-QKAA** (aQFN-94, 7.0 × 7.0 mm, 0.4 mm pitch): configured in Nordic **Circuit Configuration No. 3** (Normal Voltage Mode, `VDD = VDDH = 1.8 V`, internal DCDC enabled on `VREGMAIN` and `VREGRADIO` via `2× 10 µH` inductors, USB and NFC unused).

### Explicit Assumptions & Open Items
1. **Custom WLCSP footprints**: KiCad 9's standard library does not ship exact footprints for the 0.35 mm 42-ball `ADAU1787` WLCSP or TI's 0.4 mm 6-ball `YBG`/`YFF` DSBGA packages; their schematic footprint fields are intentionally left blank until the verified project-local `.pretty` library is generated and overlaid against datasheet land patterns before PCB layout.
2. **Zinc-air boost location**: Rev A places the `TPS61099YFF` boost stage on the schematic sheet `power.kicad_sch` behind the 3-pin sled header `J1`. For the Li-ion sled (which regulates 3.0 to 4.2 V down to 2.10 V on the sled PCB), either the zinc-air boost moves onto the Zinc-Air Sled PCB so both sleds present `2.10 V` on `J1`, or a 0 Ω / Schottky OR jumper bypasses `U1`. Rev A layout will lock the sled-side vs main-PCB split once mechanical shell CAD sets the battery bay height.
3. **RF antenna tuning**: `C39 (0.7 pF)` + `L6 (2.2 nH)` follows Nordic's reference harmonic filter; `C40 / L7 / C41` is a 3-element pi-network for VNA tuning of the `2450AT18B100` ceramic antenna inside the actual 3D-printed shell next to a human head phantom.
4. **Deterministic calculations**: `pcbcalc.py` was not present in the installed skill directory on this host; equivalent deterministic Python/TypeScript calculations (Hammerstad-Jensen microstrip, buck ripple, LDO thermal, trace IR drop, battery runtime) were executed and recorded below.

---

## 2. Modular Board Partition & Mechanical Envelope

Consistent with [ADR-002](decisions/0002-modular-repairable-power-and-shell.md) and [ADR-004](decisions/0004-wearable-pcb-stackup-and-board-partition.md), each ear is partitioned into four screw-fastened, glue-free modules:

| Module | Contents | Interconnect | Target Envelope |
| --- | --- | --- | --- |
| **1. Main HDI PCB** | `ADAU1787`, `nRF5340-QKAA`, `TPS62840`, `TPS62841`, `TPS7A2018`, 2× `IM73A135`, 3 crystals, 2.4 GHz chip antenna, `SW1` SafeMute button, `D1` LED, `J3` SWD pogo pads | Rigid 6-layer 0.8 mm HDI PCB | ~24 × 11 × 0.8 mm (fits inside ~32 × 14 × 8 mm BTE shell) |
| **2. Swappable Battery Sled** | **Option A:** Size 13 (or Size 675) zinc-air cell + air-vented door (+ `TPS61099` boost). **Option B:** Varta CP1254 A4 (70 mAh nominal / 77 mAh typical, 4.30 V charge) or 120 mAh Li-ion pouch + charger + protection + 2.10 V buck | 3-pin spring contact (`J1`: `VBAT_IN/VBUS`, `SLED_ID`, `GND`) | Snap-in spine bay |
| **3. Detachable RIC Receiver** | `Knowles RAB-32257-000` (50 Ω) in ear-canal dome + twisted micro-cable | 2-pin micro connector (`J2`) at shell nose | Field-replaceable |
| **4. Acoustic Mic Ports** | Front & rear top/bottom acoustic channels with replaceable mesh/wax filters | 10 to 12 mm end-fire spacing between `MK1` and `MK2` | Isolated from RIC nose |

---

## 3. Verified Power Tree & Power Budget

```
[Battery Sled: Zinc-Air 0.9-1.45 V] --> U1 TPS61099YFF (Boost, R1=1.10M, R2=1.00M) --> VBUS_INT (2.10 V)
[Battery Sled: Li-Ion 3.0-4.2 V]   --> [Sled Buck + Charger + Protection]          --> VBUS_INT (2.10 V)
                                                                                          |
        +-----------------------------------------+---------------------------------------+
        |                                         |                                       |
        v                                         v                                       v
  U2 TPS62840YBG (Buck)                    U3 TPS62841YBG (Buck)                   U4 TPS7A2018PDQNR (LDO)
  VSET = GND -> 1V8_DIG (1.80 V)           VSET = 1.74k -> 0V9_CORE (0.90 V)       6.5 uVrms, 95 dB PSRR -> 1V8_ANA (1.80 V)
  - nRF5340 VDD / VDDH                     - ADAU1787 DVDD (REG_EN = GND)          - ADAU1787 AVDD & HPVDD
  - ADAU1787 IOVDD & I2C pull-ups                                                  - 2x IM73A135 MEMS mics
```

### Deterministic Engineering Calculations

| Regulator / Stage | Condition | Output Power | Input Power | Loss / Thermal | Notes |
| --- | --- | --- | --- | --- | --- |
| `U2 TPS62840YBG` (`2.10→1.80 V`) | Hearing-aid mode (0.45 mA) | 0.81 mW | 0.90 mW @ 90% | 0.09 mW | `L2=2.2 µH`, `ΔI_L = 64.9 mA` (PWM @ 1.8 MHz) |
| `U2 TPS62840YBG` (`2.10→1.80 V`) | Active BLE stream (10.5 mA) | 18.90 mW | 20.54 mW @ 92% | 1.64 mW | `nRF5340` internal DCDC enabled |
| `U3 TPS62841YBG` (`2.10→0.90 V`) | Hearing-aid mode (2.80 mA) | 2.52 mW | 2.93 mW @ 86% | 0.41 mW | `L3=2.2 µH`, `ΔI_L = 129.9 mA`, `R3=1.74 kΩ` |
| `U4 TPS7A2018` (`2.10→1.80 V`) | Hearing-aid mode (3.20 mA) | 5.76 mW | 6.73 mW (85.5%) | 0.97 mW (`ΔT = 0.19 °C`) | 300 mV headroom for >90 dB PSRR |
| `U4 TPS7A2018` (`2.10→1.80 V`) | Peak audio (6.50 mA) | 11.70 mW | 13.66 mW (85.6%) | 1.96 mW (`ΔT = 0.39 °C`) | Negligible self-heating |
| **Total `VBUS_INT` (2.10 V) load** | **Hearing-aid mode** | - | **10.56 mW (5.03 mA)** | - | Active BLE: `40.34 mW (19.21 mA)` |
| `U1 TPS61099YFF` (Zinc-air boost) | 1.4 V nom (90% eff) / 1.1 V EOD (85%) | 10.56 mW | **11.74 mW** / **12.43 mW** | 1.18 to 1.87 mW | `I_batt = 8.38 mA @ 1.4 V`, `11.30 mA @ 1.1 V` |

### Runtime Sanity Check (Hearing-Aid Mode, Per Ear)
- **Size 13 zinc-air** (300 mAh @ 1.4 V, 80% usable = 336.0 mWh) @ 12.0 mW avg: **~28.0 hours** (~2.3 days of 12 h wear)
- **Size 675 zinc-air** (600 mAh @ 1.4 V, 80% usable = 672.0 mWh) @ 12.0 mW avg: **~56.0 hours** (~4.6 days of 12 h wear)
- **Varta CP1254 A4 Li-ion** (70 mAh nominal / 77 mAh typical @ 3.7 V, 4.30 V charge, 85% usable = 220.2 mWh nominal / 242.2 mWh typical) @ 11.74 mW avg: **~18.8 hours nominal (~20.6 hours typical)**
- **120 mAh Li-ion pouch** (120 mAh @ 3.7 V, 85% usable = 377.4 mWh) @ 11.74 mW avg: **~32.2 hours**

See [Rev A.4 component-level power budget](standards-power-reliability.md#4-rev-a4-component-level-power-budget) for consumption and runtime in each operating mode, and [battery chemistry and BLE pulse sag](standards-power-reliability.md#5-battery-chemistry-trade-offs-and-ble-pulse-sag) for the proposed 100-220 µF bulk holdup capacitance and 0 dBm transmit limit.

---

## 4. Verified Interface & Pin-Allocation Table

### ADAU1787BCBZRL (U5, 42-Ball 0.35 mm WLCSP, Verified from ADI Rev. A Table 12)
| Ball(s) | Mnemonic | Rev A Net | Notes |
| --- | --- | --- | --- |
| `E7, F2` | `AVDD` | `1V8_ANA` | 100 nF each to `GND` (`C11, C12`) |
| `D1` | `HPVDD` | `1V8_ANA` | Wider power trace (≥0.25 mm), 100 nF (`C13`) |
| `A5` | `IOVDD` | `1V8_DIG` | 100 nF (`C14`) |
| `A3` | `DVDD` | `0V9_CORE` | 1 µF + 100 nF (`C15, C16`) |
| `F3, F7, E1, A4` | `AGND, HPGND, DGND` | `GND` | Unified solid ground plane (per ADI Table 12) |
| `F4` | `CM` | Decoupled | 10 µF + 100 nF (`C23, C24`) to `GND` (0.85 V ref) |
| `E3` | `REG_EN` | `GND` | Disables internal LDO; uses external `0V9_CORE` |
| `D4` | `PD` | `DSP_PD_N` | Active-low power-down / SafeMute from `nRF5340 P0.06` |
| `D3` | `SW_EN/MP12` | `GND` | Required low for I²C/SPI control |
| `D6` | `SELFBOOT/MP11` | `GND` | Host-booted by `nRF5340` over I²C |
| `C6, C7` | `ADDR0, ADDR1` | `GND` | I²C 7-bit address `0x28` |
| `B7, B6` | `SCL, SDA` | `I2C_SCL, I2C_SDA` | `2.0 kΩ` pull-ups (`R6, R7`) to `1V8_DIG` (exact datasheet spec) |
| `A7, A6` | `XTALI, XTALO` | `DSP_XTALI, DSP_XTALO` | `24.576 MHz` crystal (`Y1`), `18 pF` load caps, `1.0 kΩ` damping (`R8`) |
| `F6, E5` | `AIN0, AIN1` | `MIC_F6, MIC_E5` | Front `IM73A135` (`MK1`) `OUT+`/`OUT-` via `1 µF` AC coupling |
| `F5, E4` | `AIN2, AIN3` | `MIC_F5, MIC_E4` | Rear `IM73A135` (`MK2`) `OUT+`/`OUT-` via `1 µF` AC coupling |
| `E2, F1` | `HPOUTP0, HPOUTN0` | `RIC_P / RIC_N` | Differential (bridge-tied) drive via `22 Ω` (`R9, R10`) + `600 Ω` ferrite (`FB1, FB2`) to `J2.1`/`J2.2` and `LS1` POS/NEG. Neither leg is grounded; `D4`/`D5` (`TPD1E10B06`) clamp `RIC_P`/`RIC_N` to `GND` only through the ESD diodes (fixed in Rev A.2) |
| `A1, B1, A2, B2` | `SDATAO_0, SDATAI_0, BCLK_0, FSYNC_0` | `I2S_SDOUT, I2S_SDIN, I2S_BCLK, I2S_LRCLK` | Bidirectional I²S audio & raw PCM link to `nRF5340` |
| `D7, E6, C1, D2, C3..C5, D5, B3..B5, C2` | Unused `MICBIAS, HPOUT1, SPT1, DMIC` | `NC` | Clean no-connects |

### nRF5340-QKAA-R (U6, aQFN-94, Verified from Nordic Product Spec & KiCad `MCU_Nordic`)
| Pin(s) | Name | Rev A Net | Notes |
| --- | --- | --- | --- |
| `A19` (+15 VDD), `E1` | `VDD, VDDH` | `1V8_DIG` | Normal Voltage Mode (Config. 3); `4.7 µF + 2× 100 nF` |
| `EP` | `VSS` | `GND` | Center exposed thermal/RF ground pad (9-via array) |
| `A21 → A27` | `DCC → DECR` | `L4 (10 µH)` | `VREGRADIO` DCDC; `1 µF` (`C30`) on `DECR`, `100 nF` (`C31`) on `DECRF (G31)` |
| `B10 → A15` | `DCCD → DECD` | `L5 (10 µH)` | `VREGMAIN` DCDC; `1 µF` (`C32`) on `DECD` |
| `A13, A23` | `DECA, DECN` | Decoupled | `100 nF` (`C33`), `1 µF` (`C34`) |
| `C31, B30` | `XC1, XC2` | `NRF_XC1, NRF_XC2` | `32 MHz` HFXO (`Y2`, `CL=8 pF`, `±30 ppm`), `2× 12 pF` NP0 |
| `N1, R1` | `XL1/P0.00, XL2/P0.01` | `NRF_XL1, NRF_XL2` | `32.768 kHz` LFXO (`Y3`, `CL=9 pF`, `±50 ppm`), `2× 15 pF` NP0 |
| `L31` | `ANT` | `RF_ANT_RAW → RF_ANT_50R` | `0.7 pF` + `2.2 nH` harmonic filter + pi-match → `AE1 (2450AT18B100)` |
| `W31, AA31, AC31` | `SWDCLK, SWDIO, ~RESET` | `J3` pins 3, 2, 4 | 6-pin 1.27 mm pogo debug header |
| `AE1, AF2` | `P1.02, P1.03` | `I2C_SCL, I2C_SDA` | Dedicated Nordic high-speed TWI pins |
| `AK28, AL29, AK30, AE31` | `P0.25..P0.28` | `I2S_BCLK, I2S_LRCLK, I2S_SDIN, I2S_SDOUT` | I²S link to `ADAU1787` Serial Port 0 |
| `V2, Y2` | `P0.04/AIN0, P0.05/AIN1` | `BATT_ADC, SLED_ID` | Battery voltage sense + sled chemistry ID resistor |
| `AB2, AD2, AH2, U31, AL13` | `P0.06, P0.07, P0.08, P0.29, P0.19` | `DSP_PD_N, BMI270_INT1, BTN_MODE_N, LED_STATUS, UART_TX` | Hardware SafeMute, BMI270 INT1 (matches overlay), internal bench `SW1`, status LED, debug UART |

### Bosch BMI270 IMU (U7, LGA-14, 2.5 × 3.0 × 0.8 mm, Added in Rev A.4)
| Pin(s) | Name | Rev A.4 Net | Notes |
| --- | --- | --- | --- |
| `5, 8, 12` | `VDDIO, VDD, CSB` | `1V8_DIG` | 1.8 V digital supply (`C48` 100 nF 0201 decoupling); `CSB = HIGH` selects I²C mode |
| `1, 6, 7` | `SDO, GNDIO, GND` | `GND` | `SDO = GND` sets 7-bit I²C address **`0x68`** (matching `firmware/nrf5340-wearable/`) |
| `13, 14` | `SCx, SDx` | `I2C_SCL, I2C_SDA` | Shared 1.8 V I²C bus (`2.0 kΩ` pull-ups `R6, R7`) |
| `4` | `INT1` | `BMI270_INT1` | Wired to `nRF5340` **`P0.07` (pin `AD2`)**, matching `solisona_wearable_revA3_nrf5340_cpuapp.overlay.template` |
| `2, 3, 9, 10, 11` | `ASDx, ASCx, INT2, OC, OSDO` | `NC` | Clean no-connects |

---

## 5. Verified Core BOM (Per Ear, Stage 2 Rev A)

| Ref | MPN | Function | Package | Qty | Verification Status |
| --- | --- | --- | --- | --- | --- |
| `U5` | `ADAU1787BCBZRL` | Dual-DSP 4-ADC / 2-DAC audio codec | 42-WLCSP (0.35 mm) | 1 | Verified (ADI Rev. A datasheet) |
| `U6` | `nRF5340-QKAA-R` | Dual-core BLE LE Audio SoC | aQFN-94 (7×7 mm) | 1 | Verified (Nordic PS + KiCad lib) |
| `U1` | `TPS61099YFFR` | 800 nA Iq sync boost (0.7 V min → 2.10 V) | DSBGA-6 (0.4 mm) | 1 | Verified (TI SLVSD88M) |
| `U2` | `TPS62840YBGR` | 60 nA Iq buck (`1V8_DIG`, VSET=GND) | WCSP-6 (0.4 mm) | 1 | Verified (TI SLVSEC6D) |
| `U3` | **`TPS62841YBGR`** | 60 nA Iq buck (`0V9_CORE`, RSET=1.74 kΩ) | WCSP-6 (0.4 mm) | 1 | **Verified & corrected** (replaces 2nd TPS62840 in `bom-sa.md`) |
| `U4` | `TPS7A2018PDQNR` | 1.8 V 6.5 µVrms ultra-low-noise LDO (`1V8_ANA`) | X2SON-4 (1×1 mm) | 1 | Verified (TI datasheet + KiCad lib) |
| `MK1, MK2` | `IM73A135V01XTSA1` | Differential analog MEMS mic (73 dB SNR) | PG-LLGA-5-2 (4×3 mm) | 2 | Verified (Infineon + KiCad lib) |
| `LS1` | `RAB-32257-000` | Balanced armature receiver (50 Ω, 118 dB max) | External RIC module | 1 | Verified (Knowles datasheet) |
| `AE1` | `2450AT18B100` | 2.45 GHz ceramic chip antenna | 3.2×1.6 mm SMD | 1 | Verified (Johanson + KiCad fp) |
| `Y1` | 24.576 MHz crystal | ADAU1787 master clock (`CL=10-12 pF`) | SMD 2016-4P | 1 | Generic MPN TBD at PCBA order |
| `Y2` | 32.000 MHz crystal | nRF5340 HFXO (`CL=8 pF`, `±30 ppm`) | SMD 2016-4P | 1 | Nordic Config. 3 spec |
| `Y3` | 32.768 kHz crystal | nRF5340 LFXO (`CL=9 pF`, `±50 ppm`) | SMD 2012-2P | 1 | Nordic Config. 3 spec |
| `L1-L3` | 2.2 µH shielded inductor | Boost/buck power inductors (≥0.8 A Isat) | 0603 (1608) | 3 | Standard JLCPCB / DigiKey |
| `L4, L5` | 10 µH chip inductor | nRF5340 DCDC (`VREGRADIO`, `VREGMAIN`) | 0603 (1608) | 2 | Nordic Config. 3 spec |
| `Q1` | Vishay `Si2329DS-T1-GE3` | 1.2 V-rated reverse-polarity P-FET (`VGS(th) -0.35..-0.80 V max`, `RDS(on) <= 120 mΩ @ -1.2 V`, `VDS -8 V`, `VGS ±5 V`). **Rev A.3 fix: verified at worst-case `VGS(th)_max = -0.80 V` at `0.9 V` zinc-air EOL (`VBAT_IN = 0.8946 V`); do not substitute `Si2365EDS` or `AO3401A`** | SOT-23 | 1 | Verified (Vishay Doc 67690) |
| `Q2` | Diodes `DMG1012T` | Low-Vth N-FET status LED driver (`VBUS_INT` -> isolates `1.8 V` GPIO) | SOT-523 | 1 | Verified (KiCad `Transistor_FET`) |
| `D1` | Red AlGaInP LED (`Vf ≈ 1.75 V`) | Status indicator driven from `2.10 V VBUS_INT` via `Q2` | 0402 | 1 | Replaces 1.8 V green LED (would not turn on) |
| `D2-D10` | TI `TPD1E10B06DPYR` | Bidirectional ESD diodes (`±30 kV`, `1 nA` typ leakage) on `J1/J2/SW1/J3` | X1SON-2 / 0402 | 9 | Verified (TI datasheet) |
| `U7` | Bosch Sensortec `BMI270` | 6-axis ultra-low-power IMU (I²C `0x68`, `INT1` on `P0.07`) | LGA-14 (2.5×3.0×0.8 mm) | 1 | Added in Rev A.4 (placed on `B.Cu` at `(116.00, 105.50)` with `C48` 100 nF) |
| `SW1` | Omron `B3U-1000P` | Internal-only bench bring-up / pairing button (`P0.08`/`AH2`) | SMD 3.0×2.5 mm | 1 | Kept internal under sealed shell; verified KiCad footprint |
| `J1, J2, J3` | 3-pin sled / 2-pin RIC / 6-pin SWD | J1 flat `B.Cu` ENIG pads at `(100.95, 105.70)` rot 90° mate with the `hardware/sled-carrier-revA/` PCB carrying 3× **TE Connectivity `2336713-2`** wiping-spring fingers at `1.27 mm` pitch (Option B); J2 micro RIC header; J3 1.27 mm pogo | SMD | 3 | Aligned with CAD PR #2 (`4.40 × 2.30 × 0.80 mm` carrier PCB, 100% routed, 0 ERC/DRC). See [cad/README.md](../cad/README.md). |

---

## 6. 6-Layer HDI Stackup, Layout & Bring-Up Plan

### Recommended Stackup: JLCPCB 6-Layer 0.8 mm HDI (`JLC06081H-3313` / `JLC06161H-3313`) with Via-in-Pad (POFV)
The `ADAU1787` 0.35 mm pitch 6×7 WLCSP has inner rows that **cannot** be dog-boned with standard 0.2/0.4 mm mechanical vias. JLCPCB's 6-layer process includes **epoxy-filled and copper-capped via-in-pad (POFV)** as standard:

| Layer | Role | Copper | Notes |
| --- | --- | --- | --- |
| **L1 (Top)** | Primary components, **50 Ω RF microstrip**, short audio/I²S/I²C | 1 oz (35 µm) | `W_50Ω = 0.170 mm` (6.69 mil) over L2 GND (`H = 0.0994 mm`, `εr = 4.1`, Hammerstad-Jensen `Z0 = 50.03 Ω`) |
| **L2** | **Solid unified GND plane** | 0.5 oz (17.5 µm) | Unbroken RF & analog return path; **no splits under L1 signals** |
| **L3** | Signal routing (I²S, I²C, GPIOs, WLCSP inner-ball escape) | 0.5 oz | Orthogonal to L4 |
| **L4** | Power pours (`VBUS_INT`, `1V8_DIG`, `0V9_CORE`, `1V8_ANA`) | 0.5 oz | Separate copper islands with local via stitching |
| **L5** | **Second solid GND plane** | 0.5 oz | Shields L4 power switching noise from L6 |
| **L6 (Bottom)** | Decoupling caps, SWD pogo pads (`J3`), test points (`TP1-TP8`), mic port rings | 1 oz | Keep RF antenna corner 100% copper-free on ALL 6 layers |

### Key Fab & Layout Constraints (encoded in `solisona-wearable.kicad_pro`)
- **Min trace / space**: `0.09 mm / 0.09 mm` (3.5 mil) for 0.35 mm WLCSP escape; `0.127 mm` default elsewhere.
- **Via-in-pad (POFV)**: `0.15 mm` drill / `0.25 mm` pad on `ADAU1787` and `TPS62840/41`/`TPS61099` inner balls.
- **Power traces**: `≥0.25 mm` (`1.47 mV` IR drop at 50 mA peak over 15 mm in 1 oz Cu).
- **2.4 GHz RF keepout**: Clear ALL 6 copper layers under and around `AE1` per Johanson `2450AT18B100` datasheet; place `AE1` at the top-rear spine of the BTE shell (furthest from the ear/head tissue) with a dense GND via fence along the RF edge.
- **Spatial partitioning on unified GND**: Place **RF/BLE** at the rear spine, **Power** near the battery bay, and **Analog Audio (`ADAU1787` + `MK1/MK2` + `J2`)** toward the nose, with `1V8_ANA` isolated from `1V8_DIG` switching loops.

### Gate 5 Bring-Up Plan (`TP1-TP8`)
1. Power from a current-limited bench supply (`1.40 V`, `25 mA` limit) on `J1` before connecting any receiver.
2. Probe `TP1 (VBUS_INT = 2.10 V ±2%)`, `TP2 (1V8_DIG = 1.80 V)`, `TP3 (0V9_CORE = 0.90 V)`, `TP4 (1V8_ANA = 1.80 V)` relative to `TP5 (GND)`.
3. Connect J-Link/nRF5340 DK SWD to `J3`, flash minimal I²C scanner, verify `ADAU1787` ACKs at `0x28` on `TP6/TP7` after asserting `DSP_PD_N` high.
4. Load SafeMute-capped test sine into `ADAU1787`, verify the differential waveform between `TP8 (RIC_P)` and `J2.2` (`RIC_N`; `TP8` is the only receiver test point, so probe `RIC_N` at the `J2` pad), then attach `Knowles RAB-32257-000` inside the **IEC 711 ear simulator** to calibrate and lock the hard MPO ceiling before any human ear test.

---

## 7. Risk Register & Next Steps

| Sev | Risk | Impact | Mitigation |
| --- | --- | --- | --- |
| **Critical** | **Unverified MPO ceiling** | Permanent hearing damage if receiver saturates at 118 dB SPL in-ear | Hard brick-wall limiter in `ADAU1787` FastDSP + hardware `DSP_PD_N` SafeMute + mandatory IEC 711 coupler test |
| **Major** | **0.35 mm WLCSP & 0.4 mm DSBGA assembly yield** | Opens/shorts under `U5, U1, U2, U3` | JLCPCB 6-layer POFV via-in-pad, X-ray inspection on first PCBA batch, verified custom `.pretty` footprints overlaid on datasheet drawings |
| **Major** | **RF burst coupling into `1V8_ANA` / mic traces** | Audible 217 Hz / BLE-interval buzz in receiver | Dedicated `TPS7A2018` LDO (95 dB PSRR), pseudo-differential 4-ADC mic capture, spatial separation, `22 µF` bulk cap on `VBUS_INT` |
| **Major** | **Zinc-air voltage sag under BLE TX bursts** | Brown-out reset near end-of-life (1.0 to 1.1 V) | `TPS61099` operates down to 0.7 V + `22 µF` bus bulk cap + `BATT_ADC` low-battery SafeMute; Li-ion sled recommended for sustained streaming |
| **Minor** | **Antenna detuning next to head/shell** | Reduced binaural LE Audio range | 3-element pi-match (`C40/L7/C41`) tuned on VNA inside 3D-printed shell on head phantom |

---

## 8. Rev A.1 Schematic Audit & Hardening Log (27 Dec 2026)

A net-by-net datasheet audit of Rev A (cross-checking the exported KiCad netlist against the official ADI `ADAU1787`, Nordic `nRF5340-QKAA` Config 3, TI `TPS61099` / `TPS62840` / `TPS62841` / `TPS7A20`, Infineon `IM73A135V01`, and Knowles `RAB-32257-000` datasheets) caught and fixed **3 Critical**, **6 Major**, and **3 Minor** issues. All 42 balls of `ADAU1787BCBZRL` (`A1..F7`) and all regulator pinouts were verified 100% against manufacturer tables.

| Sev | Sheet / Ref | Finding & Datasheet Evidence | Fix Applied in Rev A.1 |
| --- | --- | --- | --- |
| **Critical** | `power` / `U1, R1` | Orthogonal wire from `U1.C2 (FB)` ran vertically through `R1 (1.10 MΩ)`, shorting `R1.1` to `R1.2` and `FB` directly to `/VBUS_INT`. Because `TPS61099` `VREF = 1.00 V`, `VBUS_INT` would have failed to boost to `2.10 V` (DOA). | Routed `U1.C2 (FB)` vertically first to the `R1.2 / R2.1` midpoint. Verified `Net-(U1-FB): R1.2, R2.1, U1.C2` and `/VBUS_INT` has `R1.1` only. |
| **Critical** | `rf_ble` / `U6, C33, C34` | `nRF5340` `DECA (A13)` and `DECN (A23)` (separate internal analog & network-core LDO outputs) were shorted together by a vertical cap stub, and their values were swapped. | Separated onto independent nets: `DECA (A13) -> C34 = 1.0 µF (0402)` and `DECN (A23) -> C33 = 100 nF (0201)` per Nordic Config 3. |
| **Critical** | `rf_ble` / `U6, C31` | `nRF5340` `DECRF (G31)` was disconnected from `DECR (A27)` (`VREGRADIO`) and decoupled with `100 nF` instead of `2.2 nF`. | Tied `DECRF (G31)` to `DECR (A27)` (`L4 / C30` `VREGRADIO` node) and set `C31 = 2.2 nF X7R (0201)` close to `G31` per Nordic Config 3 BOM (`C4`). |
| **Major** | `power` / `U2, U3, U4` | ADI `ADAU1787` datasheet p. 32 mandates: *"AVDD and HPVDD must be powered up before or at the same time as IOVDD. Do not power up IOVDD when power is not applied to AVDD."* All three rails were previously enabled together on `VBUS_INT`. | Drove `U2.EN (1V8_DIG / IOVDD)` and `U3.EN (0V9_CORE / DVDD)` from `1V8_ANA (AVDD / HPVDD)`. Zero extra BOM parts; hardware-guarantees `AVDD > 1.2 V` before `IOVDD` starts. |
| **Major** | `power` / `J1, Q1` | No reverse-polarity protection on `J1` (`TPS61099` `VIN` abs-max is `-0.3 V`); a reversed Size 13/675 zinc-air cell would destroy `U1`. | Added low-`Vth` P-FET `Q1` (`Si2365EDS`, SOT-23, `VGS(th) = -0.4..-1.0 V`, `< 2 mV` drop @ `10 mA`, `VGS = ±8 V`) between `VBAT_RAW` and `VBAT_IN`. |
| **Major** | `power` / `R4, R5` | `BATT_ADC` `1:2` divider (`1.00 MΩ / 1.00 MΩ`) outputs `2.10 V` on a `4.2 V` Li-ion sled, exceeding `nRF5340` `VDD = 1.8 V` and hitting the `VDD + 0.3 V` abs-max. | Changed `R4` to `2.00 MΩ 1%` (`1:3` ratio): `4.2 V` Li-ion → `1.40 V` (`< 1.8 V`), `0.9-1.45 V` zinc-air → `0.30-0.48 V` (full 12-bit SAADC range on `0.6 V` internal ref), cutting static leakage by 33% (`0.43 µA` on zinc-air). |
| **Major** | `connectors` / `D1, Q2` | `D1` (`LED_GREEN_0402`, `Vf = 2.8-3.3 V`) powered from `1V8_DIG (1.8 V)` would never turn on. | Replaced with red AlGaInP `LED_RED_0402` (`Vf ≈ 1.75 V`) powered from `2.10 V VBUS_INT` through `R11 = 1.0 kΩ` and switched by `Q2` (`DMG1012T`, SOT-523) + `R14 = 100 kΩ` gate pull-down, isolating the `1.8 V` GPIO. |
| **Major** | `power, dsp, conn` / `D2-D10` | Zero ESD protection on user-touchable external contacts (`J1` sled, `J2` detachable RIC cable, `SW1` button, `J3` SWD pogo pads). | Added 9× `TPD1E10B06DPYR` (`±30 kV`, `1 nA` typ leakage, `0402`) on `J1.1/J1.2`, `J2.1/J2.2`, `SW1`, and `J3` (`SWDIO/SWDCLK/nRESET/UART_TX`), plus `R12 = 10 kΩ` on `SLED_ID` and `R15 = 100 Ω` ESD/arc damping on `SW1`. |
| **Major** | `rf_ble` / `U6, Y2, Y3, C27-C47` | `VBUS (A5)` & `DECUSB (B6)` were grounded (Nordic recommends floating when USB is unused); external crystal caps `C35-C38` conflicted with `nRF5340` internal programmable load caps (Config 3 BOM has none); `VDD` decoupling had only `2× 100 nF` + `0201 4.7 µF`. | Left `VBUS/DECUSB` floating (`NC`); removed `C35-C38` (using internal load caps); upgraded `VDD/VDDH` decoupling to `4.7 µF (0402) + 1.0 µF (0402) + 6× 100 nF (0201)`; added schematic layout note to tie aQFN-94 `N.C.` shield pads `A25, B12, B26, G1, H2, J31` to `VSS/GND` per Nordic Table 2. |
| **Minor** | `dsp_audio` / `C19-C22` | `ADAU1787` `AIN0..3` input impedance drops to `0.97 kΩ` at max `35.25 dB` PGA gain, giving `f_c = 164 Hz` with `1 µF (0201)`. | Upgraded `C19-C22` to `2.2 µF 6.3 V X5R (0402)` (`f_c = 74 Hz` worst-case max gain, `< 20 Hz` at typical 18 to 20 dB gain). |
| **Minor** | `dsp_audio` / `R13, LS1` | `DSP_PD_N` relied solely on internal pull-down; off-board receiver `LS1` lacked `dnp` / `on_board no` flags; `U1-U3` lacked footprint strings. | Added `R13 = 100 kΩ` external pull-down on `DSP_PD_N` (guaranteed mute during boot/reset), marked `LS1` `dnp / on_board no`, and assigned `Texas_DSBGA-6` footprints to `U1-U3`. |

### Next Actions
1. ~~Update `docs/bom-sa.md` to match Rev A.1~~ (done, synced with `TPS62841YBGR`, `TPS7A2018PDQNR`, `Si2365EDS`, `DMG1012T`, and `TPD1E10B06DPYR`).
2. Build and visually verify the custom `.pretty` footprint library for `ADAU1787` (42-WLCSP) and TI `YBG/YFF` (6-DSBGA).
3. Lock the 3D-printed BTE shell outline and sled contact geometry, then place and route the 6-layer HDI PCB in KiCad.

## 9. Rev A.2 Fixes from the Slabvolt Check (27 Dec 2026)

Running the Rev A.1 analog blocks in Slabvolt (`sim/slabvolt/`) exposed two issues. Both are fixed in Rev A.2.

| Sev | Sheet / Ref | Finding & Evidence | Fix Applied in Rev A.2 |
| --- | --- | --- | --- |
| **Critical** | `dsp_audio` / `D5, FB2, J2, LS1` | The exported Rev A.1 netlist put `FB2` pin 2, `J2.2` and `LS1.NEG` on `GND`, so the receiver was driven single-ended. Cause: on the negative leg, a wire ran from `D5`'s top pin (the RIC negative line) straight down through `D5`'s body to its bottom pin, and the `GND` symbol `#PWR052` was placed on `D5`'s centre, which that wire crossed. That shorted both `D5` pins together and tied the negative leg to `GND`. With the `ADAU1787` outputs biased at `0.9 V`, Slabvolt showed about `12.5 mA` DC through the receiver and `40.7 mA` DC from `HPOUTN0` into ground through `R10` + `FB2`, plus about `3.7 dB` less signal. | Removed the two wire segments that ran through `D5` and moved `#PWR052` below `D5`'s bottom pin, joined by a short wire. `D5` now clamps the negative leg to `GND` only through the ESD diode, the same way `D4` does on the positive leg. The negative leg is labelled `RIC_N`, and `RIC_OUT_P` is renamed `RIC_P`. Netlist after the fix: `/RIC_P` = `FB1.2, J2.1, LS1.POS, D4.1, TP8`; `/DSP, Dual MEMS Mics & RIC/RIC_N` = `FB2.2, J2.2, LS1.NEG, D5.2`; `GND` contains `D4.2` and `D5.1` only from this group. The receiver is driven purely differentially: `HPOUTP0 -> R9 -> FB1 -> RIC_P -> J2.1 / LS1.POS` and `HPOUTN0 -> R10 -> FB2 -> RIC_N -> J2.2 / LS1.NEG`. |
| **Major** | `power` / `Q1` | Audit found that `Si2365EDS` (and `SI2333CDS`) has datasheet `VGS(th)_max = -1.0 V` and no `RDS(on)` rating below `-1.8 V`, so worst-case silicon can fail at `0.9 V` zinc-air EOL. | **Rev A.3 fix:** Replaced `Q1` with **Vishay `Si2329DS-T1-GE3`** (drop-in SOT-23, `VGS(th) = -0.35..-0.80 V max`, `RDS(on) = 60 mΩ typ / 120 mΩ max @ VGS = -1.2 V`, `VDS = -8 V`, `VGS = ±5 V`). Re-simulated in Slabvolt at **worst-case `VGS(th)_max = -0.80 V`**: passes `0.8946 V` (`3.5 mV` drop @ `6.39 mA`) at `0.9 V` EOL and blocks reversed `-4.2 V` Li-ion to `-0.59 nV`. Updated `power.kicad_sch`, `solisona-wearable.kicad_pcb`, `sim/slabvolt/`, and `docs/bom-sa.md`. |
| **Critical** | `PCB` / `DRC` | Live KiCad DRC on Rev A.2 showed 4 `hole_to_hole` drill collisions (down to `0.0000 mm`), 5 `via_dangling` vias, 1 `silk_over_copper` warning, and 48 open nets, plus a stale `fab-preview/` bundle. | **Rev A.3 fix:** Merged all 4 colliding same-net via pairs (`>= 0.15 mm` drill clearance), removed all dangling vias, moved `A.3` silkscreen to a clear `B.SilkS` region, stitched `MK2.5` GND, and regenerated the entire `fab-preview/` bundle + PCB renders. Live checks now report **0 ERC violations, 0 DRC errors, and 0 DRC warnings**. A follow-up DRC-guarded 3D routing and GND stitching pass reduced unconnected items from **46 to 31** (**87.3%** routed, `214/245` connections); the remaining 24 dense WLCSP/aQFN signal/power escapes and 7 outer-pour GND islands still require interactive push-and-shove routing in KiCad before JLCPCB fab release. |

KiCad 9 ERC on Rev A.2: 0 errors, 0 warnings (all severities).

## 10. Rev A.3 PCB Layout Status (30 Dec 2026)

The 6-layer board is `hardware/wearable-revA/solisona-wearable.kicad_pcb` (KiCad 9.0.2). The outline is `24.0 × 11.0 mm` with rounded corners. It carries 106 footprints (including the `B.SilkS` concentric silkscreen mark). **Routing is partial (81.6% complete).** DRC reports **0 errors and 0 warnings**, with **45 connections** still open (39 signal/power connections + 6 GND islands) that need interactive push-and-shove routing in KiCad before fabrication. Treat `fab-preview/` as a preview, not a release.

### Custom footprint library (`solisona-footprints.pretty`, registered in `fp-lib-table`)

| Footprint | Used by | Notes |
| --- | --- | --- |
| `ADAU1787_WLCSP-42_2.70x2.35mm_P0.35mm` | `U5` | 42-ball, 0.35 mm pitch WLCSP with via-in-pad escapes |
| `Nordic_nRF5340_aQFN-94_7.0x7.0mm_P0.4mm` | `U6` | aQFN-94, 0.4 mm pitch, exposed pad plus shield pads tied to GND |
| `TI_WCSP-6_TPS6284xYBG_1.47x0.97mm_P0.4mm` | `U2`, `U3` | TPS62840 / TPS62841 WCSP-6 |
| `TI_DSBGA-6_TPS61099YFF_1.23x0.88mm_P0.4mm` | `U1` | TPS61099 DSBGA-6 |
| `TI_X2SON-4_TPS7A2018_1.0x1.0mm` | `U4` | TPS7A20 X2SON-4 |
| `TI_X1SON-2_TPD1E10B06_1.0x0.6mm` | `D2` to `D10` | ESD diodes |
| `Infineon_IM73A135V01_4.00x3.00mm` | `MK1`, `MK2` | Bottom-side MEMS mics with acoustic port |
| `Solisona_Sled_3Pin_SMD_P1.27mm`, `Solisona_RIC_2Pin_SMD_P1.27mm`, `Solisona_SWD_6Pin_Pogo_SMD_P1.27mm` | `J1`, `J2`, `J3` | Sled dock, RIC and SWD pogo pads |
| `Solisona_TestPoint_0.75mm` | `TP1` to `TP8` | 0.75 mm test pads |
| `Solisona_MountingHole_M1.2_NPTH`, `Solisona_Silkscreen_Mark_2.8mm` | mechanical / branding | 2× M1.2 NPTH, Solisona mark |

The schematic sheets point at these footprints. The optional DRC schematic-parity check reports 103 `footprint_symbol_mismatch` issues and 0 `net_conflict` issues (the PCB footprints are missing the library nickname). These are separate from the standard DRC errors and warnings above. The J1 value matches between the schematic and the PCB.

### Stackup and placement

- **Stackup:** 6 copper layers. L1 (F.Cu) and L6 (B.Cu) carry components and signals. L2 (In1.Cu) and L5 (In4.Cu) are solid GND planes, both filled as one piece of about 196 mm². L3 (In2.Cu) and L4 (In3.Cu) are signal layers. L4 does not yet have the planned power pours, so power nets are routed as tracks.
- **Outer GND pours:** GND pours were added on F.Cu and B.Cu and stitched to the inner planes with through vias. This ties most GND pads into the planes.
- **Vias:** 0.25 mm pad / 0.15 mm drill through vias, including via-in-pad (POFV) on the WLCSP and DSBGA inner balls. There are 3,128 track segments (`F.Cu`: 834, `In2.Cu`: 769, `In3.Cu`: 667, `B.Cu`: 858; `In1.Cu` and `In4.Cu` remain single-piece solid GND planes of 196.46 mm² each, with 0 signal tracks) and 214 vias.
- **RF keepout:** the antenna keepout at the `AE1` corner has no copper on any of the 6 layers (checked: 0.0 mm²).
- **Placement:** `ADAU1787` (`U5`) and the power WCSPs sit on top toward the audio/nose end. `nRF5340` (`U6`) sits on top toward the RF end. The MEMS mics, SWD pogo pads and test points are on the bottom.

### Verification (KiCad 9 CLI)

| Check | Result |
| --- | --- |
| `kicad-cli sch erc --severity-all` | **0 errors, 0 warnings** |
| `kicad-cli pcb drc --severity-all` errors | **0** (no clearance, shorting, hole-to-hole, or mask errors) |
| DRC warnings | **0** |
| Unconnected items | **45**, up from 31 before the PCB-to-CAD realignment (245 total connections) |
| Ratsnest completion | **81.6%** (`200/245` connections routed; previously 87.3%, `214/245`) |

### Remaining connections for interactive push-and-shove routing (45)

Final routing: **200/245 connections (81.6%)**, with **45 unconnected** (39 signal/power and 6 GND islands). Before the realignment, 214/245 (87.3%) were routed and 31 were unconnected. Moving J1, H2 and the displaced components temporarily increased the open count to 62; DRC-guarded routing then reduced it to 45. KiCad reports **0 ERC violations, 0 DRC errors and 0 DRC warnings**. The board is not ready for fabrication.

Signal and power nets (39 open connections):

- `/0V9_CORE` (1)
- `/1V8_ANA` (4)
- `/1V8_DIG` (1)
- `/DSP, Dual MEMS Mics & RIC/DSP_XTALO` (1)
- `/DSP, Dual MEMS Mics & RIC/MIC_E4` (1)
- `/DSP, Dual MEMS Mics & RIC/MIC_E5` (1)
- `/DSP, Dual MEMS Mics & RIC/MIC_F6` (1)
- `/DSP_PD_N` (1)
- `/I2C_SCL` (2)
- `/I2C_SDA` (2)
- `/I2S_BCLK` (1)
- `/I2S_LRCLK` (1)
- `/I2S_SDIN` (1)
- `/I2S_SDOUT` (1)
- `/LED_STATUS` (1)
- `/Power Tree & Sled Interface/VBAT_IN` (1)
- `/RIC_P` (1)
- `/VBUS_INT` (1)
- `/nRF5340 BLE LE Audio & RF/NRF_XC1` (1)
- `/nRF5340 BLE LE Audio & RF/NRF_XC2` (1)
- `/nRF5340 BLE LE Audio & RF/NRF_XL1` (1)
- `/nRF5340 BLE LE Audio & RF/RF_ANT_RAW` (1)
- `Net-(AE1-A)` (1)
- `Net-(D1-A)` (1)
- `Net-(FB2-Pad1)` (1)
- `Net-(J1-Pin_2)` (1)
- `Net-(MK2-OUT+)` (1)
- `Net-(U1-FB)` (2)
- `Net-(U1-SW)` (1)
- `Net-(U3-VSET)` (1)
- `Net-(U5-HPOUTN0/LOUTN0)` (1)
- `Net-(U5-HPOUTP0/LOUTP0)` (1)
- `Net-(U6-DECN)` (1)

GND: 6 open connections between zone fills.

Route the remaining connections with KiCad's push-and-shove router, then refill all zones and rerun DRC.

### PCB-to-CAD alignment

For the right ear, CAD Y = KiCad Y − 105.70 mm and CAD Z = KiCad X − 98.40 mm. The PCB occupies CAD X = −0.60 mm (B.Cu) to +0.20 mm (F.Cu). The left ear mirrors CAD X.

| Feature | KiCad (X, Y), mm | Right-ear CAD (Y, Z), mm |
| --- | --- | --- |
| H1, round datum pin, 1.20 mm | (101.35, 109.65) | (3.95, 2.95) |
| H2, relieved pin, 1.20 × 0.90 mm | (119.20, 101.60) | (−4.10, 20.80) |
| J1 center, B.Cu, rotated 90° | (100.95, 105.70) | (0.00, 2.55) |
| J1 pin 1, `VBAT_RAW` | (100.95, 106.97) | (+1.27, 2.55) |
| J1 pin 2, `SLED_ID` (`Net-(J1-Pin_2)`) | (100.95, 105.70) | (0.00, 2.55) |
| J1 pin 3, `GND` | (100.95, 104.43) | (−1.27, 2.55) |

**J1 contact style: Option B.** J1 is three flat B.Cu ENIG target pads on a 1.27 mm pitch, with no castellations and no component mounted on the PCB. The sled has the printable side-entry wiping-spring pocket from CAD (`4.49 × 2.40 × 1.80 mm`, 0.40 mm preload) on `main`, holding three gold wiping springs at 1.27 mm pitch. The spring supplier and MPN are not yet specified.

The sled springs press laterally onto the B.Cu face (CAD X = −0.60 mm) at Y = +1.27, 0.00 and −1.27 mm, Z = 2.55 mm. Catalog Mill-Max 854 side-entry headers were rejected because they need 5.25 mm behind B.Cu, while the B.Cu-to-wall gap is 3.53 mm. Check contact resistance and wear on the first printed sled.

The six U6 schematic-parity net conflicts are fixed: in `rf_ble.kicad_sch`, U6 shield pins A25, B12, B26, G1, H2 and J31 are now passive VSS pins stacked on the grounded EP pin (Nordic Table 2), matching the grounded pads on the PCB. The modified symbol is stored in the project library `lib/solisona-wearable.kicad_sym`. All U6 nets now match. The optional parity check still reports 103 pre-existing `footprint_symbol_mismatch` warnings, where the PCB footprint names lack the library nickname used by the schematic.

H2 moved from KiCad (122.65, 109.65), away from the RIC socket. The H1–H2 distance is now 19.58 mm, and the H2 relief follows the line between the two pins. The H2 drill edge is at least 0.226 mm from the nearest other pad (C29) and clear of the AE1 keepout. Both pins pass through their 1.35 mm holes in all four exported inner-shell STLs. Other parts of the shell, mainly the perimeter and screw bosses, still overlap the nominal PCB outline; these overlaps were present before this change and need a separate mechanical fix.

All **18/18** CAD STLs are watertight single-body manifolds (trimesh).

### Release audit

The `pcb-designer` `audit_release.py` script was missing from the installed skill, so this audit used the upstream script from SPREsxm/claude-pcb-designer commit `d808009`. The full default PCBA audit of `fab-preview/` (19 files) reported **0 errors and 0 warnings**. `solisona-wearable-bom.csv` was exported from the schematic and contains the same 103 designators as `solisona-wearable-pos.csv`; the off-board receiver LS1 is excluded. Most schematic symbols have no individual MPN, so those BOM cells are blank. The drill map is classified as an unknown Gerber without generating an issue. The board still has 45 unconnected connections and is not ready for fabrication.

### JLCPCB 6-layer HDI fabrication settings (preview)

- 6 layers, 0.8 mm, stackup `JLC06081H-3313` (or `JLC06161H-3313`), outer 1 oz / inner 0.5 oz.
- Via-in-pad: **epoxy filled and copper capped (POFV)** for the 0.15 mm drill / 0.25 mm pad vias under `U5`, `U1`, `U2`, `U3` and `U6`.
- Minimum track/space 0.09 mm / 0.09 mm. Confirm JLCPCB accepts 3.5 mil on 6-layer before ordering.
- Surface finish ENIG, which is recommended for 0.35 mm WLCSP assembly. Ask for X-ray inspection of the WLCSP/DSBGA parts on the first batch.
- Outputs in `hardware/wearable-revA/fab-preview/`: Gerbers for all copper, mask, paste, silk and Edge.Cuts, one combined PTH/NPTH Excellon drill file and a drill map, `solisona-wearable-pos.csv`, and `solisona-wearable-bom.csv`.
- Renders in `hardware/wearable-revA/renders/`: `pcb-top.png`, `pcb-bottom.png`, `pcb-copper-layers.png`.


---

## 11. Approved everyday-use requirements for Rev A.3 / Rev B (29 December 2026)

These requirements were approved on 29 December 2026. The Rev A.3 PCB on `main` still keeps `SW1` (Omron `B3U-1000P`), its ESD diode, and the pin allocations in section 4. CAD and the nRF5340 firmware already assume a sealed shell and a BMI270. That mismatch is open. Anything below that needs a board or shell change is marked **Rev A.3** or **Rev B**.

### 11.1 Sweat and humidity resilience

Commercial "IP68" ratings are tested in clean fresh water, not in salty sweat, skin oils, and humid heat. The target is a device that survives real sweat and can be opened, cleaned, and dried.

| Measure | Revision | Notes |
| --- | --- | --- |
| Conformal coating on the PCB | Assembly option for Rev A.2 boards; standard for Rev A.3 | Mask the microphone acoustic ports, the `J1` sled contact pads, the `J2` RIC contacts, the `J3` SWD pogo pads, and `TP1` to `TP8`. Coating over a mic port blocks sound; coating over a contact breaks it. |
| User-replaceable hydrophobic ePTFE acoustic membranes | Shell, Rev A.3 | Fit the `Ø2.6 × 0.55 mm` recessed mic seats already in the Rev A.2 shell ([cad/README.md](../cad/README.md)). The mechanical BOM already lists `Ø2.5 mm` hydrophobic ePTFE mesh. When salt or oil clogs a membrane, the user swaps it. Membrane IP ratings are vendor claims for the membrane, not for the assembled aid. |
| Use the microphones' own sealing | Rev A.2 already | The Infineon `IM73A135V01` is rated **IP57 at component level** (sealed dual membrane). The datasheet says such microphones can be used to build IP68 devices with minimal mesh protection. That is a component rating, not a rating of the Solisona shell. |
| Hard-gold plating on the 3-pin battery sled contacts | Rev A.3 | `J1` carries `VBAT_IN/VBUS`, `SLED_ID`, and `GND`. Thicker gold resists wear and corrosion from sweat better than thin flash gold. Specify the plating thickness with the contact supplier. |
| Thin silicone perimeter gasket on the M1.4 Torx split seam | Rev A.3 shell | Keeps the shell screw-serviceable: open it, wipe with isopropyl alcohol, dry it, and close it again. |

No assembled Solisona ingress rating is claimed. Any rating has to be tested on the finished shell.

[Field failure modes and repairable sealing](standards-power-reliability.md#6-field-failure-modes-and-repairable-moisture-and-cerumen-sealing) describes the four sealing zones: the ear-canal RIC, microphone ports, main shell and PCB, and power sled.

### 11.2 Sealed shell and IMU tap control (Rev A.3 / Rev B)

The Rev A.2 shell has a captive rocker over `SW1`. A rocker gap collects sweat and lint and is an opening through the moisture seal. The Rev A.3 sealed shell CAD removes the open rocker. The PCB on `main` still has `SW1` and no BMI270.

Bosch `BMI270` facts from its datasheet (BST-BMI270-DS000-08, revision 1.6):

- LGA-14, footprint 2.5 × 3.0 mm, height 0.83 mm. VDD 1.71 to 3.6 V, VDDIO 1.2 to 3.6 V, so it can run from the 1.8 V digital rail.
- Current at 1.8 V: 685 µA typical accelerometer plus gyroscope in normal mode; 210 µA accelerometer only at maximum ODR; **10 µA accelerometer only in low-power mode at 25 Hz**; 3.5 µA suspend.
- Two interrupt pins, I²C and SPI.
- Listed features: significant motion, any motion, motion detect, no motion, stationary detect, wrist wear wakeup, step counter, activity change, and wrist gestures.

**Datasheet catch:** the BMI270 datasheet does **not** list tap detection, and no ~30 µA tap mode appears in it. The nRF5340 scaffold classifies taps in software from accelerometer samples. Those thresholds still need hardware tuning. The IMU also needs an interrupt GPIO and a place on the I²C bus. **Resolved in Rev A.4:** `BMI270` (`U7`) is now on the wearable PCB at I²C `0x68` with `INT1` on `P0.07` (`AD2`), matching the firmware overlay template, while `SW1` is retained as an internal-only bench bring-up/pairing button moved to `P0.08` (`AH2`).

Proposed gestures: double-tap cycles Ambient Only / Blend / Stream Focus; triple-tap toggles SafeMute or diagnostic recording ([ble-gatt-spec.md](ble-gatt-spec.md), section 3.10). SafeMute must stay possible without the phone.

Removing `SW1` also removes the pairing action "holding `SW1` while inserting the battery". Rev A.3 needs a replacement deliberate action for opening the pairing window.

### 11.3 Other hardware-related requirements

- **Overnight dry-and-charge dock:** a 3D-printable desk dock with magnetic pogo charging for the Li-ion sleds and a rechargeable silica-gel desiccant bay. See [cad/README.md](../cad/README.md).
- **Diagnostic recording of the receiver signal:** the post-MPO DAC input can be routed to serial port 0 inside the ADAU1787 with no hardware change. Serial port 1 (`C3`, `C4`, `C5`, `D5`) is unused on Rev A.2 and could be brought out on Rev A.3 if a second serial link is needed. See [in-ear-signal-recording.md](in-ear-signal-recording.md).
- **Optional local recording flash (Rev B):** 1.8 V QSPI NOR flash, 128 to 256 Mb, for phone-free diagnostic logs.
