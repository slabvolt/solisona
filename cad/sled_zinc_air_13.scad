// ============================================================================
// Solisona Wearable Rev A.2 — Size 13 Zinc-Air Battery Sled (PR48)
// Cell: Ø7.9 x 5.4 mm | ~25–30 h runtime | Hinged swing-out door + air vents
// ============================================================================

include <params.scad>

/* [Render Target] */
part = "assembly"; // ["assembly", "body", "door"]
door_open_deg = 0; // [0:5:65] Swing-out angle for assembly visualization

// ----------------------------------------------------------------------------
// Reusable Modular Top Dock Interface (Keyed Dovetail + 3-Pin Pogo + Latch)
// ----------------------------------------------------------------------------
module sled_dock_top_male() {
  difference() {
    union() {
      // Keyed dovetail rail sliding rear-to-front (-Y -> +Y) into shell
      translate([0, 4.5, 0])
        rotate([90, 0, 0])
          linear_extrude(height = 9.4)
            dovetail_profile_2d(extra = 0);

      // Rear positive snap-latch detent tab (flexes into shell catch pocket)
      translate([0, latch_y, 0.55])
        cube([2.4, 1.1, 1.1], center = true);
    }
    // 3-pin pogo-pin spring contact bores (BATT+, GND, SLED_ID)
    for (i = [-1, 0, 1]) {
      translate([pcb_x_center, i * pogo_pitch, dock_rail_h / 2])
        cylinder(d = pogo_bore_d, h = dock_rail_h + 2.5, center = true);
    }
  }
}

// ----------------------------------------------------------------------------
// 2D Side Profile of Size 13 Sled (YZ plane, Z <= 0)
// Continues the BTE crescent smoothly behind the lower pinna
// ----------------------------------------------------------------------------
function z13_profile_pts() = [
  [-5.8,  0.0],
  [ 5.6,  0.0],
  [ 5.5, -3.5],
  [ 4.6, -7.2],
  [ 2.2, -9.3],
  [-1.8, -9.6],
  [-4.9, -8.0],
  [-5.9, -4.2]
];

module z13_profile_2d(inset = 0) {
  intersection() {
    offset(r = 1.0) offset(delta = -1.0 - inset)
      polygon(z13_profile_pts());
    translate([-20, -25]) square([40, 25]); // Keep Z <= 0 flat at dock seam
  }
}

module z13_yz_slice(x0, dx = 0.06, inset = 0) {
  translate([x0, 0, 0])
    rotate([90, 0, 90])
      linear_extrude(height = dx, center = true)
        z13_profile_2d(inset = inset);
}

// Sculpted outer envelope matching main shell (+X chamfer, -X smooth fillet)
module z13_outer_envelope() {
  sculpted_yz_solid(shell_w, outer_chamfer, inner_fillet)
    z13_profile_2d(inset = 0);
}

// Hinge axis at rear-bottom corner
z13_hinge_y = -3.7;
z13_hinge_z = -7.1;
z13_cell_y  =  0.2;
z13_cell_z  = -4.8;

// ----------------------------------------------------------------------------
// PART A: Size 13 Sled Body (Dock + Frame + Hinge Ears + TPS61099 Pocket)
// ----------------------------------------------------------------------------
module sled_zinc_air_13_body(s = side) {
  apply_side(s) {
    difference() {
      union() {
        z13_outer_envelope();
        sled_dock_top_male();
      }
      // Swing-out door bay cutout (clean open pocket clearing front lip)
      translate([1.8, z13_cell_y + 1.6, z13_cell_z - 1.1])
        cube([9.0, z13_dia + 3.2, z13_dia + 2.6], center = true);

      // Internal mini boost PCB pocket (TPS61099 + SLED_ID resistor) near Z = -1.2
      translate([0, 0, -1.0])
        cube([3.6, 8.2, 2.0], center = true);

      // Hinge pin bore (Ø1.2 mm stainless dowel or filament pin)
      translate([0, z13_hinge_y, z13_hinge_z])
        rotate([0, 90, 0])
          cylinder(d = 1.2 + tol, h = shell_w + 2, center = true);

      // 3-pin pogo wire channel through dock floor
      for (i = [-1, 0, 1]) {
        translate([pcb_x_center, i * pogo_pitch, 0.5])
          cylinder(d = pogo_bore_d, h = 4.0, center = true);
      }
    }
  }
}

// ----------------------------------------------------------------------------
// PART B: Size 13 Hinged Swing-Out Battery Door with Air-Intake Micro-Vents
// ----------------------------------------------------------------------------
module sled_zinc_air_13_door(s = side) {
  apply_side(s) {
    translate([0, z13_hinge_y, z13_hinge_z])
      rotate([door_open_deg, 0, 0])
        translate([0, -z13_hinge_y, -z13_hinge_z])
          difference() {
            intersection() {
              z13_outer_envelope();
              // Door volume occupying the swing-out bay (minus clearance)
              union() {
                translate([0.2, z13_cell_y, z13_cell_z])
                  cube([z13_thk + 1.2 - tol, z13_dia + 1.2 - tol, z13_dia + 1.2 - tol], center = true);
                // Hinge knuckle
                translate([0, z13_hinge_y, z13_hinge_z])
                  rotate([0, 90, 0])
                    cylinder(d = 2.6, h = 4.2, center = true);
              }
            }
            // Cylindrical Size 13 cell cradle (Ø7.9 + tol x 5.4 + tol)
            translate([0.0, z13_cell_y, z13_cell_z])
              rotate([0, 90, 0])
                cylinder(d = z13_dia + 2*tol, h = z13_thk + tol, center = true);

            // Top entry relief so cell drops smoothly into cradle
            translate([-0.4, z13_cell_y, z13_cell_z + 3.2])
              cube([z13_thk + tol, z13_dia - 0.6, 4.0], center = true);

            // Hinge pin bore
            translate([0, z13_hinge_y, z13_hinge_z])
              rotate([0, 90, 0])
                cylinder(d = 1.2 + loose_tol, h = 8.0, center = true);

            // 4x Precision Air-Intake Micro-Vent Holes (Ø0.85 mm) on +X outer face
            for (vy = [-1.4, 1.4], vz = [-1.4, 1.4]) {
              translate([shell_w/2 - 0.5, z13_cell_y + vy, z13_cell_z + vz])
                rotate([0, 90, 0])
                  cylinder(d = 0.85, h = 4.0, center = true);
            }

            // Fingernail grip notch at front-bottom lip
            translate([shell_w/2 - 0.3, z13_cell_y + 3.5, z13_cell_z - 3.6])
              cube([1.6, 2.2, 1.2], center = true);
          }
  }
}

if (part == "body") {
  sled_zinc_air_13_body(side);
} else if (part == "door") {
  sled_zinc_air_13_door(side);
} else {
  color(col_silver_inner) sled_zinc_air_13_body(side);
  color(col_silver_body)  sled_zinc_air_13_door(side);
}
