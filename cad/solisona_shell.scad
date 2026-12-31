// ============================================================================
// Solisona Wearable Rev A.2 — Ergonomic BTE / RIC Main Shell
// Split serviceable enclosure (Outer Industrial Face + Inner Skin-Facing Contour)
// plus Tactile Rocker Button & Reference Rev A.2 HDI PCB (24 x 11 x 0.8 mm).
// ============================================================================

include <params.scad>

/* [Render Target] */
part = "assembly"; // ["assembly", "outer", "inner", "rocker", "pcb"]

// ----------------------------------------------------------------------------
// 2D Base Profile (YZ plane, mapped into XY for 2D ops then rotated into YZ)
// ----------------------------------------------------------------------------
module bte_profile_2d(inset = 0) {
  // Smooth ergonomic perimeter while keeping bottom dock edge (Z=0) crisp
  intersection() {
    offset(r = 1.1) offset(delta = -1.1 - inset)
      polygon(bte_profile_pts());
    // Keep Z >= 0 flat for clean battery sled docking
    translate([-20, 0]) square([40, 40]);
  }
}

// Helper: place a 2D YZ profile at X = x0 with thin extrusion dx
module yz_slice(x0, dx = 0.05, inset = 0) {
  translate([x0, 0, 0])
    rotate([90, 0, 90])
      linear_extrude(height = dx, center = true)
        bte_profile_2d(inset = inset);
}

// ----------------------------------------------------------------------------
// Solid Outer Envelope of the Main BTE Shell (before splitting & hollowing)
//   +X: crisp flat Teenage Engineering face with 45-deg industrial chamfer
//   -X: smooth ergonomic skin-facing contour (R = 2.1 mm quarter-fillet)
// ----------------------------------------------------------------------------
module bte_outer_solid() {
  hw = shell_w / 2; // 4.2 mm
  difference() {
    sculpted_yz_solid(shell_w, outer_chamfer, inner_fillet)
      bte_profile_2d(inset = 0);

    // Subtle upper-nose width taper (8.4 mm -> 6.6 mm near RIC nose)
    for (sx = [-1, 1]) {
      translate([sx * (hw + 0.25), 5.8, 26.8])
        rotate([0, sx * -14, sx * 10])
          translate([sx * 2.5, 0, 0])
            cube([5, 10, 12], center = true);
    }
  }
}

// ----------------------------------------------------------------------------
// Internal PCB Cavity & Component Keepout Cutout
// Fits 24.0 x 11.0 x 0.8 mm PCB + 1.6 mm top (+X) + 1.0 mm bottom (-X)
// ----------------------------------------------------------------------------
module internal_cavity_cutout() {
  cav_x_min = pcb_x_center - pcb_thk/2 - pcb_bot_keepout - tol; // -1.75
  cav_x_max = pcb_x_center + pcb_thk/2 + pcb_top_keepout + tol; // +1.95
  cav_x_w   = cav_x_max - cav_x_min;
  cav_x_mid = (cav_x_min + cav_x_max) / 2;

  cav_y_w   = pcb_wid + 2 * tol + 0.2; // 11.5 mm
  cav_z_h   = pcb_len + 2 * tol + 0.2; // 24.5 mm

  intersection() {
    // Keep wall_min around outer silhouette
    translate([cav_x_mid, pcb_y_center, pcb_z_base + cav_z_h/2 - 0.1])
      cube([cav_x_w, cav_y_w, cav_z_h], center = true);

    // Constrain cavity to the shell perimeter. 0.80 mm inset keeps ≥0.60 mm
    // printable wall while giving the 24 x 11 mm PCB positive Y/Z clearance.
    translate([0, 0, 0])
      rotate([90, 0, 90])
        linear_extrude(height = 20, center = true)
          bte_profile_2d(inset = 0.80);
  }
}

// ----------------------------------------------------------------------------
// All Functional Cutouts (Mic Ports, Rocker, LED, RIC Socket, Bottom Dock)
// ----------------------------------------------------------------------------
module functional_cutouts() {
  // 1. Dual End-Fire MEMS Mic Ports (IM73A135V01) — exact 11.00 mm spacing
  // MK1 (front-top spine): normal angled up-back at 25 deg
  translate(mic1_pos)
    rotate([25, 0, 0]) {
      cylinder(d = mic_bore_d, h = 7.0, center = true);
      translate([0, 0, 1.3]) cylinder(d = mic_mesh_d, h = 2.5);
    }
  // MK2 (rear spine): normal perpendicular to rear spine (-Y)
  translate(mic2_pos)
    rotate([90, 0, 0]) {
      cylinder(d = mic_bore_d, h = 7.0, center = true);
      translate([0, 0, 0.9]) cylinder(d = mic_mesh_d, h = 2.5);
    }

  // 2. Tactile Multi-Function Rocker Button Pocket (SW1) on rear spine (-Y)
  translate([0, -shell_d/2 + 0.6, rocker_z]) {
    // Outer button pass-through slot
    cube([rocker_w + 2*loose_tol, 3.6, rocker_h + 2*loose_tol], center = true);
    // Internal retention flange pocket (keeps rocker captive)
    translate([0, 1.3, 0])
      cube([rocker_w + 1.4, 1.6, rocker_h + 1.6], center = true);
  }

  // 3. Pin-dot Status LED Light-Pipe Bore (D1 / Q2) on rear spine (-Y)
  translate([0, -shell_d/2 + 0.8, led_z])
    rotate([90, 0, 0]) {
      cylinder(d = led_bore_d, h = 5.0, center = true);
      translate([0, 0, 0.3])
        cylinder(d1 = led_bore_d, d2 = led_chamf_d, h = 1.2);
    }

  // 4. Detachable RIC Receiver Exit Socket (J2 — Knowles RAB-32257-000)
  translate([0, ric_exit_y, ric_exit_z])
    rotate([ric_angle, 0, 0]) {
      // Keyed rectangular wire-boot socket
      cube([ric_sock_w + tol, ric_sock_d * 2, ric_sock_h + tol], center = true);
      // Strain-relief chamfered collar at nose exit
      translate([0, 1.5, 0])
        rotate([90, 0, 0])
          cylinder(d = 3.6, h = 3.0, center = true);
    }

  // 5. Bottom Modular Dovetail Slot + 3-Pin Pogo Bay (J1)
  // Open at rear (-Y) so sled slides rear-to-front (-Y -> +Y) and stops at Y = +4.8
  intersection() {
    translate([0, 4.8, 0])
      rotate([90, 0, 0])
        linear_extrude(height = 14.0)
          dovetail_profile_2d(extra = tol);
    translate([-10, -15, -0.05]) cube([20, 30, 10]);
  }

  // Rear snap-latch catch recess at Z = 0.6, Y = latch_y
  translate([0, latch_y, 0.65])
    cube([2.8 + tol, 1.6, 1.3], center = true);

  // J1 Option B side-entry window onto B.Cu pads at Z=2.55
  // TE 2336713-2 fingers on the sled carrier. See params.scad.
  j1_wipe_window();
}

// ----------------------------------------------------------------------------
// Internal PCB Rails & Screw Bosses (placed inside inner shell)
// ----------------------------------------------------------------------------
module internal_bosses_and_rails() {
  // Two M1.4 screw bosses spanning inner shell up to X = 0 split plane
  for (sp = screw_pos) {
    translate([0, sp[1], sp[2]])
      rotate([0, -90, 0])
        cylinder(d = 3.1, h = shell_w/2 - 0.6);
  }
  // PCB support ledges, inset from board edges and stopped before B.Cu
  ledge_x = pcb_x_center - pcb_thk/2 - 0.05 - 0.70;
  for (z_rail = [6.5, 17.5]) {
    translate([ledge_x, -4.55, z_rail])
      cube([1.4, 1.4, 3.0], center = true);
    translate([ledge_x,  4.15, z_rail])
      cube([1.4, 1.4, 3.0], center = true);
  }
  pcb_pin_placed(h2 = false, h = shell_w/2 - 0.6);
  pcb_pin_placed(h2 = true,  h = shell_w/2 - 0.6);
}

// ----------------------------------------------------------------------------
// Outer Industrial Face Detailing (+X face: Solisona Mark, L/R, Datum Groove)
// Note: Engraved AFTER side mirroring so "L" / "R" is never backwards!
// ----------------------------------------------------------------------------
module outer_face_engravings(s = side) {
  face_x = shell_w / 2;
  depth  = 0.35;
  sx = (s == "L") ? -1 : 1;

  // 1. Solisona Concentric 64-deg Cardioid Resonance Mark (5.4 mm OD)
  translate([sx * (face_x - depth), -0.4, 13.8])
    rotate([90, 0, sx > 0 ? 90 : -90])
      linear_extrude(height = depth + 0.4)
        solisona_mark_2d(size_mm = 5.4);

  // 2. Crisp recessed L / R indicator (never mirrored)
  translate([sx * (face_x - depth), -1.8, 5.0])
    rotate([90, 0, sx > 0 ? 90 : -90])
      linear_extrude(height = depth + 0.4)
        text(s, size = 2.6, font = "Liberation Sans:style=Bold",
             halign = "center", valign = "center");

  // 3. Subtle Teenage Engineering hairline datum tick next to L/R
  translate([sx * (face_x + 0.1), -1.8, 7.6])
    cube([0.9, 5.2, 0.35], center = true);

  // 4. Tactile index pip near upper mic port
  translate([sx * (face_x + 0.1), -0.4, 20.6])
    cube([0.9, 2.2, 0.35], center = true);
}

// ----------------------------------------------------------------------------
// Split-Shell Perimeter Alignment Lip (Tongue on Inner, Groove on Outer)
// ----------------------------------------------------------------------------
module alignment_lip(clearance = 0) {
  translate([0, 0, 0])
    rotate([90, 0, 90])
      linear_extrude(height = 0.7 + clearance, center = false)
        difference() {
          bte_profile_2d(inset = 0.45 - clearance);
          bte_profile_2d(inset = 1.05 + clearance);
        }
}

// ----------------------------------------------------------------------------
// PART 1: Outer Industrial Shell (+X half for R, -X half for L)
// ----------------------------------------------------------------------------
module solisona_shell_outer(s = side) {
  difference() {
    apply_side(s) {
      difference() {
        union() {
          intersection() {
            bte_outer_solid();
            translate([0, -20, -2]) cube([20, 40, 40]); // X >= 0 half
          }
          // Internal screw boss landing pads on +X side
          for (sp = screw_pos) {
            translate([0.0, sp[1], sp[2]])
              rotate([0, 90, 0])
                cylinder(d = 3.2, h = shell_w/2 - 0.3);
          }
        }
        internal_cavity_cutout();
        functional_cutouts();
        // Mating groove for inner shell alignment lip
        translate([-0.05, 0, 0]) alignment_lip(clearance = tol * 0.6);

        // M1.4 Torx screw through-holes + outer counterbores
        for (sp = screw_pos) {
          translate([-1, sp[1], sp[2]])
            rotate([0, 90, 0])
              cylinder(d = screw_shank_d, h = 10);
          translate([shell_w/2 - screw_head_h, sp[1], sp[2]])
            rotate([0, 90, 0])
              cylinder(d = screw_head_d, h = 3.0);
        }
      }
    }
    // Engravings applied post-mirror so L/R text reads properly
    outer_face_engravings(s = s);
  }
}

// ----------------------------------------------------------------------------
// PART 2: Inner Ergonomic Skin-Facing Shell (-X half for R, +X half for L)
// ----------------------------------------------------------------------------
module solisona_shell_inner(s = side) {
  apply_side(s) {
    difference() {
      union() {
        intersection() {
          bte_outer_solid();
          translate([-20, -20, -2]) cube([20, 40, 40]); // X <= 0 half
        }
        // Perimeter alignment tongue protruding +0.6 mm into outer shell
        alignment_lip(clearance = 0);
      }
      internal_cavity_cutout();
      functional_cutouts();
    }
    // Add internal PCB rails & threaded M1.4 bosses cleanly inside cavity
    difference() {
      intersection() {
        internal_bosses_and_rails();
        bte_outer_solid();
      }
      functional_cutouts();
      // Relieve screw bosses / ledges so the 24 x 11 mm PCB seats with clearance
      translate([pcb_x_center, pcb_y_center, pcb_z_base + pcb_len/2])
        cube([pcb_thk + 0.40, pcb_wid + 0.40, pcb_len + 0.40], center = true);
      // M1.4 self-tapping pilot holes
      for (sp = screw_pos) {
        translate([-shell_w/2 + 0.9, sp[1], sp[2]])
          rotate([0, 90, 0])
            cylinder(d = screw_pilot_d, h = 6.0);
      }
    }
    intersection() {
      union() {
        pcb_pin_placed(h2 = false, h = shell_w/2 - 0.6);
        pcb_pin_placed(h2 = true,  h = shell_w/2 - 0.6);
      }
      bte_outer_solid();
    }
  }
}

// ----------------------------------------------------------------------------
// PART 3: Tactile Multi-Function Rocker Button (SW1) — Printed in Accent Color
// ----------------------------------------------------------------------------
module solisona_rocker_button(s = side) {
  apply_side(s) {
    translate([0, -shell_d/2 + 0.6, rocker_z]) {
      difference() {
        union() {
          // Protruding tactile finger pad (crisp chamfered industrial bar)
          translate([0, -rocker_protr/2 - 0.3, 0])
            hull() {
              cube([rocker_w, 1.2, rocker_h], center = true);
              translate([0, -rocker_protr, 0])
                cube([rocker_w - 0.7, 0.2, rocker_h - 0.8], center = true);
            }
          // Neck passing through shell wall
          translate([0, 0.3, 0])
            cube([rocker_w - 0.1, 1.8, rocker_h - 0.1], center = true);
          // Captive retention flange inside shell
          translate([0, 1.25, 0])
            cube([rocker_w + 1.0, 0.9, rocker_h + 1.0], center = true);
          // Center actuator pip pressing Omron B3U-1000P dome
          translate([pcb_x_center + 0.5, 2.0, 0])
            rotate([90, 0, 0])
              cylinder(d = 1.3, h = 1.2, center = true);
        }
        // 3 tactile micro-ridges on outer button face for blind thumb feel
        for (rz = [-1.8, 0, 1.8]) {
          translate([0, -rocker_protr - 0.85, rz])
            rotate([0, 90, 0])
              cylinder(d = 0.45, h = rocker_w + 1, center = true);
        }
      }
    }
  }
}

// ----------------------------------------------------------------------------
// REFERENCE MODEL: Rev A.2 6-Layer HDI PCB (24.0 x 11.0 x 0.8 mm)
// For assembly visualization & clearance verification (not a printed part)
// ----------------------------------------------------------------------------
module revA2_pcb_reference(s = side) {
  apply_side(s) {
    // Matte-black 0.8 mm rigid PCB substrate
    color(col_pcb_dark)
    difference() {
      translate([pcb_x_center, 0, 0])
        rotate([90, 0, 90])
          linear_extrude(height = pcb_thk, center = true)
            translate([pcb_y_center, pcb_z_base + pcb_len/2])
              offset(r = 1.0) offset(delta = -1.0)
                square([pcb_wid, pcb_len], center = true);
      // 2x M1.2 (1.35 mm NPTH) mounting holes H1/H2 at 19.58 mm diagonal pitch
      for (mp = pcb_mount_pos) {
        translate([0, mp[1], mp[2]])
          rotate([0, 90, 0])
            cylinder(d = 1.35, h = 6, center = true);
      }
    }

    // Major SMD ICs on +X top side (for exploded render & clearance check)
    top_x = pcb_x_center + pcb_thk/2;
    // U6: nRF5340-QKAA (7.0 x 7.0 x 0.9 mm)
    color([0.16, 0.16, 0.18])
      translate([top_x + 0.45, -0.2, 14.5])
        cube([0.9, 7.0, 7.0], center = true);
    // U5: ADAU1787 WLCSP (2.7 x 2.3 x 0.5 mm)
    color([0.22, 0.23, 0.26])
      translate([top_x + 0.25, 0.5, 7.5])
        cube([0.5, 2.3, 2.7], center = true);
    // MK1, MK2: Dual Infineon IM73A135V01 MEMS mics on B.Cu (-X side, 11.00 mm straight array)
    bot_x = pcb_x_center - pcb_thk/2;
    color(col_gold) {
      translate([bot_x - 0.5, -1.5, 19.1]) cube([1.0, 3.0, 4.0], center = true);
      translate([bot_x - 0.5, -1.5,  8.1]) cube([1.0, 3.0, 4.0], center = true);
    }
    // AE1: 2.45 GHz Johanson ceramic chip antenna (3.2 x 1.6 x 1.1 mm)
    color([0.82, 0.78, 0.70])
      translate([top_x + 0.55, 3.8, 20.5])
        cube([1.1, 1.6, 3.2], center = true);
    // SW1: Omron B3U-1000P tactile switch on rear edge
    color(col_steel)
      translate([top_x + 0.6, -4.5, rocker_z])
        cube([1.2, 2.5, 3.0], center = true);
    // J1 Option B: 3 B.Cu ENIG pads at Y=+1.27/0/−1.27, Z=2.55
    color(col_gold)
      for (i = [-1, 0, 1]) {
        translate([j1_bcu_x - 0.05, i * pogo_pitch, j1_pad_z])
          cube([0.10, 0.85, 1.40], center = true);
      }
  }
}

// ----------------------------------------------------------------------------
// Top-Level Dispatch
// ----------------------------------------------------------------------------
if (part == "outer") {
  solisona_shell_outer(side);
} else if (part == "inner") {
  solisona_shell_inner(side);
} else if (part == "rocker") {
  solisona_rocker_button(side);
} else if (part == "pcb") {
  revA2_pcb_reference(side);
} else {
  color(col_teal_body)   solisona_shell_outer(side);
  color(col_teal_inner)  solisona_shell_inner(side);
  color(col_teal_accent) solisona_rocker_button(side);
}
