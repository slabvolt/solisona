// ============================================================================
// Solisona Rev A.3 — Overnight Dry-and-Charge Silica Desiccant Dock
// License: AGPL-3.0-or-later | https://github.com/slabvolt/solisona
//
// Compact bedside clamshell (~88 x 58 mm footprint) holding both Left and
// Right Solisona aids fitted with any of the 3 swappable battery sleds.
//   * Charging bay: 2 contoured L/R cradle pockets; each cradle ends in a
//     contact wall with 2x gold charge-pad cutouts on the Li-ion sled's
//     4.54 mm charge-contact pitch plus a centre Ø3 mm magnet pocket.
//   * Electronics bay under the cradle deck for a USB-C breakout +
//     TP4056 Li-ion charger PCB, with a rear 9.2 x 3.4 mm USB-C cutout.
//   * Dry-out chamber: removable perforated silica-gel cartridge
//     (~24 x 36 x 14 mm) with 1.2 mm vent slots (retains 2-4 mm beads).
//   * Lid: magnetic snap-fit lid with a peripheral silicone gasket groove.
//
// Coordinates: X = length, Y = width (rear = -Y, USB-C side), Z = up.
// Print: base open side up, lid outer face down, cartridge open top up.
// ============================================================================

include <params.scad>

/* [Render Target] */
part = "assembly"; // ["assembly", "base", "lid", "cartridge", "exploded"]

/* [Dock Envelope] */
dock_l        = 88.0;   // X overall length
dock_w        = 58.0;   // Y overall width
base_h        = 27.6;   // Base height to rim (chamber fits the 13.6 mm cartridge)
lid_t         = 3.2;    // Lid top plate thickness
lid_skirt_h   = 6.0;    // Lid skirt depth overlapping the base
skirt_t       = 2.0;    // Lid skirt wall
skirt_gap     = 0.35;   // Skirt-to-base clearance
dock_r        = 7.0;    // Plan corner radius
dock_wall     = 2.4;    // Outer wall thickness
fit           = 0.30;   // Printed fit clearance

/* [Electronics Bay] */
deck_z        = 13.0;   // Top of cradle deck / floor of drying chamber
deck_t        = 6.4;    // Deck thick enough for 5.0 mm cradle pockets + 1.4 mm pocket floor
usb_w         = 9.2;    // Rear USB-C cutout
usb_h         = 3.4;
usb_z         = 3.3;    // Cutout centre height (electronics bay)
usb_x         = 27.0;   // Cutout position along rear wall

/* [Aid Envelope — Li-ion sled fitted (largest), from exported STLs] */
aid_len       = 47.39;  // Z extent of shell + Li-ion sled
aid_wid       = 13.45;  // Y extent
aid_thk       = 8.33;   // X extent
aid_clr       = 0.45;   // Pocket clearance per side
charge_off    = li_charge_pitch / 2 + 1.0; // 2.27 mm -> 4.54 mm pitch

/* [Cradle Layout] */
cradle_x0     = -41.2;  // Nose (RIC) end of pocket
cradle_len    = aid_len + 2 * aid_clr;
cradle_wall_x = cradle_x0 + cradle_len; // contact wall face
cradle_w      = aid_wid + 2 * aid_clr;
cradle_yc     = [-8.9, 8.9];   // Left / Right cradle centres
cradle_depth  = 5.0;           // Pocket depth below deck
contact_wall  = 3.2;           // Contact wall thickness
pocket_floor  = deck_z - cradle_depth;
pad_z         = pocket_floor + 4.15; // charge pad centre height (aid X = 0)

/* [Silica Cartridge] */
cart_l        = 24.0;   // X
cart_w        = 36.0;   // Y
cart_h        = 13.6;   // Z
cart_wall     = 1.6;
cart_floor    = 1.4;
cart_xc       = 27.6;   // cartridge centre X in the dock
vent_w        = 1.2;    // vent slot width (< 2 mm bead)

/* [Lid Seal & Magnets] */
gasket_w      = 1.4;    // peripheral lid gasket groove width
gasket_d      = 0.9;    // groove depth
magnet_d      = 4.2;    // Ø4 x 2 mm magnet pockets
magnet_h      = 2.1;

$fn = 48;

module rrect(l, w, r) {
  offset(r = r) square([l - 2 * r, w - 2 * r], center = true);
}

// Rounded-rectangle prism with a vertical edge radius via offset is not needed;
// bottom edge gets a small chamfer for bed adhesion.
module rounded_prism(l, w, h, r, cham = 0.6) {
  hull() {
    translate([0, 0, 0]) linear_extrude(eps) offset(delta = -cham) rrect(l, w, r);
    translate([0, 0, cham]) linear_extrude(h - cham) rrect(l, w, r);
  }
}

// ---------------------------------------------------------------------------
// BASE
// ---------------------------------------------------------------------------
module base_outer() {
  difference() {
    rounded_prism(dock_l, dock_w, base_h, dock_r, 0.6);
    // Lid skirt rebate: top  skirt zone is recessed so the skirt sits flush
    translate([0, 0, base_h - lid_skirt_h])
      linear_extrude(lid_skirt_h + eps)
        difference() {
          rrect(dock_l + 2, dock_w + 2, dock_r + 1);
          rrect(dock_l - 2 * (skirt_t + skirt_gap), dock_w - 2 * (skirt_t + skirt_gap), dock_r - skirt_t - skirt_gap);
        }
  }
}

module cradle_pocket_2d() {
  offset(r = 1.6) square([cradle_len - 3.2, cradle_w - 3.2], center = true);
}

module dock_base() {
  inner_l = dock_l - 2 * dock_wall;
  inner_w = dock_w - 2 * dock_wall;
  inner_r = dock_r - dock_wall + 0.4;
  difference() {
    union() {
      difference() {
        base_outer();
        // Drying chamber above the deck
        translate([0, 0, deck_z])
          linear_extrude(base_h - deck_z + 1)
            rrect(inner_l, inner_w, inner_r);
        // Electronics bay, open underneath
        translate([0, 0, -1])
          linear_extrude(deck_z - deck_t + 1)
            rrect(inner_l, inner_w, inner_r);
      }
      // Contact walls + cartridge guide ribs rise from the deck
      intersection() {
        union() {
          translate([cradle_wall_x, -inner_w / 2, deck_z - eps])
            cube([contact_wall, inner_w, 7.0]);
          // cartridge side guides
          for (sy = [-1, 1])
            translate([cart_xc - cart_l / 2 - 1.2, sy * (cart_w / 2 + fit) - (sy < 0 ? 1.2 : 0), deck_z - eps])
              cube([cart_l + 2.4, 1.2, 4.0]);
        }
        translate([0, 0, deck_z - eps])
          linear_extrude(20) rrect(inner_l, inner_w, inner_r);
      }
      // Magnet posts in the 4 chamber corners
      for (p = magnet_pts())
        translate([p[0], p[1], deck_z - eps])
          cylinder(d = 7.2, h = base_h - 2.6 - 0.3 - deck_z + eps); // top 0.3 mm below lid magnet pads
    }

    // Cradle pockets
    for (yc = cradle_yc) {
      translate([(cradle_x0 + cradle_wall_x) / 2, yc, pocket_floor])
        linear_extrude(cradle_depth + 20)
          cradle_pocket_2d();
      // Finger scoop at the nose end: shallow saddle wholly inside the chamber wall
      translate([cradle_x0 + 5.0, yc, deck_z + 3.4])
        scale([1.0, 1.25, 0.55]) sphere(r = 5.2);
      contact_wall_cuts(yc);
    }

    // Rear USB-C port cutout (-Y wall), stadium shape 9.2 x 3.4
    translate([usb_x, -dock_w / 2 - 1, usb_z])
      rotate([-90, 0, 0])
        hull() {
          translate([-(usb_w - usb_h) / 2, 0, 0]) cylinder(d = usb_h, h = dock_wall + 2);
          translate([ (usb_w - usb_h) / 2, 0, 0]) cylinder(d = usb_h, h = dock_wall + 2);
        }

    // Magnet pockets in the posts, opening upward
    for (p = magnet_pts())
      translate([p[0], p[1], base_h - 2.6 - 0.3 - magnet_h])
        cylinder(d = magnet_d, h = magnet_h + 1);

    // Chamber floor vent slots under the cartridge are not needed.
  }
}

function magnet_pts() = [
  [-dock_l / 2 + 8.2, -dock_w / 2 + 8.2],
  [-dock_l / 2 + 8.2,  dock_w / 2 - 8.2],
  [ dock_l / 2 - 8.2, -dock_w / 2 + 8.2],
  [ dock_l / 2 - 8.2,  dock_w / 2 - 8.2]
];

module contact_wall_cuts(yc) {
  // 2x gold charge pad seats (Ø2.6 through the wall) on the 4.54 mm pitch
  for (sy = [-1, 1])
    translate([cradle_wall_x - 1, yc + sy * charge_off, pad_z])
      rotate([0, 90, 0]) cylinder(d = 2.6, h = contact_wall + 2);
  // Centre alignment magnet pocket Ø3.2 x 1.6 from the contact face
  translate([cradle_wall_x - eps, yc, pad_z])
    rotate([0, 90, 0]) cylinder(d = li_magnet_d + 0.2, h = 1.6 + eps);
  // Wiring drop from behind the contact wall into the electronics bay
  translate([cradle_wall_x + contact_wall + 1.4, yc, deck_z - deck_t - 1])
    cylinder(d = 3.2, h = deck_t + 2);
}

// ---------------------------------------------------------------------------
// LID (modelled with its outer face on Z = 0 for printing; flip for assembly)
// ---------------------------------------------------------------------------
module dock_lid() {
  ol = dock_l;
  ow = dock_w;
  difference() {
    union() {
      // top plate (outer face down at Z = 0)
      rounded_prism(ol, ow, lid_t, dock_r, 0.6);
      // skirt
      translate([0, 0, lid_t - eps])
        linear_extrude(lid_skirt_h + eps)
          difference() {
            rrect(ol, ow, dock_r);
            rrect(ol - 2 * skirt_t, ow - 2 * skirt_t, dock_r - skirt_t);
          }
      // magnet pads inside the lid, landing on the base posts
      for (p = magnet_pts())
        translate([p[0], p[1], lid_t - eps])
          cylinder(d = 7.2, h = 2.6 + eps);
    }
    // Peripheral silicone gasket groove in the lid underside, centred over
    // the base rim (rim centreline inset)
    rim_in = skirt_t + skirt_gap;          // rebate depth from outer face
    rim_c  = rim_in + dock_wall / 2 - 0.0; // distance from outer surface to rim centre
    translate([0, 0, lid_t - eps])
      linear_extrude(gasket_d + eps)
        difference() {
          offset(delta = -(rim_in + (dock_wall - gasket_w) / 2)) rrect(ol, ow, dock_r);
          offset(delta = -(rim_in + (dock_wall + gasket_w) / 2)) rrect(ol, ow, dock_r);
        }
    // Magnet pockets
    for (p = magnet_pts())
      translate([p[0], p[1], lid_t + 2.6 - magnet_h])
        cylinder(d = magnet_d, h = magnet_h + 1);
    // Thumb scallop on the front skirt edge
    translate([0, ow / 2 + 0.2, lid_t + lid_skirt_h])
      rotate([90, 0, 0]) cylinder(d = 16, h = skirt_t + 0.6);
  }
}

// ---------------------------------------------------------------------------
// SILICA CARTRIDGE — open-top basket, 1.2 mm vent slots
// ---------------------------------------------------------------------------
module cartridge_outer_2d() {
  offset(r = 2.0) square([cart_l - 4, cart_w - 4], center = true);
}

module silica_cartridge() {
  difference() {
    union() {
      linear_extrude(cart_h) cartridge_outer_2d();
      // Lift tab across the top rim
    }
    // Hollow interior
    translate([0, 0, cart_floor])
      linear_extrude(cart_h)
        offset(delta = -cart_wall) cartridge_outer_2d();

    // Vent slots in the two long side walls (+/-X): vertical slots
    for (sx = [-1, 1])
      for (yy = [-14 : 3.0 : 14])
        translate([sx * (cart_l / 2 - cart_wall - eps), yy - vent_w / 2, 3.2])
          cube([cart_wall + 2 * eps, vent_w, 8.6]);
    // Vent slots in the two end walls (+/-Y)
    for (sy = [-1, 1])
      for (xx = [-8 : 3.0 : 8])
        translate([xx - vent_w / 2, sy * (cart_w / 2 - cart_wall - eps), 3.2])
          cube([vent_w, cart_wall + 2 * eps, 8.6]);
    // Vent slots in the floor
    for (xx = [-8 : 3.0 : 8])
      translate([xx - vent_w / 2, -14, -1])
        cube([vent_w, 28, cart_floor + 2]);
  }
}

if (part == "base") dock_base();
else if (part == "lid") dock_lid();
else if (part == "cartridge") silica_cartridge();
else {
  color(col_charcoal_body) dock_base();
  color(col_charcoal_inner) translate([0, 0, base_h + lid_skirt_h + 14]) dock_lid();
  color(col_teal_body) translate([cart_xc, 0, deck_z]) silica_cartridge();
}
