# ADR-004: Wearable PCB stackup, board partition, and nRF5340 package

## Status

Accepted

## Date

2026-12-27

## Context

Moving Solisona from Stage 1 bench prototyping to Stage 2 (`hardware/wearable-revA/`) requires locking three physical hardware decisions that strongly affect shell size, assembly cost, RF performance, and repairability:

1. How the electronics are partitioned across the BTE/RIC shell so the battery sled and receiver stay field-replaceable.
2. Which `nRF5340` package to use on Rev A: `QKAA` (aQFN-94, 7.0 × 7.0 mm, 0.4 mm pitch) vs `CLAA` (WLCSP-95, 4.4 × 4.0 mm, 0.35 mm pitch).
3. What PCB layer count and via technology can reliably break out the 42-ball 0.35 mm pitch `ADAU1787` WLCSP while providing a controlled 50 Ω 2.4 GHz RF feed and low-noise analog audio.

Datasheet verification during schematic capture also revealed two circuit-level constraints:
- TI's `TPS62840` outputs `1.8–3.3 V` only and cannot generate the `0.9 V` `ADAU1787` `DVDD` rail; its sibling `TPS62841` (`0.8–1.55 V`, `RSET = 1.74 kΩ`) is required.
- Infineon's `IM73A135V01` is a differential analog MEMS microphone (`OUT+`, `OUT-`), whereas `ADAU1787` has 4 single-ended ADC inputs (`AIN0..3`).

## Decision

### 1. Rigid main PCB + swappable 3-pin battery sled + detachable 2-pin RIC
- Keep all core silicon (`ADAU1787`, `nRF5340`, point-of-load regulators, dual `IM73A135` mics, crystals, 2.4 GHz chip antenna, SafeMute button, SWD pogo pads) on **one rigid 6-layer main PCB** (~24 × 11 × 0.8 mm).
- Interface the swappable battery sled over a **3-pin spring-contact header** (`VBAT_IN / VBUS_INT`, `SLED_ID`, `GND`) and the detachable `Knowles RAB-32257-000` receiver over a **2-pin micro connector** at the shell nose.

### 2. Choose `nRF5340-QKAA` (aQFN-94, 7 × 7 mm) for Rev A
- Use `nRF5340-QKAA-R` in Nordic Circuit Configuration No. 3 (Normal Voltage Mode, `1.8 V` from `TPS62840`, internal DCDC enabled on `VREGMAIN` and `VREGRADIO`).
- Reserve `CLAA` (WLCSP-95) for a future miniaturised Rev B only if shell volume measurements show 7 × 7 mm is too wide.

### 3. Use a 6-layer 0.8 mm HDI stackup with via-in-pad (POFV)
- Target JLCPCB's 6-layer process (`JLC06081H-3313` / `JLC06161H-3313`, epoxy-filled and copper-capped via-in-pad included as standard): `L1 Signal/RF — L2 Solid GND — L3 Signal — L4 Power — L5 Solid GND — L6 Decoupling/Test`.
- Route the 2.4 GHz antenna feed as a `0.170 mm` 50 Ω microstrip on L1 over unbroken L2 GND.
- Use a **unified solid ground plane** (as explicitly permitted in ADAU1787 Rev. A Table 12) with spatial partitioning between RF, power, and analog audio instead of ground splits.

### 4. Power & mic refinements
- Use `TPS62840YBGR` for `1V8_DIG`, `TPS62841YBGR` (`RSET = 1.74 kΩ`) for `0V9_CORE`, and `TPS7A2018PDQNR` (6.5 µVrms, 95 dB PSRR) for `1V8_ANA`.
- Wire both `IM73A135` mics **pseudo-differentially** into all 4 `ADAU1787` ADCs (`AIN0/1` and `AIN2/3`) via `1 µF` AC-coupling capacitors, giving full 73 dB(A) SNR and common-mode RF rejection, while allowing firmware to power down `ADC1/ADC3` for lowest-power 2-ADC operation.

## Alternatives considered

### `nRF5340-CLAA` (WLCSP-95, 4.4 × 4.0 mm) on Rev A
- Pros: saves ~36 mm² of board area; enables a sleeker shell.
- Cons: adds a second 0.35 mm pitch WLCSP with 95 balls (far higher assembly risk and harder bring-up probing), requires finer escape routing across more layers, and lacks the robust central ground slug of the aQFN-94.
- Rejected for Rev A; kept as the Rev B shrink path once firmware and RF performance are proven.

### 4-layer standard PCB (no via-in-pad)
- Pros: lower bare-PCB cost.
- Cons: cannot reliably fan out the inner rows of the 0.35 mm pitch 6×7 `ADAU1787` WLCSP without violating standard drill-to-copper limits, and forces compromises in RF/power plane shielding.
- Rejected.

### Rigid-flex PCB folding mics and battery contacts into one flex assembly
- Pros: tighter 3D packaging.
- Cons: significantly higher prototype cost and lead time, and breaks repairability if a flex tail tears.
- Rejected in favour of a rigid main PCB plus replaceable screw-mounted modules.

## Consequences

- Rev A fits comfortably inside a classic BTE/RIC shell (~32 × 14 × 8 mm) while remaining inspectable and bring-up-friendly with 8 SMD test points and a 6-pin SWD pogo header.
- Bare PCB + assembly must use a 6-layer POFV-capable fab such as JLCPCB Standard PCBA.
- `docs/bom-sa.md` needs a minor update to reflect `TPS62841YBGR` (for `0.9 V`) and `TPS7A2018PDQNR` (for `1V8_ANA`).
