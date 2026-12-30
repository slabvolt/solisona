# ADR-002: Modular, repairable power and shell

## Status

Accepted

## Date

2026-12-27

## Context

Stefan wants the hearing aid to be repairable and customisable, to run from a replaceable battery first, and to accept a rechargeable battery as an option later.

Commercial hearing aids are often glued or sealed, so a failed receiver, microphone, or battery contact means replacing the device or sending it away. Receivers in RIC aids sit in the ear canal, where wax and moisture shorten their life, and microphones clog with debris. These are the parts most likely to need replacement.

Zinc-air hearing-aid cells (Size 13, Size 312, Size 675) are sold everywhere, including South African supermarkets, and deliver about 1.4 V nominal, falling toward 0.9 V as they discharge. They have relatively high internal resistance, so their voltage sags under the current bursts of a Bluetooth radio. Lithium-ion cells deliver 3.0 to 4.2 V and handle those bursts, but need charging circuitry and protection.

Radio transmit bursts can also couple into the microphone and DSP analog supply and show up as audible noise.

## Decision

### Shell and modules

Build the BTE/RIC shell as four modules held together with small screws, with no glue or potting:

1. **Main PCB** with the ADAU1787, nRF5340, and power regulators, inside a two-piece 3D-printed shell.
2. **Detachable RIC wire and Knowles balanced armature receiver**, plugged into a micro 2-pin connector at the nose of the shell.
3. **Swappable battery door or sled** on spring contacts.
4. **Microphone ports** with replaceable mesh or wax filters.

Microphone and receiver acoustic paths are kept separate inside the shell to limit internal feedback.

### Battery

- **First: zinc-air.** The battery bay accepts a Size 13 cell, with a Size 675 option for longer runtime and better tolerance of current peaks. A boost converter raises the cell voltage (0.9 to 1.45 V) to an intermediate bus of about 2.1 V. The candidate boost converter is the TI TPS61099, which operates from 0.7 V input.
- **Later: rechargeable.** A drop-in Li-ion sled, either a Varta CP1254 A4 coin cell (70 mAh nominal / 77 mAh typical, 4.30 V charge) or a 100 to 130 mAh pouch along the shell spine, with its own charger and gold charging pads. A buck converter brings the Li-ion voltage down to the same 2.1 V bus.
- The two battery options feed one reverse-polarity-protected intermediate bus, so the rest of the board does not change between them.

### Power rails

From the 2.1 V bus, separate regulators feed:

- a 1.8 V ultra-low-noise analog rail for the ADAU1787 AVDD and the MEMS microphones,
- a 1.8 V digital and RF rail for the nRF5340 and the ADAU1787 IOVDD,
- a 0.9 V rail for the ADAU1787 DVDD.

Splitting the analog rail from the digital and RF rail keeps radio current spikes out of the microphone and converter supplies. For efficiency at milliamp loads, the 1.8 V digital and 0.9 V rails use nano-quiescent buck converters such as the TI TPS62840 where the input voltage allows it, and a low-noise LDO is kept for the small analog microphone and DSP load. See [the power budget](../power-budget.md).

## Alternatives considered

### Rechargeable only

- Pros: no cell purchases, better peak current, simpler contacts.
- Cons: Stefan asked for a replaceable battery first. A sealed rechargeable cell is also harder to replace when it wears out.
- Rejected as the only option. Kept as the drop-in sled.

### Glued or potted shell

- Pros: smaller, better sealed against sweat.
- Cons: receivers, microphones, and batteries cannot be replaced without damage.
- Rejected because repairability is a requirement. Sealing is handled with gaskets and replaceable filters instead.

### One shared regulator for analog and digital

- Pros: fewer parts and less area.
- Cons: RF bursts on a shared rail couple into the audio path.
- Rejected.

### LDO regulators for every rail

- Pros: low noise, simple.
- Cons: an LDO dropping 3.7 V to 1.8 V, or 1.8 V to 0.9 V, loses a large share of the energy as heat.
- Rejected for the digital rails. An LDO stays on the low-current analog rail.

## Consequences

- The shell needs space for a battery bay that fits both a zinc-air door and a Li-ion sled, which sets a lower bound on shell size. Size 675 needs a larger bay than Size 13.
- Spring contacts and connectors add parts and possible failure points, but each one can be replaced.
- Zinc-air suits hearing-aid mode and occasional Bluetooth control. Long calls, music streaming, and raw audio transmission draw higher peak currents, where the Li-ion sled is the better choice.
- The printed shell material must be suitable for skin contact. Material choice and biocompatibility are still open.
- Charging the Li-ion sled uses the overnight dry-and-charge dock CAD in [cad/README.md](../../cad/README.md). The dock has magnetic charge contacts for the Li-ion sled and a silica-gel bay. It has not been printed or electrically tested.
