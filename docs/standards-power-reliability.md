# Standards, safety limits, power budget and repairable reliability

This document covers primary-source electroacoustic standards, the SAHPRA, FDA and EU MDR boundaries for open-source designs, the Rev A.4 component power budget, battery chemistry trade-offs, and repairable sealing against moisture and cerumen.

> **Engineering planning aid, not legal counsel.** Every hardware figure is mapped to Solisona's verified **Rev A.4** wearable architecture (`ADAU1787`, `nRF5340-QKAA`, dual `IM73A135V01`, `Knowles RAB-32257-000`, `Bosch BMI270`, `TPS61099`/`TPS62840`/`TPS62841`/`TPS7A2018`, and swappable battery sleds). Unverified figures are flagged explicitly.

Related documents: [SAFETY.md](../SAFETY.md), [wearable Rev A hardware](hardware-wearable-revA.md), [power budget](power-budget.md), [datasheet index](datasheets-index.md), and [CAD](../cad/README.md).

## Contents

- [1. Electroacoustic and performance standards](#1-electroacoustic-and-performance-standards)
- [2. Safety, biocompatibility and RF/EMC standards](#2-safety-biocompatibility-and-rfemc-standards)
- [3. Regulatory pathways and open-source hardware boundaries](#3-regulatory-pathways-and-open-source-hardware-boundaries)
- [4. Rev A.4 component-level power budget](#4-rev-a4-component-level-power-budget)
- [5. Battery chemistry trade-offs and BLE pulse sag](#5-battery-chemistry-trade-offs-and-ble-pulse-sag)
- [6. Field failure modes and repairable moisture and cerumen sealing](#6-field-failure-modes-and-repairable-moisture-and-cerumen-sealing)
- [7. Engineering proposals and bench tests](#7-engineering-proposals-and-bench-tests)
- [8. References](#8-references)

## 1. Electroacoustic and performance standards

Four standards govern how hearing aids are measured and bounded. **ANSI/ASA S3.22** and **IEC 60118-0:2022** define laboratory test methods and tolerances (2 cm³ coupler / occluded ear simulator) rather than pass/fail clinical caps, whereas **FDA 21 CFR 800.30** enforces hard statutory ceilings for US over-the-counter (OTC) devices and incorporates **ANSI/CTA-2051:2017** test methods for bandwidth and smoothness.

| Check | Limit | Conditions |
| --- | --- | --- |
| FDA OTC Max Output | 111 / 117 dB SPL | General / with active input-controlled compression |
| FDA OTC Self-Noise (EIN) | <= 32 dBA | Measured with expansion & auto-mute disabled |
| FDA OTC Distortion | <= 5% THD+N | 500 Hz tone at 70 & 100 dB SPL output |
| FDA OTC Latency Cap | <= 15 ms | Solisona targets < 5 ms for open-fit comb-filter control |

| Metric | FDA OTC 21 CFR 800.30 | ANSI/CTA-2051:2017 | ANSI/ASA S3.22 | IEC 60118-0:2022 |
| --- | --- | --- | --- | --- |
| Max Output (OSPL90) | <= 111 dB SPL general; <= 117 dB SPL with active input-controlled compression (90 dB SPL pure-tone input, full-on gain) | Defines measurement method; no single statutory cap | OSPL90 curve & HFA-OSPL90 (1, 1.6, 2.5 kHz avg); tolerance vs spec sheet | OSPL90 curve & HFA/SPA-OSPL90; harmonised international test method |
| Gain (FOG / RTG) | No explicit gain cap (bounded indirectly by OSPL90 ceiling & compression) | Insertion response & gain characterisation | HFA-FOG (50 dB SPL input) & Reference Test Gain (RTG = HFA-OSPL90 - 77 dB) | FOG50 & Reference Test Setting (RTS) gain; tolerance typically +/- 5 dB |
| Self-Generated Noise (EIN) | <= 32 dBA; auto-muting & downward expansion MUST be disabled (800.30(e)(2)) | <= 32 dBA category threshold for personal sound amplification / OTC class | EIN = L2 - (L1 - 50) at RTG; typical clinical target <= 28-30 dB SPL | Equivalent input noise at RTS; measured unweighted/octave bands |
| Distortion (THD / THD+N) | <= 5% THD+N at 500 Hz for 70 & 100 dB SPL sine output (or 67 & 97 dB SPL 1/3-oct pulsed noise) | <= 5% THD+N test method referenced by FDA | THD at 500, 800, 1600 Hz (70 dB SPL input at RTG); spec-sheet tolerance | Total harmonic distortion at 500, 800, 1600 Hz (and 2nd/3rd harmonics) |
| Latency (Group Delay) | <= 15 ms, measured with method repeatable to +/- 1.5 ms (800.30(e)(3)) | <= 15 ms benchmark (Method in CTA-2051) | Not a core S3.22 test (measured separately in clinical verification) | Included in modern digital aid testing (group delay across passband) |
| Frequency Bandwidth | Lower cutoff <= 250 Hz; upper cutoff >= 5 kHz (per CTA-2051 cl. 4.1) | 250 Hz to >= 5 kHz diffuse-field corrected insertion response | f1 to f2 bandwidth at 20 dB below HFA-RTG curve | Frequency range f1-f2 on reference test curve |
| Response Smoothness | No 1/3-oct peak > 12 dB above avg of bands +/- 2/3 oct away (800.30(e)(5)) | <= 12 dB peak smoothness criterion (cl. 4.1 diffuse-field method) | Evaluated qualitatively against spec-sheet curve envelope | Evaluated against manufacturer tolerance envelope |
| Attack / Release & Battery | Input-controlled compression required if OSPL90 > 111 dB SPL | Covers AGC behaviour | AGC attack/release (55 -> 90 dB SPL step) & battery current at RTG (65 dB SPL, 1 kHz) | AGC dynamic characteristics & battery current drain (IEC 60118-0) |
| Coupler & Physical Limits | 2 cm³ coupler (or documented valid equivalent); >= 10 mm from eardrum; atraumatic eartip; user volume control | 2 cm³ coupler (ANSI S3.7) / KEMAR diffuse-field | HA-1 / HA-2 2 cm³ coupler (ANSI S3.7) | 2 cm³ coupler (IEC 60318-5) or occluded ear simulator (IEC 60318-4 / 711) |

> **Solisona Rev A.4 hardware MPO exceeds the OTC ceiling.** The `Knowles RAB-32257-000` receiver is rated to **118 dB SPL max (10% THD)** and `112 dB SPL @ 1 mW`, exceeding both FDA OTC limits (`111 dB SPL` general; `117 dB SPL` with input-controlled compression). Solisona MUST enforce a non-bypassable MPO hard limiter in the `ADAU1787` output stage and verify OSPL90 on an IEC 60318-4 (711) or 2 cm³ coupler before any human ear placement. Likewise, EIN testing must disable Solisona's planned <35-40 dB SPL downward expansion so the true hardware noise floor is measured honestly.

## 2. Safety, biocompatibility and RF/EMC standards

Thermal, skin-contact, lithium battery, and 2.4 GHz radio compliance requirements mapped to Rev A.4 parts.

| Domain & Standard | Core Requirement | Solisona Rev A.4 Mapping & Risk |
| --- | --- | --- |
| Electrical & Thermal Safety (IEC 60601-1) | Applied-part insulation, single-fault safety, and Table 24 skin-contact temperature limits (<= 43 °C general prolonged >10 min; <= 41 °C for applied parts with continuous skin contact without clinical justification). | Low-voltage battery powered (<4.35 V). Verified TPS7A2018 LDO worst-case loss is 1.96 mW (delta-T = 0.39 °C). Main thermal watchpoint is Li-ion charging inside the dock or a shorted cell fault on the sled, which requires NTC/thermal cut-off and overcurrent protection on the Li-ion sled. |
| Biocompatibility (ISO 10993-1, -5, -10, -23) | Surface medical device contacting intact skin for prolonged/permanent cumulative duration (>30 days): Cytotoxicity (10993-5), Skin Sensitisation (10993-10), and Skin Irritation (10993-23). Also nickel-release limits on any skin-contact metal. | Hobby SLA resin is NOT biocompatible. Use ISO 10993-certified resin (e.g. Formlabs BioMed Clear/Black) or medical vapour-smoothed SLS PA12 for shells, platinum-cured medical silicone for domes, and keep all ENIG/soldered contacts recessed inside the sled bay (no nickel on skin). |
| Battery Safety & Transport (IEC 62133-2 & UN 38.3) | Secondary Li-ion cells require IEC 62133-2 (electrical/mechanical/thermal abuse) for medical/consumer safety and UN 38.3 before air shipping. Zinc-air cells are non-hazardous primary cells. | Varta CoinPower CP1254 A4 is an established catalogue cell (UL MH13654). Any custom-shaped Li-ion pouch cell inherits NOTHING and puts UN 38.3 + IEC 62133-2 testing directly on the critical path. |
| RF / EMC (ICASA ZA, FCC Part 15.247, CE RED, IEC 60601-1-2) | 2.400-2.4835 GHz BLE emissions, spurious harmonics, SAR/RF exposure exemption (low-power BLE <= 0-3 dBm), and medical EMC immunity (IEC 60601-1-2 / ANSI C63.19 HAC). | Rev A.4 uses chip-down nRF5340-QKAA + chip antenna (AE1) with Nordic harmonic filter + pi-network. Commercial sale requires full end-product RF/EMC lab testing, ICASA type approval in South Africa, and Bluetooth SIG qualification (~USD 11.5-12k per product if commercialised). |

## 3. Regulatory pathways and open-source hardware boundaries

The classifications and market boundaries in this section are an engineering planning aid, not legal counsel.

### 3.1 South Africa (SAHPRA and ICASA)

| Topic | Item | Details | Note |
| --- | --- | --- | --- |
| Classification | SAHPRA Class B (Low-Moderate Risk Medical Device) | Under SAHPRA Guideline SAHPGL-MD-04 (Classification of Medical Devices and IVDs), air-conduction hearing aids are active therapeutic devices that administer acoustic energy to the human body (Rule 9) and classify as Class B (analogous to EU Class IIa). | - |
| Licensing | Medicines and Related Substances Act (Act 101 of 1965), Section 22C(1)(b) | Any entity that manufactures, imports, exports, or distributes medical devices in South Africa requires a valid SAHPRA Medical Device Establishment Licence (with an appointed Authorised Representative and ISO 13485 QMS pathway for Class B/C/D). Individual device registration call-ups are phased by SAHPRA, but establishment licensing applies now. | - |
| Radio Approval | ICASA Equipment Type Approval (2.400-2.4835 GHz BLE) | Under South Africa's Electronic Communications Act and ICASA Type Approval Regulations, any electronic communications equipment (including 2.4 GHz Bluetooth LE wearables) placed on the South African market requires ICASA type approval based on accredited RF/EMC test reports (e.g. ETSI EN 300 328 / EN 301 489). Prototype R&D bench units not sold or distributed commercially fall outside commercial market placement. | - |
| Open-Source Line | Publishing AGPL-3.0 Designs vs Placing a Device on the Market | Publishing schematics, KiCad files, STLs, and firmware on GitHub as an open-source research/educational reference design does NOT constitute manufacturing or distributing a finished medical device. Selling assembled Solisona units, pre-flashed PCBs, or DIY hearing-aid kits marketed for human hearing compensation in South Africa WILL trigger SAHPRA Section 22C licensing and ICASA type approval. | Hard Boundary |

### 3.2 United States (FDA)

| Topic | Item | Details | Note |
| --- | --- | --- | --- |
| OTC vs Rx | FDA 21 CFR 800.30 (OTC) vs Prescription (21 CFR 874.3300 / 874.3325) | Air-conduction hearing aids for adults (>=18) with perceived mild-to-moderate loss qualify as OTC only if they meet EVERY requirement in 21 CFR 800.30(c)-(f) (output caps, EIN, THD, latency, bandwidth, smoothness, >=10 mm insertion depth, labelling). Self-fitting wireless OTC hearing aids (21 CFR 874.3325) are Class II and require 510(k) premarket clearance before US commercial distribution. | - |
| Labelling | Mandatory Outside-Box & Electronic Brochure Rules (800.30(c)) | Must display age >=18 warning, mild-to-moderate symptoms, professional care advice, Red-Flag conditions, contact/return policy, battery type/count, required mobile platform/BLE pairing, and a free downloadable electronic user brochure without login or purchase. | - |
| Open-Source Line | When FDA Jurisdiction Triggers | FDA regulates entities that introduce or deliver a medical device into US interstate commerce (including commercial kits or assembled hardware intended to treat/compensate hearing loss). Open-source repositories strictly labelled as non-medical research/educational designs stay outside commercial distribution, provided the project never markets or ships assembled units/kits as hearing aids. | 510(k) for Self-Fitting |

### 3.3 EU (MDR 2017/745)

| Topic | Item | Details | Note |
| --- | --- | --- | --- |
| Classification | EU MDR (Regulation (EU) 2017/745): Class IIa (Annex VIII, Rule 9) | Active therapeutic devices administering energy (sound) to the body are Class IIa. Conformity assessment requires a Notified Body, ISO 13485 QMS, Technical Documentation (Annex II/III), Clinical Evaluation Report (CER), Post-Market Surveillance (PMS), and EUDAMED/UDI registration. | - |
| Open-Source Line | Article 2(27)-(28): Making Available / Placing on the Market | EU MDR applies regardless of open-source licence or whether a finished device/software is supplied for payment or free of charge in the course of a commercial activity (Johner Institute analysis). Hosting a public web app (e.g. app.solisona.com) that claims to diagnose or clinically fit a hearing aid for EU users can trigger Software as a Medical Device (SaMD) scrutiny if framed as a clinical product rather than an experimental hardware bench/simulation tool. | Watch App Framing |
| Battery Law | EU Battery Regulation (EU) 2023/1542 (Effective 18 Feb 2027) | Portable batteries in products sold in the EU must be readily removable and replaceable by the end-user from 18 February 2027 unless a narrow wet-environment/medical derogation applies. Solisona's swappable battery sled is already compliant by design, unlike glued or potted commercial RICs. | Solisona Compliant |

### 3.4 Open-source mitigation and red-flag screening

| Topic | Item | Details |
| --- | --- | --- |
| Repo & Docs | Keep Strict Non-Medical Research Framing | Maintain prominent AGPL-3.0 + SAFETY.md disclaimers on README, website, and companion app: not an FDA, CE MDR, SAHPRA, or ICASA certified medical device; intended for acoustic/DSP research and education. |
| App Framing | Label Companion App as Bench / Experimental DSP Tool | Avoid clinical diagnostic claims (e.g. do not call the in-situ test a clinical audiogram). Require an explicit user acknowledgement before unlocking amplification or BLE write commands. |
| Hardware Sales | Never Sell Assembled Units or Hearing-Aid Kits Without Approval | Do not bundle PCBs, receivers, and domes as a commercial hearing-aid kit in ZA/US/EU until SAHPRA/ICASA, FDA 510(k), or CE MDR pathways are formally completed. |

### 3.5 Proposed screening in app.solisona.com

Screen users under FDA 21 CFR 800.30(c). Halt self-fitting and show an ENT/audiologist referral prompt if the user reports any of conditions 1 to 4. Halt and refer urgently for the neurological or otological red flags in conditions 5 to 8.

1. Visible ear deformity or congenital malformation.
2. Fluid, pus, or blood drainage in the past 6 months.
3. Ear pain or discomfort.
4. Excessive earwax or foreign body sensation.
5. Dizziness or vertigo (especially with tinnitus).
6. Sudden or rapidly worsening hearing loss (medical emergency; steroids window).
7. Unilateral or noticeably asymmetric hearing loss (>10 dB interaural difference).
8. Unilateral or pulsatile tinnitus.

Require users to be aged 18 or older, and require explicit acknowledgement of the experimental, non-medical research framing before unlocking fitting controls, amplification, or BLE write commands.

## 4. Rev A.4 component-level power budget

Solisona Rev A.4 regulates all battery sleds to an internal **2.10 V** bus (`VBUS_INT`) via `U1 TPS61099YFF` (zinc-air boost, 85-90% eff) or a sled buck (Li-ion), feeding `U2 TPS62840` (1.80 V digital, 60 nA Iq), `U3 TPS62841` (0.90 V DSP core, 60 nA Iq), and `U4 TPS7A2018` (1.80 V ultra-low-noise analog LDO, 6.5 µVrms, 95 dB PSRR @ 1 kHz).

All figures below are per ear. Primary datasheet specifications are mapped to the 2.10 V VBUS_INT power tree.

### 4.1 Component specifications

| Component (Rev A.4) | Rail | Datasheet Verified Spec | Rev A.4 Operating Estimate & Caveats |
| --- | --- | --- | --- |
| ADAU1787 (U5, ADI Rev. A) | 0.9 V DVDD / 1.8 V AVDD+IOVDD | PD low: 0.52 µA (AVDD) + 11 µA (DVDD) + 0.69 µA (IOVDD) = 12.1 µW. Table 7 full dual-ch ANC (4 ADC, 2 diff DAC 32 ohm, 2 MICBIAS, FastDSP 384 kHz + SigmaDSP 24 MIPS): 11.079 mW. | Mono per ear (2 ADC, 1 diff DAC into 50 ohm, MICBIAS off): ~2.80 mA @ 0.9 V (2.52 mW) + ~2.86 mA @ 1.8 V (5.15 mW) = ~7.67 mW modelled [bench verify on Rev A.4]. |
| nRF5340-QKAA (U6, Nordic PS) | 1.8 V VDD/VDDH (DCDC on) | At 3.0 V DCDC: System OFF 1.0 µA; System ON RTC 1.5 µA; BLE TX 0 dBm 4.1 mA (+3 dBm 5.3 mA); RX 1 Mbps 3.7 mA; App CoreMark 3.6 mA (64 MHz) / 8.0 mA (128 MHz). | Note: 3.0 V -> 1.8 V DCDC scales current ~1.6x for same core power. Idle/adv ~0.45 mA avg; active LC3 LE Audio stream ~10.5 mA avg (18.9 mW) with 15-22 mA RF/CPU burst peaks. |
| 2x Infineon IM73A135V01 (MK1/MK2) | 1.8 V ANA (TPS7A2018) | Normal mode (73 dBA SNR, 135 dB SPL AOP): 170 µA typ (230 µA max) each. Low-power mode (71 dBA SNR, 130 dB SPL AOP): 70 µA typ (80 µA max) each. | Pair draws 340 µA typ (0.61 mW) in Normal mode; switching to Low-Power mode saves 200 µA (0.36 mW) at -2 dB SNR cost. |
| Knowles RAB-32257-000 (LS1) | Diff BTL from ADAU1787 | 50 ohm @ 1 kHz; 105 dB SPL @ 100 mVrms; 112 dB SPL @ 1 mW; 118 dB SPL max (10% THD). | Quiescent 0 mA (in ADAU1787 HPVDD). Conversational speech (75-85 dB SPL avg): 0.2-0.6 mA rms (<0.02 mW avg); 112 dB SPL transient peaks draw ~4.5 mA rms (~6.3 mA peak). |
| Bosch BMI270 IMU (U7, Rev A.4) | 1.8 V DIG | Full A+G Normal mode (ODRmax): 685 µA (1.23 mW). Accel-only low-power: ~30 µA. Suspend: 3.5 µA. | Engineering lever: keep gyroscope suspended and run accel-only tap/orientation UI (~30 µA) to save ~655 µA (~1.18 mW) continuously. |

### 4.2 Power by operating mode

| Operating Mode | VBUS_INT (2.1V) | Zinc-Air 1.4V | Zinc-Air 1.1V EOD |
| --- | --- | --- | --- |
| Standby / SafeMute | 0.03 mW (0.01 mA) | 0.04 mW (0.03 mA) | 0.04 mW (0.04 mA) |
| Live DSP Only (Hearing-Aid) | 10.56 mW (5.03 mA) | 11.74 mW (8.39 mA) | 12.43 mW (11.30 mA) |
| Live DSP + BLE Control | 14.20 mW (6.76 mA) | 15.78 mW (11.27 mA) | 16.71 mW (15.19 mA) |
| Live DSP + BLE LE Audio (Typ.) | 30.20 mW (14.38 mA) | 33.56 mW (23.97 mA) | 35.53 mW (32.30 mA) |

| Operating mode | DSP core (0.9 V) | Analog + mics (1.8 V) | BLE + IMU (1.8 V) | Regulator losses | VBUS_INT total | Operating conditions |
| --- | --- | --- | --- | --- | --- | --- |
| Standby / SafeMute | 0.01 mW | 0.01 mW | 0.01 mW | 0.00 mW | 0.03 mW | ADAU1787 PD low (12.1 µW), nRF5340 System ON RTC (1.5 µA), BMI270 suspend (3.5 µA) |
| Live DSP Only (Hearing-Aid) | 2.52 mW | 5.76 mW | 0.81 mW | 1.47 mW | 10.56 mW | ADAU1787 0.9V/1.8V active + 2x IM73A135V01 + RAB-32257 speech load; BLE idle; BMI270 accel-only |
| Live DSP + BLE Control | 2.52 mW | 5.76 mW | 4.15 mW | 1.77 mW | 14.20 mW | Adds periodic GATT telemetry, profile sync, and app tuning (~2.3 mA avg on 1V8_DIG) |
| Live DSP + BLE LE Audio (Typ.) | 2.52 mW | 5.76 mW | 18.90 mW | 3.02 mW | 30.20 mW | Continuous LC3 audio stream (nRF5340 ~10.5 mA @ 1.8V DCDC); peaks hit 40.34 mW on VBUS_INT |

Hearing-aid mode draws 10.56 mW on `VBUS_INT` (5.03 mA at 2.10 V). Continuous BLE LE Audio draws about 30.2 mW typically, with peaks of 40.34 mW on `VBUS_INT`.

### 4.3 Battery runtime

Runtime is usable energy divided by the average battery load shown for each mode.

| Battery | Usable energy | Capacity and impedance | Hearing-aid battery load | Hearing-aid runtime | Continuous LE Audio battery load | Continuous LE Audio runtime |
| --- | --- | --- | --- | --- | --- | --- |
| Size 13 Zinc-Air (PR48) | 336.0 mWh | 300 mAh IEC wireless @ 1.45 V (80% usable); <7.5 ohm @ 1 kHz | 12.00 mW | 28 h | 34.50 mW | 9.7 h |
| Size 675 Zinc-Air (PR44) | 672.0 mWh | 570-620 mAh @ 1.45 V (80% usable); <4.0 ohm @ 1 kHz | 12.00 mW | 56 h | 34.50 mW | 19.5 h |
| Varta CP1254 A4 (Li-ion) | 220.2 mWh | 70 mAh nom (77 typ) @ 3.7 V (85% usable); <0.5 ohm; 210 mA pulse | 11.74 mW | 18.8 h | 32.80 mW | 6.7 h |
| 120 mAh Li-ion Pouch | 377.4 mWh | 120 mAh @ 3.7 V (85% usable); requires custom UN 38.3 / IEC 62133-2 | 11.74 mW | 32.1 h | 32.80 mW | 11.5 h |

The Varta CP1254 A4 entry in [section 5](#5-battery-chemistry-trade-offs-and-ble-pulse-sag) gives 220-242 mWh usable energy. The 220.2 mWh nominal figure gives about 18.8 h in hearing-aid mode. The [wearable hardware document](hardware-wearable-revA.md#runtime-sanity-check-hearing-aid-mode-per-ear) gives 242.2 mWh for the typical 77 mAh cell, corresponding to about 20.6 h.

The 120 mAh pouch runtime calculated here is 32.1 h (377.4 mWh / 11.74 mW); the battery comparison in section 5 gives ~32.2 h.

## 5. Battery chemistry trade-offs and BLE pulse sag

Comparing primary zinc-air against rechargeable Li-ion, silver-zinc, NiMH, and solid-state cells for repairable BTEs.

| Chemistry / Cell | Nominal Voltage & Capacity | Impedance & BLE Pulse Capability | Cycle Life & Repairability | Cold Weather & Safety / Shipping |
| --- | --- | --- | --- | --- |
| Zinc-Air Size 312 (PR41) | 1.45 V \| ~160-180 mAh (~185 mWh usable) | High (~8-12 ohm AC; rises steeply at EOD). Marginal for continuous LE Audio. | Primary (single-use); universally swappable at any pharmacy. | Degrades sharply <10 °C & in very dry/humid air. Non-hazardous shipping; zero thermal runaway. |
| Zinc-Air Size 13 (PR48) [Rev A.4 Sled A] | 1.45 V \| 300 mAh IEC wireless / 315 std (336 mWh usable) | <7.5 ohm @ 1 kHz (Varta p13 / Rayovac PR48). Needs >=100-220 µF bulk cap for BLE TX bursts. | Primary (~28 h HA mode = ~2.3 days of 12 h wear); 5-second swap. | 0-45 °C (Varta) / -10-50 °C (Rayovac). Non-hazardous; ~4-6 week self-discharge once tab pulled. |
| Zinc-Air Size 675 (PR44) [High-Power Sled] | 1.45 V \| 570-620 mAh (672 mWh usable) | <4.0 ohm @ 1 kHz (Varta p675). Best zinc-air pulse handling; ~56 h HA mode. | Primary (~4.6 days of 12 h wear); larger shell footprint (1.8 g cell). | Same air-cathode humidity sensitivity; safest chemistry for DIY builders. |
| Li-ion Coin: Varta CP1254 A4 [Rev A.4 Sled B] | 3.7 V (4.30 V chg) \| 70 mAh nom / 77 typ (220-242 mWh usable) | <0.5 ohm @ 1 kHz; 140 mA cont / 210 mA @ 2 s pulse. Effortless BLE LE Audio. | >500 cycles (>80% Cini). User-swappable via Solisona modular sled (EU 2027 compliant). | Charge 0-45 °C, discharge -20-60 °C. UL MH13654; requires UN 38.3 & IEC 62133-2 + protection IC. |
| Li-ion Coin (CP1454 class) / 120 mAh Pouch | 3.7 V \| ~85-100 mAh (CP1454, unverified locally) / 120 mAh pouch (377 mWh) | <0.5 ohm; high pulse capability (>200 mA). ~32.2 h HA mode on 120 mAh pouch. | >500 cycles; pouch needs protective sled frame against puncture. | Custom pouch requires full UN 38.3 & IEC 62133-2 certification (~critical path cost & lead time). |
| Silver-Zinc (e.g. ZPower) / NiMH (Size 13) | AgZn: 1.5 V (~30-40 mAh); NiMH: 1.2 V (~20-25 mAh) | Low impedance, but 3-5x lower Wh than Li-ion coin -> <8-10 h HA runtime. | AgZn ~300-400 cycles (limited availability); NiMH ~500 cycles, high self-discharge. | Water-based non-flammable electrolytes (safer than Li-ion), but runtime penalty is too steep for BLE DSP. |
| Solid-State Ceramic (e.g. TDK CeraCharge) | 1.5 V \| ~100 µAh per SMD chip (mAh-class cells not yet BTE-viable) | Very low energy density for continuous 10+ mW DSP loads (minutes, not hours). | 1000+ cycles; reflowable SMD. | Non-flammable, wide temp range; watch future generations; not viable for Rev A/B BTEs. |

> **Zinc-air voltage sag during BLE pulses.** During an active `nRF5340` BLE TX burst (~15-22 mA on `1V8_DIG` alongside live DSP), input current into `TPS61099` from a 1.1 V end-of-life zinc-air cell can spike above **30-40 mA**. Across a `7.5-10 ohm` internal impedance, that causes a **225-400 mV** instantaneous voltage drop, which is enough to trip boost UVLO or brown-out reset well before the cell is empty. Mitigation: place `100-220 µF` low-ESR tantalum/MLCC holdup capacitance on `VBAT_RAW`/`VBUS_INT`, limit BLE TX power to `0 dBm` (saves 1.2 mA vs +3 dBm), and recommend the **Varta CP1254 A4 Li-ion sled** (<0.5 ohm, 210 mA pulse) for continuous LE Audio streaming.

## 6. Field failure modes and repairable moisture and cerumen sealing

Peer-reviewed failure evidence and defence-in-depth mechanical/PCB design that preserves full repairability.

Field failure studies consistently show that hearing aids rarely die from IC wear-out and instead fail from **human sweat, ear-canal humidity, and cerumen**. In a comparative corrosion failure analysis across markets, **Yadav et al. ([2023](https://doi.org/10.1002/maco.202213420))** (*Materials and Corrosion*) documented chloride-rich sweat penetrating housings and causing galvanic and crevice corrosion across battery contacts, solder joints, switch domes, and transducer leads. Earlier clinical field work by **Hall & Croutch (2010)** (*The Hearing Review*) identified the **receiver** as the single most failure-prone component, correlating failure rates directly with elevated relative humidity (70-90% RH) near the tympanic membrane and cerumen ingress.

### 6.1 Four sealing zones

| Zone | Environment | Protection |
| --- | --- | --- |
| 1. Ear-canal RIC | High relative humidity (70-90%) and cerumen | Medical silicone dome (ISO 10993-5/-10/-23; >=10 mm from the tympanic membrane). Field-swap wax guard (ProWax / CeruShield mesh filter). Knowles RAB-32257-000 on a detachable 2-pin J2 cable, swapped in <2 min without solder. |
| 2. Microphone ports | Sweat, dust and rain barrier | Replaceable mesh vent (IP68 ePTFE or PFAS-free film; ~0.5-1.5 dB acoustic loss). 2x Infineon IM73A135V01, IP57 sealed at component level. 10-12 mm end-fire ports; silicone boot isolates the PCB. |
| 3. Sealed shell | Serviceable, no ultrasonic weld | Silicone O-ring and screws. No rocker cutout (SW1 internal). BMI270 tap/gesture UI eliminates the main button leak path. Selective, reworkable conformal coating; J1/J2 and test pads masked. |
| 4. Power sled | Isolated wet/dry boundary | J1 ENIG with TE 2336713-2 3-pin gold wiping springs in a recessed, gasketed bay. Zinc-air or Li-ion sled; the air-vented door stays away from the PCB. Dry-and-charge dock for overnight desiccant drying. |

Design principle: isolate disposable wear parts (domes, wax guards, acoustic meshes, battery sleds) outside the main gasketed PCB envelope.

### 6.2 Protection layers

| Protection Layer | Design Option | Acoustic / Electrical Impact | Repairability & Compliance Verdict |
| --- | --- | --- | --- |
| Mic Port Membranes | Hydrophobic ePTFE (e.g. Gore IP68) vs PFAS-free micro-porous membranes | Typical ~0.5-1.5 dB insertion loss across 100 Hz-8 kHz when properly sized; blocks sweat & dust to IP68. | Mount in a replaceable adhesive ring/cap. Note: ePTFE is a fluoropolymer (PFAS); qualify a PFAS-free membrane early for future EU/US restrictions. Dual IM73A135V01 mics already provide IP57 backup. |
| Ear-Canal Cerumen | Field-replaceable wax guards (CeruShield / ProWax style) + detachable J2 RIC | Minimal acoustic shift when clean; prevents catastrophic receiver diaphragm clogging. | Mandatory wear-part. Pairing a snap-in wax guard with Rev A.4's detachable J2 Knowles RAB-32257-000 cable turns the #1 field failure into a 2-minute, solder-free swap. |
| PCB Coating | Selective acrylic/silicone conformal coating vs Parylene-C vs full potting | Thin selective coat (<50 µm) has negligible RF detuning if kept off AE1 antenna & crystals. | Choose selective acrylic/silicone coating with masked J1, J2, SW1, and test pads (reworkable with solvent/iron). Avoid potting (destroys repairability) and note Parylene-C requires mechanical abrasion to rework. |
| Shell Closure | Compressed silicone O-ring / gasket + M1.2/M1.4 stainless screws vs ultrasonic welding | Zero acoustic leak when gasket is seated; Rev A.4 eliminates external rocker cutout via internal SW1 + BMI270 tap UI. | Gasketed screw shell preserves open-source repairability and EU 2027 battery access while achieving IP54-IP67 splash/sweat resistance. |
| Sled & Charging Contacts | Gold-on-nickel (ENIG) pads + TE 2336713-2 gold wiping springs vs bare/nickel contacts | Low contact resistance (<30-50 mOhm); wiping action clears oxide film on sled swap. | Recess contacts away from skin (eliminates nickel-release risk) and implement dry-contact / low-bias-voltage sensing in the dock to prevent electrolytic galvanic corrosion when damp. |

## 7. Engineering proposals and bench tests

Design proposals and Gate 5 bench verification status as of 31 December 2026.

- [ ] [Proposal / Safety Gate] Enforce hard MPO ceiling (<=111 dB SPL general / <=117 dB SPL with input-controlled compression) in ADAU1787 firmware and verify OSPL90 on an IEC 60318-4 (711) or 2 cm³ coupler before any human ear testing. (Pillar 1: Acoustic Safety)
- [ ] [Proposal / App] Add the 8 FDA 21 CFR 800.30(c) clinical red-flag screening questions + age >=18 gate and non-medical research disclaimer acknowledgement to app.solisona.com before unlocking fitting controls. (Pillar 1: Clinical & Legal Mitigation)
- [ ] [Proposal / Bench Test] Measure EIN with downward expansion disabled (target <=32 dBA), THD+N at 500 Hz (70 & 100 dB SPL, target <=5%), end-to-end latency (target <5 ms), and bandwidth/smoothness (250 Hz-5 kHz, <=12 dB peak). (Pillar 1: Electroacoustic Verification)
- [ ] [Proposal / Power] Bench-measure Rev A.4 ADAU1787 + nRF5340 currents across all 4 modes at 1.8 V / 0.9 V and run a zinc-air end-of-life (1.1 V) BLE TX burst oscilloscope test to size bulk holdup capacitance (100-220 µF). (Pillar 2: Power & Pulse Sag)
- [ ] [Proposal / Firmware] Configure Bosch BMI270 to accelerometer-only low-power mode (~30 µA) with gyroscope suspended during normal wear, saving ~1.18 mW continuously. (Pillar 2: Runtime Optimisation)
- [ ] [Proposal / Mechanical] Specify ISO 10993-5/-10/-23 biocompatible shell resin (e.g. Formlabs BioMed) or vapour-smoothed PA12, qualify a PFAS-free replaceable mic membrane, and apply selective reworkable conformal coating masking J1/J2/AE1. (Pillar 2: Biocompatibility & Sealing)

## 8. References

1. **FDA OTC.** 21 CFR § 800.30 — Over-the-counter hearing aid controls (eCFR). <https://www.ecfr.gov/current/title-21/chapter-I/subchapter-H/part-800/subpart-B/section-800.30>
2. **SAHPRA.** SAHPRA Guideline for Classification of Medical Devices and IVDs (SAHPGL-MD-04 v4) & Act 101 of 1965 s.22C. <https://www.sahpra.org.za/document/guideline-for-classification-of-medical-devices-and-ivds/>
3. **ICASA.** ICASA Equipment Type Approval Regulations (South Africa, 2.4 GHz ISM/SRD). <https://www.icasa.org.za/>
4. **EU MDR.** Regulation (EU) 2017/745 (MDR) & Johner Institute: Open-Source Software/Hardware as a Medical Device. <https://eur-lex.europa.eu/legal-content/EN/TXT/?uri=CELEX:02017R0745-20230320> <https://blog.johner-institute.com/regulatory-affairs/open-source-software-as-a-medical-device/>
5. **Standards.** ANSI/CTA-2051:2017, ANSI/ASA S3.22-2014 (R2020), IEC 60118-0:2022, IEC 60601-1 (Ed 3.2), ISO 10993-5/-10/-23, IEC 62133-2. <https://webstore.ansi.org/preview-pages/ANSI/preview_ANSI+CTA-2051-2017.pdf> <https://standards.iteh.ai/>
6. **Datasheets.** Analog Devices ADAU1787 Rev. A; Nordic nRF5340 Product Specification; Infineon IM73A135V01 v1.20; Knowles RAB-32257-000; Bosch BMI270; TI TPS61099 / TPS62840-41 / TPS7A20. <https://www.analog.com/media/en/technical-documentation/data-sheets/adau1787.pdf> <https://docs.nordicsemi.com/bundle/ps_nrf5340/page/chapters/current_consumption/doc/current_consumption.html>
7. **Batteries.** Varta CoinPower CP1254 A4; Varta PowerOne p13 & p675 EVOLUTION; Rayovac Premium Size 13 (PR48). Verified from official manufacturer datasheets in Solisona Rev A.4 datasheet pack.
8. **Reliability.** Yadav et al. (2023) Corrosion failure analysis of hearing aid devices from different markets, Materials and Corrosion. <https://doi.org/10.1002/maco.202213420>
9. **Reliability.** Hall & Croutch (2010) A Field Study on the Effect of Relative Humidity on Hearing Aid Receivers, The Hearing Review. <https://hearingreview.com/hearing-products/accessories/components/a-field-study-on-the-effect-of-relative-humidity-on-hearing-aid-receivers>
10. **EU batteries.** EU Battery Regulation (EU) 2023/1542.
11. **Solisona hardware.** Solisona Rev A.4 BOM and official component datasheets. See the [datasheet index](datasheets-index.md).
