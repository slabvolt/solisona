# Architecture

This document describes the technical architecture of Solisona: the per-ear wearable, the hearing-aid DSP chain, the power tree, the Stage 1 bench wiring, and the operating modes. The reasons behind the main choices are in the decision records:

- [ADR-001: Two-chip DSP and Bluetooth architecture](decisions/0001-dual-chip-dsp-and-ble-architecture.md)
- [ADR-002: Modular, repairable power and shell](decisions/0002-modular-repairable-power-and-shell.md)
- [ADR-003: Binaural LE Audio and raw audio recording](decisions/0003-binaural-le-audio-and-raw-recording.md)

Parts and prices are in [bom-sa.md](bom-sa.md), and current draw and runtime are in [power-budget.md](power-budget.md).

> **Ear safety.** Nothing in this design may be placed in an ear until the hard output ceiling (MPO) has been measured on an IEC 711 ear simulator and shown to stay below the chosen limit. This is a DIY research project, not a certified medical device.

## Stages

| Stage | Hardware | Purpose |
| --- | --- | --- |
| Phase 0 | PC only | Map the audiogram to NAL-NL2 gain targets and try multi-band compression and EQ through wired earbuds. |
| Stage 1 | Teensy 4.1, Audio Shield Rev D, 4x INMP441, 2x Knowles RAB receivers, IEC 711 coupler, USB audio interface | Develop and measure the DSP chain in C++ on the bench. |
| Stage 1B | Stage 1 plus 2x nRF5340 Audio DK | Test binaural sync, calls, music mixing, and raw PCM transport. |
| Stage 2 | Custom PCB with ADAU1787 and nRF5340 in a modular BTE/RIC shell | Wearable, repairable pair with zinc-air first and a Li-ion sled option. |

## System block diagram (per ear, Stage 2)

```mermaid
flowchart TD
  BAT["Swappable battery module<br/>Zinc-air 1.4 V or Li-ion 3.7 V"] --> PMIC["Boost / buck regulator<br/>1.8 V and 0.9 V rails"]

  MICS["2x MEMS microphones<br/>Front and rear, 10-12 mm apart"] -->|Analog / PDM| DSP["Audio DSP<br/>ADAU1787"]
  DSP -->|Driven output| CONN["Detachable 2-pin<br/>RIC connector"]
  CONN --> RX["Knowles RAB receiver<br/>in ear dome"]

  NRF["Nordic nRF5340<br/>BLE LE Audio SoC"] <-->|"I2C / SPI (EQ, gain, profiles)"| DSP
  NRF <-->|"I2S (music, calls, raw mic PCM)"| DSP

  NRF <-->|"BLE LE Audio (HAP / TMAP)"| PHONE["Phone app<br/>Fitting, calls, music, recording"]
  NRF <-->|"CSIP binaural sync"| OTHER["Other ear<br/>(mirrored unit)"]
```

*Caption: One wearable ear, with the ADAU1787 on the live audio path and the nRF5340 handling Bluetooth, control, and raw audio.*

## DSP signal chain

The chain runs once per ear on every audio frame. The latency target from microphone to receiver is under 6 to 8 ms, inside the roughly 10 ms limit for open and RIC fittings.

In open and vented fittings, direct sound mixes with the delayed processed sound and causes comb-filtering. Stone et al. (2008) found that listeners rated the disturbance "just acceptable" at delays of about 5 ms when their loss started at 2 kHz, and about 6 ms when it started at 1 kHz. A proposed tighter target for open fittings is therefore about 5 ms or less. See [acclimatisation-and-adaptation.md](acclimatisation-and-adaptation.md#2-peripheral-and-psychoacoustic-mechanisms).

```mermaid
flowchart LR
  M["2x MEMS mics<br/>Front and rear"] --> HP["High-pass<br/>~100 Hz"]
  HP --> BF["Dual-mic<br/>beamformer"]
  BF --> FB["4-8 band<br/>filterbank"]
  FB --> WDRC["Per-band WDRC<br/>+ NAL-NL2 gain"]
  WDRC --> AFC["Adaptive feedback<br/>canceller"]
  BT["nRF5340 I2S<br/>Calls and music"] --> MIX["Mixer"]
  AFC --> MIX
  MIX --> MPO["Hard MPO<br/>brick-wall limiter"]
  MPO --> RX["Knowles RAB<br/>receiver"]
  HP -.->|Raw tap| RAW["Raw PCM to nRF5340<br/>or SD card"]
```

*Caption: Hearing-aid DSP chain per ear, ending in the hard MPO limiter that caps output before the receiver.*

1. **High-pass at about 100 Hz.** Removes wind rumble and handling noise before they use up headroom.
2. **Dual-microphone beamformer.** Delays the rear microphone by about 30 to 35 us, which matches a 10 to 12 mm spacing, and subtracts it from the front microphone. The result favours sound from the front and reduces noise from behind.
3. **Filterbank of 4 to 8 bands.** Splits the signal around the standard audiogram frequencies: 250 Hz, 500 Hz, 1 kHz, 2 kHz, 4 kHz, and 6 to 8 kHz.
4. **Per-band WDRC (wide dynamic range compression).** Applies more gain to soft speech, moderate gain to normal speech, and little or no gain to loud sounds, following the NAL-NL2 targets calculated from the audiogram.
5. **Adaptive feedback canceller.** Estimates the sound leaking from the ear canal back to the BTE microphones and subtracts it, which allows more high-frequency gain before whistling starts. The Stage 1 Teensy firmware currently uses an adaptive 2nd-order feedback notch. A full ADAU1787 canceller is still pending.
6. **Mixer.** Adds call or music audio from the nRF5340, shaped to the wearer's hearing curve. The Mic / Stream Blend mixer gives this block three modes: Ambient Only (microphones only, phone audio ignored), Blend (a live 0 to 100% balance, with optional gentle auto-ducking), and Stream Focus (stream only, with a quick gesture back to the room). It follows detected stream audio and returns to the room after a configurable release of 100 to 1000 ms (default 200 ms) with an exponential crossfade, so a notification cannot hold the microphones down for seconds. Attack into a stream is 10 to 500 ms (default 50 ms). Calls, media, and short notifications each have their own rule. The controls are GATT characteristic `0x0007` ([ble-gatt-spec.md](ble-gatt-spec.md)). On the Stage 1 bench this mixer is implemented in the Teensy firmware and the companion PWA. The ADAU1787 DSP program that would run it on the wearable is still pending.
7. **Hard MPO limiter.** A brick-wall ceiling on the output, typically around 100 to 110 dB SPL and set for the individual fitting. It is the last block before the receiver, so a software fault or feedback spike cannot push the output past the ceiling. The ceiling is verified on the IEC 711 coupler.

For raw recording, the signal is tapped right after the high-pass filter, before beamforming and compression.

Additions to the chain:

- **Wind-noise and own-voice handling.** Compare the front and rear microphones to detect uncorrelated wind turbulence, then roll off low-frequency wind rumble without removing speech, and apply gentle own-voice compensation. Implemented on the Stage 1 Teensy firmware and the companion PWA as Comfort (`0x0008`). The ADAU1787 DSP program is still pending.
- **Tinnitus / focus masker.** Gentle pink or brown noise blended quietly under the room sound, before the MPO limiter. Implemented on the Stage 1 Teensy firmware and the companion PWA. Generation inside the ADAU1787 is still pending.
- **Diagnostic output tap.** A second recording tap after the hard MPO limiter, so the delivered signal can be recorded next to the raw microphones. Implemented on the Teensy as lock-free 3-channel microSD WAV logging. Wearable capture of this tap remains unverified. See [in-ear-signal-recording.md](in-ear-signal-recording.md).

On the ADAU1787, the FastDSP engine is the natural place for the low-latency filtering, mixing, and limiting, and the 50 MIPS SigmaDSP core for the filterbank, WDRC, and feedback cancellation. The exact split will be decided when the chain is ported.

### Proposed Rev A DSP changes

The [clinical and DSP proposals](clinical-dsp-pillars.md) specify further changes for the dual IM73A135V01 microphones, ADAU1787, nRF5340 and Knowles RAB-32257-000. These are engineering design proposals, not clinically validated settings.

- Self-fitting: gate in-situ audiometry and LDL measurement on ambient noise, compensate for vent leakage below 1 kHz or use a closed dome, and offer 2D Gain and Brightness adjustment with check-ins at weeks 2 and 6.
- Speech in noise: use a time-domain differential beamformer adding less than 0.5 ms and mild filterbank noise reduction, for an open-fit path under 5 ms. Defer the 16 to 32 ms beamforming and DNN path to a future NPU or a closed-dome tethered mode.
- Feedback and wind: use PEM-AFC or swPEMSC with a tonal-entrainment freeze guard, targeting 10 to 15 dB of added stable gain. When front-rear coherence below 1 kHz falls under 0.35 and low-frequency energy is high, switch to the quieter omnidirectional microphone and roll off low frequencies.
- Music: lower the ADC PGA gain by 6 to 12 dB to use the microphones' 135 dB SPL acoustic overload point, capture with an omnidirectional microphone, freeze feedback adaptation, and disable noise reduction and frequency lowering. Use near-linear gain for produced music and slow WDRC for live acoustic music.

The [proposed parameters for each mode](clinical-dsp-pillars.md#5-proposed-dsp-parameters-by-operating-mode) and the [verification checklist](clinical-dsp-pillars.md#6-evidence-gaps-and-bench-verification-checklist) are in the same document. Remaining checks include SigmaStudio profiling within 50 MIPS, end-to-end group delay, ADC distortion at 125 dB SPL, and mandatory IEC 711 coupler verification of MPO and RETSPL before in-ear use.

## Power tree (Stage 2)

```mermaid
flowchart LR
  ZA["Size 13 / 675 zinc-air<br/>0.9-1.45 V"] --> BOOST["Low-ripple boost<br/>to 2.1 V"]
  LI["Swappable Li-ion sled<br/>3.0-4.2 V + charger"] --> BUCK["High-efficiency buck<br/>to 2.1 V"]
  BOOST --> BUS["2.1 V intermediate bus<br/>(reverse-polarity protected)"]
  BUCK --> BUS
  BUS --> LDOA["Ultra-low-noise LDO<br/>1.8 V analog"]
  BUS --> REGD["1.8 V digital / RF<br/>(nano-Iq buck)"]
  BUS --> DVDD["0.9 V core<br/>(ADAU1787 DVDD)"]
  LDOA --> ANA["ADAU1787 AVDD<br/>+ 2x MEMS mics"]
  REGD --> DIG["nRF5340 radio/MCU<br/>+ ADAU1787 IOVDD"]
```

*Caption: Dual-source power tree that keeps the 1.8 V analog microphone and DSP rail separate from nRF5340 radio current spikes.*

The Li-ion buck to the intermediate bus is only needed if the sled voltage must be lowered before the rail regulators. A buck such as the TPS62840 can also regulate 1.8 V directly from the Li-ion cell, so the intermediate stage may be dropped for the Li-ion sled during schematic design.

## Stage 1 bench pin and bus map

The Teensy 4.1 has two I2S ports. Port 1 drives the Audio Shield and receives the right-ear microphone pair on its receive pin. Port 2 receives the left-ear microphone pair. The pin assignments below were checked against the Teensy Audio library source for the i.MX RT1062.

| Bus | Teensy 4.1 pin | Signal | Connects to |
| --- | --- | --- | --- |
| I2S1 | 7 | TX data | Audio Shield Rev D, playback to headphone output |
| I2S1 | 8 | RX data | Right pair: 2x INMP441 SD |
| I2S1 | 20 | LRCLK (FS) | Audio Shield and right INMP441 pair WS |
| I2S1 | 21 | BCLK | Audio Shield and right INMP441 pair SCK |
| I2S1 | 23 | MCLK | Audio Shield |
| I2S2 | 5 | RX data | Left pair: 2x INMP441 SD |
| I2S2 | 3 | LRCLK (FS) | Left INMP441 pair WS |
| I2S2 | 4 | BCLK | Left INMP441 pair SCK |
| I2C | 18 (SDA), 19 (SCL) | Control | Audio Shield SGTL5000 |
| SDIO | Onboard microSD socket | 4-bit SDIO | Raw WAV logging |
| Output | Audio Shield headphone jack | Stereo analog | Left and right Knowles RAB-32257-000 receivers |

On each microphone pair, the front microphone's L/R pin goes to GND (left slot) and the rear microphone's L/R pin goes to 3.3 V (right slot). Both microphones on a pair share SCK, WS, and SD.

```mermaid
flowchart TD
  T["Teensy 4.1 (600 MHz Cortex-M7)"]
  T -->|"I2S1 TX (pin 7), clocks (20, 21, 23), I2C (18, 19)"| SH["Audio Shield Rev D (SGTL5000)<br/>Stereo headphone out to 2x Knowles RAB"]
  T -->|"I2S2 RX (pin 5), clocks (3, 4)"| M12["Left pair: 2x INMP441<br/>(front L/R=GND, rear L/R=3.3V)"]
  T -->|"I2S1 RX (pin 8)"| M34["Right pair: 2x INMP441<br/>(front L/R=GND, rear L/R=3.3V)"]
  T -->|"Native 4-bit SDIO"| SD["Onboard microSD<br/>Raw WAV logging"]
```

*Caption: Stage 1 bench wiring, using both Teensy 4.1 I2S ports for four microphones and the onboard microSD for raw logging.*

The two I2S ports run from separate clocks, so the left and right pairs can drift by a sample over long periods. That does not matter while each ear is processed on its own, but any binaural processing that compares the ears sample by sample should use microphones on the same port or compensate for the drift.

The starter sketch for this wiring is in [firmware/teensy-bench](../firmware/teensy-bench/README.md).

## Operating modes

```mermaid
stateDiagram-v2
  [*] --> Off
  Off --> HearingAid: Battery door closed / power on
  HearingAid --> StreamingCall: Phone LE Audio (HAP/TMAP) active
  StreamingCall --> HearingAid: Call or media ends
  HearingAid --> RawRecord: App or shell control starts raw PCM stream / log
  RawRecord --> HearingAid: Stop recording
  HearingAid --> Charging: Li-ion sled placed on dock
  Charging --> Off: Fully charged / removed
  HearingAid --> SafeMute: MPO fault or low-battery cutoff
  StreamingCall --> SafeMute: MPO fault or low-battery cutoff
  RawRecord --> SafeMute: MPO fault or low-battery cutoff
  SafeMute --> Off: Reset / battery swapped
```

*Caption: Operating modes, including the SafeMute state entered on an MPO fault or battery brownout.*

SafeMute silences the receiver output. It is entered if the limiter or output monitoring detects a fault, or if the battery falls below the cutoff voltage, where a regulator dropout could otherwise produce uncontrolled output.

On the Stage 1 bench, the Teensy firmware boots muted. `ARM` is refused until an IEC 711 coupler calibration offset is confirmed with `CAL_SET`. The physical coupler measurement is still required before any in-ear use.

## Everyday-use requirements (approved 29 December 2026)

These requirements came from daily use of commercial hearing aids. Software items are implemented on the Stage 1 Teensy firmware and the companion PWA. Wearable hardware, the ADAU1787 DSP program, and sealed-shell tap control on the current PCB are still incomplete.

| Requirement | Design response | Where |
| --- | --- | --- |
| Phone audio sometimes takes over for longer than needed | Mic / Stream Blend mixer with Ambient Only, Blend, and Stream Focus, fast release, and per-type rules | This document, [ble-gatt-spec.md](ble-gatt-spec.md), [companion-app.md](companion-app.md) |
| Sweat and humidity damage, despite IP68 marketing claims | Conformal coating, user-replaceable ePTFE membranes, IP57 MEMS microphones, hard-gold sled contacts, silicone seam gasket | [hardware-wearable-revA.md](hardware-wearable-revA.md), [cad/README.md](../cad/README.md) |
| Mechanical rocker clogs and breaks the seal | Rev A.3 / Rev B: continuous sealed shell with IMU tap gestures instead of the rocker | [hardware-wearable-revA.md](hardware-wearable-revA.md), [cad/README.md](../cad/README.md) |
| Wind noise and own voice | Dual-microphone wind detector, rumble roll-off, gentle own-voice compensation | This document |
| Overnight drying and charging | 3D-printable dry-and-charge dock with magnetic pogo charging for Li-ion sleds and a rechargeable silica-gel bay | [cad/README.md](../cad/README.md) |
| Tinnitus or focus masking | On-ear masker generated in the ADAU1787 | This document |
| Moving phones or rebuilding an ear | Zero-cloud JSON profile backup and restore, including blend rules | [companion-app.md](companion-app.md) |
| Knowing what the aid delivered | Diagnostic recording of the post-MPO speaker feed | [in-ear-signal-recording.md](in-ear-signal-recording.md) |

## Open questions

- Stefan's audiogram, needed for the NAL-NL2 gain table and the individual MPO setting.
- Measured latency of the Teensy bench chain at the chosen block size.
- Whether the SGTL5000 headphone output on the Audio Shield drives the 48 ohm Knowles RAB receivers cleanly at the levels needed. This must be checked on the coupler.
- Shell material, battery bay dimensions, and the RIC connector part.
- Real BLE 2M PHY throughput for raw stereo PCM next to the head.
