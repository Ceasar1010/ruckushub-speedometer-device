// RuckusHub Speedometer device: case, version 2 (round puck)
// -------------------------------------------------------------------------
// Open in OpenSCAD (free, openscad.org). Change the numbers at the top,
// then press F5 (preview) or F6 (render) and export an STL per part.
//
// NOT READY TO PRINT. Sizes come from the makers' drawings (docs/specs/,
// NOTES.md "Hardware specs"). Numbers marked CHECK still need calipers on the
// real parts; numbers marked PHOTO were judged from a picture.
//
// Layout:
//   front:  round tub, screen window; the screen glass presses on a TPU ring
//   inside: board, screwed by its 4 M2 holes to a printed CARRIER plate;
//           behind the carrier: foam, battery, foam
//   top:    GPS pod for the BE-880, antenna facing up (+Y), only plastic above it
//   back:   lid on 4 x M3 socket-head (Allen) screws into M3 heat-set inserts in the ears, gasket groove,
//           AMPS mount pattern into 4 x M4 heat-set inserts
//   bottom: opening for a standard USB-C cable, plugged straight into the board's port
//           (USB-C is the only power input; nothing is wired to the bike)
//
// Axes: X = width, Y = height (+Y up toward the sky when mounted),
//       Z = depth (front face at Z=0, back toward the bars). Units: mm.
// Seen from the BACK, +X is to the right, the same as the board's pinout
// picture (which shows the back of the board).
// -------------------------------------------------------------------------

/* [What to show] */
part = "exploded"; // [assembly, exploded, tub, carrier, lid, fittest, screengasket, lidgasket, buttons]
// fittest = just the front of the tub (screen window, board ring, RST/BOOT flex buttons):
// a quick print to check the board fits before printing the whole case
show_parts = true;     // see-through stand-ins for board, battery, GPS
upright = false;       // stand it up as on the bike (preview only)

/* [Board: Waveshare ESP32-S3-Touch-AMOLED-1.43] */
board_d = 46.0;        // display module outside diameter (drawing)
screen_d = 36.75;      // visible screen diameter (drawing)
board_front_t = 6.2;   // glass + display + PCB (drawing)
board_back_t = 5.2;    // measured: 11.34 total, glass to the tallest part on the back, minus the 6.2 above
// M2 mounting holes, measured from the board centre, seen from the back (drawing; CHECK)
hole_top_dx = 31.5;    // spacing of the top pair (Waveshare drawing: 31.50 centre to centre)
hole_top_y = 11.6;     // top pair above centre
hole_bot_dx = 31.5;    // spacing of the bottom pair (same 31.50)
hole_bot_y = -11.5;    // bottom pair below centre
// Edge features, as an angle around the board seen from the back
// (0 = right, 90 = top, -90 = bottom). PHOTO, CHECK on the real board.
rst_angle = 23;         // from the owner's board photo
boot_angle = -23;       // from the owner's board photo
usb_angle = -90;

/* [Battery: 803040] */
batt_l = 42.5;  batt_w = 30.2;  batt_t = 7.8;   // measured 42.32 x 29.98 x 7.74 incl. the protection board end

/* [GPS: Beitian BE-880] */
gps_s = 28.4;          // measured 28.18 across
gps_t = 10.8;          // measured 10.56 thick (two stacked boards + ceramic antenna)
gps_plug_room = 6;     // room beside the module for its 6-pin plug and wires

/* [Fit and walls] */
clear = 0.6;
wall = 3.0;
front_t = 2.0;         // front wall in front of the screen glass
gasket_t = 1.0;        // TPU ring between glass and front wall
carrier_t = 2.0;
foam_t = 1.5;
lid_t = 7.0;           // thick enough for the M4 mount inserts (5 long + 1 mm, + 1 mm floor)

/* [Screws, gasket, mount] */
// Heat-set inserts from the owner's 3DZWMAN kit. Its rule for printed holes:
// hole = D3, hole depth = insert length + 1 mm, wall around it at least W.
//   M2   D3 2.9  length 3  W 1.3     M3  D3 4.0  length 4  W 1.6
//   M2.5 D3 3.3  length 4  W 1.6     M4  D3 4.7  length 5  W 2.1
m3_insert_hole = 4.0;  m3_insert_len = 4;  m3_insert_wall = 1.6;
m4_insert_hole = 4.7;  m4_insert_len = 5;
ear_d = 10;            // lid screw ears
lid_screw_d = 3.4;     // M3 clearance
lid_head_d = 6.2;      // M3 socket head (Allen) is 5.5 across: flat-bottomed pocket for it
lid_head_h = 3.4;      // M3 socket head is 3.0 tall: sits just below the surface
ear_angles = [20, 160, 240, 300];
groove_w = 1.6;  groove_d = 1.2;
amps = true;  amps_x = 30;  amps_y = 38;   // AMPS pattern, M4 inserts from the outside
usb_open_w = 13.0;     // USB-C opening: fits a typical plug's moulded body (CHECK with your cable)
usb_open_h = 7.5;
usb_z_above_pcb = 1.6; // port centre above the back of the PCB (connector shell about 3.2 tall; CHECK)
vent_d = 5.2;          // M5 pressure vent on the left side; 0 = none
button_hole_d = 4;     // RST / BOOT holes (for the printed push-buttons, or a paperclip + rubber cap)
// Height of the RST/BOOT switches: their centre is this far BEHIND the back of the PCB
// (the switches sit on the back of the board). Was -0.8 in the first print; the owner's
// photo (30 Nov 2026) showed the switch about 1.6 mm further back, so +0.8. CHECK on a print.
button_z_from_pcb = 0.8;

/* [RST and BOOT buttons] */
// "flex": a tongue cut into the wall by a U-shaped slot, joined at the screen end, with a
//         bump on its inside that presses the board's switch (no loose parts). Default.
// "hole": plain holes, for the separate printed push-buttons (part = "buttons") or a paperclip.
button_style = "flex"; // [flex, hole]
flex_w = 6.5;          // tongue width
flex_t = 1.2;          // tongue thickness (the wall is 3): thin enough to flex
flex_slot = 0.8;       // width of the U-shaped slot
flex_past = 4.5;       // tongue runs this far past the switch (toward the back): press here
flex_nub_d = 3.0;      // the bump on the inside
flex_dot = true;       // small raised dot on the outside: where to press

/* [Printed push-buttons (only with button_style = "hole")] */
// A plunger goes into each hole from the inside (before the board goes in): its collar
// stops it falling out, the board's own switch pushes it back out.
btn_shaft_d = 3.5;     // through the 4 mm hole
btn_collar_d = 6.0;    // stays inside the case
btn_collar_t = 1.0;
btn_stick_out = 1.0;   // how far the button face stands out of the case
btn_switch_out = 0.5;  // how far the board's switches stand out of the board edge (CHECK)
btn_gap = 0.3;         // free play before the switch clicks

$fn = 96;

// ---------- derived ----------
r_in = max(board_d / 2 + clear, sqrt(batt_l * batt_l + batt_w * batt_w) / 2 + clear);
r_out = r_in + wall;
stack = gasket_t + board_front_t + board_back_t + 0.3 + carrier_t + foam_t + batt_t + foam_t;
inner_d = max(stack, gps_s + 2 * clear);
depth = front_t + inner_d;
pcb_back_z = front_t + gasket_t + board_front_t;       // back face of the PCB
button_z = pcb_back_z + button_z_from_pcb;              // centre height of the RST/BOOT switches
carrier_z = pcb_back_z + board_back_t + 0.3;           // front face of the carrier
pod_w = gps_s + gps_plug_room + 2 * clear + 2 * wall;
gps_y0 = board_d / 2 + 1;                                // GPS bottom face, just above the board
pod_top = gps_y0 + gps_t + clear + wall;                 // outside top of the pod
holes = [[-hole_top_dx / 2, hole_top_y], [hole_top_dx / 2, hole_top_y],
         [-hole_bot_dx / 2, hole_bot_y], [hole_bot_dx / 2, hole_bot_y]];

echo(str("Outside: ", 2 * r_out + 0, " wide (", 2 * (r_in + m3_insert_hole / 2 + m3_insert_wall + ear_d / 2), " at the ears) x ",
         r_out + pod_top, " tall x ", depth + lid_t, " deep (mm)"));

// ---------- 2D shapes ----------
function ear_pos(a) = [cos(a), sin(a)] * (r_in + m3_insert_hole / 2 + m3_insert_wall);
// Body seen from the front: round puck plus the GPS pod (no ears).
module body() {
  offset(r = 2) offset(delta = -2) union() {
    circle(r = r_out);
    translate([-pod_w / 2, 0]) offset(r = 8) offset(delta = -8) square([pod_w, pod_top]);
  }
}
// Body plus the four lid-screw ears (the lid and the tub's rim use this).
module outline() {
  offset(r = 1.5) offset(delta = -1.5) union() {
    body();
    for (a = ear_angles) translate(ear_pos(a)) circle(d = ear_d);
  }
}
ear_h = 9;   // ears only at the back of the tub, with a 45-degree underside (prints without support)
module cavity() {
  union() {
    circle(r = r_in);
    translate([-pod_w / 2 + wall, 0]) square([pod_w - 2 * wall, pod_top - wall]);
  }
}
module groove() {
  difference() {
    offset(delta = -(wall - groove_w) / 2) outline();
    offset(delta = -(wall + groove_w) / 2) outline();
  }
}
// Seen from the back, X is to the right. The model's back faces +Z, so mirror X
// nowhere: the board's back-view picture and the model's back view agree.
module at_angle(a, r) { translate([cos(a) * r, sin(a) * r]) children(); }

// ---------- tub ----------
module tub() {
  difference() {
    union() {
      difference() {
        union() {
          linear_extrude(depth) body();
          for (a = ear_angles) hull() {
            translate([each ear_pos(a) * 0.86, depth - ear_h]) cylinder(d = 1, h = 0.01);
            translate([each ear_pos(a), depth - ear_h + 4.5]) cylinder(d = ear_d, h = ear_h - 4.5);
          }
        }
        translate([0, 0, front_t]) linear_extrude(depth) cavity();
      }
      // ring that centres the round board right behind the front wall
      translate([0, 0, front_t]) linear_extrude(gasket_t + board_front_t - 1)
        difference() {
          circle(r = r_in + 0.01);
          circle(d = board_d + 2 * clear);
          translate([-pod_w / 2, gps_y0 - clear]) square([pod_w, pod_top]);   // keep the GPS pod open
        }
    }
    // screen window, chamfered outward
    translate([0, 0, -0.01]) cylinder(d1 = screen_d + 2 * front_t, d2 = screen_d, h = front_t + 0.02);
    // lid screw inserts in the ears
    for (a = ear_angles) translate([each ear_pos(a), depth - (m3_insert_len + 1)]) cylinder(d = m3_insert_hole, h = m3_insert_len + 1.01);
    // lid gasket groove
    translate([0, 0, depth - groove_d]) linear_extrude(groove_d + 0.01) groove();
    // USB-C opening at the bottom: a slot from outside to the board's edge, at the port's height,
    // so a normal USB-C cable plugs straight in
    translate([-usb_open_w / 2, -r_out - 1, pcb_back_z + usb_z_above_pcb - usb_open_h / 2])
      cube([usb_open_w, r_out + 1 - board_d / 2 + 0.5, usb_open_h]);
    // pressure vent on the left side (seen from the back)
    if (vent_d > 0) translate([-r_in - wall - 1, 0, carrier_z + carrier_t + foam_t + batt_t / 2])
      rotate([0, 90, 0]) cylinder(d = vent_d, h = wall + 2);
    // RST and BOOT
    if (button_style == "hole")
      // holes at the height of the switches, plus room inside for the push-buttons' collars
      for (a = [rst_angle, boot_angle]) translate([0, 0, button_z]) rotate([0, 0, a]) rotate([0, 90, 0]) {
        cylinder(d = button_hole_d, h = r_out + 5);
        translate([0, 0, r_in - btn_collar_t - 0.8]) cylinder(d = btn_collar_d + 0.8, h = btn_collar_t + 0.8 + 0.01);
      }
    else
      for (a = [rst_angle, boot_angle]) rotate([0, 0, a]) flex_cut();
  }
  if (button_style == "flex") for (a = [rst_angle, boot_angle]) rotate([0, 0, a]) flex_add();
}

// ---------- flex buttons (in the tub wall) ----------
// Worked out along +X (the switch direction); rotated to each switch angle.
flex_end = button_z + flex_past;                         // free end of the tongue
module flex_cut() {
  r0 = board_d / 2 + clear - 0.05;                        // don't touch anything nearer the centre
  // the U: two slots along the depth and one across the free end
  for (sy = [-1, 1]) translate([r0, sy * (flex_w + flex_slot) / 2 - flex_slot / 2, front_t])
    cube([r_out + 2 - r0, flex_slot, flex_end - front_t]);
  translate([r0, -flex_w / 2 - flex_slot, flex_end]) cube([r_out + 2 - r0, flex_w + 2 * flex_slot, flex_slot]);
  // thin the tongue from the inside (this also frees it from the board-centring ring)
  intersection() {
    translate([0, 0, front_t]) cylinder(r = r_out - flex_t, h = flex_end - front_t + 0.01);
    translate([r0, -flex_w / 2 - 0.01, front_t]) cube([r_out, flex_w + 0.02, flex_end - front_t + 0.01]);
  }
}
module flex_add() {
  tip_r = board_d / 2 + btn_switch_out + btn_gap;         // bump stops this far out (just off the switch)
  face_r = r_out - flex_t + 0.3;                          // a little into the tongue so they join
  reach = face_r - tip_r;
  // bump: a short bar to the switch, with a 45-degree underside so it prints without support
  hull() {
    translate([tip_r, 0, button_z]) rotate([0, 90, 0]) cylinder(d = flex_nub_d, h = 0.5);
    translate([face_r - 0.5, -flex_nub_d / 2, button_z - flex_nub_d / 2 - reach]) cube([0.5, flex_nub_d, reach + flex_nub_d]);
  }
  // raised dot on the outside, near the free end: press here
  if (flex_dot) translate([r_out - 0.4, 0, flex_end - 2.5]) rotate([0, 90, 0]) scale([1, 1, 0.5]) sphere(d = 2.6);
}

// ---------- carrier plate (board screws to it, battery rests behind it) ----------
module carrier() {
  difference() {
    union() {
      cylinder(r = r_in - 0.4, h = carrier_t);
      // posts that reach the back of the PCB
      for (h = holes) translate([h[0], h[1], -(board_back_t + 0.3)]) cylinder(d = 5, h = board_back_t + 0.3 + 0.01);
    }
    // M2 screw holes with a counterbore at the back
    for (h = holes) {
      translate([h[0], h[1], -10]) cylinder(d = 2.3, h = 20);
      translate([h[0], h[1], carrier_t - 1.2]) cylinder(d = 4.2, h = 2);
    }
    // room around the USB-C port
    at_angle(usb_angle, r_in - 6) translate([0, 0, -1]) cube([16, 14, 10], center = true);
    // notch at the top for the GPS wires
    translate([0, r_in - 3, -1]) cube([12, 8, 10], center = true);
    // notch for the battery wires (BAT plug is top left on the board)
    at_angle(125, r_in - 3) translate([0, 0, -1]) cylinder(d = 8, h = 10);
  }
}

// ---------- lid ----------
module lid() {
  difference() {
    union() {
      linear_extrude(lid_t) outline();
      translate([0, 0, -2]) linear_extrude(2) difference() {
        circle(r = r_in - 0.25);
        circle(r = r_in - 1.65);
        if (amps) for (sx = [-1, 1], sy = [-1, 1]) translate([sx * amps_x / 2, sy * amps_y / 2]) circle(d = 10);
      }
    }
    for (a = ear_angles) {
      translate([each ear_pos(a), -3]) cylinder(d = lid_screw_d, h = lid_t + 4);
      translate([each ear_pos(a), lid_t - lid_head_h]) cylinder(d = lid_head_d, h = lid_head_h + 0.01);  // counterbore
    }
    if (amps) for (sx = [-1, 1], sy = [-1, 1]) translate([sx * amps_x / 2, sy * amps_y / 2]) {
      translate([0, 0, lid_t - (m4_insert_len + 1)]) cylinder(d = m4_insert_hole, h = m4_insert_len + 1.01);
    }
  }
}

// ---------- printed push-button (RST / BOOT), printed standing on its inner tip ----------
// From the outside in: rounded face (stands btn_stick_out proud), shaft through the wall,
// collar against the inside of the wall, tip that reaches the board's switch.
btn_tip_len = r_in - btn_collar_t - (board_d / 2 + btn_switch_out) - btn_gap;
module push_button() {
  tip_d = 3.0;
  cone_h = (btn_collar_d - tip_d) / 2;                  // 45 degrees: prints without support
  tip_flat = max(0.4, btn_tip_len - cone_h);
  shaft_len = wall + btn_stick_out;
  cylinder(d = tip_d, h = tip_flat);
  translate([0, 0, tip_flat]) cylinder(d1 = tip_d, d2 = btn_collar_d, h = btn_tip_len - tip_flat);
  translate([0, 0, btn_tip_len]) cylinder(d = btn_collar_d, h = btn_collar_t);
  translate([0, 0, btn_tip_len + btn_collar_t]) cylinder(d = btn_shaft_d, h = shaft_len - 0.6);
  translate([0, 0, btn_tip_len + btn_collar_t + shaft_len - 0.6])
    scale([1, 1, 0.6 / (btn_shaft_d / 2)]) sphere(d = btn_shaft_d);   // gently rounded face
}
echo(str("Push-button: tip ", btn_tip_len, " mm, total length ", btn_tip_len + btn_collar_t + wall + btn_stick_out, " mm"));

// ---------- stand-ins ----------
module stand_ins() {
  z0 = front_t + gasket_t;
  color("#111111", 0.9) translate([0, 0, z0]) cylinder(d = board_d, h = board_front_t - 1.6);
  color("#1d4fa0", 0.6) translate([0, 0, z0 + board_front_t - 1.6]) cylinder(d = board_d - 3, h = 1.6);
  color("#2a6fd6", 0.35) translate([0, 0, pcb_back_z]) cylinder(d = board_d - 8, h = board_back_t);
  color("#d9a441", 0.6) translate([-batt_l / 2, -batt_w / 2, carrier_z + carrier_t + foam_t]) cube([batt_l, batt_w, batt_t]);
  gx = -(gps_s + gps_plug_room) / 2 + gps_plug_room;
  gz = front_t + (inner_d - gps_s) / 2;
  color("#222222", 0.8) translate([gx, gps_y0, gz]) cube([gps_s, gps_t - 4, gps_s]);
  color("#f2f2f2", 0.95) translate([gx + 1.5, gps_y0 + gps_t - 4, gz + 1.5]) cube([gps_s - 3, 4, gps_s - 3]);
}

// ---------- show ----------
module show() {
  if (part == "tub") tub();
  else if (part == "lid") translate([0, 0, lid_t]) rotate([180, 0, 0]) lid();
  else if (part == "fittest") intersection() { tub(); translate([-100, -100, 0]) cube([200, 200, max(front_t + gasket_t + board_front_t + 3, button_style == "flex" ? flex_end + 2.5 : 0)]); }
  else if (part == "carrier") translate([0, 0, carrier_t]) rotate([180, 0, 0]) carrier();
  // TPU gaskets (print in TPU / flexible filament)
  else if (part == "screengasket")   // ring between the screen glass and the front wall
    linear_extrude(gasket_t) difference() { circle(d = board_d - 0.6); circle(d = screen_d + 1.0); }
  else if (part == "buttons")        // two push-buttons (RST and BOOT), print in PETG/ASA or TPU
    for (x = [-5, 5]) translate([x, 0, 0]) push_button();
  else if (part == "lidgasket")      // sits in the tub's rim groove; a bit taller so the lid squeezes it
    linear_extrude(groove_d + 0.6) offset(delta = -0.1) groove();
  else {
    g = part == "exploded" ? 1 : 0;
    color("#3b3d42") tub();
    color("#8a5cf0") translate([0, 0, carrier_z + g * 22]) carrier();
    color("#55585e") translate([0, 0, depth + g * 45]) lid();
    if (show_parts) translate([0, 0, g * 10]) stand_ins();
    if (button_style == "hole") color("#ff6a13") for (a = [rst_angle, boot_angle]) translate([0, 0, button_z]) rotate([0, 0, a])
      translate([board_d / 2 + btn_switch_out + btn_gap + g * 0, 0, 0]) rotate([0, 90, 0]) push_button();
  }
}
if (upright) rotate([90, 0, 0]) show(); else show();
