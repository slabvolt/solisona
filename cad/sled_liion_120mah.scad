// ============================================================================
// Solisona Wearable Rev A.2 — Rechargeable 120 mAh Li-ion Battery Sled
// Supports 18.0 x 10.0 x 4.5 mm pouch cell (default) OR Varta CP1254 coin cell.
// Features recessed magnetic/pogo bottom charge contacts + serviceable cover.
// ============================================================================

include <params.scad>

/* [Render Target] */
part = "assembly"; // ["assembly", "body", "cap"]

module li_dock_top_male() {
  difference() {
    union() {
      translate([0, 4.5, 0])
        rotate([90, 0, 0])
          linear_extrude(height = 9.4)
            dovetail_profile_2d(extra = 0);
      translate([0, latch_y, 0.55])
        cube([2.4, 1.1, 1.1], center = true);
    }
    for (i = [-1, 0, 1]) {
      translate([pcb_x_center, i * pogo_pitch, dock_rail_h / 2])
        cylinder(d = pogo_bore_d, h = dock_rail_h + 2.5, center = true);
    }
  }
}

// Ergonomic gently forward-sweeping profile following lower mastoid behind ear
function li_profile_pts() = (liion_cell_mode == "cp1254") ? [
  [-5.8,   0.0],
  [ 5.6,   0.0],
  [ 6.9,  -3.2],
  [ 7.2,  -8.0],
  [ 5.6, -12.4],
  [ 2.0, -14.0],
  [-3.4, -14.0],
  [-6.6, -11.4],
  [-7.2,  -6.8],
  [-6.4,  -2.2]
] : [
  [-5.8,   0.0],
  [ 5.6,   0.0],
  [ 6.1,  -5.5],
  [ 6.4, -12.0],
  [ 6.2, -17.5],
  [ 4.2, -20.4],
  [-3.8, -20.4],
  [-6.0, -18.0],
  [-6.5, -12.0],
  [-6.3,  -5.5]
];

module li_profile_2d(inset = 0) {
  intersection() {
    offset(r = 1.0) offset(delta = -1.0 - inset)
      polygon(li_profile_pts());
    translate([-20, -25]) square([40, 25]);
  }
}

module li_yz_slice(x0, dx = 0.06, inset = 0) {
  translate([x0, 0, 0])
    rotate([90, 0, 90])
      linear_extrude(height = dx, center = true)
        li_profile_2d(inset = inset);
}

module li_outer_envelope() {
  sculpted_yz_solid(shell_w, outer_chamfer, inner_fillet)
    li_profile_2d(inset = 0);
}

// ----------------------------------------------------------------------------
// PART A: Li-ion Sled Main Housing (Dock + Cell Cavity + Bottom Charge Contacts)
// ----------------------------------------------------------------------------
module sled_liion_120mah_body(s = side) {
  bot_z = -li_sled_h;
  apply_side(s) {
    difference() {
      union() {
        li_outer_envelope();
        li_dock_top_male();
      }

      // Split off the removable +X outer service cap (X > 1.8 mm)
      translate([1.8, -15, bot_z - 1])
        cube([10, 30, li_sled_h + 0.2]);

      // Internal cell cavity
      if (liion_cell_mode == "cp1254") {
        translate([-0.2, 0.0, -7.2])
          rotate([0, 90, 0])
            cylinder(d = li_cp1254_d + 2*tol, h = li_cp1254_t + tol, center = true);
      } else {
        // 18.0 x 10.0 x 4.5 mm Li-ion pouch cell + charger/protection PCB strip
        translate([-0.2, 0.0, -10.0])
          cube([li_pouch_t + 2*tol, li_pouch_w + 2*tol, li_pouch_l + 2*tol], center = true);
      }

      // Bottom recessed 2-pin magnetic / pogo charge contact wells (VCHG+, GND)
      for (sy = [-1, 1]) {
        translate([0, sy * (li_charge_pitch / 2 + 1.0), bot_z + 0.5])
          cylinder(d = 1.9, h = 1.8, center = true);
        // Through-wire channel into charger PCB
        translate([0, sy * (li_charge_pitch / 2 + 1.0), bot_z + 1.5])
          cylinder(d = 0.9, h = 2.6, center = true);
      }

      // Bottom centered magnetic alignment pocket (Ø3.0 x 1.0 mm neodymium disc)
      translate([0, 0, bot_z + 0.5])
        cylinder(d = li_magnet_d + tol, h = 1.1, center = true);

      // Pogo channels at top dock
      for (i = [-1, 0, 1]) {
        translate([pcb_x_center, i * pogo_pitch, 0.5])
          cylinder(d = pogo_bore_d, h = 4.0, center = true);
      }

      // Single M1.4 service screw pilot at lower center
      translate([-2.0, 0, bot_z + 3.2])
        rotate([0, 90, 0])
          cylinder(d = screw_pilot_d, h = 5.0);
    }
  }
}

// ----------------------------------------------------------------------------
// PART B: Li-ion Sled Outer Industrial Service Cap (+X face)
// ----------------------------------------------------------------------------
module sled_liion_120mah_cap(s = side) {
  bot_z = -li_sled_h;
  apply_side(s) {
    difference() {
      intersection() {
        li_outer_envelope();
        translate([1.8 + tol, -15, bot_z + 0.2])
          cube([10, 30, li_sled_h - 0.5]);
      }
      // M1.4 counterbore for serviceable Li-ion cell replacement
      translate([1.0, 0, bot_z + 3.2])
        rotate([0, 90, 0])
          cylinder(d = screw_shank_d, h = 6.0);
      translate([shell_w/2 - screw_head_h, 0, bot_z + 3.2])
        rotate([0, 90, 0])
          cylinder(d = screw_head_d, h = 3.0);

      // Industrial telemetry grooves on outer face (3 parallel charge bars)
      for (gz = [-5.0, -7.0, -9.0]) {
        translate([shell_w/2 + 0.1, 0, gz])
          cube([0.9, 5.4, 0.45], center = true);
      }
    }
  }
}

if (part == "body") {
  sled_liion_120mah_body(side);
} else if (part == "cap") {
  sled_liion_120mah_cap(side);
} else {
  color(col_silver_inner) sled_liion_120mah_body(side);
  color(col_silver_body)  sled_liion_120mah_cap(side);
}
