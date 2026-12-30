---
title: "Solisona social launch templates"
platform: canonical
status: draft
target_audience: "Open-hardware builders, DSP engineers, audiologists, and hearing-aid users"
---

# Solisona social launch templates

Status: `draft`. All posts below require Stefan's explicit review and approval before scheduling or publishing.

Every draft uses verified facts from `https://github.com/slabvolt/solisona` (AGPL-3.0-or-later): Stefan wears Phonak Audeo hearing aids, started Solisona to build a repairable alternative to clinic-locked pricing, develops Stage 1 on a Teensy 4.1 + Audio Shield bench prototype (8-band WDRC, live Web Serial control), targets a Stage 2 Rev A.3 wearable built on an ADAU1787 DSP and nRF5340 BLE LE Audio SoC with three modular battery sleds (Size 13 zinc-air, Size 675 zinc-air, and drop-in Li-ion), and gates any in-ear test on IEC 711 coupler MPO verification.

## X (Twitter)

### Option A: Standard single post (under 280 chars, 0 hashtags)

- Attach: `png/solisona-github-social-dark-1280x640.png`
- Alt text: `Solisona dark charcoal and translucent teal social card showing the ADAU1787 DSP, nRF5340 BLE LE Audio SoC, three modular battery sleds (Size 13 zinc-air, Size 675 zinc-air, drop-in Li-ion), an acoustic sine wave, a dotted 11 mm cardioid polar pattern, and the IEC 711 MPO ear-safety gate.`

> I wear Phonak hearing aids and got tired of clinic-locked fitting software and sealed shells. Building Solisona in the open: Teensy 4.1 bench DSP now, ADAU1787 + nRF5340 wearable with modular Size 13, Size 675, and Li-ion sleds next. AGPL-3.0-or-later: https://github.com/slabvolt/solisona

### Option B: 3-post micro-thread (0 hashtags)

Post 1 (attach `png/solisona-github-social-dark-1280x640.png`):

> Commercial hearing aids lock basic EQ tweaks behind clinic visits and seal the battery behind glue. I am building Solisona, an open-source BTE/RIC hearing aid you can study, tune, and repair yourself: https://github.com/slabvolt/solisona

Post 2:

> Hardware path: Stage 1 runs 8-band WDRC, a dual-mic cardioid beamformer, and hard output limiting on a Teensy 4.1 bench. Stage 2 Rev A.3 shrinks to an ADAU1787 DSP (audio path target under 6 to 8 ms) + nRF5340 BLE LE Audio SoC with three swap-in sleds: Size 13 zinc-air, Size 675 zinc-air, and drop-in Li-ion.

Post 3:

> Ear safety comes first: nothing goes in an ear until the hard output ceiling (MPO) is measured on an IEC 711 ear simulator. Schematics, CAD shells, firmware, and ADRs are all AGPL-3.0-or-later. Hardware, DSP, and audiology contributors are welcome.

## Bluesky (under 300 graphemes, mandatory alt text)

- Attach: `png/solisona-github-social-dark-1280x640.png`
- Alt text: `Solisona Rev A.3 open-source hearing aid card on matte charcoal with translucent teal polycarbonate battery sled callouts (Size 13, Size 675, drop-in Li-ion), ADAU1787 and nRF5340 chip diagrams, acoustic waveform, cardioid beamformer polar plot, and IEC 711 MPO safety notice.`

> Building Solisona, an open-source, repairable BTE/RIC hearing aid (AGPL-3.0-or-later). Stage 1 runs 8-band WDRC on a Teensy 4.1 bench; Stage 2 Rev A.3 targets ADAU1787 DSP + nRF5340 LE Audio with modular Size 13, Size 675, and Li-ion sleds. IEC 711 MPO verified before in-ear use: https://github.com/slabvolt/solisona

## LinkedIn (peer-to-peer engineering field note, 2 hashtags)

- Attach: `png/solisona-github-social-dark-1280x640.png`
- Alt text: `Solisona Rev A.3 architecture overview card showing modular battery sleds, ADAU1787 DSP, nRF5340 BLE LE Audio SoC, 8-band WDRC acoustic waveform, and 11 mm cardioid beamformer.`

> Hearing aids cost thousands of dollars and still lock basic fitting adjustments behind proprietary clinic software and glued shells.
>
> I wear Phonak Audeo aids and started Solisona to see how far an open, repairable BTE/RIC design can go. The repository is public under AGPL-3.0-or-later: https://github.com/slabvolt/solisona
>
> The architecture splits the problem into two stages:
> 1. Stage 1 (bench): Teensy 4.1 + Audio Shield running an 8-band WDRC chain, 11 mm dual-mic cardioid beamformer, hard MPO limiter, and live Web Serial control.
> 2. Stage 2 (Rev A.3 wearable): Analog Devices ADAU1787 is targeted to keep the hearing-aid audio path under 6 to 8 ms while a Nordic nRF5340 handles Bluetooth LE Audio (HAP, TMAP, CSIP binaural sync) and sleeps between events.
>
> Power is modular by design: three swap-in sleds for Size 13 zinc-air, Size 675 zinc-air, or a drop-in Li-ion cell, held together with small screws instead of glue.
>
> One non-negotiable rule: no receiver goes in an ear until the hard output ceiling (MPO) is measured on an IEC 711 ear simulator. This is a research project, not a certified medical device.
>
> If you work on low-power audio DSP, KiCad HDI layout, 3D-printed shells, or audiology, the schematics, ADRs, and firmware are open for review.
>
> #OpenHardware #DSP
