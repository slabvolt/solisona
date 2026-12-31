// ============================================================================
// Solisona Wearable Rev A.2 — Full Modular BTE / RIC Assembly
// Views: "assembled" | "exploded" | "sleds_compare"
// Themes: "smoky_teal" (Smoky Teal Polycarbonate) | "deep_charcoal" (Deep Smoky Charcoal)
// ============================================================================

include <params.scad>
use <solisona_shell.scad>
use <sled_zinc_air_13.scad>
use <sled_zinc_air_675.scad>
use <sled_liion_120mah.scad>

/* [View & Theme] */
view  = "assembled"; // ["assembled", "exploded", "sleds_compare"]
theme    = "smoky_teal"; // ["smoky_teal":Smoky Teal Polycarbonate, "deep_charcoal":Deep Smoky Charcoal]
explode_dist = 10.0; // [0:1:20]

// Theme color helpers
c_outer  = (theme == "deep_charcoal") ? col_charcoal_body   : col_teal_body;
c_inner  = (theme == "deep_charcoal") ? col_charcoal_inner  : col_teal_inner;
c_accent = (theme == "deep_charcoal") ? col_charcoal_accent : col_teal_accent;

// Hardware visualization helpers (M1.4 Torx screws + 3x pogo pins + RIC cable stub)
module hardware_screws(s = side, dx = 0) {
  apply_side(s) {
    color(col_steel)
    for (sp = screw_pos) {
      translate([shell_w/2 - screw_head_h + dx, sp[1], sp[2]])
        rotate([0, 90, 0]) {
          cylinder(d = 2.4, h = 0.9);
          translate([0, 0, -4.5]) cylinder(d = 1.4, h = 4.5);
        }
    }
  }
}

module hardware_pogo_pins(s = side, dz = 0) {
  apply_side(s) {
    // 0.80 mm carrier on the 0.35 mm rib. Finger length runs along Z.
    // Ramp faces -Z; contact dome, not body centre, sits on the pad at Z=2.55.
    finger_zc = (j1_finger_z0 + j1_finger_z1) / 2;
    color(col_pcb_dark)
      translate([j1_rib_face_x + j1_carrier_thk/2, 0, finger_zc + dz])
        cube([j1_carrier_thk, 4.40, 2.20], center = true);
    color(col_gold)
    for (i = [-1, 0, 1]) {
      translate([j1_rib_face_x + j1_carrier_thk, i * pogo_pitch, finger_zc + dz])
        cube([j1_spring_work_h, j1_spring_w, j1_spring_len], center = true);
      // Contact dome on the B.Cu pad
      translate([j1_bcu_x - 0.08, i * pogo_pitch, j1_pad_z + dz])
        sphere(d = 0.45);
    }
  }
}

// Active battery sled selector
module active_sled(stype = sled_type, s = side) {
  if (stype == "zinc675") {
    color(c_inner) sled_zinc_air_675_body(s);
    color(c_outer) sled_zinc_air_675_door(s);
  } else if (stype == "liion") {
    color(c_inner) sled_liion_120mah_body(s);
    color(c_outer) sled_liion_120mah_cap(s);
  } else {
    color(c_inner) sled_zinc_air_13_body(s);
    color(c_outer) sled_zinc_air_13_door(s);
  }
}

// ----------------------------------------------------------------------------
// View Dispatch
// ----------------------------------------------------------------------------
if (view == "assembled") {
  color(c_outer)  solisona_shell_outer(side);
  color(c_inner)  solisona_shell_inner(side);
  color(c_accent) solisona_rocker_button(side);
  hardware_screws(side, 0);
  hardware_pogo_pins(side, 0);
  active_sled(sled_type, side);
} else if (view == "exploded") {
  d = explode_dist;
  sx = (side == "L") ? -1 : 1;
  translate([sx *  d * 1.1, 0, 0]) color(c_outer)  solisona_shell_outer(side);
  translate([sx * -d * 1.1, 0, 0]) color(c_inner)  solisona_shell_inner(side);
  revA2_pcb_reference(side);
  translate([0, -d * 0.7, 0])      color(c_accent) solisona_rocker_button(side);
  hardware_screws(side, d * 1.9);
  hardware_pogo_pins(side, -d * 0.5);
  translate([0, 0, -d * 1.1])      active_sled(sled_type, side);
} else if (view == "sleds_compare") {
  // Side-by-side comparison of all 3 swappable battery sleds
  translate([0, -22, 0]) {
    color(c_inner) sled_zinc_air_13_body(side);
    color(c_outer) sled_zinc_air_13_door(side);
  }
  translate([0, 0, 0]) {
    color(c_inner) sled_zinc_air_675_body(side);
    color(c_outer) sled_zinc_air_675_door(side);
  }
  translate([0, 22, 0]) {
    color(c_inner) sled_liion_120mah_body(side);
    color(c_outer) sled_liion_120mah_cap(side);
  }
}
