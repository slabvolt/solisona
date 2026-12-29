# Recording the signal that goes to the in-ear speaker

This document compares the places where Solisona can capture the audio that reaches the wearer's ear, works out how that audio can be moved and stored, and sets the privacy rules for it. The goal is a recording of **what Solisona actually delivered to the receiver**, so a complaint such as "the phone took over" or "that sounded harsh" can be checked against the real output instead of guessed at.

> **Ear safety.** Nothing here changes the MPO rules. Any capture path that touches the receiver wiring is a bench measurement on the IEC 711 coupler, never a reason to put a receiver in an ear before the ceiling has been measured. See [SAFETY.md](../SAFETY.md). Recordings of conversations are personal data ([SAFETY.md](../SAFETY.md), "Recordings").

Status: design study. None of the capture paths below is implemented yet. Datasheet facts come from the local PDF set indexed in [datasheets-index.md](datasheets-index.md). Figures marked *estimate* or *proposed* are planning numbers to confirm on hardware.

## 1. What "the signal going to the speaker" means

There are three different signals that people call "what the speaker played":

1. **The digital samples handed to the DAC.** On the wearable this is the ADAU1787 DAC input, which is the last digital point after beamforming, WDRC, feedback cancellation, the mic/stream blend, and the hard MPO limiter. On the Teensy bench it is the block the DSP node sends to the Audio Shield.
2. **The analog voltage across the receiver terminals.** This adds the DAC, the output amplifier, the series resistors and ferrites, and any analog clipping or distortion.
3. **The sound pressure in the ear canal.** This adds the receiver's own frequency response, the tubing, the dome or mould, vent leakage, and the ear-canal resonance.

Each one answers a different question, so this document treats them as four capture points (the fourth is a time-aligned combination of the others).

## 2. Datasheet facts used

### ADAU1787 (Analog Devices Rev. A)

| Fact | Source in the datasheet |
| --- | --- |
| Two serial audio ports, port 0 and port 1, "supporting I2S, left justified, right justified, and up to TDM16". | Features list, page 1; "Serial data ports", page 57 |
| In stereo mode the left channel maps to output channel 0 and the right channel to output channel 1. In TDM mode each channel gets a slot of 16, 24, or 32 BCLKs, set by `SPTx_SLOT_WIDTH`. | "Serial data ports" |
| Serial port 0 pins: `SDATAO_0` A1, `SDATAI_0` B1, `BCLK_0` A2, `FSYNC_0` B2. Serial port 1 pins: `SDATAO_1` C3, `SDATAI_1` C4, `BCLK_1` C5, `FSYNC_1` D5. | Table 12, pin descriptions |
| Each serial-port output slot has its own routing register. `SPT0_ROUTE0` is at `0xC0B7` (reset `0x10`), and slots 0 to 15 run to the slot 15 register. The 6-bit source field selects FastDSP channels 0–15 (`000000`–`001111`), SigmaDSP channels 0–15 (`010000`–`011111`), output ASRC channels 0–3 (`100000`–`100011`), ADC channels 0–3 (`100100`–`100111`), digital microphone channels 0–7 (`101000`–`101111`), fast-to-slow decimator channels 0–7 (`110000`–`110111`), or no output (`111111`). | "Serial Port 0 Output Routing Slot 0", Table 223, page 219 |
| The DAC input is chosen by `DAC_ROUTE0` (`0xC03E`, reset `0x00`) and `DAC_ROUTE1` (`0xC03F`, reset `0x01`). Sources include serial port channels, FastDSP channels 0–15 (`0100000`–`0101111`), SigmaDSP channels 0–15 (`0110000`–`0111111`), input ASRC channels, ADC channels 0–3, and digital microphone channels 0–7. | "DAC Channel 0 Routing Register", Table 102, pages 113–114 |
| Data can be routed to the DACs from the serial ports, the SigmaDSP core, the FastDSP core, the ADCs, the digital microphones, or the input ASRCs. | "Output signal paths", page 37 |
| The DACs are 24-bit. Full scale (0 dBFS) is nominally 1 V rms for a differential output. Each DAC has a digital volume control from +24 dB to −71.25 dB in 0.375 dB steps (`DACx_VOL`), a digital mute (`DACx_MUTE`), and an optional 1 Hz DC-blocking high-pass (`DACx_HPF_EN`). | "DACs", page 37 |
| Headphone outputs can drive a minimum load of 10 Ω. Output power at <0.1% THD+N: 30 mW into 32 Ω, 40 mW into 24 Ω, 50 mW into 16 Ω. | Output specifications |
| The DSP core input and output word length is 24 bits, with internal 28-bit precision. | DSP core section |
| Digital microphone inputs are independent of the four analog ADCs, so analog and PDM microphones can run together ([datasheets-index.md](datasheets-index.md), section 1). | Digital microphone section |
| Typical stereo ANC power is 11.079 mW. | Table 7 |

### Knowles RAB-32257-000 (performance specification, scanned)

| Fact | Value |
| --- | --- |
| Type | Magnetic balanced armature receiver for earphone applications, with a back vent |
| DC resistance | 22.0 Ω ±10% |
| Impedance | 33.0 Ω ±15% at 500 Hz; **49.5 Ω ±15% at 1 kHz** |
| Inductance | 3.8 mH typical at 500 Hz |
| Test drive | Nominal source voltage **0.115 V rms**, source impedance < 1 Ω, tubeless, IEC 60318-4 (IEC 711) coupler |
| Sensitivity | Plotted as a constant-voltage response at 0.115 V rms; nominal about 106 dB SPL at 1 kHz |
| Polarity | A positive voltage at terminal 2 relative to terminal 1 increases pressure at the sound outlet |
| Isolation | Case electrically isolated from the coil circuit |
| Size | Body about 5.15 × 2.96 mm, nominal weight 0.16 g |

The receiver is driven differentially on Rev A.2: `HPOUTP0 -> R9 (22 Ω) -> FB1 -> RIC_P -> J2.1` and `HPOUTN0 -> R10 (22 Ω) -> FB2 -> RIC_N -> J2.2`, with neither leg grounded ([hardware-wearable-revA.md](hardware-wearable-revA.md), section 9).

### Batteries

| Cell | Datasheet facts |
| --- | --- |
| Rayovac Premium 13 (PR48) | Zinc-air, 1.45 V nominal, impedance < 7.5 Ω at 1 kHz. IEC standard test: 91 h at 3 mA background with a 12 mA, 100 ms pulse every 2 h, 12 h/day, to 1.05 V. IEC wireless streaming test: 71 h at 3 mA background for 45 min and 5 mA for 15 min each hour, to 1.1 V. |
| Rayovac Premium 675 (PR44) | Zinc-air, 1.45 V nominal, impedance < 4.0 Ω at 1 kHz. IEC standard test: 111 h at 5 mA background with a 15 mA, 100 ms pulse. High-drain test: 59 h at 8 mA background with a 24 mA pulse. |
| Varta CoinPower CP1254 A4 | Li-ion, 3.7 V nominal. Typical capacity 77 mAh (0.1C, 4.3 V to 3.0 V), nominal 70 mAh (0.2C). Maximum continuous discharge 140 mA, maximum pulse 210 mA for 2 s. Impedance < 0.5 Ω at 1 kHz. Must be used with a protection circuit. |

### Bosch BMI270 (BST-BMI270-DS000-08, revision 1.6)

LGA-14, 2.5 × 3.0 mm, 0.83 mm high. VDD 1.71–3.6 V. Current at 1.8 V: 685 µA typical for accelerometer plus gyroscope in normal mode, 210 µA for accelerometer only at maximum ODR, **10 µA for accelerometer only in low-power mode at 25 Hz**, 3.5 µA in suspend. Two interrupt pins.

**Datasheet catch:** the BMI270 feature list is "Significant motion / Any motion / Motion detect / No motion / Stationary detect / Wrist wear wakeup / Wrist worn step counter and detector / Activity change recognition / Push arm down / Pivot up / Wrist jiggle / Flick in/out". It does **not** list a tap detector. The earlier "~30 µA tap-detect" figure is not supported by this datasheet. Tap gestures for Solisona therefore have to be detected either by running the accelerometer and classifying taps on the nRF5340, or by choosing an IMU whose datasheet lists single, double, and triple tap. This must be settled before Rev A.3 commits to the BMI270 for tap control. See [hardware-wearable-revA.md](hardware-wearable-revA.md), "Rev A.3 / Rev B".

## 3. Four capture points compared

| | Tap 1: digital post-DSP / post-MPO loopback | Tap 2: receiver-terminal voltage sense | Tap 3: in-ear acoustic probe / REM mic | Tap 4: combined synchronized capture |
| --- | --- | --- | --- | --- |
| What it records | The digital samples routed to the DAC input, after WDRC, feedback cancellation, blend, and MPO | The differential voltage between `RIC_P` and `RIC_N` | Sound pressure in the coupler or ear canal | Raw front mic, raw rear mic, and post-MPO speaker feed, time-aligned |
| Extra hardware | None on Rev A.2 if serial port 0 carries it; none on the Teensy bench | High-impedance differential probe or buffer, bench only | Stage 1: IEC 711 coupler and its microphone into the UMC22. Rev B: optional in-ear mic | None beyond Tap 1 on the bench; on the wearable it depends on the serial-port channel count |
| Includes analog DAC / amplifier faults | No | Yes | Yes | No, unless Tap 2 or 3 is added |
| Includes receiver response, vent, ear canal | No | No | Yes | No |
| Changes the signal it measures | No | Only if the probe loads the receiver (see rules) | No | No |
| Accuracy for "what the DSP decided to play" | Exact, sample for sample, apart from the DAC volume stage noted below | Good, but includes analog noise and needs calibration to dB SPL | Best for "what the ear heard", but depends on coupler and probe calibration | Exact for the digital comparison |
| Daily on-ear use | Yes | No, bench only | Only with a Rev B in-ear mic | Yes, for the digital channels |
| Cost | Firmware only | Probe parts, bench time | Coupler already on the parts list; in-ear mic is new hardware | Firmware and storage |

### Tap 1 — digital post-DSP / post-MPO loopback inside the ADAU1787 (recommended primary path)

The ADAU1787 routing matrix lets a serial-port output slot take its data from the same internal channel that feeds the DAC. The procedure is:

1. Read `DAC_ROUTE0` (`0xC03E`) to learn which internal channel feeds DAC 0, the receiver output on Rev A.2.
2. Write that same source into a serial-port output slot register, for example `SPT0_ROUTE1` for the right slot of a stereo stream, or slots 2 and 3 of a TDM stream.
3. Put the raw microphone channels in the other slots: `100100`–`100111` for ADC channels. On Rev A.2 the front mic uses `AIN0/AIN1` and the rear mic `AIN2/AIN3` as pseudo-differential pairs, so the firmware has to confirm which ADC channel carries each mic's signal in the chosen input mode.

Because the slot source is the DAC input source, the recorded samples are the samples the DAC receives, after the blend mixer and the hard MPO limiter, as long as the MPO limiter is implemented in the DSP program that produces that channel. Two details keep this honest:

- **DAC volume and mute come after the routing point.** `DACx_VOL` (+24 to −71.25 dB) and `DACx_MUTE` act on the DAC path, not on the internal channel. The recording firmware must log the `DACx_VOL` and mute state alongside the audio, or the DSP program must do all level control before the routing point and leave `DACx_VOL` at 0 dB. The second option is preferred, and it also means SafeMute by `DACx_MUTE` shows up in the log as a state change rather than as silence in the samples.
- **The analog stage is not included.** DAC distortion, amplifier clipping, and the series 22 Ω resistors and ferrites are invisible to Tap 1. That is what Tap 2 is for.

**Channel plan on serial port 0 (Rev A.2, no hardware change):**

| Serial port 0 format | Slots | Proposed contents |
| --- | --- | --- |
| Stereo I²S (as wired today) | 2 | Slot 0: raw front mic (or the beamformer input). Slot 1: post-MPO DAC input. Enough for "what entered" against "what was delivered" on one mic. |
| TDM4 | 4 | Slot 0: raw front mic. Slot 1: raw rear mic. Slot 2: post-MPO DAC input. Slot 3: decoded LE Audio stream before the blend, or unused. This is the Golden Diagnostic Stream of Tap 4. |
| TDM8 | 8 | Spare slots for the stream before blending, the feedback estimate, or a future in-ear mic. |

Serial port 0 is shared with the audio coming **from** the nRF5340 (decoded calls and music on `SDATAI_0`), which is fine because each port is full duplex. The open question is whether the nRF5340 I²S peripheral accepts TDM4 from the ADAU1787. The downloaded nRF5340 product brief and specification index only say "I2S compatible", so this has to be checked in the full product specification and on the nRF5340 Audio DK in Stage 1B. If TDM is not available, the fallback is stereo on port 0 (raw front plus post-MPO), and Rev A.3 can bring serial port 1 pins `C3`, `C4`, `C5`, and `D5` to test pads or to the nRF5340 for a second stereo link. Those pins are unused on Rev A.2.

All channels in one serial-port frame share the same clocks, so they are aligned to the sample. A channel that passes through extra DSP stages is delayed relative to the raw mic by those stages; the log should record the known processing delay so the app can line the channels up.

**Stage 1 Teensy 4.1 implementation:**

The bench firmware already logs audio to the onboard microSD card, but only one channel: `AudioConnection cRaw(leftMics, 0, rawQueue, 0)` records the raw left front mic, and `writeWavHeader()` writes a mono 16-bit header (`channels = 1`). The DSP node `SolisonaAudioNode` has four inputs (left front, left rear, right front, right rear) and two outputs that go to `receivers` (the Audio Shield). The post-MPO signal is therefore already present as the node's output blocks.

A multichannel diagnostic log is a small addition, not yet made:

- Give `SolisonaAudioNode` extra outputs that copy the raw input blocks, or add separate record queues fed from the mic inputs and from the node outputs.
- Write interleaved frames in a fixed order, for one ear: **channel 1 raw front mic, channel 2 raw rear mic, channel 3 post-MPO output to the receiver**. For both ears, six channels.
- Change the WAV header to the chosen channel count, with matching `blockAlign` and `byteRate`.
- Add a serial command such as `LOG_DIAG` next to the existing `LOG` / `STOP`, so the current mono raw log keeps working.
- Keep the writes out of the audio interrupt, as the current queue does, and count dropped blocks.

Because every channel comes from the same audio update, the channels are sample-aligned by construction. The Teensy output is the digital signal sent over I²S to the SGTL5000, so the same caveat applies: SGTL5000 volume and the analog headphone stage are not in the file. The SGTL5000 output can be checked with Tap 2 or Tap 3 on the bench.

### Tap 2 — electrical receiver-terminal sense

Use this when the question is about the analog path: analog clipping, DAC or amplifier distortion, or the real voltage across the receiver.

Rules:

- **Measure differentially** between `RIC_P` and `RIC_N`. Neither leg is ground on Rev A.2, and each output sits on the ADAU1787 common-mode bias, so a single-ended probe to ground measures the bias plus half the signal and can inject ground noise.
- **High impedance.** The differential input impedance must be **at least 100 kΩ**, far above the receiver's 49.5 Ω at 1 kHz plus the two 22 Ω series resistors, so the probe changes the load by well under 1%. A 10 MΩ oscilloscope probe meets this easily; a low-impedance audio input may not.
- **No DC load or bias onto the coil.** AC-couple the probe, or use an instrumentation-amplifier buffer with AC-coupled inputs. The coil's DC resistance is 22.0 Ω, so even a small DC voltage from a probe or interface input would drive a DC current through the balanced armature.
- **Do not ground either leg**, even temporarily. Grounding `RIC_N` is the Rev A.1 fault that put about 12.5 mA DC through the receiver.
- **Keep ESD protection intact.** `D4` and `D5` stay in circuit.

Bench setup: probe `TP8` (`RIC_P`) and the `J2.2` pad (`RIC_N`), as the Gate 5 bring-up plan already describes, with a differential probe into an oscilloscope, or through a differential-to-single-ended buffer into the Behringer UMC22 line input. Put the receiver in the IEC 711 coupler at the same time so the voltage and the acoustic output can be compared. Convert voltage to expected SPL with the receiver's constant-voltage response, which is specified at 0.115 V rms.

Why not on the ear every day: it needs extra analog parts, adds a path that could disturb the receiver drive, and still does not show what the ear canal does to the sound. Tap 1 covers daily diagnostics, and Tap 3 covers the acoustics.

### Tap 3 — in-ear acoustic probe / REM microphone

This is the only tap that records what the ear really receives, after the receiver response, tubing, dome leakage or venting, and canal resonance.

- **Stage 1 bench:** place the receiver in the IEC 711 occluded-ear simulator and record the coupler microphone through the Behringer UMC22. The coupler clone is not a calibrated reference, so check it against a known source first ([SAFETY.md](../SAFETY.md)). Real-ear measurement (REM) on a person comes only after the MPO check passes.
- **Rev B option:** a tiny in-ear microphone in the RIC module, wired back through spare contacts of the RIC connector. The ADAU1787 digital microphone inputs are independent of the four analog inputs, which are already used by the two BTE mics, so a PDM in-ear mic can be added without displacing them. The connector pin count has to be chosen with the shell ([open-source-benchmark-deep-dive.md](open-source-benchmark-deep-dive.md)). An in-ear mic also helps feedback cancellation, because it sees the real leakage path.

### Tap 4 — combined synchronized capture (Golden Diagnostic Stream)

Record **raw front mic, raw rear mic, and post-MPO speaker feed** together, sample-aligned, per ear. This lets Stefan compare what entered the hearing aid with what Solisona delivered to the speaker, for example to see whether a phone notification ducked the room mics and for how long, or whether the limiter was working.

On the Teensy bench this is a 3-channel WAV per ear (6 channels for the pair). On the wearable it is the TDM4 plan in Tap 1, or stereo plus a second port. Adding the Tap 2 or Tap 3 signal on the bench gives a four-way comparison: raw input, digital output, terminal voltage, and coupler SPL.

## 4. Transport, codec, and storage

### Bitrates

Payload bitrates, not counting L2CAP or file headers. IMA-ADPCM is taken as 4 bits per sample, one quarter of 16-bit PCM, before its small block headers. LC3 is shown per channel at 32, 64, and 96 kbps. FLAC is lossless and variable; for speech it often lands around half to two thirds of PCM, but that depends on the signal, so it is not given a fixed bitrate here.

| Sample rate | Channels | 16-bit PCM | IMA-ADPCM (4:1) | LC3 32 kbps/ch | LC3 64 kbps/ch | LC3 96 kbps/ch | PCM within ~700 kbps? |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 16 kHz | 1 (post-DSP) | 256 kbps | 64 kbps | 32 | 64 | 96 | Yes |
| 16 kHz | 2 (raw + post-DSP) | 512 kbps | 128 kbps | 64 | 128 | 192 | Yes |
| 16 kHz | 3 (front, rear, post-DSP) | 768 kbps | 192 kbps | 96 | 192 | 288 | No, use ADPCM or LC3 |
| 24 kHz | 1 | 384 kbps | 96 kbps | 32 | 64 | 96 | Yes |
| 24 kHz | 2 | 768 kbps | 192 kbps | 64 | 128 | 192 | No, use ADPCM or LC3 |
| 24 kHz | 3 | 1,152 kbps | 288 kbps | 96 | 192 | 288 | No |
| 48 kHz | 1 | 768 kbps | 192 kbps | 32 | 64 | 96 | No, marginal even for one channel |
| 48 kHz | 2 | 1,536 kbps | 384 kbps | 64 | 128 | 192 | No |
| 48 kHz | 3 | 2,304 kbps | 576 kbps | 96 | 192 | 288 | No, ADPCM fits |

The ~700 kbps figure is the planning envelope per connection on BLE 2M PHY from [ble-gatt-spec.md](ble-gatt-spec.md), section 4, which estimates an upper bound of about 1.40 Mbps and halves it until Stage 1B measures the real throughput. Each ear has its own connection, so these are per-ear figures. If both ears send at once they share the phone's radio time, so the binaural budget is tighter than two separate 700 kbps links.

Practical choices (*proposed*):

- **Live diagnostic stream to the phone:** 16 kHz, 3 channels, IMA-ADPCM (192 kbps) or LC3, which fits easily. 16 kHz, 2 channels, PCM (512 kbps) also fits.
- **Full-band 48 kHz capture:** keep it on local storage (Teensy microSD now, optional flash on Rev B), or send it compressed.
- The existing raw recording format in `0x0006` allows PCM at 16 or 24 kHz and LC3, with `source = 0` meaning the raw tap before beamforming. Post-DSP capture needs new `source` values and a channel map; see [ble-gatt-spec.md](ble-gatt-spec.md), "Diagnostic output capture".

### Phone-free local logging on Rev B

A small 1.8 V QSPI NOR flash connected to the nRF5340 QSPI peripheral (listed in the nRF5340 product brief as "96 MHz encrypted QSPI") can hold a rolling ring buffer, so a recording can be made without the phone and downloaded later. This is a Rev B option; Rev A.2 has no external flash.

Minutes of recording, ignoring file headers and flash reserved for wear levelling:

| Sample rate | Channels | 128 Mb (16 MB) PCM | 128 Mb ADPCM | 256 Mb (32 MB) PCM | 256 Mb ADPCM | 128 Mb LC3 32 kbps/ch | 256 Mb LC3 32 kbps/ch | 128 Mb LC3 64 kbps/ch | 256 Mb LC3 64 kbps/ch |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 16 kHz | 1 | 8.7 | 35.0 | 17.5 | 69.9 | 69.9 | 139.8 | 35.0 | 69.9 |
| 16 kHz | 2 | 4.4 | 17.5 | 8.7 | 35.0 | 35.0 | 69.9 | 17.5 | 35.0 |
| 16 kHz | 3 | 2.9 | 11.7 | 5.8 | 23.3 | 23.3 | 46.6 | 11.7 | 23.3 |
| 24 kHz | 1 | 5.8 | 23.3 | 11.7 | 46.6 | 69.9 | 139.8 | 35.0 | 69.9 |
| 24 kHz | 3 | 1.9 | 7.8 | 3.9 | 15.5 | 23.3 | 46.6 | 11.7 | 23.3 |
| 48 kHz | 1 | 2.9 | 11.7 | 5.8 | 23.3 | 69.9 | 139.8 | 35.0 | 69.9 |
| 48 kHz | 3 | 1.0 | 3.9 | 1.9 | 7.8 | 23.3 | 46.6 | 11.7 | 23.3 |

LC3 at 96 kbps per channel stores two thirds of the 64 kbps time. A 30-second "save what I just heard" pre-trigger buffer needs, for 3 channels, about 2.8 MB as 16-bit PCM at 16 kHz (0.7 MB ADPCM), 4.2 MB at 24 kHz (1.1 MB ADPCM), and 8.4 MB at 48 kHz (2.1 MB ADPCM). A 30-second, 3-channel, 16 kHz PCM buffer therefore fits in the 2 KB on-chip RAM only if it is compressed or shortened; in practice it belongs in external flash or in a compressed RAM buffer. NOR flash has finite erase cycles, so a continuous rolling buffer should spread writes across the chip.

Package: 128–256 Mb QSPI NOR parts are available in USON-8 (about 4 × 4 mm) and smaller WLCSP options. The exact part, and whether it fits the Rev B board area, is not chosen yet.

### Power impact

Baseline runtimes are the Rev A.2 hearing-aid figures in [hardware-wearable-revA.md](hardware-wearable-revA.md): about 12.0 mW at the battery for zinc-air and 11.74 mW for Li-ion. The "active BLE" load there is 40.34 mW at the 2.10 V bus, which is about 44.8 mW at the battery after regulator losses. Continuous recording to the phone keeps the radio in that active state.

| Battery | Usable energy | Hearing-aid mode | Continuous BLE streaming / recording (*estimate*) | Share of runtime lost |
| --- | --- | --- | --- | --- |
| Size 13 zinc-air | 336 mWh | ~28.0 h | ~7.5 h | ~73% |
| Size 675 zinc-air | 672 mWh | ~56.0 h | ~15.0 h | ~73% |
| Varta CP1254 A4 Li-ion | 220.2 mWh nominal (70 mAh nom / 77 mAh typ @ 3.7 V, 4.30 V charge) | ~18.8 h | ~4.9 h | ~74% |
| 120 mAh Li-ion pouch | 377.4 mWh | ~32.2 h | ~8.4 h | ~74% |

What this means:

- Continuous streaming or recording roughly quarters the runtime on every battery. It should default to the **Li-ion sled**, which is rechargeable and has low impedance (< 0.5 Ω for the CP1254), or to **Size 675**, whose impedance is < 4.0 Ω against < 7.5 Ω for Size 13, so it copes better with radio current peaks. Size 13 is the weakest choice for sustained radio use, as [power-budget.md](power-budget.md) already says.
- Short diagnostic captures are cheap. A 30-second save or a few minutes of logging costs little energy; the problem is leaving the stream on.
- Local flash logging avoids the radio cost, but the flash write energy and any extra nRF5340 wake time have not been measured. The BMI270 figures above show why always-on sensors also need care: 10 µA at 1.8 V is about 0.018 mW, while 210 µA is about 0.38 mW.
- Zinc-air cells are specified with short pulses (12 mA for 100 ms on Size 13, 15–24 mA on Size 675). Whether BLE transmit bursts exceed what the cell can supply without sag has to be measured.

## 5. Everyday use and privacy

- **Start and stop:** a triple-tap on the shell (Rev A.3 / Rev B, once the tap-detection question in section 2 is settled) or a button in the companion app. On the Stage 1 bench, a serial command.
- **"Save what I just heard":** an optional rolling 30-second pre-trigger buffer, kept only in volatile memory or in the local ring buffer and overwritten continuously. A trigger saves the previous 30 seconds plus the audio after the trigger. The buffer is never uploaded.
- **Visible recording state:** the status LED (`D1`) shows a distinct pattern while recording, so the wearer and people nearby can tell. Recording is off by default.
- **Local only:** recordings are stored on the phone or on the bench SD card, never uploaded, and leave the device only if the user exports them. This matches the companion app's offline-first rules.
- **Consent:** recordings of conversations are personal data, and the consent and storage rules still have to be settled before recording is released ([SAFETY.md](../SAFETY.md)). A post-DSP recording contains the room sound picked up by the mics as well as any streamed audio, so it can include other people's voices.

## 6. Open questions

- Whether the nRF5340 I²S peripheral supports TDM4 or TDM8 input from the ADAU1787.
- Which ADC channel carries each microphone in the pseudo-differential Rev A.2 input mode.
- Whether the MPO limiter and user volume are placed before the DAC routing point in the final ADAU1787 program.
- Real BLE 2M PHY throughput next to the head, with and without LE Audio streaming.
- Flash part choice and write endurance for a Rev B ring buffer.
- Whether the BMI270, or another IMU, provides reliable tap detection at an acceptable current.
