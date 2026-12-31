# Solisona Rev A.4: acoustic bench verification, BLE LE Audio / HAP and biocompatible ergonomics

Related documents: [SAFETY.md](../SAFETY.md), [standards, power and reliability](standards-power-reliability.md), [BLE GATT specification](ble-gatt-spec.md), and [CAD](../cad/README.md).

## Contents

- [1. Overview of Solisona Rev A.4](#1-overview-of-solisona-rev-a4)
- [2. Coupler physics: IEC 60318-5 vs IEC 60318-4](#2-coupler-physics-iec-60318-5-vs-iec-60318-4)
- [3. Maker bench rig and acoustic test procedures](#3-maker-bench-rig-and-acoustic-test-procedures)
- [4. Pre-ear safety gate checklist](#4-pre-ear-safety-gate-checklist)
- [5. Bluetooth hearing protocols and platform support in 2026](#5-bluetooth-hearing-protocols-and-platform-support-in-2026)
- [6. nRF5340 LE Audio and HAP firmware with ADAU1787 mixing](#6-nrf5340-le-audio-and-hap-firmware-with-adau1787-mixing)
- [7. Pinna anthropometry and BTE/RIC ergonomics](#7-pinna-anthropometry-and-bteric-ergonomics)
- [8. Biocompatible 3D-printed shells and coatings (ISO 10993)](#8-biocompatible-3d-printed-shells-and-coatings-iso-10993)
- [9. Domes, wax guards and repairable RIC hardware](#9-domes-wax-guards-and-repairable-ric-hardware)
- [10. Open bring-up gaps](#10-open-bring-up-gaps)
- [11. References](#11-references)

## 1. Overview of Solisona Rev A.4

This report closes the final three hardware-adjacent engineering tracks for Solisona Rev A.4 (AGPL-3.0-or-later): low-cost acoustic bench metrology before any prototype touches a human ear, 2026 Bluetooth LE Audio / Hearing Access Profile (HAP) reality on the dual-core nRF5340-QKAA, and skin-safe behind-the-ear (BTE/RIC) ergonomics, ISO 10993 shell manufacturing, and replaceable acoustic consumables. Every recommendation is aligned directly to the current repository state: the 6-layer HDI main PCB (24.0 × 11.0 × 0.8 mm, 85.2% routed), ADAU1787BCBZRL DSP/codec, dual end-fire IM73A135V01 MEMS mics (11.00 mm spacing at 52°), Knowles RAB-32257-000 48 Ω balanced-armature receiver, TE 2336713-2 hot-swappable battery sleds, and the Rev A.3 sealed shell.

| Metric | Value | Notes |
| --- | --- | --- |
| Adult HA-1 RECD (1–6 kHz) | +6.3 to +13.7 dB | Why 2 cm³ caps read higher on 711 / eardrum |
| Solisona Hard MPO Ceiling | ≤ 110.0 dB SPL | Calibrated on IEC 711; stricter than FDA 2 cm³ |
| Live ADAU1787 Mic Path | < 5 ms | Decoupled from 20–40 ms BLE LC3 audio |
| Rev A.4 End-Fire Mic Pitch | 11.00 mm | IM73A135V01 pair along 52° upper spine |

## 2. Coupler physics: IEC 60318-5 vs IEC 60318-4

Regulatory spec sheets use 2 cm³ rigid cavities, while Solisona's safety gate relies on an occluded-ear simulator.

Hearing-aid electroacoustic testing uses two fundamentally different acoustic loads. The IEC 60318-5 (ANSI S3.7) 2 cm³ coupler (HA-1 for direct/custom/RIC-with-putty coupling; HA-2 with an 18 mm × 3 mm bore + earhook tubing for BTEs) is a simple rigid cylindrical cavity. It is intentionally NOT a model of human eardrum acoustic impedance; rather, it is a reproducible inter-comparison standard mandated by ANSI/ASA S3.22-2014 (R2020), IEC 60118-0:2024, and FDA 21 CFR 800.30 OTC hearing-aid limits (111 dB SPL OSPL90 ceiling, or 117 dB SPL with input-controlled compression).

By contrast, the IEC 60318-4 (historically IEC 60711 / "711") occluded-ear simulator uses a primary cavity coupled to branched auxiliary volumes via calibrated acoustic flow resistors to mimic the complex acoustic transfer impedance of an average adult occluded ear canal and tympanic membrane from 100 Hz to 10 kHz. Because an average adult residual ear-canal volume (~0.8–1.2 cm³) is significantly smaller and more reactive at high frequencies than a rigid 2 cm³ cavity, the exact same hearing aid produces substantially higher SPL at the eardrum (and inside a 711 simulator) than it does in a 2 cm³ coupler—quantified by the Real-Ear-to-Coupler Difference (RECD).

| Frequency | HA-1 (2 cm³) Adult RECD (+dB) | HA-2 (2 cm³) Adult RECD (+dB) |
| --- | --- | --- |
| 250 Hz | +2.2 | +2.3 |
| 500 Hz | +4.6 | +4.5 |
| 750 Hz | +4.3 | +3.9 |
| 1 kHz | +6.3 | +5.2 |
| 1.5 kHz | +7.7 | +4.9 |
| 2 kHz | +8.8 | +4.8 |
| 3 kHz | +11.2 | +8.9 |
| 4 kHz | +13.1 | +10.9 |
| 6 kHz | +13.7 | +9.1 |

> **Critical safety implication for Solisona Rev A.4.** Using published DSL average adult RECD values (> 60 months, Bagatto et al., Trends in Amplification, PMC4168927), an HA-1 2 cm³ measurement under-reports real-ear / 711 eardrum SPL by +6.3 dB at 1 kHz, +8.8 dB at 2 kHz, +13.1 dB at 4 kHz, and +13.7 dB at 6 kHz. Therefore, a hearing aid capped at the FDA OTC 111 dB SPL 2 cm³ limit can deliver ~122–125 dB SPL at the adult eardrum at 3–6 kHz. Solisona's firmware hard-cap (110.0 dB SPL calibrated on an IEC 711 coupler in [`SAFETY.md`](../SAFETY.md)) is therefore far more conservative at the eardrum—provided the 711 coupler's sensitivity is actually calibrated against a known 94 dB / 114 dB SPL pistonphone or reference calibrator.

| Parameter | IEC 60318-5 (2 cm³ HA-1 / HA-2) | IEC 60318-4 (711 Occluded-Ear Simulator) |
| --- | --- | --- |
| Acoustic model | Rigid 2.0 cm³ cylindrical cavity (compliance only) | Branched cavities + resistive damping matching adult ear-canal impedance |
| Valid bandwidth | 100 Hz – 4 kHz (unreliable > 5 kHz due to standing waves) | 100 Hz – 10 kHz (half-wave longitudinal resonance near ~8–13.5 kHz depending on insertion depth) |
| Primary standards | ANSI/ASA S3.22, IEC 60118-0, FDA 21 CFR 800.30 | RECD estimation, perceptual frequency response, eardrum MPO safety check |
| SPL reading vs real adult ear | Reads 4–14 dB LOWER than eardrum across 500 Hz – 6 kHz | Closely tracks average adult eardrum SPL up to ~8 kHz |
| Role in Solisona | Regulatory spec-sheet comparison (OSPL90, HFA-FOG, EIN, THD) | Pre-ear safety gate (MPO ≤ 110 dB SPL) & NAL-NL2 target verification |

## 3. Maker bench rig and acoustic test procedures

A sub-R5,000 (~$250) verification bench can be built around Solisona's existing BOM (IEC 711 clone + Behringer UMC22 + REW).

Solisona's [`docs/bom-sa.md`](bom-sa.md) and [`SAFETY.md`](../SAFETY.md) already specify a clone IEC 711 coupler, a Behringer UMC22 USB audio interface, and Room EQ Wizard (REW). Clinical test boxes (Audioscan Verifit2, Otometrics Aurical HIT) cost $10,000+ primarily for traceable calibration, automated ANSI S3.22 sequences, and built-in acoustic isolation chambers. A maker rig can verify safety ceilings and gross defects reliably if three systematic error sources are controlled: (1) absolute SPL calibration using a 94 dB / 114 dB 1 kHz acoustic calibrator (never trust unverified clone sensitivity files), (2) the ~8 kHz half-wave insertion resonance on clone 711 tubes (align insertion depth so the resonance sits at 8 kHz and treat > 7–8 kHz peaks as coupler artifacts unless verified), and (3) ambient room noise, which will mask Equivalent Input Noise (EIN ≤ 32 dBA) unless the aid is measured inside a DIY heavy-walled acoustic isolation box.

```mermaid
flowchart LR
    pc["PC (REW / Python)<br/>Swept-sine, dual-FFT, ANSI S3.22 scripts"]
    iface["USB Audio Interface<br/>Behringer UMC22 (24-bit, 48 kHz, phantom/plug-in power)"]
    spk["Reference Speaker + Ref Mic<br/>Flat near-field driver inside DIY MDF isolation box"]
    dut["Solisona Rev A.4 (DUT)<br/>IM73A135 mics → ADAU1787 → RAB-32257-000"]
    coupler["Calibrated Coupler<br/>IEC 711 clone (MPO/target) OR 3D-printed HA-1 2 cm³ (ANSI)"]
    pc --> |"Line Out"| iface
    iface --> |"50 / 60 / 90 dB SPL"| spk
    spk --> |"Acoustic field (calibrated)"| dut
    dut --> |"Blu-Tack / putty seal"| coupler
    coupler --> |"Mic In (94 dB cal)"| iface
    iface -.-> |"Capture + Loopback ref"| pc
```

| Test Rig Tier | Approx. Cost | Absolute SPL Accuracy | EIN Floor Capability | Best Use Case |
| --- | --- | --- | --- | --- |
| Clone IEC 711 + UMC22 + REW (no calibrator) | ~$120 | ±4 to ±8 dB (unreliable for MPO) | Poor in open room (> 40 dBA) | Relative curve shaping only — NOT safe for MPO sign-off |
| Clone 711 + 3D-printed HA-1 2 cm³ + 94/114 dB Calibrator + DIY Isolation Box | ~$250–$350 | ±1.5 to ±2.5 dB (100 Hz – 6 kHz) | ~24–28 dBA inside 18 mm MDF + mineral-wool box | Solisona pre-ear safety gate & maker ANSI S3.22 screening |
| Clinical Test Box (Audioscan Verifit2 / Aurical HIT) | $10,000+ | ±0.5 to ±1.0 dB (NIST/IEC traceable) | < 20 dBA integrated chamber | Formal compliance audit, clinic cross-check of maker rig |

> **DIY Acoustic Isolation Box for EIN ≤ 32 dBA.** Measuring EIN requires the ambient noise inside the test chamber to be at least 10 dB below the hearing aid's own self-noise (so < 22 dBA for a 32 dBA target). Build a sealed 18 mm MDF box (~350 × 350 × 350 mm), decouple it on neoprene feet, line the interior with 50 mm high-density mineral wool or melamine acoustic foam, route cables through putty-sealed glands, and seal the lid with closed-cell EPDM weatherstripping. Always run a "DUT-off" noise-floor capture first to prove the chamber + UMC22 preamp floor is at least 6–10 dB below the DUT-on reading.

### Test procedures

#### 1. Absolute Coupler Calibration (Mandatory First Step)

Couple a 94 dB or 114 dB SPL 1 kHz acoustic calibrator to the coupler mic (via a 3D-printed snug adapter if using a 711 clone) and enter the exact dBFS-to-dB SPL offset in REW and via Solisona's `CAL_SET` command. Verify linearity at both 94 dB and 114 dB.

#### 2. OSPL90 & Hard MPO Ceiling (ANSI S3.22 §6.1 / 6.2)

Seal the Knowles RAB-32257-000 spout to the coupler with Blu-Tack (zero air leaks). Set gain to full-on, present a 90 dB SPL swept sine (200 Hz – 8 kHz), and record peak OSPL90 and HFA-OSPL90 (average of 1000, 1600, 2500 Hz). Confirm peak stays ≤ 110.0 dB SPL on 711 (and ≤ 111 dB SPL on 2 cm³ without input-controlled compression).

#### 3. HFA-FOG & Reference Test Gain (RTG)

Present a 50 dB SPL sweep at full-on gain to obtain HFA-FOG (gain at 1000, 1600, 2500 Hz). Then lower gain until a 60 dB SPL input produces HFA output equal to (HFA-OSPL90 − 17 dB); this is the Reference Test Setting (RTS) used for EIN and THD.

#### 4. Equivalent Input Noise — EIN (EXPANSION MUST BE OFF!)

At RTS, disable Solisona's low-level expansion (< 35–40 dB SPL) and noise reduction—otherwise expansion artificially hides preamp/mic self-noise and invalidates the ANSI S3.22 test. Turn off the stimulus speaker inside the isolation box, measure total coupler output noise L₂ (dB SPL), and compute EIN = L₂ − (HFA output at 60 dB − 60). Target ≤ 32 dBA (FDA OTC cap).

#### 5. Total Harmonic Distortion (THD) & Attack/Release Times

At RTS, present pure tones at 500 Hz (70 dB SPL), 800 Hz (70 dB SPL), and 1600 Hz (65 dB SPL); verify THD < 3% (FDA OTC limit < 5%). For WDRC attack/release (ANSI S3.22 §6.12), step a 2 kHz tone from 55 dB to 90 dB SPL and back; measure time to settle within ±3 dB (attack) and ±4 dB (release) of steady state.

#### 6. End-to-End Group Delay (Open-Fit Comb-Filter Check)

Use REW's dual-channel impulse response (electrical loopback on UMC22 Channel 2 as timing reference; coupler mic on Channel 1). Subtract the known acoustic propagation delay (~0.29 ms per 10 cm speaker-to-mic distance). Confirm total ADAU1787 DSP + ADC/DAC latency stays < 5 ms for open-dome wearability.

## 4. Pre-ear safety gate checklist

Recorded gate status as of Rev A.4 pre-fab bench bring-up (all items must pass before any Rev A.4 unit is placed in a human ear).

- [ ] 94 dB / 114 dB 1 kHz coupler calibration verified and logged via `CAL_SET` (Blocks ARM)
- [ ] OSPL90 peak ≤ 110.0 dB SPL on calibrated IEC 711 coupler across 200 Hz – 8 kHz (full-on gain) (Hard safety ceiling)
- [ ] Streamed BLE LC3 + live mic mixed sum hard-capped by ADAU1787 brick-wall MPO limiter ([ADR-003](decisions/0003-binaural-le-audio-and-raw-recording.md) / [`SAFETY.md`](../SAFETY.md))
- [ ] Power-on / reset / `DSP_PD_N` fault state verified muted (no turn-on pop > 85 dB SPL) (SafeMute check)
- [ ] EIN ≤ 32 dBA measured at RTS with low-level expansion OFF inside isolation box (FDA OTC / ANSI S3.22)
- [ ] THD < 3% at 500 Hz (70 dB), 800 Hz (70 dB), 1600 Hz (65 dB) on 48 Ω RAB-32257-000 (BTL drive headroom)
- [ ] Live mic-to-receiver group delay < 5.0 ms (open-dome comb-filtering threshold) (ADAU1787 path)
- [ ] Thermal soak: enclosure skin-contact surface < 41 °C during 30 min BLE streaming + DSP (IEC 60601-1 skin limit)

## 5. Bluetooth hearing protocols and platform support in 2026

Verified 2025–2026 OS support across Android, iOS, and Windows 11, plus open-source licensing barriers.

Choosing the right wireless stack for an AGPL-3.0 open-source hearing aid is governed as much by licensing as by silicon. Apple's Made for iPhone (MFi) hearing-aid protocol remains proprietary, requiring commercial MFi programme enrolment, strict NDAs, and Apple certification—making it legally and practically incompatible with an open-source AGPL-3.0 hardware/firmware project. Crucially, primary-source verification as of late 2026 (October–November 2026, through iOS 26 and iOS 27.2.1) confirms that Apple still documents ZERO native Bluetooth LE Audio, HAP, or Auracast support on iPhone or iPad—Apple's documented iOS hearing tracks remain exclusively MFi (104 manufacturers) and AirPods Pro 2/3 hearing features.

By contrast, Bluetooth SIG's open Hearing Access Profile (HAP v1.0.1) and Hearing Access Service (HAS v1.0) over LE Audio (LC3, CIS unicast, BIS Auracast) have reached mainstream native OS support across Android 15/16 (Google Pixel 8/9+ and Samsung Galaxy S23–S25+ One UI 7, with Android 16 adding native ambient-volume sliders and phone-mic switching for HAP devices) and Windows 11 24H2+ (native preset and ambient-volume controls in Settings and Quick Settings). Android's older ASHA (Audio Streaming for Hearing Aids) protocol—an open Google GATT spec over L2CAP CoC using G.722—remains useful only as a fallback for older Android phones lacking LE Audio radios, though it is unidirectional (no hands-free call microphone return) and is steadily being superseded by HAP/LE Audio.

| Protocol | Audio Codec & Transport | 2026 OS Support (Verified) | Two-Way Calls & Auracast | AGPL-3.0 Open-Source Viability |
| --- | --- | --- | --- | --- |
| Bluetooth LE Audio + HAP v1.0.1 / HAS + TMAP | LC3 over Isochronous Channels (CIS unicast / BIS broadcast) | Android 13–16 (Pixel 8+, Galaxy S23+/One UI 7+); Windows 11 24H2+; iOS/iPadOS 26–27: NOT supported natively as of Nov 2026 | Yes (bidirectional calls + Auracast BIS) | Primary choice — open Bluetooth SIG spec, native Zephyr/NCS |
| Android ASHA (Audio Streaming for Hearing Aids) | G.722 (16 kHz) over BLE L2CAP CoC | Broad Android 10–16 support (legacy fallback); not supported on iOS or Windows | No (unidirectional audio only; phone mic used for calls) | Permitted (open AOSP spec), optional legacy fallback |
| Apple MFi Hearing Aids | Proprietary BLE / Apple-private streaming | iPhone / iPad / Mac / Vision Pro (iOS 15.2+ bidirectional on iPhone 11+) | Yes (bidirectional on iPhone 11+) | Blocked — requires Apple MFi commercial licence & NDA |

> **iOS user strategy for Solisona in 2026.** Because iOS 27 still lacks native LE Audio / HAP and MFi is closed to AGPL-3.0 projects, Solisona should NOT waste engineering effort chasing MFi. Instead: (1) use standard BLE GATT ([`solisona_gatt_service.c`](../firmware/nrf5340-wearable/src/solisona_gatt_service.c), Web Bluetooth / native companion app) for full fitting, preset, and acclimatisation control on both iOS and Android, and (2) target Android 15/16 and Windows 11 24H2+ for native HAP/TMAP/Auracast audio streaming—while iPhone users can optionally use a USB-C LE Audio / Auracast dongle if they need direct streaming before Apple adopts LE Audio.

## 6. nRF5340 LE Audio and HAP firmware with ADAU1787 mixing

Keeping live hearing-aid mics below 5 ms while mixing 20–40 ms BLE LC3 audio cleanly on Solisona Rev A.4.

Solisona Rev A.4 pairs the dual-core Nordic nRF5340-QKAA with the Analog Devices ADAU1787BCBZRL over a bidirectional I²S bus (SDATAO_0, SDATAI_0, BCLK_0, FSYNC_0) plus I²C control (0x28). In Nordic's nRF Connect SDK (NCS, Zephyr-based, sysbuild multi-image architecture), the 64 MHz network core (cpunet, ipc_radio) runs Nordic's SoftDevice Controller handling BLE 5.3+ 2M PHY and Isochronous Channels (CIS unicast for TMAP/HAP phone audio and BIS broadcast sink for Auracast), while the 128 MHz application core (cpuapp) runs Zephyr's Bluetooth Audio stack (BAP, CAP, CSIP, HAS, VCP) and the software LC3 decoder/encoder.

A critical psychoacoustic distinction: LC3's 7.5 ms or 10 ms frame interval is NOT end-to-end latency. Codec framing and look-ahead alone add ~11.5 ms (7.5 ms frames) or ~12.5 ms (10 ms frames), and once BLE ISO transport intervals, retransmission windows, jitter buffering, and presentation delay are included, real-world phone-to-ear LE Audio latency sits around 20–40 ms (acceptable for music and phone calls, fatal for open-fit live hearing-aid amplification). Solisona's dual-chip split solves this cleanly: the live IM73A135V01 microphone path stays 100% inside the ADAU1787 (< 5 ms), while the nRF5340 decodes LC3 to PCM and feeds it asynchronously via I²S into a dedicated ADAU1787 mixer node BEFORE the final prescription EQ and brick-wall MPO limiter.

```mermaid
flowchart LR
    cpunet["nRF5340 cpunet (64 MHz)<br/>SoftDevice Controller: BLE 2M PHY, CIS (TMAP) + BIS (Auracast)"]
    cpuapp["nRF5340 cpuapp (128 MHz)<br/>Zephyr HAP/HAS, CSIP (L/R sync), LC3 (16/24/48 kHz, 10 ms)"]
    mics["2× IM73A135V01 Mics<br/>AIN0–AIN3 differential, 11 mm end-fire array"]
    dsp["ADAU1787 Fast DSP<br/>Live path (#60; 5 ms): HPF → Beamformer → WDRC → Expansion"]
    mix["ADAU1787 Mixer + Hard MPO<br/>Live Mic + I²S BLE PCM → Prescription EQ → Brick-Wall Limiter"]
    ric["Knowles RAB-32257-000<br/>48 Ω BTL HPOUTP0/N0 via 22 Ω + 600 Ω FB"]
    cpunet --> |"HCI IPC (ISO)"| cpuapp
    cpuapp --> |"I²S PCM (20–40 ms)"| mix
    cpuapp -.-> |"I²C 0x28 (HAS presets)"| dsp
    mics --> |"Live audio"| dsp
    dsp --> |"#60; 5 ms live path"| mix
    mix --> |"Capped ≤ 110 dB SPL"| ric
```

| nRF5340 / NCS Design Choice | Recommended Rev A.4 Configuration | Rationale & Power / Latency Impact |
| --- | --- | --- |
| LC3 frame interval & sample rate | 10 ms frames; 16/24 kHz for calls (HAP/TMAP), 48 kHz for media | 10 ms halves packet rate vs 7.5 ms, cutting radio wakeups and LC3 CPU load; 10 ms is mandatory in HAP v1.0.1 |
| Binaural L/R coordination | CSIP Set Member (set size 2, rank 1=L, rank 2=R) + per-pair SIRK | Already scaffolded in [`firmware/nrf5340-wearable/src/hap_binaural.c`](../firmware/nrf5340-wearable/src/hap_binaural.c); replaces placeholder SIRK before release |
| Preset & volume control | HAS (4 presets: Quiet, Restaurant, Music, Calls/Stream) + VCP/AICS | Maps directly to Android 16 & Windows 11 24H2 native hearing-device UI; cpuapp writes ADAU1787 safeload RAM over I²C |
| Clocking & sample-rate sync | ADAU1787 I²S master from 24.576 MHz XTAL (Y1); nRF5340 I²S slave + audio PLL / drift compensation | Prevents audible clicks/buffer slips between BLE ISO timing and ADAU1787 24.576 MHz crystal without adding live-path delay |
| Streaming power budget & gap | Baseline [`power-budget.md`](power-budget.md) budgets ~18 mW (~10 mA @ 1.8 V) for nRF5340 active streaming (~49 mW total) | EXPLICIT GAP: Exact nRF5340 LC3 + CIS/BIS current draw depends on 16 vs 48 kHz, DCDC config, and TX power (cap at 0 dBm for zinc-air); must be profiled with Nordic PPK2 on Rev A.4 bring-up |

## 7. Pinna anthropometry and BTE/RIC ergonomics

The behind-the-ear sulcus envelope must allow all-day comfort alongside eyeglasses and accurate dual-mic beamforming.

A behind-the-ear hearing aid sits inside the retroauricular (postauricular) sulcus—a tight anatomical groove shared by eyeglasses temples and surgical mask loops. Adult ear anthropometry studies report mean adult pinna height around 60–65 mm (wide population spread ~52–74 mm) and an auriculocephalic (ear-to-head) projection angle typically between 20° and 35°. If a BTE housing is too thick laterally or lacks a smooth medial (-X) contour, it either pushes the pinna outward (causing cartilage tenderness within 2–3 hours) or collides with eyeglass temples, generating constant mechanical scraping noise right next to the microphones.

| Ergonomic Factor | Target / Clinical Guideline | Solisona Rev A.3 / A.4 Alignment & Action |
| --- | --- | --- |
| Total on-ear mass (with battery) | < 3.0–5.0 g per ear; centre of gravity low in the sulcus | Keep battery sled at inferior end (-Z) so the lower mass counterbalances the anterior RIC wire and prevents forward tipping |
| Medial (-X) skin contour & width | Continuous curved saddle with ≥ 2.0 mm edge fillets; slim superior neck for glasses temples | [`cad/params.scad`](../cad/params.scad) already specifies `inner_fillet = 2.1 mm` and 11.0 mm PCB width; verify superior nose thickness (≤ 6.5–7.5 mm) with 4–6 mm eyeglass temples |
| Eyeglasses temple clearance | Keep superior-anterior arch narrow and smooth; route RIC cable medial to the temple arm | Print fit-check shells in 3–5 min test segments and wear with both thin wire and thick acetate frames for 2+ hours |
| RIC wire / thin-tube routing | Pre-formed 90°–110° anterior bend clearing the crus of helix; soft strain relief, zero tragus pressure | Size RIC wire length in 3–4 standard lengths (typically 0/1/2/3, ~35–55 mm) so the cable hugs the concha wall without buckling |
| Dual-mic end-fire spacing & axis | 10–12 mm port spacing aligned horizontally (~0° to head plane) when worn for optimal front-rear null | VERIFY ON-EAR ANGLE: [`cad/params.scad`](../cad/params.scad) sets `mic_spacing = 11.0 mm` at `mic_angle = 52°` along the spine. Confirm that when seated behind the pinna, the vector between MK1 and MK2 lies within ±15° of horizontal so the cardioid/hypercardioid null aims rearward rather than downward |

## 8. Biocompatible 3D-printed shells and coatings (ISO 10993)

Standard hobby SLA resin and uncoated FDM filaments can cause contact dermatitis; open-source builders need materials suitable for daily skin contact.

A hearing-aid enclosure sits against warm, sweaty, mildly acidic skin (pH ~4.5–5.5) for 10–16 hours every day—classified under ISO 10993-1 as prolonged-to-permanent intact surface skin contact (> 24 h to > 30 days), requiring at minimum ISO 10993-5 (cytotoxicity), ISO 10993-10 (skin sensitisation), and ISO 10993-23 (skin irritation). Standard consumer hobby SLA/MSLA photopolymers contain uncured acrylate/methacrylate monomers and photoinitiators (e.g., TPO) that leach into sweat and trigger allergic contact dermatitis. Even certified medical photopolymers lose their biocompatibility certificate if washed or UV post-cured outside the manufacturer's exact Instructions for Use (IFU)—especially with oxygen inhibition leaving a tacky monomer skin unless cured under nitrogen or glycerine immersion.

| Material / Process | Biocompatibility Standards | Key Mechanical / Sweat Properties | Maker / Small-Batch Caveats & IFU Requirements |
| --- | --- | --- | --- |
| Formlabs BioMed Clear / Black / White (SLA) | ISO 10993-5, -10, -23; USP Class VI (Clear also ISO 18562) | Rigid, non-brittle, smooth low-porosity surface; sweat-resistant and sterilisable | Requires dedicated medical resin tank/wash bath (no cross-contamination with hobby resin) + exact IPA wash & heated Form Cure cycle per IFU |
| DETAX Freeprint shell / Dreve FotoTec SLA (405 nm DLP/SLA) | ISO 10993-5, -10 (purpose-built Class IIa audiological shell resins) | High Shore D (~82D), UV-stable, engineered specifically for hearing-aid shells & earmoulds | Industry gold standard for hearing aids; requires validated UV post-cure (often N₂ atmosphere or glycerine bath) + medical lacquer |
| SLS / MJF PA12 Nylon (biocompatible grade, e.g., PA2200 / HP PA12) | ISO 10993-5, -10 (material-level; verify service-bureau certification) | Tough, lightweight, no supports, low skin-allergy risk, good screw thread retention (M1.4 Torx) | MUST be vapour-smoothed (chemical smoothing) or sealed—raw SLS PA12 is porous and traps sweat, salt, and bacteria |
| Medical Barrier Coatings (Dreve Fotoplast Lack / Parylene-C) | ISO 10993 biocompatible surface barrier | Parylene-C provides pinhole-free 5–25 µm conformal moisture + skin barrier; UV lacquer seals micro-pores | Parylene-C requires outsourced vacuum vapour deposition (great for small batches); UV lacquer is bench-friendly for SLA shells |
| Hobby PLA / PETG (FDM) & Consumer SLA Resins | NOT certified for prolonged skin contact | FDM layer lines harbour biofilm/sweat; consumer SLA leaches sensitising monomers | Bench fit-checks and mechanical mockups ONLY (< 15 min) — never for daily wear |

## 9. Domes, wax guards and repairable RIC hardware

Keeping Solisona 100% repairable with globally stocked audiology consumables instead of proprietary lock-in.

Consumables—silicone domes, cerumen wax guards, and receiver cables—account for the majority of real-world hearing-aid maintenance. Because Solisona Rev A.4 uses a standard Knowles RAB-32257-000 balanced-armature receiver (48 Ω, top-port, 5.28 × 2.96 × 2.58 mm), builders should design the receiver boot/nozzle adapter around widely available hearing-aid consumables rather than bespoke 3D-printed ear tips.

| Accessory Category | Standard Options & Ecosystem | Mechanical / Acoustic Fit Notes for Solisona |
| --- | --- | --- |
| Silicone Ear Domes (Open, Tulip, Closed, Power Double) | Standard RIC receiver domes (e.g., Widex, Oticon miniFit, Phonak Smokey, or generic 1.35–1.5 mm / 2.0 mm barb domes) | Start mild-to-moderate users with Open domes to eliminate the 20–30 dB low-frequency occlusion effect; move to Tulip/Closed only if feedback limits high-frequency gain. Verify dome retention force (> 5 N pull test) so domes never detach inside the ear canal. |
| Replaceable Wax Guards (Cerumen Filters) | Knowles / Phonak CeruShield / CeruStop, Oticon ProWax miniFit, Widex NanoCare, Starkey Hear Clear | Wax guards are NOT universal—each system requires a matching nozzle counterbore diameter and thread/press-fit geometry (typically ~1.3–2.0 mm). Pick ONE widely available standard (e.g., CeruStop / ProWax miniFit) and mould or machine the RIC receiver boot tip to accept it natively. |
| RIC Receiver Boot & Spout Interface | Knowles RAB-32257-000 (bare BA capsule) → custom moulded silicone boot or commercial pre-terminated RIC assembly | EXPLICIT GAP: The RAB-32257-000 is a bare balanced-armature transducer (not a pre-terminated commercial RIC module). Verify its exact port OD from the Knowles mechanical outline drawing before designing a snap-on nozzle adapter that holds both a standard wax guard and a retention-tested silicone dome. |
| RIC Cable & Detachable Micro-Connector | Commercial Knowles/Sonion RIC mini-connectors (proprietary tooling) vs repairable 2-pin micro-connectors (e.g., MMCX / 0.78 mm 2-pin IEM or JST/Molex pico-blade with O-ring) | True proprietary RIC connectors are hard for DIY builders to source in low volume. For Rev A.4 repairability, a ruggedised 2-pin micro-connector or silicone-grommeted strain-relieved solder-pad dock (matching J2.1/J2.2) keeps cable replacement tool-free or 5-minute serviceable while preserving sweat sealing. |

- Ear-canal detachment safety: Every custom receiver nozzle/dome interface MUST pass a mechanical pull-off test (domes seated on a barbed lip with mechanical undercut) so a dome cannot stay behind in the ear canal on removal.
- South African sourcing note: Standard Oticon ProWax miniFit, Phonak CeruStop, and Widex NanoCare wax-guard packs and domes are readily stocked by local South African audiology clinics and online suppliers, avoiding international courier delays for routine maintenance.

## 10. Open bring-up gaps

- LC3 power profiling: the exact nRF5340 LC3 current draw for CIS unicast and BIS broadcast depends on 16 vs 48 kHz operation, DCDC configuration, and TX power (cap at 0 dBm for zinc-air). Measure it with Nordic PPK2 during Rev A.4 bring-up. See [nRF5340 LE Audio and HAP firmware](#6-nrf5340-le-audio-and-hap-firmware-with-adau1787-mixing).
- Receiver port and nozzle adapter: the Knowles RAB-32257-000 is a bare balanced-armature transducer. Verify its exact port outer diameter (OD) from the Knowles mechanical outline drawing before designing a snap-on nozzle adapter that holds both a standard wax guard and a retention-tested silicone dome. Dome retention must pass a > 5 N pull test. See [domes, wax guards and repairable RIC hardware](#9-domes-wax-guards-and-repairable-ric-hardware).

## 11. References

1. Bagatto et al. / DSL — Average Adult & Paediatric RECD Values (HA-1 & HA-2 2 cm³ Couplers). Trends in Amplification (PMC4168927). <https://pmc.ncbi.nlm.nih.gov/articles/PMC4168927/table/table1-108471380100500202/>
2. ANSI/ASA S3.22-2014 (R2020) — Specification of Hearing Aid Characteristics. ANSI / Acoustical Society of America. <https://webstore.ansi.org/preview-pages/ASA/preview_ANSI+ASA+S3.22-2014+(R2020).pdf>
3. EN IEC 60118-0:2024 — Electroacoustics: Hearing Aids — Measurement of Performance Characteristics. IEC / iTeh Standards. <https://standards.iteh.ai/catalog/standards/clc/7643b018-fdaf-48f9-ad22-e99ef151df6e/en-iec-60118-0-2024>
4. IEC 60318-4 (711) Couplers: Ear Simulator Acoustic Impedance Physics. Headphone Palace (Technical Reference). <https://www.headphonepalace.com/iec-60318-4-coupler-acoustics/>
5. RIC Hearing Aid Coupler Measurements (HA-1, HA-2, 0.4 cc & 711 Comparison). Hearing Health & Technology Matters (Wayne Staab, PhD). <https://hearinghealthmatters.org/waynesworld/2012/ric-hearing-aid-coupler-measurements-2/>
6. Bluetooth SIG — Hearing Access Profile (HAP v1.0.1) & Hearing Access Service (HAS v1.0). Bluetooth SIG Specifications. <https://www.bluetooth.com/specifications/specs/hearing-access-service-1-0/>
7. nRF5340 Audio Overview & Firmware Architecture (nRF Connect SDK 3.3.0). Nordic Semiconductor Docs. <https://docs.nordicsemi.com/bundle/ncs-3.3.0/page/nrf/applications/nrf5340_audio/doc/firmware_architecture.html>
8. iPhone Hearing Aids: What Apple Actually Documents (MFi vs LE Audio, Verified Oct 2026). blafili lab. <https://lab.blafili.com/compatibility/iphone-hearing-aids>
9. Does the iPhone Support Auracast? (iOS 26 / iOS 27 Verification, Nov 2026). 3 Pairs. <https://3pairs.app/stories/iphone-auracast-support/>
10. Android 16 Hearing Aid Upgrades (LE Audio / HAP Ambient Volume & Mic Switching). Android Authority. <https://www.androidauthority.com/android-16-hearing-aids-3520978/>
11. Hearing Aid Audio Support Using Bluetooth LE (ASHA GATT Specification). Android Open Source Project (AOSP). <https://source.android.com/docs/core/connect/bluetooth/asha>
12. Using Hearing Devices with Your Windows 11 PC (LE Audio / HAP 24H2+). Microsoft Support. <https://support.microsoft.com/en-us/windows/using-hearing-devices-with-your-windows-11-pc-fcb566e7-13c3-491a-ad5b-8219b098d647>
13. Using BioMed Clear, Black & White Resins (ISO 10993-5, -10, -23 & USP Class VI). Formlabs Medical. <https://formlabs.com/support/Using-BioMed-Clear-Resin/>
14. Dreve FotoTec Audiology Digital Manufacturing Materials (ISO 10993). Dreve America. <https://dreve-america.com/audiology/products/digital-manufacturing/materials>
15. Knowles Balanced Armature Receivers (RAB Series — RAB-32257-000). Knowles. <https://www.knowles.com/subdepartment/dpt-ba-receivers/subdpt-hearing-instruments-receivers>
16. Hearing Aid Receiver & Wax Guard Compatibility Guide (2026). Hears Hearing & Hearables. <https://hearshearingandhearables.com/receiver-and-wax-guard-compatibility/>
