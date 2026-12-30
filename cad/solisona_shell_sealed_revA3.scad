// ============================================================================
// Solisona Wearable Rev A.3 — Sealed Zero-Rocker BTE / RIC Shell Variant
// Split serviceable enclosure (Outer Industrial Face + Inner Skin-Facing Contour)
// derived from solisona_shell.scad (Rev A.2). Changes vs Rev A.2:
//   * SW1 mechanical rocker cutout removed completely (continuous rear spine;
//     tap gestures are handled by the PCB IMU).
//   * 0.60 x 0.25 mm peripheral silicone gasket channel in the floor of the
//     outer-half alignment groove, compressed by the inner-half tongue.
//   * Gasket relief: inner tongue shortened by gasket_relief so the 2x M1.4
//     Torx screws compress a 0.70 mm silicone cord by 0.21 mm (30%).
//     Pocket = lip_groove_d (0.79) + gasket_d (0.25) - tongue tip (0.55) = 0.49 mm.
//   * J1 Option B: side-entry wiping pocket onto B.Cu pads at Z=2.55.
//     H1 remains a round datum pin; H2 is a relocated diamond pin.
// All other Rev A.3 interfaces are unchanged from params.scad:
//   24.0 x 11.0 x 0.8 mm PCB cavity, 19.58 mm diagonal H1/H2 pitch,
//   1.27 mm 3-pin pogo bottom dock, 11.00 mm end-fire mic ports with
//   Ø2.6 mm recessed ePTFE seats, concentric 64-deg cardioid mark.
// ============================================================================

include <params.scad>

/* [Rev A.3 Sealed Seam Gasket] */
gasket_w       = 0.60;  // Channel width (mm), centred on the 0.60 mm alignment tongue
gasket_d       = 0.25;  // Channel depth (mm) below the alignment-groove floor (was 0.50; 0.50 left a 0.74 mm pocket / 0% seal)
gasket_relief  = 0.15;  // Tongue shortening (mm) leaving compression gap for the cord (tip at X = 0.55, clear of the LED bore tangent at X = 0.50)
gasket_cord    = 0.70;  // Nominal silicone cord diameter / height (mm)
lip_tongue_h   = 0.70;  // Rev A.2 alignment tongue protrusion (mm)
lip_groove_d   = 0.70 + tol * 0.6; // Rev A.2 alignment groove depth (mm)
// Nominal pocket = lip_groove_d + gasket_d - (lip_tongue_h - gasket_relief) = 0.49 mm
// Nominal compression = 0.70 - 0.49 = 0.21 mm (30%). Channel floor X = 1.04 mm.

/* [Render Target] */
part = "assembly"; // ["assembly", "outer", "inner", "gasket", "pcb"]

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
// All Functional Cutouts (Mic Ports, LED, RIC Socket, Bottom Dock) — no rocker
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

  // 2. Rev A.3: SW1 rocker pocket removed — continuous sealed rear spine.
  //    Tap gestures are sensed by the PCB IMU instead of a mechanical button.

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

  // J1 Option B: side-entry window so TE 2336713-2 fingers reach B.Cu pads
  // Pads at CAD Y=+1.27/0/−1.27, Z=2.55. See params.scad stack-up notes.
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
  // PCB support ledges on -X inner wall, kept inside the 11 mm board with 0.25 mm
  // edge clearance and stopped 0.05 mm before B.Cu so the PCB seats without bite-in.
  ledge_x = pcb_x_center - pcb_thk/2 - 0.05 - 0.70;
  for (z_rail = [6.5, 17.5]) {
    translate([ledge_x, -4.55, z_rail])
      cube([1.4, 1.4, 3.0], center = true);
    translate([ledge_x,  4.15, z_rail])
      cube([1.4, 1.4, 3.0], center = true);
  }
  // H1 round datum + relocated H2 diamond pin (19.58 mm diagonal pitch)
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
// ----------------------------------------------------------------------------
// Split-Shell Perimeter Alignment Lip (Tongue on Inner, Groove on Outer)
// ----------------------------------------------------------------------------
module alignment_lip(clearance = 0, height = -1) {
  h = (height < 0) ? 0.7 + clearance : height;
  rotate([90, 0, 90])
    linear_extrude(height = h, center = false)
      difference() {
        bte_profile_2d(inset = 0.45 - clearance);
        bte_profile_2d(inset = 1.05 + clearance);
      }
}

// ----------------------------------------------------------------------------
// Rev A.3 Peripheral Silicone Gasket Channel (0.60 x 0.25 mm)
// Cut into the floor of the outer-half alignment groove, centred on the
// inner-half tongue (profile inset 0.45 .. 1.05 mm), so the tongue presses
// the cord when the two M1.4 Torx screws clamp the halves together.
// ----------------------------------------------------------------------------
module gasket_channel_cutter() {
  translate([lip_groove_d - eps, 0, 0])
    rotate([90, 0, 90])
      linear_extrude(height = gasket_d + eps)
        difference() {
          bte_profile_2d(inset = 0.75 - gasket_w / 2);
          bte_profile_2d(inset = 0.75 + gasket_w / 2);
        }
}

// Reference silicone cord (visualisation only, not a printed part)
module gasket_cord_reference() {
  // Seat the uncompressed 0.70 mm cord on the channel floor (X = lip_groove_d + gasket_d)
  translate([lip_groove_d + gasket_d - gasket_cord, 0, 0])
    rotate([90, 0, 90])
      linear_extrude(height = gasket_cord)
        difference() {
          bte_profile_2d(inset = 0.75 - gasket_w / 2 + 0.03);
          bte_profile_2d(inset = 0.75 + gasket_w / 2 - 0.03);
        }
}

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
        // Mating groove for inner shell alignment lip (starts slightly outside X = 0)
        translate([-0.05, 0, 0]) alignment_lip(clearance = tol * 0.6, height = lip_groove_d + 0.05);
        // Rev A.3 peripheral silicone gasket channel in the groove floor
        gasket_channel_cutter();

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
        // Perimeter alignment tongue protruding into outer shell, shortened by
        // gasket_relief so the silicone cord is compressed, not crushed
        alignment_lip(clearance = 0, height = lip_tongue_h - gasket_relief);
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
    // Re-add locating pins after the PCB relief so they still enter H1/H2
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
// REFERENCE MODEL: Rev A.3 6-Layer HDI PCB (same 24.0 x 11.0 x 0.8 mm outline as Rev A.2) (24.0 x 11.0 x 0.8 mm)
// For assembly visualization & clearance verification (not a printed part)
// ----------------------------------------------------------------------------
module revA2_pcb_reference(s = side) {
  apply_side(s) {
    // Matte-black 0.8 mm rigid PCB substrate
    color(col_pcb_dark)
    difference() {
      // 24 x 11 mm outline with 1.0 mm corner radii, matching KiCad Edge.Cuts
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
} else if (part == "gasket") {
  gasket_cord_reference();
} else if (part == "pcb") {
  revA2_pcb_reference(side);
} else {
  color(col_teal_body)   solisona_shell_outer(side);
  color(col_teal_inner)  solisona_shell_inner(side);
  color(col_teal_accent) gasket_cord_reference();
}
