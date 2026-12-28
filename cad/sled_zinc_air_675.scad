// ============================================================================
// Solisona Wearable Rev A.2 — Size 675 Zinc-Air High-Capacity Sled (PR44)
// Cell: Ø11.6 x 5.4 mm | ~56 h runtime | Hinged swing-out door + 5 air vents
// ============================================================================

include <params.scad>

/* [Render Target] */
part = "assembly"; // ["assembly", "body", "door"]
door_open_deg = 0; // [0:5:65]

module z675_dock_top_male() {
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

// 2D Side Profile of Size 675 Sled (accommodates Ø11.6 mm cell cleanly)
function z675_profile_pts() = [
  [-5.8,   0.0],
  [ 5.6,   0.0],
  [ 6.9,  -3.0],
  [ 7.1,  -7.5],
  [ 5.4, -11.6],
  [ 1.8, -13.4],
  [-3.2, -13.4],
  [-6.5, -11.0],
  [-7.1,  -6.5],
  [-6.4,  -2.2]
];

module z675_profile_2d(inset = 0) {
  intersection() {
    offset(r = 1.1) offset(delta = -1.1 - inset)
      polygon(z675_profile_pts());
    translate([-20, -25]) square([40, 25]);
  }
}

module z675_yz_slice(x0, dx = 0.06, inset = 0) {
  translate([x0, 0, 0])
    rotate([90, 0, 90])
      linear_extrude(height = dx, center = true)
        z675_profile_2d(inset = inset);
}

module z675_outer_envelope() {
  sculpted_yz_solid(shell_w, outer_chamfer, inner_fillet)
    z675_profile_2d(inset = 0);
}

z675_hinge_y = -4.6;
z675_hinge_z = -10.8;
z675_cell_y  =  0.0;
z675_cell_z  = -7.0;

module sled_zinc_air_675_body(s = side) {
  apply_side(s) {
    difference() {
      union() {
        z675_outer_envelope();
        z675_dock_top_male();
      }
      // Clean open swing-out door bay on +X / lower front (clears front lip cleanly)
      translate([1.8, z675_cell_y + 1.8, z675_cell_z - 1.2])
        cube([9.0, z675_dia + 3.2, z675_dia + 2.6], center = true);

      // Mini boost PCB pocket
      translate([0, 0, -1.0])
        cube([3.6, 8.6, 2.0], center = true);

      // Hinge pin bore
      translate([0, z675_hinge_y, z675_hinge_z])
        rotate([0, 90, 0])
          cylinder(d = 1.2 + tol, h = shell_w + 2, center = true);

      // Pogo channels
      for (i = [-1, 0, 1]) {
        translate([pcb_x_center, i * pogo_pitch, 0.5])
          cylinder(d = pogo_bore_d, h = 4.0, center = true);
      }
    }
  }
}

module sled_zinc_air_675_door(s = side) {
  apply_side(s) {
    translate([0, z675_hinge_y, z675_hinge_z])
      rotate([door_open_deg, 0, 0])
        translate([0, -z675_hinge_y, -z675_hinge_z])
          difference() {
            intersection() {
              z675_outer_envelope();
              union() {
                translate([0.2, z675_cell_y, z675_cell_z])
                  cube([z675_thk + 1.2 - tol, z675_dia + 1.0 - tol, z675_dia + 1.0 - tol], center = true);
                translate([0, z675_hinge_y, z675_hinge_z])
                  rotate([0, 90, 0])
                    cylinder(d = 2.6, h = 4.2, center = true);
              }
            }
            // Cylindrical Size 675 cell cradle (Ø11.6 x 5.4 mm)
            translate([0.0, z675_cell_y, z675_cell_z])
              rotate([0, 90, 0])
                cylinder(d = z675_dia + 2*tol, h = z675_thk + tol, center = true);

            // Top cell drop-in relief
            translate([-0.4, z675_cell_y, z675_cell_z + 4.4])
              cube([z675_thk + tol, z675_dia - 0.8, 4.5], center = true);

            // Hinge bore
            translate([0, z675_hinge_y, z675_hinge_z])
              rotate([0, 90, 0])
                cylinder(d = 1.2 + loose_tol, h = 8.0, center = true);

            // 5x Air-intake micro-vent holes (quincunx pattern on +X outer face)
            for (vp = [[0,0], [-2.2,-2.2], [2.2,-2.2], [-2.2,2.2], [2.2,2.2]]) {
              translate([shell_w/2 - 0.5, z675_cell_y + vp[0], z675_cell_z + vp[1]])
                rotate([0, 90, 0])
                  cylinder(d = 0.85, h = 4.0, center = true);
            }

            // Fingernail grip notch
            translate([shell_w/2 - 0.3, z675_cell_y + 4.8, z675_cell_z - 4.8])
              cube([1.6, 2.4, 1.2], center = true);
          }
  }
}

if (part == "body") {
  sled_zinc_air_675_body(side);
} else if (part == "door") {
  sled_zinc_air_675_door(side);
} else {
  color(col_silver_inner) sled_zinc_air_675_body(side);
  color(col_silver_body)  sled_zinc_air_675_door(side);
}
