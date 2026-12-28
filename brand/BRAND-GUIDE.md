# Solisona brand guide

Solisona is an open-source, repairable behind-the-ear (BTE/RIC) personal audio and hearing aid platform published under AGPL-3.0-or-later at `https://github.com/slabvolt/solisona`.

The visual identity pairs two industrial hardware themes: Field-Series Silver (light) and Matte Carbon (dark). Both use the same framed standing-wave encoder mark, rigid 90-degree geometry, hairline blueprint grids, and technical typography. There are no ear-helix icons, BTE-hook silhouettes, soft pastels, or clinical wellness tropes anywhere in the system.

## Dual-theme colour system

All text pairings below were verified with Python against WCAG 2.1 contrast rules. Primary text passes AAA; secondary and accent text pass AA (>= 4.5:1). Design tokens live in `tokens.css` and `tokens.json`.

### Light theme: Field-Series Silver

| Token | Hex | Role | Contrast ratio | Rating |
| --- | --- | --- | --- | --- |
| `--sol-bg-canvas` | `#F7F7F5` | Primary off-white canvas | - | Base |
| `--sol-bg-surface` | `#EFEFEF` | Anodized silver surface and panels | - | Surface |
| `--sol-border-grid` | `#D4D4D8` | 1px structural hairline grid | - | Hairline |
| `--sol-fg-primary` | `#111113` | Primary jet carbon ink | 17.58:1 on canvas, 16.40:1 on surface | AAA |
| `--sol-fg-secondary` | `#52525B` | Secondary graphite telemetry | 7.21:1 on canvas, 6.72:1 on surface | AAA / AA |
| `--sol-accent-signal` | `#FF4D00` | Signal orange fills, mark index bar, large UI | 3.10:1 on canvas (UI/large only); 5.67:1 with `#111113` badge ink | AA Large / AA |
| `--sol-accent-signal-text` | `#C43800` | Signal orange small text and links on light | 5.00:1 on canvas, 4.67:1 on surface; 5.37:1 with `#FFFFFF` | AA |

Never use `#FF4D00` for body copy or small labels on light backgrounds. Use `#C43800` for small text on `#F7F7F5` and `#EFEFEF`, and reserve `#FF4D00` for graphic fills, the encoder index bar, and solid badges carrying `#111113` text.

### Dark theme: Matte Carbon

| Token | Hex | Role | Contrast ratio | Rating |
| --- | --- | --- | --- | --- |
| `--sol-bg-canvas` | `#0F1012` | Primary anodized black canvas | - | Base |
| `--sol-bg-surface` | `#18191C` | Matte carbon surface and panels | - | Surface |
| `--sol-border-grid` | `#2A2B30` | 1px structural hairline grid | - | Hairline |
| `--sol-fg-primary` | `#F5F5F7` | Primary white telemetry ink | 17.48:1 on canvas, 16.14:1 on surface | AAA |
| `--sol-fg-secondary` | `#A1A1AA` | Secondary steel labels | 7.43:1 on canvas, 6.86:1 on surface | AAA / AA |
| `--sol-accent-signal` | `#FF4500` | Solar vermilion accent, mark index bar, badges | 5.53:1 on canvas, 5.11:1 on surface | AA |
| `--sol-accent-highlight` | `#FFB000` | Solar amber center peak bar and active telemetry | 10.39:1 on canvas, 9.59:1 on surface | AAA |

When placing text inside a `#FF4500` or `#FFB000` badge on dark mode, use `#0F1012` dark ink (5.53:1 on vermilion, 10.39:1 on amber).

## Typography

| Role | Typeface | Weights | Tracking and usage |
| --- | --- | --- | --- |
| Display and wordmark | Space Grotesk | 500, 600, 700 | Tight tracking (`-0.03em`) for headlines; `+0.10em` uppercase for the `SOLISONA` wordmark. |
| Body and UI | Inter | 400, 500, 600 | Base 16px, line-height 1.5, plain sentence case. |
| Telemetry and specs | JetBrains Mono | 400, 500, 600 | Uppercase with `+0.06em` to `+0.12em` tracking for chip IDs, firmware tags, and coordinates. |

## Mark geometry and clear space

The Solisona mark is a framed standing-wave encoder built on an exact `64 x 64` coordinate grid centered at `x = 32`:

- Outer frame: `58 x 58` square (`x=3, y=3`), 90-degree corners, `2px` stroke, with four `6 x 6` corner registration datums.
- Standing wave: 7 vertical bars (`4px` wide, `6.5px` pitch, `2.5px` gap, baseline at `y=49`) peaking symmetrically on bar 4 (`x=30..34`).
- Baseline datum rail: `43 x 2` bar (`x=10.5, y=52`) spanning the exact outer edges of bars 1 and 7.
- Encoder index bar: `8 x 3.5` block (`x=28, y=6.5`) centered above the peak bar.

In Light mode (`svg/solisona-mark-light.svg`), all structural strokes and bars use `#111113` and the index bar uses `#FF4D00`. In Dark mode (`svg/solisona-mark-dark.svg`), structural strokes and outer bars use `#F5F5F7`, the index bar uses `#FF4500`, and the center peak bar uses `#FFB000`.

Keep clear space equal to at least 25% of the mark width (`16` units on the `64 x 64` grid) on all four sides. Minimum rendered size for the full 7-bar mark is `24px`. Below `24px`, use the simplified 5-bar favicon (`svg/solisona-favicon.svg`, `png/solisona-favicon-16.png`, `png/solisona-favicon-32.png`), which removes corner ticks and thickens the frame to `3px` for crisp pixel alignment.

Do not round the outer frame corners, add gradients or drop shadows, recolour the bars into rainbow gradients, or pair the mark with ear or medical icons.

## PCB silkscreen guidelines

The two silkscreen files are built as 1-bit pure `#FFFFFF` filled vector paths with no strokes, no opacity, and no `<text>` elements, so KiCad imports them without font substitution or thin-line collapse:

- `svg/solisona-pcb-silkscreen-mark.svg` (`64 x 64` viewBox): place at `8 mm x 8 mm` minimum. At `8 mm` physical width, the outer frame is `0.31 mm`, corner datums are `0.25 mm`, and standing-wave bars are `0.50 mm`, all above the `0.15 mm` JLCPCB and PCBWay silkscreen minimum.
- `svg/solisona-pcb-silkscreen-lockup.svg` (`290 x 64` viewBox): place at `24 mm` width minimum so every letter stroke (`4.2` units) prints at `>= 0.34 mm`.

Place silkscreen marks on `F.SilkS` or `B.SilkS` with at least `0.5 mm` clearance from exposed copper pads and vias. Both files have been checked against matte black (`#141517`) and green (`#14532D`) solder masks.

## Voice and copy rules

Write like a hardware and DSP engineer documenting a real bench project. Keep sentences plain, specific, and grounded in what actually exists in `slabvolt/solisona`.

- Lead with concrete hardware facts: ADAU1787 DSP, nRF5340 BLE LE Audio, replaceable zinc-air and drop-in Li-ion power, Stage 1 Teensy 4.1 bench prototype, AGPL-3.0-or-later licence.
- Never frame Solisona as a certified medical device. Whenever output audio, fitting, or wearable testing comes up, keep the IEC 711 ear-simulator MPO verification requirement visible.
- Avoid medical-brochure phrasing ("empowering your hearing journey", "assistive wellness") and avoid em dashes or hype adjectives.

Approved short taglines:

- Open-source, repairable personal audio hardware.
- Replaceable power, open DSP firmware, binaural sync, and zero clinic lock-in.

## GitHub README light/dark banner snippet

The banners live in `brand/png/`. The snippet below uses paths relative to this guide. In `README.md` at the repository root, the same files are referenced as `brand/png/...`, and GitHub switches between them with each viewer's theme:

```html
<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="png/solisona-readme-banner-dark-1280x320.png">
    <source media="(prefers-color-scheme: light)" srcset="png/solisona-readme-banner-light-1280x320.png">
    <img alt="Solisona: open-source, repairable personal audio hardware" src="png/solisona-readme-banner-dark-1280x320.png" width="100%">
  </picture>
</p>
```

Set the GitHub repository social preview image (Settings > General > Social preview) to `png/solisona-github-social-dark-1280x640.png` (or the light variant if preferred).

## Asset inventory

- `svg/`: 9 vector masters (light mark, dark mark, mono black, mono white, light lockup, dark lockup, tuned favicon, PCB silkscreen mark, PCB silkscreen lockup).
- `png/`: 11 raster exports (512px dark and light avatars, 16px and 32px favicons, 180px Apple touch icon, 512px app icon, 1280x640 dark and light GitHub social cards, 1280x320 dark and light README banners, and the 1600x1140 overview contact sheet).
- `tokens.css` and `tokens.json`: dual-theme design tokens with `prefers-color-scheme` and `[data-theme]` support.
