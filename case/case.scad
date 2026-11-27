// RuckusHub Speedometer device: case, first concept
// -------------------------------------------------------------------------
// Open in OpenSCAD (free, openscad.org). Change the numbers in the MEASURE
// section, then press F5 (preview) or F6 (render) and export an STL.
//
// NOT READY TO PRINT. The board numbers below are placeholders until the
// Waveshare ESP32-S3-Touch-AMOLED-1.43 arrives and is measured.
//
// Layout (see NOTES.md, "Case"):
//   front: tub with the round screen window; the screen glass presses on a
//          TPU gasket ring behind the window
//   inside, front to back: board, foam, battery, foam
//   top:   GPS pod, antenna facing up (+Y), only plastic above it
//   back:  screw-on lid with a perimeter gasket and an AMPS mount pattern
//          (fits RAM 1" ball bases, bar clamps and most phone-mount bases)
//   bottom: cable gland for the power cable, optional pressure vent
//
// Axes: X = width, Y = height (+Y is up toward the sky when mounted),
//       Z = depth (front face at Z=0, back toward the rider's bars).
// Units: millimetres.
// -------------------------------------------------------------------------

/* [What to show] */
// assembly = everything in place; exploded = pulled apart; tub / lid = one printable part
part = "exploded"; // [assembly, exploded, tub, lid]
// Show see-through stand-ins for the board, battery and GPS
show_parts = true;
// Stand the case up as it sits on the bike (screen facing you, GPS on top). Preview only.
upright = false;

/* [MEASURE: board (placeholders!)] */
board_w = 46;        // board width (X). PLACEHOLDER
board_h = 46;        // board height (Y). PLACEHOLDER
board_t = 9;         // screen glass to tallest part on the back. PLACEHOLDER
screen_d = 37;       // visible round screen diameter. PLACEHOLDER (1.43" round ≈ 36.3)
screen_dx = 0;       // screen centre offset from board centre, X. PLACEHOLDER
screen_dy = 0;       // screen centre offset from board centre, Y. PLACEHOLDER

/* [MEASURE: battery (seller's size, check it)] */
batt_l = 40;         // 803040: 40 long (X)
batt_w = 30;         // 30 wide (Y)
batt_t = 8;          // 8 thick (Z)

/* [MEASURE: GPS BN-220 (listed size, check it)] */
gps_w = 22;          // across (X)
gps_l = 20;          // front to back (Z)
gps_t = 6;           // thickness, antenna face up (Y)

/* [Fit and walls] */
clear = 0.6;         // gap around each part
wall = 3.0;          // side walls (room for the lid gasket groove)
front_t = 2.0;       // front wall in front of the screen
gasket_t = 1.2;      // TPU / foam ring between screen glass and front wall
foam_t = 1.5;        // foam layer behind the board and behind the battery
lid_t = 4.5;         // back lid (holds the AMPS nuts)
corner_r = 7;        // outside corner rounding

/* [Screws, gasket, mount] */
lid_screw_d = 2.7;   // M2.5 clearance
insert_d = 3.6;      // M2.5 heat-set insert hole
insert_depth = 5;
boss_d = 7;          // corner pillars that hold the lid screws and clamp the board
groove_w = 1.6;      // lid gasket groove (1.5 mm TPU cord or printed TPU)
groove_d = 1.2;
amps = true;         // AMPS hole pattern 30 x 38 mm, M4
amps_x = 30;
amps_y = 38;
gland_d = 12.5;      // PG7 cable gland hole (USB power cable)
vent_d = 5.2;        // M5 pressure vent (Gore-style) hole; 0 = none

$fn = 72;

// ---------- derived sizes ----------
inner_w = max(board_w, batt_l) + 2 * clear;
inner_h = max(board_h, batt_w) + 2 * clear;
body_w = inner_w + 2 * wall;
body_h = inner_h + 2 * wall;
inner_d = gasket_t + board_t + foam_t + batt_t + foam_t;
depth = front_t + inner_d;                 // tub depth, front face to rim
pod_w = gps_w + 2 * clear + 2 * wall;
pod_h = gps_t + 2 * clear;                 // how far the pod rises above the body (wall-thick plastic over the antenna)
board_back_z = front_t + gasket_t + board_t;
boss_inset = boss_d / 2 - 0.5;             // pillar centre from the inner corner
boss_x = inner_w / 2 - boss_inset;
boss_y = inner_h / 2 - boss_inset;

echo(str("Outside size: ", body_w, " wide x ", body_h + pod_h, " tall x ", depth + lid_t, " deep (mm)"));
// The battery has to fit between the corner pillars.
pillar_gap_ok = (batt_l / 2 <= boss_x - boss_d / 2) || (batt_w / 2 <= boss_y - boss_d / 2);
if (!pillar_gap_ok) echo("WARNING: battery hits the corner pillars; make the cavity bigger or the pillars smaller.");
if (depth < gland_d + 3) echo("WARNING: too shallow for the cable gland.");

// ---------- 2D shapes ----------
module rrect(w, h, r) {
  offset(r = r) offset(delta = -r) square([w, h], center = true);
}
// Outline of the whole case seen from the front: body plus the GPS pod on top.
module outline() {
  offset(r = 2) offset(delta = -2) union() {
    rrect(body_w, body_h, corner_r);
    translate([0, body_h / 2 + pod_h / 2 - 2]) rrect(pod_w, pod_h + 4, 3);
  }
}
module cavity() { offset(delta = -wall) outline(); }
module groove() {
  difference() {
    offset(delta = -(wall - groove_w) / 2) outline();
    offset(delta = -(wall + groove_w) / 2) outline();
  }
}
module corners() {
  for (sx = [-1, 1], sy = [-1, 1]) translate([sx * boss_x, sy * boss_y]) children();
}
module amps_holes() {
  for (sx = [-1, 1], sy = [-1, 1]) translate([sx * amps_x / 2, sy * amps_y / 2]) children();
}

// ---------- tub (front + walls + GPS pod) ----------
module tub() {
  difference() {
    union() {
      difference() {
        linear_extrude(depth) outline();
        translate([0, 0, front_t]) linear_extrude(depth) cavity();
      }
      // corner pillars: from just behind the board to the rim
      corners() translate([0, 0, board_back_z + 0.5])
        cylinder(d = boss_d, h = depth - board_back_z - 0.5);
    }
    // screen window, chamfered outward so the edge doesn't shade the screen
    translate([screen_dx, screen_dy, -0.01])
      cylinder(d1 = screen_d + 2 * front_t, d2 = screen_d, h = front_t + 0.02);
    // heat-set inserts for the lid screws
    corners() translate([0, 0, depth - insert_depth]) cylinder(d = insert_d, h = insert_depth + 0.01);
    // lid gasket groove in the rim
    translate([0, 0, depth - groove_d]) linear_extrude(groove_d + 0.01) groove();
    // cable gland through the bottom wall, centred in depth
    translate([0, -body_h / 2 - 0.01, front_t + inner_d / 2])
      rotate([-90, 0, 0]) cylinder(d = gland_d, h = wall + 0.02);
    // optional pressure vent next to it
    if (vent_d > 0)
      translate([gland_d / 2 + vent_d + 3, -body_h / 2 - 0.01, front_t + inner_d / 2])
        rotate([-90, 0, 0]) cylinder(d = vent_d, h = wall + 0.02);
    // TODO once measured: USB-C plug room, RST/BOOT access holes, SD card slot access
  }
}

// ---------- back lid ----------
module lid() {
  difference() {
    union() {
      linear_extrude(lid_t) outline();
      // locating lip that drops into the cavity (cut away at the pillars)
      translate([0, 0, -2]) linear_extrude(2) difference() {
        offset(delta = -wall - 0.25) outline();
        offset(delta = -wall - 1.65) outline();
        corners() circle(d = boss_d + 1);
      }
    }
    // countersunk M2.5 screws into the pillars
    corners() {
      translate([0, 0, -3]) cylinder(d = lid_screw_d, h = lid_t + 4);
      translate([0, 0, lid_t - 1.5]) cylinder(d1 = lid_screw_d, d2 = 5.2, h = 1.51);
    }
    // AMPS mount: M4 through-holes, hex nut traps on the inside face
    if (amps) amps_holes() {
      translate([0, 0, -1]) cylinder(d = 4.4, h = lid_t + 2);
      translate([0, 0, -0.01]) cylinder(d = 8.1, h = 3.3, $fn = 6);
    }
  }
}

// ---------- see-through stand-ins ----------
module stand_ins() {
  // board with the round screen
  color("#2f6f4f", 0.55) translate([-board_w / 2, -board_h / 2, front_t + gasket_t]) cube([board_w, board_h, board_t]);
  color("#111111", 0.8) translate([screen_dx, screen_dy, front_t + gasket_t - 0.01]) cylinder(d = screen_d, h = 1.2);
  // battery
  color("#d9a441", 0.6) translate([-batt_l / 2, -batt_w / 2, board_back_z + foam_t]) cube([batt_l, batt_w, batt_t]);
  // GPS in the pod, antenna (tan) facing up
  gz = front_t + (inner_d - gps_l) / 2;
  gy = body_h / 2 - wall + clear;
  color("#3a5f9f", 0.6) translate([-gps_w / 2, gy, gz]) cube([gps_w, gps_t, gps_l]);
  color("#e8d5a8", 0.9) translate([-gps_w / 2 + 2, gy + gps_t - 0.01, gz + 2]) cube([gps_w - 4, 0.6, gps_l - 4]);
}

// ---------- what to show ----------
module show() {
  if (part == "tub") tub();
  else if (part == "lid") translate([0, 0, lid_t]) rotate([180, 0, 0]) lid(); // outer face down for printing
  else {
    gap = part == "exploded" ? 25 : 0;
    color("#3b3d42") tub();
    color("#55585e") translate([0, 0, depth + gap]) lid();
    if (show_parts) translate([0, 0, part == "exploded" ? gap / 3 : 0]) stand_ins();
  }
}
if (upright) rotate([90, 0, 0]) show(); else show();
