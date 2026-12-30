// ============================================================================
// Solisona Wearable Rev A.2 — Parametric Mechanical Specifications
// License: AGPL-3.0-or-later | https://github.com/slabvolt/solisona
// All dimensions in millimeters (mm).
// Coordinate frame (Right ear, side = "R"; Left ear mirrors across X = 0):
//   +X = lateral / outer industrial face (visible side)
//   -X = medial / skin-facing inner contour (behind pinna)
//   +Y = anterior / front (towards ear / RIC nose)
//   -Y = posterior / rear spine (rocker button, LED, mic ports)
//   +Z = superior / top (arches over top of pinna)
//   -Z = inferior / bottom (modular battery sled dock at Z = 0)
// ============================================================================

/* [Configuration] */
side = "R";              // ["R":Right Ear, "L":Left Ear]
process = "SLA";         // ["SLA":SLA Tough Resin (0.15 mm), "SLS":SLS PA12 Nylon (0.20 mm)]
sled_type = "zinc13";    // ["zinc13":Size 13 Zinc-Air, "zinc675":Size 675 Zinc-Air, "liion":120mAh Li-ion]
liion_cell_mode = "pouch"; // ["pouch":18x10x4.5mm Pouch (120mAh), "cp1254":Varta CP1254 A4 Coin (70mAh nom / 77mAh typ)]

/* [Quality] */
$fn = 48;

/* [Tolerances & Clearances] */
tol = (process == "SLS") ? 0.20 : 0.15;   // Mating fit clearance (mm)
loose_tol = tol + 0.10;                   // Moving hinge / button clearance
eps = 0.04;                               // Boolean overlap epsilon (prevents coplanar artifacts)

/* [Rev A.2 Main HDI PCB Envelope] */
pcb_len   = 24.0;   // Z axis (vertical along spine)
pcb_wid   = 11.0;   // Y axis (front-to-back)
pcb_thk   = 0.8;    // X axis (6-layer rigid HDI)
pcb_top_keepout = 1.6; // +X side / F.Cu (nRF5340, ADAU1787, inductors, SW1)
pcb_bot_keepout = 1.0; // -X side / B.Cu (MK1/MK2 IM73A135 mics, J1 sled pads, passives, ESD)
pcb_z_base = 1.6;   // Bottom edge of PCB above Z = 0 dock plane
pcb_y_center = -0.2; // Slight rearward offset to give front curve room
pcb_x_center = -0.2; // PCB center shifted slightly medial so +X has 1.6mm keepout

/* [Main BTE/RIC Shell Outer Envelope] */
shell_w       = 8.4;   // Max lateral width (X): -4.2 to +4.2
shell_w_nose  = 6.6;   // Tapered width at upper RIC nose
shell_d       = 13.4;  // Front-to-back depth (Y): -6.7 to +6.7
shell_h       = 27.0;  // Main shell height above Z = 0 dock plane
wall_min      = 1.15;  // Minimum structural wall thickness
outer_chamfer = 0.65;  // Crisp 45-deg Teenage Engineering industrial bezel on +X
inner_fillet  = 2.1;   // Smooth ergonomic skin-facing fillet on -X

/* [Split-Shell M1.4 Torx Micro-Screw Fasteners] */
// Serviceable, glue-free closure (2x M1.4 x 5mm Torx T4)
screw_pos = [
  [ 0,  3.4,  4.4],   // Lower-front boss (balanced bezel margin)
  [ 0,  3.0, 22.8]    // Upper-front boss (below RIC nose)
];
screw_shank_d  = 1.4 + tol;      // Through-hole in outer shell
screw_head_d   = 2.6 + tol;      // Counterbore diameter on +X face
screw_head_h   = 1.1;            // Counterbore depth
screw_pilot_d  = 1.15;           // Self-tapping / M1.4 thread-forming pilot in inner shell

/* [Internal PCB Alignment Pins — H1 / H2 (M1.2, 1.35 mm NPTH)]
   KiCad → CAD (Right ear): CAD_Z = 1.6 + (KiCad_X − 100); CAD_Y = KiCad_Y − 105.7
   H1 stays at KiCad (101.35, 109.65) → CAD (Y=+3.95, Z=+2.95)
   H2 moved to KiCad (119.20, 101.60) → CAD (Y=−4.10, Z=+20.80)
   Diagonal pitch = 19.58 mm, clear of the RIC socket, LED bore, and AE1 RF keepout. */
pcb_mount_pos = [
  [ 0,  3.95,  2.95],  // H1 lower PCB locating pin (round primary datum)
  [ 0, -4.10, 20.80]   // H2 diamond pin, relocated off the RIC cut
];
pcb_pin_d      = 1.20;           // H1 locating pin OD for 1.35 mm NPTH holes (0.15 mm clearance)
pcb_pin_h2_along = 0.90;         // H2 diamond width along the H1–H2 vector; 1.20 mm across
pcb_h2_dy      = pcb_mount_pos[1][1] - pcb_mount_pos[0][1];
pcb_h2_dz      = pcb_mount_pos[1][2] - pcb_mount_pos[0][2];
pcb_h2_ang     = atan2(pcb_h2_dy, pcb_h2_dz); // rotate diamond relief onto H1–H2

/* [Dual End-Fire MEMS Mic Ports — IM73A135V01] */
// Exact 11.00 mm center-to-center spacing along upper-rear spine (52 deg);
// internal silicone/printed acoustic ducts couple the straight 11.00 mm B.Cu (-X)
// PCB mic array (MK1/MK2) to these two spine ports.
mic1_pos = [0,  1.2, 25.0];      // Front-top acoustic port
mic_spacing = 11.0;              // Exact end-fire spacing (mm)
mic_angle = 52;                  // Spine angle from horizontal (deg)
mic2_pos = [
  0,
  mic1_pos[1] - mic_spacing * cos(mic_angle),
  mic1_pos[2] - mic_spacing * sin(mic_angle)
];
mic_bore_d = 1.2;                // Acoustic channel diameter
mic_mesh_d = 2.6;                // Recessed hydrophobic mesh/wax filter seat
mic_mesh_h = 0.55;

/* [Tactile Multi-Function Rocker Button — SW1 (Omron B3U-1000P)] */
rocker_z     = 10.2;             // Rear spine Z center (natural thumb position)
rocker_h     = 7.2;              // Vertical button length along rear spine
rocker_w     = 3.4;              // Lateral width (X)
rocker_protr = 1.15;             // Tactile protrusion beyond rear spine

/* [Status LED Light-Pipe — D1 / Q2] */
led_z        = 19.2;             // Upper-rear spine between mic2 and rocker
led_bore_d   = 1.0;              // Pin-dot light-pipe bore
led_chamf_d  = 1.6;              // Outer chamfered bezel

/* [Detachable RIC Receiver Socket — J2 (Knowles RAB-32257-000)] */
ric_exit_y   = 5.9;              // Front-top nose exit
ric_exit_z   = 24.4;
ric_angle    = -32;              // Downward-forward angle over top of pinna
ric_sock_w   = 3.0;              // X width of keyed 2-pin boot socket
ric_sock_h   = 3.8;              // Height of boot socket
ric_sock_d   = 4.2;              // Socket depth into nose

/* [Bottom Modular Dovetail & 3-Pin Pogo Dock — J1 (BATT+, GND, SLED_ID)] */
dock_len_y     = 10.8;           // Dovetail length along Y
dock_rail_h    = 2.2;            // Height of dovetail engagement into shell
dock_w_narrow  = 4.2;            // Neck width at Z = 0
dock_w_wide    = 5.6;            // Flared dovetail top width inside shell
dock_key_x     = 1.3;            // Asymmetric X keyway rib (prevents reverse insertion)
dock_key_w     = 0.9;
dock_key_h     = 0.8;
pogo_pitch     = 1.27;           // 3 contacts at Y = +1.27, 0, −1.27 (Hearing J1 Option B)
pogo_bore_d    = 0.90;           // Legacy discrete-bore diameter; unused after Option B pocket
latch_y        = -5.2;           // Rear snap-latch detent position

/* [J1 Option B — side-entry wiping contacts onto B.Cu ENIG pads]
   Hearing pad lock: KiCad J1 (100.95, 105.70) rotated 90°
     → Right-ear CAD Y = +1.27, 0.00, −1.27 mm, Z = 2.55 mm, contact plane = B.Cu.
   Evaluated catalog side-entry headers (Mill-Max drawings PR661 / 854 RA & HSMT):
     854-22-003-40-001101  HSMT, 3-pin, 1.27 mm, housing 4.04 mm along plunger,
                           plunger projection 1.91 mm, mid-stroke 0.70 mm, max stroke 1.40 mm
     854-22-003-20-001101  right-angle TH, same plunger geometry
   Mid-stroke stack from B.Cu: 1.21 mm remaining plunger + 4.04 mm housing = 5.25 mm.
   Measured B.Cu-to-inner-wall gap at Z=2.55 is 3.53 mm. The catalog housing cannot
   reach mid-stroke without breaking the 1.6 mm +X keepout or the 0.60 mm skin.
   Option B therefore uses a printable side-entry wiping-spring pocket on the same
   pad coordinates, 1.27 mm pitch, 0.40 mm nominal preload, ≥0.80 mm pocket walls. */
j1_pad_z         = 2.55;         // B.Cu pad centre height
j1_wipe_len      = 4.49;         // Pocket length along Y (3 × 1.27 + end lands)
j1_wipe_h        = 2.40;         // Pocket height along Z
j1_wipe_depth    = 1.80;         // Pocket depth along −X from B.Cu; keeps ≥0.80 mm skin
j1_wipe_preload  = 0.40;         // Nominal finger preload against B.Cu
j1_wipe_wall     = 0.80;         // Minimum printed wall around the pocket
j1_bcu_x         = pcb_x_center - pcb_thk/2; // −0.60 mm B.Cu plane

/* [Battery Cell Real-World Dimensions] */
// 1. Size 13 Zinc-Air (PR48)
z13_dia        = 7.9;
z13_thk        = 5.4;
z13_sled_h     = 9.6;            // Sled height below Z = 0 dock plane (net +7.4mm with step)
z13_sled_d     = 12.6;

// 2. Size 675 Zinc-Air (PR44 — High-Capacity ~56h)
z675_dia       = 11.6;
z675_thk       = 5.4;
z675_sled_h    = 13.4;           // Sled height below Z = 0 dock plane
z675_sled_d    = 14.2;

// 3. 120 mAh Li-ion Pouch (18 x 10 x 4.5 mm) or Varta CP1254 (Ø12.1 x 5.4 mm)
li_pouch_l     = 18.0;
li_pouch_w     = 10.0;
li_pouch_t     = 4.5;
li_cp1254_d    = 12.1;
li_cp1254_t    = 5.4;
li_sled_h      = (liion_cell_mode == "cp1254") ? 14.0 : 20.4;
li_sled_d      = (liion_cell_mode == "cp1254") ? 14.4 : 13.0;
li_charge_pitch = 2.54;          // 2-pin recessed magnetic/pogo charge contacts on bottom
li_magnet_d    = 3.0;            // Ø3x1mm alignment magnet pocket on bottom

/* [Brand Palette — Smoky Teal Polycarbonate & Deep Charcoal] */
col_teal_body       = [0.16, 0.32, 0.33]; // Frosted smoky-teal polycarbonate shell
col_teal_inner      = [0.09, 0.13, 0.15]; // Deep matte charcoal inner contour (#0B0F12)
col_teal_accent     = [0.31, 0.82, 0.77]; // #4FD1C5 Seafoam Teal accent
col_charcoal_body   = [0.08, 0.11, 0.13]; // #0B0F12 Deep Smoky Charcoal
col_charcoal_inner  = [0.06, 0.08, 0.10]; // Matte obsidian skin-facing half
col_charcoal_accent = [0.39, 0.89, 0.84]; // #64E3D6 Luminous Teal accent
col_titanium        = [0.58, 0.61, 0.63]; // Brushed titanium hardware trim
col_pcb_dark      = [0.08, 0.10, 0.11]; // Matte black solder mask
col_gold          = [0.86, 0.72, 0.28]; // ENIG / pogo brass
col_steel         = [0.35, 0.36, 0.38]; // Black-oxide Torx M1.4

/* [Helper: Side Mirroring] */
module apply_side(s = side) {
  if (s == "L") mirror([1, 0, 0]) children();
  else children();
}

/* [Helper: H1 round pin / H2 diamond pin]
   Pin axis is local +Z; callers rotate into +X.
   After rotate([0,-90,0]), local +X maps to world +Z.
   H2 is then rotated about X by pcb_h2_ang so the 0.90 mm relief follows H1–H2. */
module pcb_locating_pin(h2 = false, h = 1) {
  if (!h2) {
    cylinder(d = pcb_pin_d, h = h);
  } else {
    intersection() {
      cylinder(d = pcb_pin_d, h = h);
      translate([0, 0, h/2])
        cube([pcb_pin_h2_along, pcb_pin_d + eps, h + eps], center = true);
    }
  }
}

module pcb_pin_placed(h2 = false, h = 1) {
  mp = h2 ? pcb_mount_pos[1] : pcb_mount_pos[0];
  translate([pcb_x_center + pcb_thk/2 + 0.35, mp[1], mp[2]])
    rotate([h2 ? pcb_h2_ang : 0, 0, 0])
      rotate([0, -90, 0])
        pcb_locating_pin(h2 = h2, h = h);
}

/* [Helper: J1 Option B side-entry wiping pocket]
   Opens toward +X / B.Cu. Used in the sled dock and as a shell clearance window. */
module j1_wipe_pocket(depth = j1_wipe_depth, extra = 0) {
  translate([j1_bcu_x - depth/2, 0, j1_pad_z])
    cube([depth + extra, j1_wipe_len + 2*extra, j1_wipe_h + 2*extra], center = true);
}

module j1_wipe_window() {
  // Shell clearance for the sled contact tower, 0.15 mm per side
  translate([j1_bcu_x - j1_wipe_depth/2 - 0.40, 0, j1_pad_z])
    cube([j1_wipe_depth + 1.10, j1_wipe_len + 1.90, j1_wipe_h + 1.90], center = true);
}

module sled_j1_contact_tower() {
  // Raises a -X land so the wiping pocket can sit at the B.Cu pad height
  translate([j1_bcu_x - j1_wipe_depth/2 - 0.40, 0, j1_pad_z])
    cube([j1_wipe_depth + 0.80, j1_wipe_len + 1.60, j1_wipe_h + 1.60], center = true);
}

/* [Helper: Solisona Concentric 64-deg Cardioid Resonance Mark (128x128 SVG scaled to size_mm)] */
// Exact geometry from brand/svg/solisona-mark-dark.svg:
// - Outer full ring: R = 52 / 44
// - Inner 64-deg open cardioid ring: R = 33 / 25.5 (gap -32 deg to +32 deg)
// - Centre acoustic node: R = 11
module solisona_mark_2d(size_mm = 5.4) {
  s = size_mm / 104.0;
  scale([s, s]) {
    difference() {
      circle(r = 52, $fn = 64);
      circle(r = 44, $fn = 64);
    }
    difference() {
      circle(r = 33, $fn = 64);
      circle(r = 25.5, $fn = 64);
      polygon([[0, 0], [42, 42 * tan(32)], [42, -42 * tan(32)]]);
    }
    circle(r = 11, $fn = 48);
  }
}

/* [Helper: Clean 2D Side-Profile Silhouette of the BTE Main Shell (YZ plane)] */
// Coordinates are in (Y, Z) where +Y is front (pinna) and +Z is top.
// Real behind-the-ear crescent: gently curves forward at top (RIC nose) and
// wraps smoothly along the back of the pinna with zero medical-blob bulk.
function bte_profile_pts() = [
  // Bottom dock edge (Z = 0), from rear (-Y) to front (+Y)
  [-5.8,  0.0],
  [ 5.6,  0.0],
  // Anterior (front, ear-facing) gentle concave curve cradling the back of the pinna
  [ 6.1,  4.0],
  [ 6.2,  9.5],
  [ 6.0, 15.5],
  [ 6.3, 20.5],
  // Upper-front RIC nose arching smoothly forward over the top of the pinna
  [ 6.5, 22.6],
  [ 6.8, 24.4],
  [ 6.0, 26.0],
  [ 4.0, 26.9],
  [ 1.2, 27.0],
  // Superior-posterior curve (top spine)
  [-1.8, 26.2],
  [-4.4, 24.0],
  [-5.9, 20.4],
  // Posterior (rear) ergonomic spine (houses mic2, LED, rocker)
  [-6.6, 15.5],
  [-6.7, 10.2],
  [-6.5,  5.0],
  [-6.1,  1.4]
];

/* [Helper: Dovetail Male Rail Profile (XZ cross-section extruded along Y)] */
// Positive geometry for the sled's male rail (minus clearance).
// Pass extra = 0 for nominal, extra = tol for female slot cutout in main shell.
module dovetail_profile_2d(extra = 0) {
  nw = dock_w_narrow / 2 + extra;
  ww = dock_w_wide   / 2 + extra;
  h  = dock_rail_h + extra;
  union() {
    polygon([
      [-nw, -0.6],
      [ nw, -0.6],
      [ ww,  h],
      [-ww,  h]
    ]);
    // Asymmetric anti-reverse keyway rib on +X side
    translate([dock_key_x - (dock_key_w/2 + extra), h - eps])
      square([dock_key_w + 2*extra, dock_key_h + extra]);
  }
}

/* [Helper: Sculpted Industrial +X Chamfer & Ergonomic -X Fillet Solid] */
// Takes a 2D child profile in the XY plane (representing Y, Z) and builds
// a watertight 3D solid spanning X = [-shell_w/2, +shell_w/2]:
//   +X face: crisp flat Teenage Engineering facet with 45-deg industrial chamfer
//   -X face: true smooth spherical ergonomic fillet (R = inner_fillet)
// Zero stacked hull() seams -> 100% single-body watertight manifold.
module sculpted_yz_solid(w = shell_w, ch = outer_chamfer, fil = inner_fillet) {
  hw = w / 2;
  rotate([90, 0, 90]) {
    // 1. Center straight core spanning from -(hw - fil) to +(hw - ch)
    translate([0, 0, -(hw - fil)])
      linear_extrude(height = (hw - ch) + (hw - fil))
        children();

    // 2. +X crisp 45-deg chamfer cap from (hw - ch) to exact +hw
    translate([0, 0, hw - ch - 0.05])
      minkowski() {
        linear_extrude(height = 0.05)
          offset(delta = -ch) children();
        cylinder(r1 = ch, r2 = 0.01, h = ch, $fn = 20);
      }

    // 3. -X smooth ergonomic skin-facing fillet from -(hw - fil) to exact -hw
    translate([0, 0, -(hw - fil) + 0.05])
      mirror([0, 0, 1])
        minkowski() {
          linear_extrude(height = 0.05)
            offset(delta = -fil) children();
          intersection() {
            sphere(r = fil - 0.05, $fn = 24);
            translate([-fil - 1, -fil - 1, 0])
              cube([2*fil + 2, 2*fil + 2, fil + 1]);
          }
        }
  }
}
