# Solisona social launch templates

Status: `draft` (all posts below require Stefan's explicit review and approval before any scheduling or publishing).

Every draft is grounded in verified facts from `https://github.com/slabvolt/solisona` (AGPL-3.0-or-later): Stefan wears Phonak Audeo hearing aids, wants to break out of clinic-locked pricing and closed fitting software, starts Stage 1 on a Teensy 4.1 + Audio Shield bench prototype, targets an ADAU1787 DSP + nRF5340 BLE LE Audio Stage 2 wearable with replaceable zinc-air and drop-in Li-ion power, and gates any in-ear test on IEC 711 coupler MPO verification.

## X (Twitter)

### Option A: Standard single post (under 280 chars, 0 hashtags)

- Attach: `png/solisona-github-social-dark-1280x640.png`
- Alt text: `Solisona Matte Carbon social card showing the framed standing-wave mark, ADAU1787 DSP, nRF5340 BLE LE Audio, zinc-air and Li-ion power, IEC 711 MPO gate, and AGPL-3.0 licence.`

> Clinic-locked hearing aids cost a small fortune and lock users out of their own DSP settings. I started Solisona: an open-source, repairable BTE/RIC personal audio platform (Teensy 4.1 bench -> ADAU1787 + nRF5340 wearable, AGPL-3.0).
>
> https://github.com/slabvolt/solisona

### Option B: 3-post micro-thread (0 hashtags)

Post 1 (attach `png/solisona-github-social-dark-1280x640.png`):
> I wear Phonak Audeo hearing aids, and I got tired of clinic-locked fitting software and sealed hardware you cannot repair. So I started Solisona, an open-source BTE/RIC personal audio platform under AGPL-3.0.
>
> https://github.com/slabvolt/solisona

Post 2 (attach `png/solisona-brand-sheet-overview.png` or Stage 2 KiCad schematic export):
> Architecture split:
> - Stage 1 bench: Teensy 4.1 + Audio Shield, 4x INMP441 mics, 2x Knowles RAB receivers for C++ DSP bring-up
> - Stage 2 wearable: ADAU1787 low-latency DSP + nRF5340 for binaural BLE LE Audio, calls, and raw PCM recording
> - Power: replaceable zinc-air first, drop-in Li-ion option

Post 3:
> Hard safety rule from day one: nothing goes near an ear until the hard output ceiling (MPO) is measured on an IEC 711 ear simulator. Output boots muted until explicitly armed over serial.
>
> Schematics, BOM, power budget, and ADRs are all public in the repo. Feedback from DSP, KiCad, and audiology folks welcome.

## LinkedIn

- Target length: ~1,150 chars (crisp engineering field note, direct in-body URL, 2 hashtags)
- Attach: `png/solisona-github-social-dark-1280x640.png` and `png/solisona-github-social-light-1280x640.png` (or `png/solisona-brand-sheet-overview.png`)
- Alt text: `Solisona dual-theme hardware identity and architecture card showing ADAU1787 DSP, nRF5340 BLE LE Audio, zinc-air and Li-ion power, and IEC 711 MPO safety gate.`

> Modern hearing aids are tiny low-latency DSP computers, yet owners are locked out of their own fitting curves, firmware, and batteries.
>
> I wear Phonak Audeo hearing aids and decided to build an open alternative from scratch. The project is called Solisona, and the hardware docs, power budget, South African BOM, ADRs, and Stage 1 bench firmware are now public under AGPL-3.0-or-later:
>
> https://github.com/slabvolt/solisona
>
> The engineering path is split into two stages so audio safety and DSP quality come before miniaturization:
>
> 1. Stage 1 (bench): Teensy 4.1 + Audio Shield Rev D, 4x INMP441 MEMS mics, and 2x Knowles RAB receivers. Current starter firmware runs a 100 Hz high-pass, delay-and-subtract beamformer, 6-band filterbank, per-band gain, and a hard limiter per ear, booting muted until armed over serial.
> 2. Stage 2 (wearable): Custom PCB pairing an ADAU1787 dedicated audio DSP with an nRF5340 for binaural BLE LE Audio sync, phone calls, and raw audio recording, powered by replaceable zinc-air cells with a drop-in rechargeable Li-ion option.
>
> One non-negotiable rule: this is a DIY research platform, not a certified medical device. Nothing in the design goes into an ear until maximum power output (MPO) is measured and capped on an IEC 711 ear simulator.
>
> If you work on embedded DSP, KiCad miniaturization, BLE LE Audio, or audiology fitting algorithms (NAL-NL2, WDRC, feedback cancellation), pull requests and critical reviews are welcome.
>
> #OpenHardware #EmbeddedAudio

## Hacker News (Show HN) and Hackaday

### Show HN title (under 80 chars)

`Show HN: Solisona - Open-source, repairable BTE/RIC hearing aid platform (AGPL)`

### Show HN top comment (author context)

> Hi HN, I wear Phonak Audeo hearing aids and started Solisona because commercial hearing aids pair commodity silicon with clinic-locked software, sealed batteries, and steep markups.
>
> Repo: https://github.com/slabvolt/solisona (AGPL-3.0-or-later)
>
> Where it stands today (pre-bench / Stage 2 Rev A.2 schematic hardened):
> - Architecture, power budget, South African BOM, and ADRs 0001-0003 are written.
> - Stage 1 starter firmware targets a Teensy 4.1 + Audio Shield Rev D bench rig (4x INMP441 mics, 2x Knowles RAB receivers) with a 100 Hz HPF, delay-and-subtract beamformer, 6-band filterbank, and hard limiter per ear. WDRC and adaptive feedback cancellation are not implemented yet.
> - Stage 2 shrinks to an ADAU1787 DSP + nRF5340 wearable supporting replaceable zinc-air cells with a drop-in Li-ion option, binaural BLE LE Audio sync, and raw audio recording.
>
> Safety note: this is not a certified medical device. Output boots muted until explicitly armed over serial, and nothing goes in an ear until MPO is measured and capped on an IEC 711 coupler.
>
> Would love feedback on the ADAU1787 + nRF5340 split, feedback cancellation approaches that fit the power budget, and IEC 711 bench calibration setups.
