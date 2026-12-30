# Contributing

Contributions to hardware, firmware, mechanics, and audiology are welcome. The Stage 1 Teensy firmware and companion PWA exist in software and have not run on hearing-aid hardware. The [roadmap](ROADMAP.md) lists what is planned.

Read [SAFETY.md](SAFETY.md) first. Anything that can change the sound level at a receiver affects hearing.

## Ways to help

- Hardware: the Stage 1 bench wiring, the Stage 2 custom PCB, and the power tree. The [parts list](docs/bom-sa.md) notes the assembly risks, such as the 0.35 mm pitch ADAU1787 package.
- DSP and firmware: latency measurement on the [Teensy bench firmware](firmware/teensy-bench/README.md), a full ADAU1787 adaptive feedback canceller, the ADAU1787 port in SigmaStudio, and building the [nRF5340 scaffold](firmware/nrf5340-wearable/README.md) against a real nRF Connect SDK tree.
- Mechanical and 3D printing: the modular shell, battery bay, RIC connector, microphone filters, and a skin-safe shell material, which is still undecided.
- Audiology and measurement: NAL-NL2 target calculation, coupler calibration, MPO measurement on the IEC 711 ear simulator, and fitting practice.
- Measurements: the open items in the [power budget](docs/power-budget.md), such as ADAU1787 and nRF5340 current draw.

## Changes that affect audio output

If a change touches gain, compression, the limiter, codec volume, output muting, or the output path:

- Keep the hard limiter as the last block before the receiver, and keep streamed audio routed through it.
- Keep the output muted at boot, and keep `ARM` tied to a valid IEC 711 coupler calibration (`CAL_SET` on the Teensy).
- Say in the pull request what changed in the output path and whether the MPO ceiling was measured again on the coupler.
- Do not describe a firmware default such as `100.0 dB SPL` as a measured ceiling unless it was measured on a calibrated coupler.

## Decision records

Significant design decisions are recorded in [docs/decisions/](docs/decisions/). The existing records are numbered `0001` to `0005` and use the headings Status, Date, Context, Decision, Alternatives considered, and Consequences. For a new decision, add the next number with the same pattern, for example `0006-short-title.md`. If a decision changes, add a new record that refers to the old one and update the old record's status, and leave the old record in place.

## Pull requests

- Keep each pull request focused on one change.
- Update the related document when a change affects the architecture, parts, power figures, or wiring.
- Keep recorded audio out of git. `*.wav` files are ignored except under `docs/`.
- Say what was tested and on what hardware. If something was only compiled or simulated, say so.

## Licence

By contributing, you agree that your contribution is licensed under AGPL-3.0-or-later, the licence of this repository. See [LICENSE](LICENSE).
