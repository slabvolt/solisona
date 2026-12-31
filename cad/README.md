# Solisona Wearable Rev A.3: ergonomic BTE / RIC enclosure, modular battery sleds, and dry-and-charge dock

Parametric OpenSCAD mechanical design for the **Solisona Stage 2 Wearable (Rev A.3)** behind-the-ear (BTE / RIC) enclosure, all three hot-swappable bottom-docked battery sleds, the sealed zero-rocker shell, and the overnight dry-and-charge dock. Rendered in Solisona's frosted smoky-teal polycarbonate, brushed titanium, and charcoal brand finishes, with glue-free Torx M1.4 serviceability.

The Rev A.2 rocker shell and sled sources remain in this folder as the earlier mechanical baseline. The current sealed shell and dock are Rev A.3.

> **Ear & skin-contact safety notice.** Solisona is an open-source research hardware project (AGPL-3.0-or-later), **not** a certified medical device. Prototype enclosures printed in standard hobby SLA resin are **not** biocompatible for prolonged skin contact; use ISO 10993-5 / 10993-10 certified biocompatible SLA resin (e.g. Formlabs BioMed Clear/Black) or SLS PA12 nylon with medical-grade vapor smoothing before any human wear testing. See [SAFETY.md](../SAFETY.md).

---

## Studio Renders

| Smoky Teal (L & R Pair) | Deep Smoky Teal (L & R Pair) |
| :---: | :---: |
| ![Smoky Teal Hero](renders/hero_smoky_teal.png) | ![Deep Smoky Teal Hero](renders/hero_deep_charcoal.png) |

| Exploded Internal Assembly (Rev A.3 PCB + Dock) | All 3 Swappable Battery Sleds |
| :---: | :---: |
| ![Exploded Assembly](renders/exploded_assembly.png) | ![Battery Sled Comparison](renders/sled_comparison_all3.png) |

*Technical 4-angle orthographic inspection sheet:* [renders/orthographic_views.png](renders/orthographic_views.png)

Regenerate all studio renders from the repository root with `blender -b -P cad/render_studio.py`.

---

## Outer Envelope Dimensions (Verified from Exported STLs)

All parts are parameterized in [`params.scad`](params.scad) in millimeters (mm) with mirrorable Left/Right support (`side = "R"` / `"L"`; engraved `L`/`R` marks are applied post-mirror so text never reverses).

| Configuration | Height (Z) | Depth (Y) | Width (X) | Notes |
| --- | :---: | :---: | :---: | --- |
| **Main BTE/RIC Shell** (no sled) | `27.00 mm` | `13.45 mm` | `8.40 mm` (tapers to `6.6 mm` at RIC nose) | Houses `24.0 × 11.0 × 0.8 mm` Rev A.3 HDI PCB |
| **Assembled + Size 13 Zinc-Air Sled** (PR48) | **`36.60 mm`** (`34.0 mm` curved arc) | `13.45 mm` | `8.40 mm` | Everyday compact wearable (~25 to 30 h runtime) |
| **Assembled + Size 675 Zinc-Air Sled** (PR44) | **`40.40 mm`** | `14.01 mm` | `8.40 mm` | High-capacity extended sled (~56 h runtime) |
| **Assembled + 120 mAh Li-ion Sled** (`pouch`) | **`47.40 mm`** | `13.45 mm` | `8.40 mm` | Houses `18.0 × 10.0 × 4.5 mm` pouch + magnetic/pogo bottom charge dock (`cp1254` coin mode: `41.0 mm` H) |

### Ergonomic & Structural Specs
- **Skin-facing inner contour (`-X`):** Smooth spherical quarter-fillet (`R = 2.10 mm`) across the entire medial perimeter, zero sharp edges touching the pinna or mastoid.
- **Outer industrial face (`+X`):** Crisp flat anodized-style facet framed by a `0.65 mm` 45° bevel chamfer, recessed Solisona concentric 64° cardioid resonance mark (`5.4 mm` OD × `0.35 mm` deep, exact geometry from `brand/svg/solisona-mark-dark.svg`), recessed `R`/`L` side indicator, and 2 recessed M1.4 Torx screw counterbores.
- **Internal PCB cavity:** Sized for the `24.0 × 11.0 × 0.8 mm` rigid 6-layer HDI PCB plus `1.6 mm` top (`+X`) and `1.0 mm` bottom (`-X`) component keepout clearances, internal alignment rails, two M1.4 shell-closure screw bosses (`18.40 mm` apart at `(Y=3.4, Z=4.4)` and `(Y=3.0, Z=22.8)`), and KiCad `H1`/`H2` (`1.35 mm` NPTH). `H1` stays at KiCad `(101.35, 109.65)`, CAD `(Y=+3.95, Z=+2.95)`, as a round `Ø1.20 mm` datum. CAD `H2` is at KiCad `(119.20, 101.60)`, CAD `(Y=-4.10, Z=+20.80)`, a `19.58 mm` diagonal pitch, as a diamond pin (`1.20 × 0.90 mm`) relieved along the H1 to H2 vector. Screw bosses and PCB ledges are relieved so the board seats with positive clearance. The PCB on `main` still places `H2` at KiCad `(122.65, 109.65)`.
- **Wall thickness:** `1.15 mm` minimum structural wall (`1.4-2.1 mm` nominal across outer/inner faces).
- **Acoustic & hardware openings:**
  - **Dual end-fire MEMS mic ports (`MK1`, `MK2`, `IM73A135V01`):** Exact `11.00 mm` center-to-center spacing along the upper-rear spine (`52°`); `Ø1.2 mm` acoustic bores with `Ø2.6 × 0.55 mm` recessed hydrophobic wax-guard / mesh seats, coupled via internal acoustic channels to `MK1`/`MK2` mounted on the PCB `B.Cu` (`-X`) side.
  - **Tactile multi-function rocker (`SW1`, Omron `B3U-1000P`):** present on the Rev A.2 rocker-shell baseline, with 3 tactile grip micro-ridges for blind thumb location. The Rev A.3 sealed shell removes this opening.
  - **Status LED light-pipe (`D1` / `Q2`):** `Ø1.0 mm` pinhole with `Ø1.6 mm` chamfered bezel on the upper-rear spine.
  - **Detachable RIC exit (`J2`, Knowles `RAB-32257-000`):** Upper-front nose socket angled `-32°` over the pinna with keyed `3.0 × 3.8 mm` boot relief.
  - **Modular bottom dock (`J1`, `VBAT_IN/VBUS`, `SLED_ID`, `GND`):** Asymmetric keyed dovetail rail (offset `+1.3 mm` keyway prevents reverse insertion), positive rear snap-latch detent, and an Option B side-entry wiping-spring pocket. CAD targets Hearing-locked PCB pads at KiCad `(100.95, 105.70)` rotated 90 degrees, CAD `Y=+1.27/0/-1.27 mm`, `Z=2.55 mm` on `B.Cu`. Catalog side-entry headers Mill-Max `854-22-003-40-001101` (HSMT) and `854-22-003-20-001101` (right-angle TH) were checked against the datasheet: housing `4.04 mm` along the plunger, plunger projection `1.91 mm`, mid-stroke `0.70 mm`, so mid-stroke needs `5.25 mm` behind `B.Cu`. The measured `B.Cu`-to-wall gap is `3.53 mm`, so those housings cannot reach working compression without breaking the `1.6 mm` +X keepout or `0.60 mm` skin. The printed dock uses a side-entry pocket for 3× TE Connectivity `2336713-2` SMT spring fingers on a `0.80 mm` carrier PCB. Each finger is `1.70 mm` long, `1.10 mm` wide, `1.45 mm` free height, working range `0.80–1.15 mm`, `1.5 A`, `0.25 µm` gold, on `1.27 mm` pitch at CAD `Y=+1.27/0/−1.27 mm`. The finished pocket is `4.70 × 3.00 × 2.20 mm` behind `B.Cu`. A `0.35 mm` printed rib plus the `0.80 mm` carrier leaves `1.05 mm` compressed finger height and `0.40 mm` nominal preload. A wire slot runs from the pocket floor into each sled cavity and leaves a `0.60 mm` back wall. Pocket height is `3.00 mm` rather than `2.60 mm`: TE drawing `C-2336713` puts the contact dome `0.35 mm` from the hook tip, so aligning the dome to `Z=2.55 mm` places the finger at `Z=1.20–2.90 mm`, and a `2.60 mm` pocket centred on the pad would clip the ramp. Assembly: orient each ramp toward the PCB bottom edge (`−Z`) so the board edge rides up the ramp; align the contact dome, not the finger body centre, to `Z=2.55 mm`. The sled itself docks by sliding rear-to-front along `+Y`.

---

## Print Recommendations (SLA Resin & SLS Nylon)

Select the tolerance preset in `params.scad` before exporting:
- `process = "SLA"` → `tol = 0.15 mm` (default, calibrated for 25 to 50 µm LCD/SLA resin printers).
- `process = "SLS"` → `tol = 0.20 mm` (calibrated for PA12 SLS nylon / MJF service bureaus).

| Process | Recommended Material | Layer Height | Orientation & Supports |
| --- | --- | :---: | --- |
| **SLA Resin** (prototyping) | Translucent smoky-teal or matte charcoal tough resin (seafoam-teal dyed/painted rocker) | `0.025-0.05 mm` | Angle `30-45°` with supports on the internal cavity / split seam only; keep `+X` engraved face and `-X` skin contour support-free. |
| **SLA Biocompatible** (wear testing) | Formlabs BioMed Clear / BioMed Black (ISO 10993) | `0.05 mm` | Same `30-45°` orientation; full UV post-cure + IPA wash per manufacturer IFU. |
| **SLS / MJF** (durable daily shell) | PA12 Nylon (bead-blasted or vapor-smoothed, dyed matte black or natural silver-grey) | `0.10 mm` | Self-supporting powder bed; blow out `Ø1.0-1.2 mm` mic/LED/pogo bores thoroughly during depowdering. |

For daily wear, print in ISO 10993 tested SLA resin (Formlabs BioMed, DETAX Freeprint, Dreve FotoTec) following the manufacturer's IFU, or use vapour-smoothed biocompatible-grade PA12 SLS. Raw SLS PA12 is porous and must be vapour-smoothed or sealed. ISO 10993-5 (cytotoxicity), -10 (skin sensitisation) and -23 (skin irritation) are the minimum requirements for prolonged skin contact; check the certification listed for the chosen material. Uncoated hobby prints are only for bench fit-checks and mechanical mockups of less than 15 minutes. See [biocompatible shell materials](../docs/bench-ble-biocompatibility.md#8-biocompatible-3d-printed-shells-and-coatings-iso-10993).

---

## Mechanical Hardware BOM (Per Ear)

| Item | Specification | Qty | Purpose |
| --- | --- | :---: | --- |
| Micro-screws | **M1.4 × 5 mm** Torx T4 pan/cheese head (black-oxide or stainless) | 2 (+1 for Li-ion sled) | Glue-free split-shell & Li-ion cap closure |
| J1 wiping contacts | 3x gold wiping springs, `1.27 mm` pitch, side-entry onto `B.Cu` pads at `Z=2.55 mm` | 1 set | Modular dock `VBAT_IN/VBUS`, `SLED_ID`, `GND`. Catalog `854-22-003-40-001101` and `-20-001101` do not fit the `3.53 mm` B.Cu-to-wall gap. |
| Battery door hinge pin | `Ø1.1-1.2 mm × 7.5 mm` stainless dowel pin (or 1.15 mm brass rod) | 1 (per Zinc-Air sled) | Size 13 / Size 675 swing-out door pivot |
| Acoustic mesh | `Ø2.5 mm` hydrophobic ePTFE acoustic mesh / wax guard (Saati Acoustex / Gore) | 2 | Recessed `MK1` / `MK2` mic port protection |
| Light-pipe | `Ø1.0 mm × 3.0 mm` clear PMMA / acrylic optical rod | 1 | `D1` status LED pin-dot indicator |
| Li-ion dock contacts | `2× Ø1.6 mm` gold-plated brass charge pads + `1× Ø3.0 × 1.0 mm` N52 neodymium disc magnet | 1 set (Li-ion sled only) | Bottom magnetic charging cradle alignment |

---

## Source Files & Verified Watertight STL Index

The folder contains **18** exported STLs: 11 from the Rev A.2 rocker-shell baseline, plus 7 Rev A.3 sealed-shell and dock parts. The original 11 were compiled with OpenSCAD 2026.01.02 (Manifold backend) and checked with Python `trimesh` (watertight, single-body manifold). Later Rev A.3 DFM re-exports of the shells and sled bodies were rechecked with OpenSCAD 2021.01 and trimesh. The Rev A.2 STL files are not unchanged: later J1 Option B and H2 relocation work re-exported several of them.

### OpenSCAD Sources (`cad/`)
- `params.scad`: dimensions, tolerances (`SLA`/`SLS`), `side = "R"/"L"`, brand mark geometry, and chamfer/fillet helpers.
- `solisona_shell.scad`: Rev A.2 rocker-shell baseline, inner skin-facing shell, captive tactile rocker button, and reference PCB.
- `solisona_shell_sealed_revA3.scad`: Rev A.3 sealed zero-rocker shell with gasket channel.
- `dry_charge_dock.scad`: overnight dry-and-charge dock, lid, and silica cartridge.
- `sled_zinc_air_13.scad`: Size 13 (PR48, `Ø7.9 × 5.4 mm`) sled body and hinged swing-out door with 4 air-intake micro-vents.
- `sled_zinc_air_675.scad`: Size 675 (PR44, `Ø11.6 × 5.4 mm`) high-capacity sled body and swing-out door with 5 air-intake micro-vents.
- `sled_liion_120mah.scad`: rechargeable 120 mAh Li-ion pouch (`18 × 10 × 4.5 mm`) / Varta CP1254 coin sled with bottom magnetic/pogo charge dock and serviceable cap.
- `assembly.scad`: full assembly viewer (`assembled`, `exploded`, `sleds_compare`) in `smoky_teal` and `deep_charcoal` themes.
- `render_studio.py` and `render_revA3_dock.py`: Blender studio renders.

### Watertight STLs (`cad/stl/`)

| STL File | Watertight | Bodies | Facets | Volume (mm³) | Bounding Box (X × Y × Z mm) |
| --- | :---: | :---: | :---: | :---: | :---: |
| `solisona_shell_outer_R.stl` | Pass | 1 | 3,620 | 714.2 | `4.20 × 13.45 × 26.99` |
| `solisona_shell_inner_R.stl` | Pass | 1 | 3,128 | 712.8 | `4.83 × 13.45 × 26.98` |
| `solisona_shell_outer_L.stl` | Pass | 1 | 3,404 | 714.7 | `4.20 × 13.45 × 26.99` |
| `solisona_shell_inner_L.stl` | Pass | 1 | 3,128 | 712.8 | `4.83 × 13.45 × 26.98` |
| `solisona_rocker_button.stl` | Pass | 1 | 664 | 100.6 | `4.40 × 4.73 × 8.20` |
| `sled_zinc_air_13_body.stl` | Pass | 1 | 1,192 | 354.0 | `8.33 × 11.40 × 14.25` |
| `sled_zinc_air_13_door.stl` | Pass | 1 | 1,562 | 150.5 | `6.45 × 9.68 × 8.95` |
| `sled_zinc_air_675_body.stl` | Pass | 1 | 1,266 | 457.9 | `8.33 × 14.01 × 18.09` |
| `sled_zinc_air_675_door.stl` | Pass | 1 | 1,762 | 242.3 | `6.45 × 12.45 × 12.45` |
| `sled_liion_120mah_body.stl` | Pass | 1 | 1,640 | 708.7 | `8.33 × 12.90 × 25.25` |
| `sled_liion_120mah_cap.stl` | Pass | 1 | 944 | 522.2 | `2.25 × 12.90 × 19.90` |

---

## On-ear alignment and eyeglasses clearance check

The dual end-fire `IM73A135V01` microphones are spaced 11.00 mm apart at 52° along the upper spine. With the shell seated behind the pinna, confirm that the line between MK1 and MK2 is within ±15° of horizontal, so the beamformer's null points rearward. Check the superior nose thickness (≤ 6.5–7.5 mm) against 4–6 mm eyeglass temples by wearing skin-safe fit-check shells with both thin wire and thick acetate frames for 2 hours or more. See [BTE/RIC ergonomics](../docs/bench-ble-biocompatibility.md#7-pinna-anthropometry-and-bteric-ergonomics).

---

## Remaining mechanical notes for Rev A.3 / Rev B

The Rev A.2 rocker shell, captive rocker, and `solisona_rocker_button.stl` remain in this folder as the earlier baseline. The sealed shell and dock below are already in the OpenSCAD sources and STLs.

Sweat and humidity items that CAD can carry, without claiming an assembled ingress rating:

- Keep the `Ø2.6 × 0.55 mm` recessed mic seats and make the hydrophobic ePTFE membranes easy for the user to replace.
- The sealed shell already includes a silicone perimeter gasket channel on the split seam.
- Specify `0.25 µm` gold on the 3× TE Connectivity `2336713-2` `J1` sled contacts.
- Keep the status LED light-pipe sealed; it is the visible recording indicator.

No assembled Solisona ingress rating is claimed. Any rating has to be tested on the finished shell.

---

## Rev A.3 sealed zero-rocker shell and overnight dry-and-charge dock

Two mechanical additions for **Rev A.3**, built from the same `params.scad` geometry and finished in the frosted smoky-teal polycarbonate, brushed titanium and matte charcoal palette. The Rev A.2 rocker-shell sources remain as the earlier baseline. Several Rev A.2 STLs were later re-exported for J1 and H2 DFM, so they are not frozen at the first export.

| Sealed Rev A.3 Shell | Dry-and-Charge Dock |
| :---: | :---: |
| ![Sealed Rev A.3 shell](renders/sealed_shell_revA3.png) | ![Dry-and-charge dock](renders/dry_charge_dock.png) |

Regenerate these two renders from the repository root with `blender -b -P cad/render_revA3_dock.py` (Cycles, 48 samples, OpenImageDenoise).

### Sealed Zero-Rocker Shell (`solisona_shell_sealed_revA3.scad`)

- **No rocker:** the `SW1` rocker pocket and captive button are removed, leaving a continuous rear spine. Tap gestures are expected from a PCB IMU. On `main`, the wearable PCB still has `SW1` and no BMI270, so this shell does not yet match the current board. See [docs/hardware-wearable-revA.md](../docs/hardware-wearable-revA.md).
- **Gasket channel:** a `0.60 × 0.25 mm` peripheral channel is cut into the floor of the outer-half alignment groove, centred on the inner-half tongue. It takes a `0.70 mm` silicone cord.
- **Compression relief:** the inner tongue is shortened by `0.15 mm` (tip at `X = 0.55`, clear of the `Ø1.0 mm` LED bore tangent at `X = 0.50`). Pocket height is `lip_groove_d 0.79 + gasket_d 0.25 - 0.55 = 0.49 mm`, so the `2× M1.4` Torx screws compress the cord by `0.21 mm` (30%). The previous `gasket_d = 0.50 mm` left a `0.74 mm` pocket and a `0.04 mm` leak gap.
- **J1 Option B:** side-entry wiping pocket onto CAD `B.Cu` pads at `Y=+1.27/0/-1.27`, `Z=2.55`. Catalog 854 right-angle and HSMT housings were rejected on stack-up. See the dock note above.
- **H2 relocated in CAD:** diamond pin at CAD `(Y=-4.10, Z=+20.80)`, clear of the RIC socket, so the CAD pin can enter a PCB hole at that location.
- **Open hardware and CAD items on `main`:** confirm the `0.70 mm` silicone cord and 30% compression on a printed seam. The PCB on `main` still has `J1` at KiCad `(104.8, 109.5)` and `H2` at KiCad `(122.65, 109.65)`, while CAD now uses Option B pads at `(100.95, 105.70)` and relocated `H2` at `(119.20, 101.60)`. The Rev A.3 Option B PCB alignment has not merged. The PCB also still has `SW1` and no BMI270.
- **Unchanged interfaces:** `24.0 × 11.0 × 0.8 mm` PCB cavity, `1.27 mm` 3-pin bottom dock compatible with all 3 battery sleds, `11.00 mm` end-fire mic ports with `Ø2.6 × 0.55 mm` recessed ePTFE seats, `2× M1.4` Torx screws, and the recessed concentric 64 degree cardioid mark with `L`/`R` indicator.
- `part` options: `assembly`, `outer`, `inner`, `gasket` (reference cord, not printed), `pcb`.

### Dry-and-Charge Dock (`dry_charge_dock.scad`)

| Part | Bounding box (X × Y × Z mm) | Notes |
| --- | :---: | --- |
| Base `dry_dock_base.stl` | `88.0 × 58.0 × 27.6` | Two contoured L/R cradle pockets (`5.0 mm` deep) with finger scoops; contact wall behind each cradle with `2× Ø2.6 mm` charge-pad seats on the Li-ion `4.54 mm` pitch and a centre `Ø3.2 mm` magnet pocket; electronics bay underneath the deck for a USB-C breakout + TP4056 board; rear `9.2 × 3.4 mm` USB-C cutout; `4×` corner posts with `Ø4.2 mm` magnet pockets. |
| Lid `dry_dock_lid.stl` | `88.0 × 58.0 × 9.2` | Magnetic snap-fit skirt lid with a `1.4 × 0.9 mm` peripheral silicone gasket groove and `4×` magnet pads. Modelled outer face down for printing. |
| Silica cartridge `dry_dock_silica_cartridge.stl` | `24.0 × 36.0 × 13.6` | Removable open-top basket located by guide ribs, `1.2 mm` vent slots in walls and floor so `2-4 mm` silica beads stay in; pour out to recharge. |

Closed dock height is `30.8 mm` (`27.6 + 3.2 mm` lid plate). The cradles accept aids fitted with the Li-ion sled (longest, `47.4 mm`) or either zinc-air sled; zinc-air aids are stored switched off or with the battery door open, since zinc-air cells need air.

Print notes: base open side up (electronics bay opens downward), lid outer face down, cartridge open top up. SLA `0.05 mm` or FDM PETG `0.16-0.2 mm`; the dock needs no supports except possibly the USB-C cutout roof on FDM.

### New STL Verification (trimesh)

| STL File | Watertight | Bodies | Facets | Volume (mm³) | Bounding Box (X × Y × Z mm) |
| --- | :---: | :---: | :---: | :---: | :---: |
| `solisona_shell_sealed_revA3_outer_R.stl` | Pass | 1 | 3,752 | 724.6 | `4.20 × 13.45 × 26.99` |
| `solisona_shell_sealed_revA3_inner_R.stl` | Pass | 1 | 3,026 | 736.2 | `4.68 × 13.45 × 26.98` |
| `solisona_shell_sealed_revA3_outer_L.stl` | Pass | 1 | 3,536 | 725.2 | `4.20 × 13.45 × 26.99` |
| `solisona_shell_sealed_revA3_inner_L.stl` | Pass | 1 | 3,026 | 736.2 | `4.68 × 13.45 × 26.98` |
| `dry_dock_base.stl` | Pass | 1 | 4,750 | 38,405.5 | `88.00 × 58.00 × 27.60` |
| `dry_dock_lid.stl` | Pass | 1 | 2,698 | 19,515.2 | `88.00 × 58.00 × 9.20` |
| `dry_dock_silica_cartridge.stl` | Pass | 1 | 852 | 2,835.3 | `24.00 × 36.00 × 13.60` |

All 18 STLs (11 Rev A.2 + 7 new) are watertight, single-body manifolds. Fit checks with OpenSCAD intersections: seated L/R Li-ion aids vs base, cartridge vs base, and closed lid vs base show no solid overlap.
