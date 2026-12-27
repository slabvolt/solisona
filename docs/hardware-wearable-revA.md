# Solisona Stage 2 Wearable — Rev A Hardware Design

This document specifies the Stage 2 per-ear wearable PCB schematic (`hardware/wearable-revA/solisona-wearable.kicad_pro`), modular board partition, verified power tree, pin allocations, BOM, 6-layer HDI stackup, and Gate 5 bring-up plan.

> **Ear safety & regulatory boundary.** Solisona is an open-source research hardware project under AGPL-3.0-or-later, **not** a certified medical device. It carries no FDA, CE MDR, SAHPRA, ICASA, or FCC approval. Nothing built from these files may be placed in a human ear until the hard Maximum Power Output (MPO) ceiling has been measured on an IEC 60318-4 (711) occluded ear simulator and confirmed below the fitting limit, and qualified human review has been completed for lithium-ion battery safety, RF exposure, and skin-contact shell materials. See [SAFETY.md](../SAFETY.md).

---

## 1. Assumptions & Open Questions

### Verified Facts (from official datasheets)
- **ADAU1787** (Analog Devices Rev. A, 42-ball 0.35 mm WLCSP, 2.695 × 2.320 mm): `AVDD = 1.8 V` (1.7–1.98 V), `IOVDD = 1.8 V` (1.1–1.98 V), `DVDD = 0.9 V` (0.85–0.99 V). Tying `REG_EN` (ball `E3`) to `GND` disables the internal LDO so external high-efficiency `0.9 V` buck power is used. `SW_EN/MP12` (ball `D3`) must be tied to `DGND` for I²C/SPI control. `PD` (ball `D4`) has an internal pull-down, so holding `DSP_PD_N` low provides a clean hardware power-down / SafeMute.
- **TI TPS62840 vs TPS62841** (TI SLVSEC6D, 6-ball WCSP `YBG`, 0.97 × 1.47 mm, 60 nA Iq): **Datasheet catch** — `TPS62840` only regulates `1.8 V – 3.3 V` (`VSET = GND` → `1.80 V`). It **cannot** produce `0.9 V`. The `0.90 V` core rail requires its low-voltage sibling **`TPS62841YBGR`** (`0.8 V – 1.55 V` range, `RSET = 1.74 kΩ` 1% E96 → `0.90 V`).
- **TI TPS61099** (TI SLVSD88M, 6-ball DSBGA `YFF`, 0.8 × 1.2 mm, 800 nA Iq): operates down to `0.7 V` input, `VREF = 1.00 V` (±2%). With `R1 = 1.10 MΩ` and `R2 = 1.00 MΩ` (1% E96), `VBUS_INT = 2.100 V` at `1.0 µA` divider current.
- **TI TPS7A2018PDQNR** (1.0 × 1.0 mm X2SON-4): `1.80 V` ultra-low-noise LDO (`6.5 µVrms`, `95 dB PSRR @ 1 kHz`, `6.5 µA` Iq), giving `300 mV` headroom from `VBUS_INT = 2.10 V`.
- **Infineon IM73A135V01** (PG-LLGA-5-2, 4.0 × 3.0 × 1.2 mm): analog **differential** output (`OUT+` pin 1, `OUT-` pin 3), `1.52–3.00 V` supply, `170 µA`, `73 dB(A)` SNR, `135 dB SPL` AOP. Because `ADAU1787` has 4 single-ended PGA/ADC inputs (`AIN0..3`) for 2 mics per ear, Rev A AC-couples both mics **pseudo-differentially** (`MK1 → AIN0/AIN1`, `MK2 → AIN2/AIN3`) for full 73 dB(A) SNR and common-mode RF burst rejection; firmware can power down `ADC1/ADC3` for lowest-power 2-ADC mode with zero hardware change.
- **Knowles RAB-32257-000** (balanced armature receiver): `50 Ω` impedance at 1 kHz, `105 dB SPL` @ 100 mVrms, `112 dB SPL` @ 1 mW, `118 dB SPL` max (10% THD). Driven differentially by `ADAU1787` `HPOUTP0/HPOUTN0` (rated to 16–32 Ω, 30 mW @ 32 Ω).
- **Nordic nRF5340-QKAA** (aQFN-94, 7.0 × 7.0 mm, 0.4 mm pitch): configured in Nordic **Circuit Configuration No. 3** (Normal Voltage Mode, `VDD = VDDH = 1.8 V`, internal DCDC enabled on `VREGMAIN` and `VREGRADIO` via `2× 10 µH` inductors, USB and NFC unused).

### Explicit Assumptions & Open Items
1. **Custom WLCSP footprints**: KiCad 9's standard library does not ship exact footprints for the 0.35 mm 42-ball `ADAU1787` WLCSP or TI's 0.4 mm 6-ball `YBG`/`YFF` DSBGA packages; their schematic footprint fields are intentionally left blank until the verified project-local `.pretty` library is generated and overlaid against datasheet land patterns before PCB layout.
2. **Zinc-air boost location**: Rev A places the `TPS61099YFF` boost stage on the schematic sheet `power.kicad_sch` behind the 3-pin sled header `J1`. For the Li-ion sled (which regulates 3.0–4.2 V down to 2.10 V on the sled PCB), either the zinc-air boost moves onto the Zinc-Air Sled PCB so both sleds present `2.10 V` on `J1`, or a 0 Ω / Schottky OR jumper bypasses `U1`. Rev A layout will lock the sled-side vs main-PCB split once mechanical shell CAD sets the battery bay height.
3. **RF antenna tuning**: `C39 (0.7 pF)` + `L6 (2.2 nH)` follows Nordic's reference harmonic filter; `C40 / L7 / C41` is a 3-element pi-network for VNA tuning of the `2450AT18B100` ceramic antenna inside the actual 3D-printed shell next to a human head phantom.
4. **Deterministic calculations**: `pcbcalc.py` was not present in the installed skill directory on this host; equivalent deterministic Python/TypeScript calculations (Hammerstad-Jensen microstrip, buck ripple, LDO thermal, trace IR drop, battery runtime) were executed and recorded below.

---

## 2. Modular Board Partition & Mechanical Envelope

Consistent with [ADR-002](decisions/0002-modular-repairable-power-and-shell.md) and [ADR-004](decisions/0004-wearable-pcb-stackup-and-board-partition.md), each ear is partitioned into four screw-fastened, glue-free modules:

| Module | Contents | Interconnect | Target Envelope |
| --- | --- | --- | --- |
| **1. Main HDI PCB** | `ADAU1787`, `nRF5340-QKAA`, `TPS62840`, `TPS62841`, `TPS7A2018`, 2× `IM73A135`, 3 crystals, 2.4 GHz chip antenna, `SW1` SafeMute button, `D1` LED, `J3` SWD pogo pads | Rigid 6-layer 0.8 mm HDI PCB | ~24 × 11 × 0.8 mm (fits inside ~32 × 14 × 8 mm BTE shell) |
| **2. Swappable Battery Sled** | **Option A:** Size 13 (or Size 675) zinc-air cell + air-vented door (+ `TPS61099` boost). **Option B:** Varta CP1254 (74 mAh) or 120 mAh Li-ion pouch + charger + protection + 2.10 V buck | 3-pin spring contact (`J1`: `VBAT_IN/VBUS`, `SLED_ID`, `GND`) | Snap-in spine bay |
| **3. Detachable RIC Receiver** | `Knowles RAB-32257-000` (50 Ω) in ear-canal dome + twisted micro-cable | 2-pin micro connector (`J2`) at shell nose | Field-replaceable |
| **4. Acoustic Mic Ports** | Front & rear top/bottom acoustic channels with replaceable mesh/wax filters | 10–12 mm end-fire spacing between `MK1` and `MK2` | Isolated from RIC nose |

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
| **Total `VBUS_INT` (2.10 V) load** | **Hearing-aid mode** | — | **10.56 mW (5.03 mA)** | — | Active BLE: `40.34 mW (19.21 mA)` |
| `U1 TPS61099YFF` (Zinc-air boost) | 1.4 V nom (90% eff) / 1.1 V EOD (85%) | 10.56 mW | **11.74 mW** / **12.43 mW** | 1.18–1.87 mW | `I_batt = 8.38 mA @ 1.4 V`, `11.30 mA @ 1.1 V` |

### Runtime Sanity Check (Hearing-Aid Mode, Per Ear)
- **Size 13 zinc-air** (300 mAh @ 1.4 V, 80% usable = 336.0 mWh) @ 12.0 mW avg: **~28.0 hours** (~2.3 days of 12 h wear)
- **Size 675 zinc-air** (600 mAh @ 1.4 V, 80% usable = 672.0 mWh) @ 12.0 mW avg: **~56.0 hours** (~4.6 days of 12 h wear)
- **Varta CP1254 Li-ion** (74 mAh @ 3.7 V, 85% usable = 232.7 mWh) @ 11.74 mW avg: **~19.8 hours**
- **120 mAh Li-ion pouch** (120 mAh @ 3.7 V, 85% usable = 377.4 mWh) @ 11.74 mW avg: **~32.2 hours**

---

## 4. Verified Interface & Pin-Allocation Table

### ADAU1787BCBZRL (U5, 42-Ball 0.35 mm WLCSP — Verified from ADI Rev. A Table 12)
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
| `E2, F1` | `HPOUTP0, HPOUTN0` | `RIC_OUT_P / N` | Differential drive via `22 Ω` (`R9, R10`) + `600 Ω` ferrite (`FB1, FB2`) to `J2` |
| `A1, B1, A2, B2` | `SDATAO_0, SDATAI_0, BCLK_0, FSYNC_0` | `I2S_SDOUT, I2S_SDIN, I2S_BCLK, I2S_LRCLK` | Bidirectional I²S audio & raw PCM link to `nRF5340` |
| `D7, E6, C1, D2, C3..C5, D5, B3..B5, C2` | Unused `MICBIAS, HPOUT1, SPT1, DMIC` | `NC` | Clean no-connects |

### nRF5340-QKAA-R (U6, aQFN-94 — Verified from Nordic Product Spec & KiCad `MCU_Nordic`)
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
| `AB2, AD2, U31, AL13` | `P0.06, P0.07, P0.29, P0.19` | `DSP_PD_N, BTN_MODE_N, LED_STATUS, UART_TX` | Hardware SafeMute, tactile button, status LED, debug UART |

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
| `Y1` | 24.576 MHz crystal | ADAU1787 master clock (`CL=10–12 pF`) | SMD 2016-4P | 1 | Generic MPN TBD at PCBA order |
| `Y2` | 32.000 MHz crystal | nRF5340 HFXO (`CL=8 pF`, `±30 ppm`) | SMD 2016-4P | 1 | Nordic Config. 3 spec |
| `Y3` | 32.768 kHz crystal | nRF5340 LFXO (`CL=9 pF`, `±50 ppm`) | SMD 2012-2P | 1 | Nordic Config. 3 spec |
| `L1–L3` | 2.2 µH shielded inductor | Boost/buck power inductors (≥0.8 A Isat) | 0603 (1608) | 3 | Standard JLCPCB / DigiKey |
| `L4, L5` | 10 µH chip inductor | nRF5340 DCDC (`VREGRADIO`, `VREGMAIN`) | 0603 (1608) | 2 | Nordic Config. 3 spec |
| `SW1` | Omron `B3U-1000P` | Ultra-small tactile button (SafeMute / mode) | SMD 3.0×2.5 mm | 1 | Verified KiCad footprint |
| `J1, J2, J3` | 3-pin sled / 2-pin RIC / 6-pin SWD | Spring contacts, micro RIC header, 1.27 mm pogo | SMD | 3 | Exact mating connectors locked with shell CAD |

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
| **L6 (Bottom)** | Decoupling caps, SWD pogo pads (`J3`), test points (`TP1–TP8`), mic port rings | 1 oz | Keep RF antenna corner 100% copper-free on ALL 6 layers |

### Key Fab & Layout Constraints (encoded in `solisona-wearable.kicad_pro`)
- **Min trace / space**: `0.09 mm / 0.09 mm` (3.5 mil) for 0.35 mm WLCSP escape; `0.127 mm` default elsewhere.
- **Via-in-pad (POFV)**: `0.15 mm` drill / `0.25 mm` pad on `ADAU1787` and `TPS62840/41`/`TPS61099` inner balls.
- **Power traces**: `≥0.25 mm` (`1.47 mV` IR drop at 50 mA peak over 15 mm in 1 oz Cu).
- **2.4 GHz RF keepout**: Clear ALL 6 copper layers under and around `AE1` per Johanson `2450AT18B100` datasheet; place `AE1` at the top-rear spine of the BTE shell (furthest from the ear/head tissue) with a dense GND via fence along the RF edge.
- **Spatial partitioning on unified GND**: Place **RF/BLE** at the rear spine, **Power** near the battery bay, and **Analog Audio (`ADAU1787` + `MK1/MK2` + `J2`)** toward the nose, with `1V8_ANA` isolated from `1V8_DIG` switching loops.

### Gate 5 Bring-Up Plan (`TP1–TP8`)
1. Power from a current-limited bench supply (`1.40 V`, `25 mA` limit) on `J1` before connecting any receiver.
2. Probe `TP1 (VBUS_INT = 2.10 V ±2%)`, `TP2 (1V8_DIG = 1.80 V)`, `TP3 (0V9_CORE = 0.90 V)`, `TP4 (1V8_ANA = 1.80 V)` relative to `TP5 (GND)`.
3. Connect J-Link/nRF5340 DK SWD to `J3`, flash minimal I²C scanner, verify `ADAU1787` ACKs at `0x28` on `TP6/TP7` after asserting `DSP_PD_N` high.
4. Load SafeMute-capped test sine into `ADAU1787`, verify differential waveform on `TP8 (RIC_OUT_P)`, then attach `Knowles RAB-32257-000` inside the **IEC 711 ear simulator** to calibrate and lock the hard MPO ceiling before any human ear test.

---

## 7. Risk Register & Next Steps

| Sev | Risk | Impact | Mitigation |
| --- | --- | --- | --- |
| **Critical** | **Unverified MPO ceiling** | Permanent hearing damage if receiver saturates at 118 dB SPL in-ear | Hard brick-wall limiter in `ADAU1787` FastDSP + hardware `DSP_PD_N` SafeMute + mandatory IEC 711 coupler test |
| **Major** | **0.35 mm WLCSP & 0.4 mm DSBGA assembly yield** | Opens/shorts under `U5, U1, U2, U3` | JLCPCB 6-layer POFV via-in-pad, X-ray inspection on first PCBA batch, verified custom `.pretty` footprints overlaid on datasheet drawings |
| **Major** | **RF burst coupling into `1V8_ANA` / mic traces** | Audible 217 Hz / BLE-interval buzz in receiver | Dedicated `TPS7A2018` LDO (95 dB PSRR), pseudo-differential 4-ADC mic capture, spatial separation, `22 µF` bulk cap on `VBUS_INT` |
| **Major** | **Zinc-air voltage sag under BLE TX bursts** | Brown-out reset near end-of-life (1.0–1.1 V) | `TPS61099` operates down to 0.7 V + `22 µF` bus bulk cap + `BATT_ADC` low-battery SafeMute; Li-ion sled recommended for sustained streaming |
| **Minor** | **Antenna detuning next to head/shell** | Reduced binaural LE Audio range | 3-element pi-match (`C40/L7/C41`) tuned on VNA inside 3D-printed shell on head phantom |

### Next Actions
1. Update `docs/bom-sa.md` to replace one `TPS62840YBGR` with `TPS62841YBGR` and add `TPS7A2018PDQNR`.
2. Build and visually verify the custom `.pretty` footprint library for `ADAU1787` (42-WLCSP) and TI `YBG/YFF` (6-DSBGA).
3. Lock the 3D-printed BTE shell outline and sled contact geometry, then place and route the 6-layer HDI PCB in KiCad.
