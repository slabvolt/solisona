# ADR-001: Two-chip DSP and Bluetooth architecture

## Status

Accepted

## Date

2026-12-27

## Context

The wearable has to do two jobs with very different timing needs.

The hearing-aid path takes sound from the microphones, applies the wearer's prescription, and plays it into the ear canal. For an open or RIC fitting, sound also leaks into the ear directly. If the processed sound arrives more than about 10 ms after the direct sound, the two combine into a comb-filtered, hollow tone. The target for this path is under 6 to 8 ms from microphone to receiver, and it must keep running whenever the aid is on.

The second job is wireless: binaural synchronisation between the two ears, phone calls, music streaming, fitting from a phone app, and later raw audio recording. This traffic is bursty, and its latency budget is set by Bluetooth, not by the ear.

Stefan's requirements for the build are that it be customisable, repairable, battery powered first with a rechargeable option later, binaural, able to record raw audio, and eventually usable as earphones for calls tethered to a phone.

An earlier plan used the Analog Devices ADAU1772 and its EVAL-ADAU1772Z evaluation board (about $326, roughly R5,800) for the bench stage. Checking the datasheet changed that plan. The ADAU1772 processing core has a maximum of 32 instructions per audio frame (ADAU1772 datasheet, Rev. C, "a maximum of 32 instructions"). That is enough for the active noise cancelling the chip was designed for, but it cannot hold a hearing-aid chain with a multi-band filterbank, per-band compression, and adaptive feedback cancellation.

## Decision

Split each ear into two chips.

- **Audio DSP: Analog Devices ADAU1787.** It combines a low-latency FastDSP engine (biquads, limiters, volume, mixing) with a 28-bit SigmaDSP core rated up to 50 MIPS, both programmed in SigmaStudio. It also has four ADCs and two DACs, so one chip per ear can take two microphones and drive one receiver. The FastDSP path carries the live hearing-aid signal with sub-millisecond latency inside the chip, and the SigmaDSP core runs the heavier blocks.
- **Wireless: Nordic nRF5340.** It runs Bluetooth LE Audio and controls the DSP. It talks to the ADAU1787 over I2C or SPI for gain, EQ, and profile changes, and over I2S for streamed call and music audio and for raw microphone PCM. At boot it loads the stored SigmaStudio register images into the ADAU1787, so profiles and firmware can be updated from the phone without opening the shell.

For Stage 1 bench prototyping, use a Teensy 4.1 with a Teensy Audio Shield Rev D and four INMP441 I2S MEMS microphones, two per ear.

- The Teensy 4.1 uses the same 600 MHz Cortex-M7 class processor as the Tympan, an existing open-source hearing-aid platform, and runs the MIT-licensed [Tympan_Library](https://github.com/Tympan/Tympan_Library), which already contains hearing-aid DSP blocks in C++.
- The Teensy 4.1 has two I2S ports, so four digital microphones connect without analog front ends.
- The parts cost far less than the evaluation boards: Teensy 4.1 R549.90, Audio Shield Rev D R170.29, four INMP441 R476. See [the BOM](../bom-sa.md).

The bench firmware keeps each DSP block separate (high-pass, beamformer, filterbank, compression, feedback cancellation, limiter) so the same topology can be moved to the ADAU1787 FastDSP and SigmaDSP cores later.

## Alternatives considered

### ADAU1772 as the wearable DSP

- Pros: low latency, integrated codec, headphone driver, SigmaStudio programming.
- Cons: 32 instructions per frame. Multi-band compression, delay-based beamforming, and adaptive feedback cancellation do not fit together in that budget.
- Rejected for the full hearing-aid chain.

### EVAL-ADAU1772Z or EVAL-ADAU1787Z for the bench stage

- Pros: real target silicon, SigmaStudio workflow.
- Cons: EVAL-ADAU1772Z cannot run the full chain. EVAL-ADAU1787Z was $664.30 at DigiKey on 27 December 2026, and SigmaStudio programming is less convenient for iterative algorithm work than C++ on a Cortex-M7.
- Rejected for Stage 1. The EVAL-ADAU1787Z remains an option for checking the Stage 2 DSP port on real silicon before the custom PCB.

### Single-chip wearable (nRF5340 does the DSP too)

- Pros: fewer parts, smaller board, lower idle power.
- Cons: the LE Audio stack and the low-latency audio path would share one processor and its scheduling. Keeping the ear path on a dedicated DSP makes its latency predictable and lets the radio sleep between events.
- Rejected for now. It can be revisited if power or size measurements on the two-chip design fall short.

### Tympan hardware as the bench platform

- Pros: purpose-built open-source hearing-aid hardware with the Tympan_Library.
- Cons: not stocked by the South African suppliers checked, and the Teensy 4.1 plus Audio Shield gives the same processor class and library support from local and DigiKey stock.
- Rejected for Stage 1 purchasing. The Tympan_Library is still the reference DSP code.

## Consequences

- Stage 1 firmware is C++ on the Teensy 4.1. Stage 2 DSP programs are SigmaStudio designs for the ADAU1787, so algorithms proven on the bench need a second implementation.
- The ADAU1787 comes in a 42-ball WLCSP with 0.35 mm pitch (2.695 mm x 2.320 mm). Hand assembly is not realistic, so the custom board needs assembly by a service such as JLCPCB, likely with HDI routing. See [the BOM](../bom-sa.md).
- Two chips per ear cost more board area and power than one. [The power budget](../power-budget.md) covers how to keep the radio asleep when it is not needed.
- The I2S link between the nRF5340 and the ADAU1787 must be planned on the custom PCB from the start, because raw recording and streamed audio both use it.
