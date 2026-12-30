# Solisona Wearable Rev A.2 — Ergonomic BTE / RIC Enclosure & Modular Battery Sleds

Parametric OpenSCAD mechanical design for the **Solisona Stage 2 Wearable (Rev A.2)** behind-the-ear (BTE / RIC) enclosure and all three hot-swappable bottom-docked battery sleds. Rendered in Solisona's **frosted smoky-teal polycarbonate**, **brushed titanium**, and **charcoal** brand finishes, with genuine behind-the-ear wearability, glue-free Torx M1.4 serviceability, and zero medical-blob styling.

> **Ear & skin-contact safety notice.** Solisona is an open-source research hardware project (AGPL-3.0-or-later), **not** a certified medical device. Prototype enclosures printed in standard hobby SLA resin are **not** biocompatible for prolonged skin contact; use ISO 10993-5 / 10993-10 certified biocompatible SLA resin (e.g. Formlabs BioMed Clear/Black) or SLS PA12 nylon with medical-grade vapor smoothing before any human wear testing. See [SAFETY.md](../SAFETY.md).

---

## Studio Renders

| Smoky Teal (L & R Pair) | Deep Smoky Teal (L & R Pair) |
| :---: | :---: |
| ![Smoky Teal Hero](renders/hero_smoky_teal.png) | ![Deep Smoky Teal Hero](renders/hero_deep_charcoal.png) |

| Exploded Internal Assembly (Rev A.2 PCB + Dock) | All 3 Swappable Battery Sleds |
| :---: | :---: |
| ![Exploded Assembly](renders/exploded_assembly.png) | ![Battery Sled Comparison](renders/sled_comparison_all3.png) |

*Technical 4-angle orthographic inspection sheet:* [renders/orthographic_views.png](renders/orthographic_views.png)

Regenerate all studio renders from the repository root with `blender -b -P cad/render_studio.py`.

---

## Outer Envelope Dimensions (Verified from Exported STLs)

All parts are parameterized in [`params.scad`](params.scad) in millimeters (mm) with mirrorable Left/Right support (`side = "R"` / `"L"`; engraved `L`/`R` marks are applied post-mirror so text never reverses).

| Configuration | Height (Z) | Depth (Y) | Width (X) | Notes |
| --- | :---: | :---: | :---: | --- |
| **Main BTE/RIC Shell** (no sled) | `27.00 mm` | `13.45 mm` | `8.40 mm` (tapers to `6.6 mm` at RIC nose) | Houses `24.0 × 11.0 × 0.8 mm` Rev A.2 HDI PCB |
| **Assembled + Size 13 Zinc-Air Sled** (PR48) | **`36.60 mm`** (`34.0 mm` curved arc) | `13.45 mm` | `8.40 mm` | Everyday compact wearable (~25–30 h runtime) |
| **Assembled + Size 675 Zinc-Air Sled** (PR44) | **`40.40 mm`** | `14.01 mm` | `8.40 mm` | High-capacity extended sled (~56 h runtime) |
| **Assembled + 120 mAh Li-ion Sled** (`pouch`) | **`47.40 mm`** | `13.45 mm` | `8.40 mm` | Houses `18.0 × 10.0 × 4.5 mm` pouch + magnetic/pogo bottom charge dock (`cp1254` coin mode: `41.0 mm` H) |

### Ergonomic & Structural Specs
- **Skin-facing inner contour (`-X`):** Smooth spherical quarter-fillet (`R = 2.10 mm`) across the entire medial perimeter — zero sharp edges touching the pinna or mastoid.
- **Outer industrial face (`+X`):** Crisp flat anodized-style facet framed by a `0.65 mm` 45° bevel chamfer, recessed Solisona concentric 64° cardioid resonance mark (`5.4 mm` OD × `0.35 mm` deep, exact geometry from `brand/svg/solisona-mark-dark.svg`), recessed `R`/`L` side indicator, and 2 recessed M1.4 Torx screw counterbores.
- **Internal PCB cavity:** Sized for the `24.0 × 11.0 × 0.8 mm` rigid 6-layer HDI PCB plus `1.6 mm` top (`+X`) and `1.0 mm` bottom (`-X`) component keepout clearances, internal alignment rails, two M1.4 shell-closure screw bosses (`18.40 mm` apart at `(Y=3.4, Z=4.4)` and `(Y=3.0, Z=22.8)`), and KiCad `H1`/`H2` (`1.35 mm` NPTH, `21.30 mm` pitch). `H1` is a round `Ø1.20 mm` primary datum pin; `H2` is a diamond/obround pin (`1.20 mm` across Y, `0.90 mm` along the H1–H2 Z axis) so SLA pitch error cannot bind two round holes.
- **Wall thickness:** `1.15 mm` minimum structural wall (`1.4–2.1 mm` nominal across outer/inner faces).
- **Acoustic & hardware openings:**
  - **Dual end-fire MEMS mic ports (`MK1`, `MK2` — `IM73A135V01`):** Exact `11.00 mm` center-to-center spacing along the upper-rear spine (`52°`); `Ø1.2 mm` acoustic bores with `Ø2.6 × 0.55 mm` recessed hydrophobic wax-guard / mesh seats, coupled via internal acoustic channels to `MK1`/`MK2` mounted on the PCB `B.Cu` (`-X`) side.
  - **Tactile multi-function rocker (`SW1` — Omron `B3U-1000P`):** Rear-spine captive accent button with 3 tactile grip micro-ridges for blind thumb location.
  - **Status LED light-pipe (`D1` / `Q2`):** `Ø1.0 mm` pinhole with `Ø1.6 mm` chamfered bezel on the upper-rear spine.
  - **Detachable RIC exit (`J2` — Knowles `RAB-32257-000`):** Upper-front nose socket angled `-32°` over the pinna with keyed `3.0 × 3.8 mm` boot relief.
  - **Modular bottom dock (`J1` — `VBAT_IN/VBUS`, `SLED_ID`, `GND`):** Asymmetric keyed dovetail rail (offset `+1.3 mm` keyway prevents reverse insertion), positive rear snap-latch detent, and a single rectangular slot (`4.49 × 2.51 mm`) for a pre-moulded Mill-Max `854-22-003-30-004101` 3-pin `1.27 mm` SMT spring-pin header. Housing envelope used for the slot: `4.19 × 2.21 × 2.49 mm` insulator, `4.216 mm` initial height, `1.016 mm` stroke. PCB mate remains the `Solisona_Sled_3Pin_SMD_P1.27mm` target pads. The MPN is a CAD assumption for Hearing/hardware to confirm; it is not locked on the PCB branch.

---

## Print Recommendations (SLA Resin & SLS Nylon)

Select the tolerance preset in `params.scad` before exporting:
- `process = "SLA"` → `tol = 0.15 mm` (default — calibrated for 25–50 µm LCD/SLA resin printers).
- `process = "SLS"` → `tol = 0.20 mm` (calibrated for PA12 SLS nylon / MJF service bureaus).

| Process | Recommended Material | Layer Height | Orientation & Supports |
| --- | --- | :---: | --- |
| **SLA Resin** (prototyping) | Translucent smoky-teal or matte charcoal tough resin (seafoam-teal dyed/painted rocker) | `0.025–0.05 mm` | Angle `30–45°` with supports on the internal cavity / split seam only; keep `+X` engraved face and `-X` skin contour support-free. |
| **SLA Biocompatible** (wear testing) | Formlabs BioMed Clear / BioMed Black (ISO 10993) | `0.05 mm` | Same `30–45°` orientation; full UV post-cure + IPA wash per manufacturer IFU. |
| **SLS / MJF** (durable daily shell) | PA12 Nylon (bead-blasted or vapor-smoothed, dyed matte black or natural silver-grey) | `0.10 mm` | Self-supporting powder bed; blow out `Ø1.0–1.2 mm` mic/LED/pogo bores thoroughly during depowdering. |

---

## Mechanical Hardware BOM (Per Ear)

| Item | Specification | Qty | Purpose |
| --- | --- | :---: | --- |
| Micro-screws | **M1.4 × 5 mm** Torx T4 pan/cheese head (black-oxide or stainless) | 2 (+1 for Li-ion sled) | Glue-free split-shell & Li-ion cap closure |
| J1 spring header | Mill-Max `854-22-003-30-004101` (3-pin, `1.27 mm` pitch, SMT, `4.216 mm` initial height, `1.016 mm` stroke) | 1 | Modular dock `VBAT_IN/VBUS`, `SLED_ID`, `GND` — confirm MPN vs sled stack-up |
| Battery door hinge pin | `Ø1.1–1.2 mm × 7.5 mm` stainless dowel pin (or 1.15 mm brass rod) | 1 (per Zinc-Air sled) | Size 13 / Size 675 swing-out door pivot |
| Acoustic mesh | `Ø2.5 mm` hydrophobic ePTFE acoustic mesh / wax guard (Saati Acoustex / Gore) | 2 | Recessed `MK1` / `MK2` mic port protection |
| Light-pipe | `Ø1.0 mm × 3.0 mm` clear PMMA / acrylic optical rod | 1 | `D1` status LED pin-dot indicator |
| Li-ion dock contacts | `2× Ø1.6 mm` gold-plated brass charge pads + `1× Ø3.0 × 1.0 mm` N52 neodymium disc magnet | 1 set (Li-ion sled only) | Bottom magnetic charging cradle alignment |

---

## Source Files & Verified Watertight STL Index

All 11 exported STLs were compiled with **OpenSCAD 2026.01.02 (Manifold backend)** with zero errors/warnings and verified via Python `trimesh` (**100% watertight, single-body manifold**). The Rev A.3 DFM re-export of the shells and sled bodies was rechecked with OpenSCAD 2021.01 and trimesh: zero compile errors/warnings, watertight, single-body.

### OpenSCAD Sources (`cad/`)
- `params.scad` — Single source of truth for dimensions, tolerances (`SLA`/`SLS`), `side = "R"/"L"`, brand mark geometry, and sculpted chamfer/fillet helper.
- `solisona_shell.scad` — Main BTE/RIC outer industrial shell, inner skin-facing shell, captive tactile rocker button, and Rev A.2 reference PCB.
- `sled_zinc_air_13.scad` — Size 13 (PR48, `Ø7.9 × 5.4 mm`) sled body & hinged swing-out door with 4 air-intake micro-vents.
- `sled_zinc_air_675.scad` — Size 675 (PR44, `Ø11.6 × 5.4 mm`) high-capacity sled body & swing-out door with 5 air-intake micro-vents.
- `sled_liion_120mah.scad` — Rechargeable 120 mAh Li-ion pouch (`18 × 10 × 4.5 mm`) / Varta CP1254 coin sled with bottom magnetic/pogo charge dock & serviceable cap.
- `assembly.scad` — Full assembly viewer (`assembled`, `exploded`, `sleds_compare`) in `smoky_teal` and `deep_charcoal` themes.

### Watertight STLs (`cad/stl/`)

| STL File | Watertight | Bodies | Facets | Volume (mm³) | Bounding Box (X × Y × Z mm) |
| --- | :---: | :---: | :---: | :---: | :---: |
| `solisona_shell_outer_R.stl` | Pass | 1 | 4,100 | 731.2 | `4.20 × 13.45 × 26.99` |
| `solisona_shell_inner_R.stl` | Pass | 1 | 3,518 | 789.2 | `4.83 × 13.45 × 26.98` |
| `solisona_shell_outer_L.stl` | Pass | 1 | 3,884 | 731.7 | `4.20 × 13.45 × 26.99` |
| `solisona_shell_inner_L.stl` | Pass | 1 | 3,518 | 789.2 | `4.83 × 13.45 × 26.98` |
| `solisona_rocker_button.stl` | Pass | 1 | 664 | 100.6 | `4.40 × 4.73 × 8.20` |
| `sled_zinc_air_13_body.stl` | Pass | 1 | 1,104 | 303.0 | `8.33 × 11.40 × 12.36` |
| `sled_zinc_air_13_door.stl` | Pass | 1 | 1,562 | 150.5 | `6.45 × 9.68 × 8.95` |
| `sled_zinc_air_675_body.stl` | Pass | 1 | 1,178 | 406.9 | `8.33 × 14.01 × 16.20` |
| `sled_zinc_air_675_door.stl` | Pass | 1 | 1,762 | 242.3 | `6.45 × 12.45 × 12.45` |
| `sled_liion_120mah_body.stl` | Pass | 1 | 1,552 | 652.7 | `8.33 × 12.90 × 23.36` |
| `sled_liion_120mah_cap.stl` | Pass | 1 | 944 | 522.2 | `2.25 × 12.90 × 19.90` |


---

## Planned Mechanical Changes for Rev A.3 / Rev B (Approved 29 December 2026)

The Rev A.2 design above stays as documented, including the captive rocker and `solisona_rocker_button.stl`. The following changes are approved for later revisions and are **not** in the current OpenSCAD sources or STLs.

### Sealed shell without the rocker (Rev A.3 / Rev B)

- Remove the rear-spine rocker opening and the captive rocker button, so the outer shell is continuous at that point.
- Replace button presses with tap gestures sensed by an IMU on the PCB (Bosch `BMI270` is the candidate; its datasheet does not list a tap detector, see [hardware-wearable-revA.md](../docs/hardware-wearable-revA.md), section 11.2).
- Keep the M1.4 Torx screws so the shell stays serviceable.

### Sweat and humidity (Rev A.3)

- Keep the `Ø2.6 × 0.55 mm` recessed mic seats and make the hydrophobic ePTFE membranes easy for the user to replace.
- Add a thin silicone perimeter gasket on the split seam between the outer and inner shells.
- Specify heavy hard-gold plating on the 3-pin `J1` sled contacts.
- Keep the status LED light-pipe sealed; it is the visible recording indicator.

### Overnight dry-and-charge dock

A 3D-printable desk dock, not yet designed, with:

- Magnetic pogo charging contacts for the Li-ion sleds, using the existing Li-ion sled charge pads and magnet.
- A bay for rechargeable silica-gel desiccant, so the aids dry overnight after a day of sweat and humidity.
- Space for both ears, with the zinc-air sleds stored in the drying bay as well.

Zinc-air cells need air to work, so the drying bay is for storage with the aids switched off or the battery door open, not for use while worn.

---

## Rev A.3 Sealed Zero-Rocker Shell & Overnight Dry-and-Charge Dock

Two mechanical additions for **Rev A.3**, built from the same `params.scad` geometry and finished in the frosted smoky-teal polycarbonate, brushed titanium and matte charcoal palette. The Rev A.2 sources and all 11 Rev A.2 STLs are unchanged.

| Sealed Rev A.3 Shell | Dry-and-Charge Dock |
| :---: | :---: |
| ![Sealed Rev A.3 shell](renders/sealed_shell_revA3.png) | ![Dry-and-charge dock](renders/dry_charge_dock.png) |

Regenerate these two renders with `cad run cad/render_revA3_dock.py` (Cycles, 48 samples, OpenImageDenoise).

### Sealed Zero-Rocker Shell (`solisona_shell_sealed_revA3.scad`)

- **No rocker:** the `SW1` rocker pocket and captive button are removed, leaving a continuous rear spine. Tap gestures are handled by the PCB IMU.
- **Gasket channel:** a `0.60 × 0.25 mm` peripheral channel is cut into the floor of the outer-half alignment groove, centred on the inner-half tongue. It takes a `0.70 mm` silicone cord.
- **Compression relief:** the inner tongue is shortened by `0.15 mm` (tip at `X = 0.55`, clear of the `Ø1.0 mm` LED bore tangent at `X = 0.50`). Pocket height is `lip_groove_d 0.79 + gasket_d 0.25 − 0.55 = 0.49 mm`, so the `2× M1.4` Torx screws compress the cord by `0.21 mm` (30%). The previous `gasket_d = 0.50 mm` left a `0.74 mm` pocket and a `0.04 mm` leak gap.
- **J1 / H2 DFM:** discrete `Ø0.90 mm` pogo bores are replaced by the `4.49 × 2.51 mm` Mill-Max header slot; `H2` is a diamond pin. Hearing/hardware should confirm the header MPN, mid-stroke working height (`≈ 3.71 mm`), and that KiCad `J1` pad placement mates with this dock.
- **Hearing review items:** this is a hearing-aid enclosure change (sweat seal + dock contacts). Confirm (1) the `0.70 mm` silicone cord and 30% compression on a printed seam, (2) Mill-Max `854-22-003-30-004101` vs the sled stack-up, (3) KiCad `J1` currently sits at board `(104.8, 109.5)` on `B.Cu`, which maps to CAD `Y ≈ 3.8`, `Z ≈ 6.4`, while the CAD dock contacts remain at the PCB bottom edge, and (4) the `H2` pin is clipped by the RIC socket cut before it reaches the PCB hole — a pre-existing conflict that still needs a coordinated hardware/CAD fix.
- **Unchanged interfaces:** `24.0 × 11.0 × 0.8 mm` PCB cavity, `21.30 mm` `H1`/`H2` pitch, `1.27 mm` 3-pin bottom dock compatible with all 3 battery sleds, `11.00 mm` end-fire mic ports with `Ø2.6 × 0.55 mm` recessed ePTFE seats, `2× M1.4` Torx screws, and the recessed concentric 64° cardioid mark with `L`/`R` indicator.
- `part` options: `assembly`, `outer`, `inner`, `gasket` (reference cord, not printed), `pcb`.

### Dry-and-Charge Dock (`dry_charge_dock.scad`)

| Part | Bounding box (X × Y × Z mm) | Notes |
| --- | :---: | --- |
| Base `dry_dock_base.stl` | `88.0 × 58.0 × 27.6` | Two contoured L/R cradle pockets (`5.0 mm` deep) with finger scoops; contact wall behind each cradle with `2× Ø2.6 mm` charge-pad seats on the Li-ion `4.54 mm` pitch and a centre `Ø3.2 mm` magnet pocket; electronics bay underneath the deck for a USB-C breakout + TP4056 board; rear `9.2 × 3.4 mm` USB-C cutout; `4×` corner posts with `Ø4.2 mm` magnet pockets. |
| Lid `dry_dock_lid.stl` | `88.0 × 58.0 × 9.2` | Magnetic snap-fit skirt lid with a `1.4 × 0.9 mm` peripheral silicone gasket groove and `4×` magnet pads. Modelled outer face down for printing. |
| Silica cartridge `dry_dock_silica_cartridge.stl` | `24.0 × 36.0 × 13.6` | Removable open-top basket located by guide ribs, `1.2 mm` vent slots in walls and floor so `2–4 mm` silica beads stay in; pour out to recharge. |

Closed dock height is `30.8 mm` (`27.6 + 3.2 mm` lid plate). The cradles accept aids fitted with the Li-ion sled (longest, `47.4 mm`) or either zinc-air sled; zinc-air aids are stored switched off or with the battery door open, since zinc-air cells need air.

Print notes: base open side up (electronics bay opens downward), lid outer face down, cartridge open top up. SLA `0.05 mm` or FDM PETG `0.16–0.2 mm`; the dock needs no supports except possibly the USB-C cutout roof on FDM.

### New STL Verification (trimesh)

| STL File | Watertight | Bodies | Facets | Volume (mm³) | Bounding Box (X × Y × Z mm) |
| --- | :---: | :---: | :---: | :---: | :---: |
| `solisona_shell_sealed_revA3_outer_R.stl` | Pass | 1 | 4,352 | 741.5 | `4.20 × 13.45 × 26.99` |
| `solisona_shell_sealed_revA3_inner_R.stl` | Pass | 1 | 3,430 | 817.0 | `4.68 × 13.45 × 26.98` |
| `solisona_shell_sealed_revA3_outer_L.stl` | Pass | 1 | 4,136 | 742.1 | `4.20 × 13.45 × 26.99` |
| `solisona_shell_sealed_revA3_inner_L.stl` | Pass | 1 | 3,430 | 817.0 | `4.68 × 13.45 × 26.98` |
| `dry_dock_base.stl` | Pass | 1 | 4,750 | 38,405.5 | `88.00 × 58.00 × 27.60` |
| `dry_dock_lid.stl` | Pass | 1 | 2,698 | 19,515.2 | `88.00 × 58.00 × 9.20` |
| `dry_dock_silica_cartridge.stl` | Pass | 1 | 852 | 2,835.3 | `24.00 × 36.00 × 13.60` |

All 18 STLs (11 Rev A.2 + 7 new) are watertight, single-body manifolds. Fit checks with OpenSCAD intersections: seated L/R Li-ion aids vs base, cartridge vs base, and closed lid vs base show no solid overlap.
