# open-hearing

Open-source, repairable behind-the-ear (BTE/RIC) hearing aid: hardware, DSP firmware, and a self-fitting stack.

The full README and the human-facing documentation are being written next. The technical documents are in [`docs/`](docs/):

- [Architecture](docs/architecture.md): system block diagram, DSP signal chain, power tree, Stage 1 bench pin map, and operating modes.
- [Bill of materials for South Africa](docs/bom-sa.md): staged parts list with supplier links and ZAR prices checked on 27 December 2026.
- [Power budget](docs/power-budget.md): per-ear current estimates and runtime for zinc-air and Li-ion batteries.
- [Decision records](docs/decisions/): ADR-001 to ADR-003.
- [Teensy 4.1 bench firmware](firmware/teensy-bench/README.md): starter sketch for Stage 1.

> **Ear safety.** Measure the output ceiling on an IEC 711 ear simulator before any in-ear use. This is a research project, not a certified medical device.

## Licence

AGPL-3.0-or-later. See [LICENSE](LICENSE).
