<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="brand/png/solisona-readme-banner-dark-1280x320.png">
    <source media="(prefers-color-scheme: light)" srcset="brand/png/solisona-readme-banner-light-1280x320.png">
    <img alt="Solisona: open-source, repairable personal audio hardware" src="brand/png/solisona-readme-banner-dark-1280x320.png" width="100%">
  </picture>
</p>

# Solisona

Solisona is an open-source, repairable behind-the-ear (BTE/RIC) hearing aid. The repository holds the hardware design, the DSP firmware, and the plans for a self-fitting stack.

I wear Phonak Audéo hearing aids. Hearing aids like mine come with paywalled, clinic-locked pricing. I started this project to build an open alternative: a customisable, repairable aid whose design anyone can study and change.

> **Ear safety.** Do not put a receiver in an ear until the hard output ceiling (MPO) has been measured with the receiver in an IEC 711 ear simulator and shown to stay below the limit chosen for the fitting. This is a research project, not a certified medical device. Read [SAFETY.md](SAFETY.md) before building or testing anything.

## Goals

- A replaceable zinc-air battery first (Size 13, with a Size 675 option), and a drop-in rechargeable Li-ion sled later.
- A repairable shell. The design in [ADR-002](docs/decisions/0002-modular-repairable-power-and-shell.md) uses four modules held together with small screws, with no glue or potting, so the receiver, microphone filters, and battery can be replaced.
- Binaural left/right synchronisation, so volume and program changes on one side apply to the other.
- Bluetooth LE Audio for phone calls and music, so the aids can later work as earphones tethered to a phone.
- Raw audio recording, tapped before beamforming and compression and kept uncompressed.

## Current status

The project is in Stage 1 (bench preparation) with the Stage 2 Rev A wearable schematic captured in KiCad 9 (0 ERC errors/warnings). The repository contains the architecture document, five decision records, the Stage 2 Rev A wearable hardware design and KiCad schematics, a South African parts list, a power budget, and a starter Teensy 4.1 bench sketch. Nothing on the parts list has been ordered yet. The sketch compiled for Teensy 4.1 with Teensy core 1.62.0 on 27 December 2026, but it has not been run on hardware. The power figures are estimates from datasheets and have not been measured.

The Teensy 4.1 bench firmware (`firmware/teensy-bench/`) implements an 8-band Linkwitz-Riley WDRC filterbank with NAL-NL2 defaults, an 11 mm end-fire cardioid beamformer, an adaptive feedback notch, a hard MPO limiter (`<= 110 dB SPL`), Mic/Stream Blend (`0x0007`), Comfort DSP (`0x0008`: dual-mic wind reduction, own-voice low-shelf, pre-MPO pink/brown tinnitus masker), lock-free 3-channel microSD WAV logging (`[Raw Front | Raw Rear | Exact Post-MPO Speaker Feed]`), and the Web Serial control protocol. Output starts muted on every boot and stays muted until calibrated and armed.

## Stages

| Stage | Hardware | Purpose |
| --- | --- | --- |
| Phase 0 | PC only | Map the audiogram to NAL-NL2 gain targets and try multi-band compression and EQ through wired earbuds. |
| Stage 1 | Teensy 4.1, Audio Shield Rev D, 4x INMP441, 2x Knowles RAB receivers, IEC 711 coupler, USB audio interface | Develop and measure the DSP chain in C++ on the bench. |
| Stage 1B | Stage 1 plus 2x nRF5340 Audio DK | Test binaural sync, calls, music mixing, and raw PCM transport. |
| Stage 2 | Custom PCB with ADAU1787 and nRF5340 in a modular BTE/RIC shell | Wearable, repairable pair with zinc-air first and a Li-ion sled option. |

The [roadmap](ROADMAP.md) lists the work planned for each stage.

## How the design works

On the Stage 2 wearable, each ear has two chips ([ADR-001](docs/decisions/0001-dual-chip-dsp-and-ble-architecture.md)). An Analog Devices ADAU1787 runs the hearing-aid audio path, which has to stay under 6 to 8 ms from microphone to receiver. A Nordic nRF5340 handles Bluetooth LE Audio, control, and raw audio, and can sleep between events. The Teensy 4.1 bench uses the same 600 MHz Cortex-M7 class processor as the Tympan, an existing open-source hearing-aid platform, and can run the MIT-licensed [Tympan_Library](https://github.com/Tympan/Tympan_Library).

The DSP chain for each ear runs in this order: a high-pass at about 100 Hz, a dual-microphone beamformer, a 4 to 8 band filterbank, per-band WDRC following NAL-NL2 targets, an adaptive feedback canceller, a mixer for call or music audio, and a hard MPO limiter. The limiter is the last block before the Knowles RAB receiver, so streamed audio is capped at the same ceiling as the hearing-aid path. [docs/architecture.md](docs/architecture.md) has the diagrams, the power tree, and the Stage 1 pin map.

For wireless, [ADR-003](docs/decisions/0003-binaural-le-audio-and-raw-recording.md) picks Bluetooth LE Audio: HAP for hearing-aid control, TMAP for calls and music, and CSIP to treat the left and right aids as one coordinated set. Raw recording uses a separate uncompressed path of 16-bit, 16 kHz PCM.

## Documentation

- [brand/BRAND-GUIDE.md](brand/BRAND-GUIDE.md): brand kit with the dual-theme palette, logo marks, PCB silkscreen files, and design tokens.
- [SAFETY.md](SAFETY.md): ear safety, the IEC 711 coupler check, output limiting, feedback, batteries, and the medical-device disclaimer.
- [ROADMAP.md](ROADMAP.md): planned work from the Stage 1 bench to the Stage 2 wearable.
- [CONTRIBUTING.md](CONTRIBUTING.md): how to contribute hardware, firmware, mechanical, or audiology work.
- [docs/architecture.md](docs/architecture.md): system block diagram, DSP signal chain, power tree, Stage 1 bench pin map, and operating modes.
- [docs/bom-sa.md](docs/bom-sa.md): staged parts list with supplier links and ZAR prices checked on 27 December 2026.
- [docs/power-budget.md](docs/power-budget.md): per-ear current estimates and runtime for zinc-air and Li-ion batteries.
- [docs/hardware-wearable-revA.md](docs/hardware-wearable-revA.md): Stage 2 wearable Rev A hardware design, with the [KiCad 9 schematic](hardware/wearable-revA/).
- [ADR-004: Wearable PCB stackup, board partition, and nRF5340 package](docs/decisions/0004-wearable-pcb-stackup-and-board-partition.md).
- [docs/companion-app.md](docs/companion-app.md): companion app architecture, the Stage 1 web app and Stage 2 mobile app, screens, and the local profile format.
- [docs/ble-gatt-spec.md](docs/ble-gatt-spec.md): Bluetooth LE Audio profiles, the custom Solisona Control Service, security, raw audio throughput, and binaural sync.
- [docs/decisions/](docs/decisions/): ADR-001 to ADR-005, including [ADR-005: Companion app platforms and Bluetooth protocol](docs/decisions/0005-companion-app-and-ble-protocol.md).
- [sim/dsp/](sim/dsp/): software DSP simulator (48 kHz) for the hearing-aid chain, with the NAL-NL2-inspired fitting, beamformer, WDRC, feedback suppressor and hard MPO limiter.
- [firmware/teensy-bench/README.md](firmware/teensy-bench/README.md): starter sketch for Stage 1, with wiring, build steps, and serial commands.
- [docs/open-source-benchmark-deep-dive.md](docs/open-source-benchmark-deep-dive.md): review of open-source hearing-aid hardware, DSP, speech enhancement, benchmarks and LE Audio firmware, with prioritised upgrades for the bench, Rev A.3 and Rev B.
- [docs/datasheets-index.md](docs/datasheets-index.md): public hardware datasheet index, verified package, pin, receiver, battery and FET figures, and the download script [scripts/fetch-datasheets.sh](scripts/fetch-datasheets.sh).
- [docs/in-ear-signal-recording.md](docs/in-ear-signal-recording.md): how to record the signal delivered to the in-ear speaker, comparing the digital post-MPO loopback, receiver-terminal sensing, an acoustic probe, and a synchronized multichannel capture, with transport, storage, power, and privacy notes.

## Licence

AGPL-3.0-or-later. See [LICENSE](LICENSE).
