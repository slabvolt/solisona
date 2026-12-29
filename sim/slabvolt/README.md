# Solisona Rev A.1 / A.2 in Slabvolt: feasibility check and proof of concept

This folder holds the parts of the Solisona Stage 2 Wearable Rev A.1 schematic (`hardware/wearable-revA/`) that can run in **Slabvolt** today, plus the simulation output that was recorded from them.

Checked on 27 December 2026 against the local Slabvolt checkout at commit `086cc1c` (27 Dec 2026, 18:26 SAST). Slabvolt was only read. The CLI was built from that checkout into a separate target folder.

> **Rev A.2 update (27 Dec 2026).** Both findings below were fixed in the schematic (Wearable Rev A.2). The receiver is now driven purely differentially: the exported Rev A.2 netlist has `RIC_P` = `FB1.2, J2.1, LS1.POS, D4.1, TP8` and `RIC_N` = `FB2.2, J2.2, LS1.NEG, D5.2`, and neither is on `GND`. See "Receiver load" under Recorded results. In Rev A.3, `Q1` was upgraded to **Vishay `Si2329DS-T1-GE3`** (1.2 V-rated SOT-23 P-FET, `VGS(th)_max = -0.80 V`, `RDS(on) <= 120 mΩ @ -1.2 V`), simulated at worst-case `Vto = -0.80 V` (`parts/si2329ds-worstcase`); neither `Si2365EDS` nor `AO3401A` may be substituted. The Rev A.1 text below is kept as the record of what was found.

## Short answer

**Partly.** Slabvolt can simulate the analog and discrete parts of Rev A.1 today: the battery-sled reverse-polarity P-FET, the `BATT_ADC` divider, the status-LED driver, the mic AC-coupling high-pass, and the receiver load. It cannot simulate the board as a whole. There is no model for the `ADAU1787` DSP, the `nRF5340`, the BLE radio, or the TI switching regulators and LDO, and there is **no KiCad importer**, so the conversion from KiCad is manual.

## What Slabvolt loads and simulates (from the checkout)

| Question | What the Slabvolt source and docs say |
| --- | --- |
| Circuit formats | `*.circuit.toml` (RFC 0003, `format = 1`: parts, nets, probes, optional schematic geometry) and SPICE `*.cir` netlists (`slabvolt run <netlist.cir>`). |
| SPICE subset | Elements `R C L K V I D Q M E G F H S W X`, `.model`, `.subckt`, `.op`, `.dc`, `.ac`, `.tran`; sources DC, `PULSE`, `SIN`, `EXP`, `PWL` and `AC`. No behavioural `B` sources. |
| Parts library | 62 part packs: R, C, L, potentiometer, diodes, Zener, LEDs, BJTs, MOSFETs (including P-FETs `AO3401A`, `BSS84` and N-FETs `AO3400A`, `2N7002`), switch, photodiode, LM358/MCP6002 op-amps, LM393, NE555, AMS1117/XC6206 LDOs, TL431, 74HC logic, bench supply. **No MEMS microphone, balanced-armature receiver, battery, audio codec/DSP, or switching-regulator model.** |
| MCUs | ESP32-C3 only (runs unmodified firmware). Classic ESP32 and ESP32-S3 are listed as planned. No ARM Cortex-M, no `nRF5340`, no `ADAU1787`. |
| KiCad | `slabvolt-kicad` and `slabvolt fab` export a KiCad netlist and BOM **from** Slabvolt. Nothing reads `.kicad_sch` or a KiCad netlist **into** Slabvolt. |
| Running it | `slabvolt run FILE.circuit.toml --until 10ms --parts DIR`, `slabvolt run FILE.cir`, `slabvolt circuit check`. The desktop app opens any `.circuit.toml` (**Open circuit...**). |

## Coverage map for Rev A.1

| Rev A.1 block | In Slabvolt today? | How |
| --- | --- | --- |
| `J1` battery sled, `Q1` `Si2329DS-T1-GE3` reverse-polarity P-FET, `C1`, `BATT_ADC` `R4`/`R5`/`C10` 1:3 divider | **Yes** | `.circuit.toml`. `Q1` uses `parts/si2329ds-worstcase` set to datasheet worst-case `Vto = -0.80 V` (Vishay Doc 67690). |
| `Q2` `DMG1012T` + `D1` red LED + `R11` + `R14` | **Yes, with a stand-in** | `.circuit.toml`. `Q2` uses `AO3400A` (Vto 1.05 V) because `DMG1012T` is not in the library. |
| `MK1`/`MK2` `IM73A135` AC coupling `C19`–`C22` (2.2 µF) into `ADAU1787` `AIN0..3` | **Yes, as a linear front end** | `.cir` AC sweep. The mic is an ideal differential source and each ADC input is `Rin` to AC ground. |
| `R9`/`R10` 22 Ω + `FB1`/`FB2` + `LS1` `RAB-32257-000` receiver load | **Yes, as a linear load** | `.cir`. Outputs are ideal sources, ferrites are 0.1 Ω at audio, receiver is 50 Ω. |
| `1V8_ANA` → `U2.EN`/`U3.EN` power sequencing | **Only as a behavioural model** | `.cir` with PWL rails and voltage-controlled switches timed from datasheet thresholds and delays. It checks the intended order, not the real regulators. |
| `U1` `TPS61099` boost, `U2` `TPS62840`, `U3` `TPS62841` bucks | **No** | No switching-converter models. Could be added as vendor SPICE subcircuits or averaged behavioural models. |
| `U4` `TPS7A2018` LDO | **No exact model** | Library has AMS1117 and XC6206 LDOs only. A `TPS7A20` model would have to be imported (`slabvolt part import-spice`). |
| `U5` `ADAU1787` (FastDSP/SigmaDSP, ADCs, DACs) | **No** | Proprietary DSP. Only its pin loads (input impedance, output drive) can be represented by passive stand-ins. The DSP chain itself belongs in the software DSP simulator. |
| `U6` `nRF5340` (dual Cortex-M33, BLE LE Audio) | **No** | Slabvolt simulates the ESP32-C3 only. |
| `D2`–`D10` `TPD1E10B06` ESD diodes, crystals, RF matching, antenna | **Not meaningfully** | ESD events, crystals and 2.4 GHz matching are outside what these models are for. At DC the ESD diodes are just leakage. |
| Whole board, one simulation | **No** | Blocked by the DSP, radio SoC and regulators. |

### Stage 1 / ESP32 angle

- Stage 1 in `docs/architecture.md` is a **Teensy 4.1** bench rig, not an ESP32, and Slabvolt has no Teensy or Cortex-M model.
- An **ESP32-C3 bench mock** is possible today: the C3 runs real firmware, reads a battery-divider voltage on its SAR ADC, drives the `Q2` LED, and talks I²C to a slave. Slabvolt already has I²C master/slave support and an I²C EEPROM part. It could stand in for the controller side of the `nRF5340`, but not for BLE, LE Audio, or the `ADAU1787` DSP.
- An ESP32-S3 version would need the planned Xtensa/S3 support.

## Files

```
sim/slabvolt/
  README.md
  run-all.sh                 runs every circuit and writes results/
  parts/si2329ds-worstcase/  Vishay Si2329DS-T1-GE3 worst-case corner model (Vto = -0.80 V max, Doc 67690)
parts/si2365eds-approx/    legacy Rev A.2 stand-in part (superseded by si2329ds-worstcase)
  circuits/                  *.circuit.toml (open these in the Slabvolt desktop app)
  spice/                     *.cir decks (AC sweeps, behavioural sequencing)
  results/                   recorded Slabvolt output
```

## How to run

From a Slabvolt checkout (so the official `parts/` folder is found), or pass its path:

```bash
SLABVOLT=/path/to/slabvolt-binary SLABVOLT_PARTS=/path/to/slabvolt/parts sim/slabvolt/run-all.sh
```

Single files:

```bash
slabvolt circuit check --parts /path/to/slabvolt/parts --parts sim/slabvolt/parts sim/slabvolt/circuits/battery-sled-q1-forward-zincair-1v4.circuit.toml
slabvolt run sim/slabvolt/circuits/battery-sled-q1-forward-zincair-1v4.circuit.toml --until 50ms --parts /path/to/slabvolt/parts --parts sim/slabvolt/parts
slabvolt run sim/slabvolt/spice/mic-frontend-im73a135-ac-coupling.cir
```

In the desktop app, use **Open circuit...** on a file in `circuits/`. The battery-sled files that use `solisona.si2329ds-worstcase` need `sim/slabvolt/parts` on the parts path.

Reversed-cell files swap the bench-supply terminals, because Slabvolt rejects a negative `bench.psu` voltage.

## Recorded results (Slabvolt 0.0.1, commit 086cc1c)

All 8 `.circuit.toml` files pass `slabvolt circuit check` and `circuit fmt --check`, and all 12 runs exit with code 0. See `results/summary.txt`.

### Battery sled, Q1 and BATT_ADC (steady state at 50 ms)

Columns: `v(vbat_raw)`, `v(vbat_in)`, `v(batt_adc)`, `i(V1)`.

| Case | VBAT_RAW | VBAT_IN | BATT_ADC | Cell current |
| --- | --- | --- | --- | --- |
| Forward, zinc-air 1.4 V | 1.3970 V | 1.3956 V | 0.4652 V | 9.97 mA |
| Reversed, zinc-air 1.4 V | -1.4000 V | -0.2 nV | ~0 V | ~1 pA |
| Forward, end of life 0.9 V, Si2329DS worst-case (`Vto = -0.80 V`) | 0.8981 V | 0.8946 V | 0.2982 V | 6.39 mA |
| Forward, end of life 0.9 V, AO3401A stand-in | 0.8995 V | **0.2314 V** | 0.0771 V | 1.65 mA |
| Forward, 4.2 V worst case | 4.1910 V | 4.1891 V | **1.3964 V** | 29.9 mA |
| Reversed, 4.2 V | -4.2000 V | -0.6 nV | ~0 V | ~4 pA |

- `Q1` drops about 1.4 mV at 10 mA when forward (the design note says < 2 mV), and blocks a reversed cell.
- `BATT_ADC` is 1/3 of `VBAT_IN`. At 4.2 V it reads 1.396 V, below the `nRF5340` 1.8 V supply.
- The 0.9 V comparison shows the model matters: with a -0.9 V threshold P-FET the channel never turns on and `VBAT_IN` collapses to the body-diode drop. `Q1` has to stay a true 1.2 V-rated ultra-low-threshold part such as the **Vishay `Si2329DS-T1-GE3`** (`VGS(th)_max = -0.80 V`, guaranteed `RDS(on) <= 120 mΩ @ -1.2 V`).
- Assumptions: cell ESR 0.3 Ω (`series_r`), and `RL` = 140 Ω stands in for the boost input at about 10 mA. The stand-in `Q1` only changes the threshold of the AO3401A model.

### Status LED Q2

| Case | LED current | LED anode | Q2 drain |
| --- | --- | --- | --- |
| `LED_STATUS` = 1.8 V | 0.364 mA | 1.736 V | 0.03 mV |
| `LED_STATUS` = 0 V | 1.4 pA | 2.100 V | 1.403 V |

The LED lights from 2.10 V with about 1.74 V across it, and is off when the GPIO is low.

### Mic front end (AC)

`C19`/`C20` = 2.2 µF, `Rin` = 0.97 kΩ (worst case at maximum PGA gain, from `docs/hardware-wearable-revA.md`).

- -3 dB corner **74.8 Hz**. Theory for 1/(2π·970·2.2 µF) is 74.6 Hz, and the design note says 74 Hz.
- Gain: 0.258 at 20 Hz, 0.802 at 100 Hz, 0.997 at 1 kHz, 1.000 at 10 kHz.
- Agrees with ngspice on the same deck to within 0.07 %.

### Power sequencing (behavioural)

With the datasheet timings (LDO enable above 0.9 V, `tSTR` 750 µs; buck EN threshold ≤ 1.1 V, start-up delay 200 µs, soft-start 120 µs):

- `1V8_ANA` passes 1.1 V at 1.044 ms and reaches 90 % at 1.261 ms.
- `1V8_DIG` starts rising at 1.248 ms, when `1V8_ANA` is already **1.59 V**.
- `0V9_CORE` starts rising at 1.246 ms, when `1V8_ANA` is **1.58 V**.

So in this model `AVDD` is up before `IOVDD` and `DVDD` start, which is the order the `ADAU1787` requires. This is a timing sketch built from thresholds, not a simulation of the regulators.

### Receiver load: Rev A.1 netlist did not match the documented differential drive (fixed in Rev A.2)

The exported KiCad netlist of Rev A.1 connects `LS1.NEG` and `J2.2` to **GND**, and `FB2` pin 2 to **GND**. `HPOUTN0` therefore goes through `R10` and `FB2` into ground, and the receiver is driven single-ended from `HPOUTP0`. The docs (`docs/hardware-wearable-revA.md`, pin table row `E2, F1`) say "Differential drive ... to J2".

| Model (outputs biased at 0.9 V, 1 V peak differential drive) | DC current from HPOUTP0 | DC current from HPOUTN0 | AC voltage on receiver | AC current from HPOUTN0 |
| --- | --- | --- | --- | --- |
| As wired in the netlist | 12.5 mA | **40.7 mA** | 0.347 V peak | 22.6 mA peak |
| As documented (receiver between P and N legs) | ~0 | ~0 | 0.531 V peak | 10.6 mA peak |

As wired, the biased outputs put DC through the receiver and into a 22 Ω path to ground, and the receiver gets about 3.7 dB less signal. This depends on the `ADAU1787` outputs sitting at a DC bias, which is normal for headphone outputs but was not checked against the datasheet here. **Fixed in Rev A.2.** The cause was on `dsp_audio.kicad_sch`: a wire ran from the top pin of `D5` (the `TPD1E10B06` ESD diode on the negative leg) straight down through `D5`'s body to its bottom pin, and the `GND` symbol `#PWR052` sat on `D5`'s centre, on that wire. That shorted `D5` and tied `FB2.2`, `J2.2` and `LS1.NEG` to `GND`. Rev A.2 removes that wire and moves `#PWR052` below `D5`, so `D5` clamps `RIC_N` to `GND` only through the ESD diode.

Re-run against the Rev A.2 wiring (`spice/receiver-load-revA2-differential.cir`, same model as the documented differential case):

| Model (outputs biased at 0.9 V, 1 V peak differential drive) | DC current from HPOUTP0 | DC current from HPOUTN0 | DC current through receiver | DC dump to GND |
| --- | --- | --- | --- | --- |
| Rev A.1 as wired (`receiver-load-as-wired.cir`) | 12.5 mA | 40.7 mA | 12.5 mA | 40.7 mA through `R10` + `FB2` |
| **Rev A.2 as wired (`receiver-load-revA2-differential.cir`)** | **~0 (5.8e-16 A)** | **~0 (6.7e-16 A)** | **0 mA** | **0 mA** |

Both receiver legs sit at the 0.9 V bias at DC, so there is no DC offset current through the receiver and no DC path from `RIC_N` to `GND`.

## Where Slabvolt helps Solisona now

1. Analog checks of the discrete blocks: reverse polarity, dividers, LED drive, mic high-pass, receiver load. These run today and already exposed the receiver wiring mismatch.
2. Behavioural timing sketches such as power sequencing, using SPICE switches and PWL sources.
3. Later, an ESP32-C3 bench mock of the controller logic (ADC battery sense, LED, button, I²C), once that is worth doing.

It does not replace the software DSP simulator for the hearing chain, and it cannot run the `ADAU1787`, `nRF5340` or BLE parts without new models.
