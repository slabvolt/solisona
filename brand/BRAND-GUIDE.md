# Solisona brand guide

Solisona is an open-source, repairable behind-the-ear (BTE/RIC) hearing aid platform published under AGPL-3.0-or-later at `https://github.com/slabvolt/solisona`.

The visual direction pairs translucent smoky teal polycarbonate surfaces with a deep matte charcoal backdrop, cool seafoam-teal ambient light, crisp 45-degree PCB traces, flowing acoustic sine waves, and a dotted cardioid polar pattern. A cool porcelain light companion covers GitHub light mode and technical documentation. The system avoids ear-helix icons, BTE-hook silhouettes, beige wellness palettes, and clinic brochure clichés.

## Dual-theme colour system

Every text pairing below was verified with Python against WCAG 2.1 contrast rules. All text pairings pass AA (>= 4.5:1) and all primary pairings pass AAA (>= 7.0:1). Machine-readable tokens live in `tokens.css` and `tokens.json`.

### Dark flagship (primary)

| Token | Value | Role | Contrast on `#0B0F12` | Contrast on `#11171B` | Rating |
| --- | --- | --- | --- | --- | --- |
| `--sol-bg-canvas` | `#0B0F12` | Deep matte charcoal canvas | Base | - | Base |
| `--sol-bg-surface` | `#11171B` | Elevated obsidian surface | - | Base | Surface |
| `--sol-bg-glass` | `rgba(20, 38, 42, 0.55)` | Translucent polycarbonate card (effective `#101C1F`) | 15.64:1 (primary ink) | - | AAA |
| `--sol-border-hairline` | `#233A3F` | Structural hairline border | - | - | Border |
| `--sol-ink-primary` | `#EEF4F5` | Wordmark, headings, primary copy | 17.31:1 | 16.26:1 | AAA |
| `--sol-ink-muted` | `#9BB3B8` | Subtitles, secondary copy, captions | 8.74:1 | 8.20:1 | AAA |
| `--sol-accent` | `#4FD1C5` | Primary seafoam-teal accent | 10.32:1 | 9.69:1 | AAA |
| `--sol-accent-bright` | `#64E3D6` | Active states, core node, waveform peak | 12.37:1 | 11.62:1 | AAA |
| `--sol-trace-cyan` | `#2A8C8C` | PCB trace bus and polar guides | 4.79:1 | - | AA |
| `--sol-warning` | `#F5B841` | IEC 711 MPO ear-safety notice | 10.83:1 | - | AAA |

Button text `#0B0F12` on `#4FD1C5` measures 10.32:1 (AAA).

### Light companion (GitHub light and documentation)

| Token | Value | Role | Contrast on `#F5F8F8` | Contrast on `#EAF0F0` | Rating |
| --- | --- | --- | --- | --- | --- |
| `--sol-bg-canvas` | `#F5F8F8` | Cool porcelain canvas | Base | - | Base |
| `--sol-bg-surface` | `#EAF0F0` | Elevated surface and frosted card | - | Base | Surface |
| `--sol-border-hairline` | `#C9D8DA` | Structural hairline border | - | - | Border |
| `--sol-ink-primary` | `#0E1619` | Wordmark, headings, primary copy | 17.14:1 | 15.88:1 | AAA |
| `--sol-ink-muted` | `#44585D` | Subtitles, secondary copy, captions | 7.02:1 | 6.51:1 | AAA / AA |
| `--sol-accent` | `#0E7470` | Deep seafoam-teal accent | 5.24:1 | 4.86:1 | AA |
| `--sol-accent-bright` | `#0B5E5B` | Hover and high-emphasis accent | 7.11:1 | 6.59:1 | AAA / AA |
| `--sol-warning` | `#945B00` | IEC 711 MPO ear-safety notice | 5.24:1 | - | AA |

White button text `#FFFFFF` on `#0E7470` measures 5.60:1 (AA).

## Mark and wordmark

The Solisona mark is a concentric acoustic resonance emblem built from three filled geometric paths: a full outer precision ring, an inner concentric phase ring with a 64-degree forward aperture referencing directional beamforming, and a solid centre resonance node.

Keep at least 25% of the mark's width as clear space on every side. Do not stretch the mark, apply drop shadows behind the monochrome variants, or swap the forward aperture to a literal ear outline.

The primary wordmark sets `SOLISONA` in light uppercase `Jost` (weight 300) with `+0.28em` tracking, paired with `OPEN SOURCE HEARING AID` in `JetBrains Mono` and a short seafoam-teal accent rule between them. Both `O` letters are custom split forms of the Jost Light `O`: a horizontal stencil gap cuts the ring at 3 o'clock and at 9 o'clock, and each gap is twice the stroke thickness of the `O`, so the stroke weight, overshoot, and baseline stay aligned with `S`, `L`, `I`, `N`, and `A`. The lockup SVGs and the PCB silkscreen lockup store this wordmark as outlined filled paths, so it renders the same on machines without Jost installed.

## Typography

Use `Jost` (Google Fonts, weights 300, 400, 500, and 600) for the wordmark, display titles, body copy, documentation, and web UI, with `font-feature-settings: "ss01" 1` so the lowercase `a` is single-story. Set body copy at a 16px base with 1.5 line-height. Use `JetBrains Mono` for IC part numbers (`ADAU1787`, `nRF5340`), battery sled specifications, revision stamps (`REV A.3`), and telemetry labels.

## Graphic language and hardware accuracy

Technical cards, banners, and landing pages combine three recurring motifs: translucent smoky teal polycarbonate cards with hairline borders, 45-degree chamfered PCB trace buses with circular vias, and a multi-strand acoustic sine wave feeding a mathematical dotted cardioid polar plot (`r(theta) = a * (1 + cos(theta))`).

Every public visual must reflect the real hardware in `slabvolt/solisona`. Never use generic placeholder Li-Po mAh labels. State the real specifications:

- Dual-chip Stage 2 wearable (Rev A.3): Analog Devices `ADAU1787` low-power audio DSP/codec (8-band WDRC, audio path target under 6 to 8 ms) paired with Nordic `nRF5340` dual-core Bluetooth LE Audio SoC (HAP, TMAP, CSIP binaural sync).
- Three modular battery sleds: Size 13 zinc-air (primary replaceable), Size 675 zinc-air (extended runtime), and a drop-in rechargeable Li-ion sled.
- Acoustic processing: 8-band WDRC targeting NAL-NL2 gains and an 11 mm dual-microphone cardioid beamformer.
- Development path: Stage 1 Teensy 4.1 + Audio Shield bench prototype leading to the Stage 2 Rev A.3 wearable PCB, licensed under `AGPL-3.0-or-later`.
- Ear safety: include the notice that hard output ceiling (MPO) must be verified on an IEC 711 ear simulator before any in-ear test, and that Solisona is a research project, not a certified medical device.

## PCB silkscreen assets

`svg/solisona-pcb-silkscreen-mark.svg` (10 mm x 10 mm) and `svg/solisona-pcb-silkscreen-lockup.svg` (36 mm x 7.8 mm) use 1-bit pure `#FFFFFF` filled `<path>` geometry with zero strokes, zero `<text>` nodes, and zero gradients. At 5 mm minimum mark size, the narrowest ring width is 0.29 mm, well above the 0.15 mm silkscreen floor of standard PCB fabs. Import directly onto `F.SilkS` or `B.SilkS` in KiCad Footprint Editor.

## Asset inventory

- `svg/solisona-mark-{dark,light,mono-black,mono-white}.svg`: standalone concentric marks.
- `svg/solisona-lockup-{dark,light}.svg`: horizontal mark and wide-tracked split-O Jost wordmark lockups, fully outlined.
- `svg/solisona-favicon.svg`: rounded-square dark favicon with ambient teal glow.
- `svg/solisona-pcb-silkscreen-{mark,lockup}.svg`: 1-bit KiCad silkscreen filled-path vectors. The lockup carries the outlined split-O Jost wordmark.
- `png/solisona-avatar-512-{dark,light}.png`: 512x512 square profile avatars.
- `png/solisona-favicon-{16,32}.png`, `png/solisona-apple-touch-180.png`, `png/solisona-icon-512.png`: web and app icon set.
- `png/solisona-github-social-{dark,light}-1280x640.png`: 1280x640 GitHub social preview cards (Rev A.3).
- `png/solisona-readme-banner-{dark,light}-1280x320.png`: 1280x320 README header banners wired through `<picture>` for automatic GitHub dark and light switching.
- `png/solisona-brand-sheet-overview.png`: single-sheet visual reference of the full dual-theme kit.
