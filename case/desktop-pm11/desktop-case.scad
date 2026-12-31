// Provisional 30-degree desktop enclosure; dimensions in millimetres.
part = "assembled"; // [body, rear, logo, front, assembled, check_parts, check_pm11, check_arch, check_logo, check_logo_holes, check_mount_pilots, check_open_interior, check_protrusions, check_face_screws, check_pilot_support, check_pm11_window, check_pm11_window_envelope, check_right_wall]

width = 114;
height = 68;
rear_height = 66;
depth = 112;
wall = 2.4;
corner = 12;
rear_corner = 8;
angle = 30;
face_bottom = 4;
eps = 0.02;
$fn = 48;

// PM11 PCB is vertical with its short USB-C/switch edge at the left wall.
pm_x = 4;
pm_z = 10;
pm_board_y = 105;
pm_width = 56;
pm_height = 40;
pm_supports = [
    [pm_x + 4, pm_z + 4], [pm_x + 4, pm_z + 36],
    [pm_x + 52, pm_z + 4], [pm_x + 52, pm_z + 36]
];
cover_screws = [[7, 6], [107, 6], [7, 60], [107, 60]];
face_screws = [[7, 7], [107, 7], [7, 61], [107, 61]];

module rounded(w, h, r) {
    translate([r, r]) offset(r = r) square([w - 2*r, h - 2*r]);
}

// Front local X,Y lie on the display face; local Z points into the case.
module face_frame() {
    translate([0, 0, face_bottom])
        rotate([90-angle, 0, 0]) mirror([0, 0, 1]) children();
}

// Rear local X,Y correspond to world X,Z; local Z points into the case.
module rear_frame() {
    translate([0, depth, 0]) rotate([90, 0, 0]) children();
}

module face_section(inset = 0, d = 0) {
    face_frame() translate([inset, inset, d])
        linear_extrude(eps)
            rounded(width-2*inset, height-2*inset, corner-inset);
}

module rear_section(inset = 0, d = wall) {
    rear_frame() translate([inset, inset, d])
        linear_extrude(eps)
            rounded(width-2*inset, rear_height-2*inset, rear_corner-inset);
}

module rear_pillars() {
    rear_frame()
        for (p = cover_screws) {
            translate([p[0], p[1], wall])
                cylinder(h=8, d=7);
            translate([p[0] < width/2 ? 1 : p[0], p[1]-1, wall])
                cube([p[0] < width/2 ? p[0]-1 : width-1-p[0], 2, 8]);
        }
}

module outer_envelope() {
    union() {
        linear_extrude(2.4) rounded(width, depth-wall, rear_corner);
        hull() {
            face_section();
            rear_section(d=wall);
        }
    }
}

module raw_body() {
    difference() {
        union() {
            linear_extrude(2.4) rounded(width, depth-wall, rear_corner);
            difference() {
                hull() {
                    face_section();
                    rear_section(d=wall);
                }
                hull() {
                    face_section(inset=wall, d=-eps);
                    rear_section(inset=wall, d=wall-eps);
                }
            }
            face_frame()
                for (p = face_screws)
                    translate([p[0], p[1], 0])
                        cylinder(h=8, d=7.4);
            rear_pillars();
        }
        face_frame() {
            for (p = face_screws)
                translate([p[0], p[1], -2*eps])
                    cylinder(h=8+3*eps, d=2);
            // Clearance for the existing front's 2 mm locating lip.
            translate([0, 0, -eps]) linear_extrude(2.2+eps)
                difference() {
                    translate([2.6, 2.6]) rounded(108.8, 62.8, 9.4);
                    translate([4.1, 4.1]) rounded(105.8, 59.8, 7.9);
                    for (p = face_screws)
                        translate([p[0], p[1]]) circle(d=7);
                }
        }
        rear_frame()
            for (p = cover_screws)
                translate([p[0], p[1], wall-eps])
                    cylinder(h=8+2*eps, d=2);
        // Wide exploratory window for the PM11 switch and USB-C plug.
        translate([-eps, 93, 10]) cube([wall+2*eps, 19, 30]);
    }
}

module body() {
    intersection() {
        raw_body();
        outer_envelope();
        translate([-10, -10, 0]) cube([width+20, depth+20, rear_height+20]);
    }
}

module cover() {
    difference() {
        union() {
            linear_extrude(wall) rounded(width, rear_height, rear_corner);
            for (p = pm_supports)
                translate([p[0], p[1], wall-eps])
                    cylinder(h=depth-pm_board_y-wall+eps, d=7);
        }
        for (p = cover_screws) {
            translate([p[0], p[1], -eps]) cylinder(h=wall+2*eps, d=2.8);
            translate([p[0], p[1], -eps]) cylinder(h=1.2+eps, d=5.2);
        }
        for (p = pm_supports)
            translate([p[0], p[1], wall])
                cylinder(h=depth-pm_board_y-wall+eps, d=2.2);
        translate([0, 0, -eps]) scale([1, 1, (0.8+eps)/0.8]) logo();
    }
}

module logo() {
    // The rear is viewed from its exterior with the case standing upright.
    translate([width, rear_height, 0]) rotate([0, 0, 180])
        translate([0, -1, 0]) import("../logo.stl");
}
module front() { import("../front.stl"); }
module assembled_front() { face_frame() translate([0, 0, -wall]) front(); }
module assembled_cover() { rear_frame() cover(); }
module print_body() {
    translate([0, 0, depth-wall]) rotate([-90, 0, 0]) body();
}

// Bounding-box checks are not a substitute for checking actual components.
module pm11_board_envelope() {
    translate([pm_x, pm_board_y-11.5, pm_z])
        cube([pm_width, 11.5, pm_height]);
}
module cable_envelope() {
    // Conservative reserved box: PCB underside to 45 mm arch, plus
    // 15 mm lateral reach; deliberately does not claim exact cable shape.
    translate([pm_x+26, pm_board_y-45, pm_z+17])
        cube([20, 45, 20]);
}

if (part == "body") print_body();
else if (part == "rear") cover();
else if (part == "logo") logo();
else if (part == "front") front();
else if (part == "assembled") {
    color("slategray") body();
    color("lightsteelblue") assembled_front();
    color("slategray") assembled_cover();
    color("gold") rear_frame() logo();
}
else if (part == "check_parts")
    intersection() { body(); union() { assembled_front(); assembled_cover(); } }
else if (part == "check_pm11")
    intersection() { union() { body(); assembled_cover(); } pm11_board_envelope(); }
else if (part == "check_arch")
    intersection() { union() { body(); assembled_cover(); } cable_envelope(); }
else if (part == "check_logo")
    intersection() { cover(); logo(); }
else if (part == "check_logo_holes")
    intersection() {
        logo();
        for (p = cover_screws)
            translate([p[0], p[1], -eps]) cylinder(h=wall+2*eps, d=5.2);
    }
else if (part == "check_mount_pilots")
    intersection() {
        cover();
        for (p = pm_supports)
            translate([p[0], p[1], wall+eps])
                cylinder(h=depth-pm_board_y-wall-2*eps, d=2.1);
    }
else if (part == "check_open_interior")
    intersection() {
        body();
        face_frame() translate([25, 20, 16]) cube([64, 28, 8]);
    }
else if (part == "check_protrusions")
    difference() {
        body();
        outer_envelope();
    }
else if (part == "check_face_screws")
    difference() {
        face_frame()
            for (p = face_screws)
                translate([p[0], p[1], 0])
                    cylinder(h=8, d=3);
        outer_envelope();
    }
else if (part == "check_pilot_support")
    difference() {
        face_frame()
            for (p = face_screws)
                translate([p[0], p[1], 0.1])
                    difference() {
                        cylinder(h=7.8, d=3);
                        translate([0, 0, -eps]) cylinder(h=7.8+2*eps, d=2.1);
                    }
        body();
    }
else if (part == "check_pm11_window")
    intersection() {
        body();
        translate([-eps, 94, 11]) cube([wall+2*eps, 16, 28]);
    }
else if (part == "check_pm11_window_envelope")
    intersection() {
        outer_envelope();
        translate([-eps, 94, 11]) cube([wall+2*eps, 16, 28]);
    }
else if (part == "check_right_wall")
    intersection() {
        body();
        face_frame()
            translate([width-wall-eps, 12, 4])
                cube([wall+2*eps, 17, 12]);
    }
else assert(false, "Unknown part");
