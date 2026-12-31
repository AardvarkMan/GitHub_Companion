// GitHub Companion CYD case. Dimensions are millimetres and provisional.
part = "assembled"; // [front, rear, logo, separator, assembled, exploded]

/* [Enclosure] */
case_width = 114;
case_height = 68;
rear_depth = 36;
corner_radius = 12;
wall = 2.4;
face_thickness = 2.4;
fit_clearance = 0.3;
separator_level = 18;
separator_thickness = 2.4;

/* [Rear two-color logo] */
logo_scale = 0.52;
logo_depth = 0.8;

/* [CYD board: verify on the actual device] */
board_width = 86.7;
board_height = 50;
board_y = 9;
hole_spacing_x = 77.8;
hole_spacing_y = 41.7;
screen_width = 63;
screen_height = 47.5;
screen_offset_x = 0;
screen_offset_y = 0;
module_width = 70;
module_height = 50;
module_relief_depth = 1;
board_standoff_height = 4.6;

/* [Right-edge USB opening: measure the plugged-in connector] */
usb_center_from_board_bottom = 11.5;
usb_opening_width = 17;
usb_opening_height = 9;
usb_center_from_front = 9.5;

/* [Fasteners, fit and cable passage] */
case_screw_diameter = 2.8;
case_pilot_diameter = 2;
board_pilot_diameter = 2;
boss_diameter = 7.4;
board_boss_diameter = 6;
lip_height = 2;
lip_wall = 1.2;
passage_width = 12;
passage_depth = 5;

/* [Hidden] */
$fn = 64;
eps = 0.02;
board_x = (case_width - board_width) / 2;
screen_x = case_width / 2 + screen_offset_x;
screen_y = board_y + board_height / 2 + screen_offset_y;
screw_inset = 7;
screw_points = [
    [screw_inset, screw_inset],
    [case_width - screw_inset, screw_inset],
    [screw_inset, case_height - screw_inset],
    [case_width - screw_inset, case_height - screw_inset]
];
board_points = [
    [case_width / 2 - hole_spacing_x / 2, board_y + board_height / 2 - hole_spacing_y / 2],
    [case_width / 2 + hole_spacing_x / 2, board_y + board_height / 2 - hole_spacing_y / 2],
    [case_width / 2 - hole_spacing_x / 2, board_y + board_height / 2 + hole_spacing_y / 2],
    [case_width / 2 + hole_spacing_x / 2, board_y + board_height / 2 + hole_spacing_y / 2]
];
usb_y = board_y + usb_center_from_board_bottom;
usb_z = rear_depth + face_thickness - usb_center_from_front;

assert(wall > 0 && face_thickness > 0 && rear_depth > wall);
assert(corner_radius > wall && 2 * corner_radius < min(case_width, case_height));
assert(fit_clearance > 0 && module_relief_depth < face_thickness);
assert(module_width >= screen_width && module_height >= screen_height);
assert(board_y > wall && board_y + board_height < case_height - wall);
assert(separator_level > wall && separator_level + separator_thickness < rear_depth - board_standoff_height - 1.6);
assert(usb_y - usb_opening_width / 2 > wall);
assert(usb_z - usb_opening_height / 2 > separator_level + separator_thickness);
assert(usb_z + usb_opening_height / 2 < rear_depth);
assert(logo_scale > 0 && logo_depth > 0 && logo_depth < wall);
assert(107.08611 * logo_scale < case_width - 2 * corner_radius);
assert(102.95427 * logo_scale < case_height - 2 * wall);

module rounded_2d(w, h, r) {
    translate([r, r]) offset(r = r) square([w - 2 * r, h - 2 * r]);
}

module outer_2d() {
    rounded_2d(case_width, case_height, corner_radius);
}

module logo_2d() {
    translate([case_width / 2, case_height / 2])
        mirror([0, 1, 0])
            scale(logo_scale)
                translate([-107.08611 / 2, -102.95427 / 2])
                    import("logo.svg");
}

module logo() {
    linear_extrude(logo_depth) logo_2d();
}

module support_rail(x, right = false) {
    // A 45-degree shelf supports the removable separator without loose supports.
    hull() {
        translate([x - eps, 14, separator_level - 1.6])
            cube([2 * eps, case_height - 28, eps]);
        translate([right ? x - 1.5 : x, 14, separator_level - eps])
            cube([1.5, case_height - 28, eps]);
    }
}

module rear() {
    difference() {
        union() {
            difference() {
                linear_extrude(rear_depth) outer_2d();
                translate([wall, wall, wall])
                    linear_extrude(rear_depth)
                        rounded_2d(case_width - 2 * wall, case_height - 2 * wall,
                                   corner_radius - wall);
            }
            for (p = screw_points)
                translate([p[0], p[1], wall - eps])
                    cylinder(h = rear_depth - wall + eps, d = boss_diameter);
            support_rail(wall);
            support_rail(case_width - wall, true);
        }
        translate([case_width - wall - eps, usb_y - usb_opening_width / 2,
                   usb_z - usb_opening_height / 2])
            cube([wall + 2 * eps, usb_opening_width, usb_opening_height]);
        for (p = screw_points)
            translate([p[0], p[1], rear_depth - 8])
                cylinder(h = 8 + eps, d = case_pilot_diameter);
        translate([0, 0, -eps])
            linear_extrude(logo_depth + eps) logo_2d();
    }
}

// This removable insulating partition is a third printed part, not a third
// exterior case half. Its edge notch is for a future user-designed cable.
module separator() {
    difference() {
        translate([wall + fit_clearance, wall + fit_clearance, 0])
            linear_extrude(separator_thickness)
                rounded_2d(case_width - 2 * (wall + fit_clearance),
                           case_height - 2 * (wall + fit_clearance),
                           corner_radius - wall - fit_clearance);
        for (p = screw_points)
            translate([p[0], p[1], -eps])
                cylinder(h = separator_thickness + 2 * eps,
                         d = boss_diameter + 2 * fit_clearance);
        translate([(case_width - passage_width) / 2, wall + fit_clearance - eps, -eps])
            cube([passage_width, passage_depth + eps, separator_thickness + 2 * eps]);
    }
}

module locating_lip() {
    difference() {
        translate([wall + fit_clearance, wall + fit_clearance, face_thickness - eps])
            linear_extrude(lip_height + eps)
                difference() {
                    rounded_2d(case_width - 2 * (wall + fit_clearance),
                               case_height - 2 * (wall + fit_clearance),
                               corner_radius - wall - fit_clearance);
                    translate([lip_wall, lip_wall])
                        rounded_2d(case_width - 2 * (wall + fit_clearance + lip_wall),
                                   case_height - 2 * (wall + fit_clearance + lip_wall),
                                   corner_radius - wall - fit_clearance - lip_wall);
                }
        for (p = screw_points)
            translate([p[0], p[1], face_thickness - 2 * eps])
                cylinder(h = lip_height + 4 * eps, d = boss_diameter + 2 * fit_clearance);
    }
}

// Export with the exterior face down on the build plate.
module front() {
    difference() {
        union() {
            linear_extrude(face_thickness) outer_2d();
            locating_lip();
            for (p = board_points)
                translate([p[0], p[1], face_thickness - eps])
                    cylinder(h = board_standoff_height + eps, d = board_boss_diameter);
        }
        translate([screen_x - screen_width / 2, screen_y - screen_height / 2, -eps])
            cube([screen_width, screen_height, face_thickness + 2 * eps]);
        translate([screen_x - module_width / 2, screen_y - module_height / 2,
                   face_thickness - module_relief_depth])
            cube([module_width, module_height, module_relief_depth + eps]);
        for (p = screw_points) {
            translate([p[0], p[1], -eps])
                cylinder(h = face_thickness + 2 * eps, d = case_screw_diameter);
            translate([p[0], p[1], -eps])
                cylinder(h = 1.2 + eps, d = 5.2);
        }
        for (p = board_points)
            translate([p[0], p[1], face_thickness + board_standoff_height - 4])
                cylinder(h = 4 + eps, d = board_pilot_diameter);
    }
}

module assembled_front() {
    translate([0, 0, rear_depth + face_thickness]) mirror([0, 0, 1]) front();
}

if (part == "front")
    front();
else if (part == "rear")
    rear();
else if (part == "logo")
    logo();
else if (part == "separator")
    separator();
else if (part == "assembled") {
    color("slategray") render() rear();
    color("gold") logo();
    color("lightsteelblue") assembled_front();
    color("wheat") translate([0, 0, separator_level]) separator();
}
else if (part == "exploded") {
    color("slategray") render() rear();
    color("gold") logo();
    color("wheat") translate([0, 0, rear_depth + 12]) separator();
    color("lightsteelblue") translate([0, 0, 28]) assembled_front();
}
// Internal checks export empty geometry when modeled clearances are valid.
else if (part == "check_fit")
    intersection() { rear(); assembled_front(); }
else if (part == "check_logo")
    intersection() { rear(); logo(); }
else if (part == "check_plate")
    // The plate normally rests on the rails; exclude that shared surface.
    intersection() { rear(); translate([0, 0, separator_level + 0.001]) separator(); }
else if (part == "check_bay")
    intersection() {
        union() { rear(); assembled_front(); translate([0, 0, separator_level]) separator(); }
        translate([12, 12, wall]) cube([90, 44, 14.5]);
    }
else if (part == "check_screen")
    intersection() {
        assembled_front();
        translate([screen_x - screen_width / 2, screen_y - screen_height / 2, rear_depth])
            cube([screen_width, screen_height, face_thickness]);
    }
else if (part == "check_usb")
    intersection() {
        rear();
        translate([case_width - wall + eps, usb_y - usb_opening_width / 2 + eps,
                   usb_z - usb_opening_height / 2 + eps])
            cube([wall - 2 * eps, usb_opening_width - 2 * eps, usb_opening_height - 2 * eps]);
    }
else if (part == "check_fasteners")
    intersection() {
        union() { rear(); assembled_front(); }
        for (p = screw_points)
            translate([p[0], p[1], rear_depth - 7.9])
                cylinder(h = 7.9 + face_thickness, d = case_pilot_diameter - 2 * eps);
    }
else if (part == "check_board")
    intersection() {
        union() { rear(); assembled_front(); translate([0, 0, separator_level]) separator(); }
        union() {
            translate([board_x, board_y, rear_depth - board_standoff_height - 1.6])
                cube([board_width, board_height, 1.6]);
            translate([screen_x - module_width / 2, screen_y - module_height / 2,
                       rear_depth - board_standoff_height])
                cube([module_width, module_height, board_standoff_height]);
        }
    }
else
    assert(false, "Choose front, rear, logo, separator, assembled, or exploded");
