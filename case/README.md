# Rounded GitHub Companion CYD case: provisional prototype

An experimental 30-degree desktop design for a vertically mounted PM11 is
provided separately in [`desktop-pm11`](desktop-pm11/README.md). The files
and dimensions described below are the original flat case, not that prototype.

This compact landscape enclosure has two rounded exterior halves and a
removable insulating separator. There are no ears or tail. The supplied logo is
embedded in the outside of the rear panel as a flush two-color inlay.
The empty space is **behind the screen**, for
a future user-designed battery and charger; there is no oversized lower
compartment. No battery, charger, electrical design or mounting is provided.
Fit, heat management and battery safety are **not verified**. Do not install a
battery until your complete enclosure and power design have been independently
assessed. Do not force a board or cable into the prototype.

## Files and dimensions

- `companion-case.scad` and `logo.svg`: editable OpenSCAD source and the
  supplied logo. Select `front`, `rear`, `logo`, `separator`, `assembled` or
  `exploded` in the Customizer. Dimensions are mm.
- `front.stl` and `rear.stl`: the two exterior parts. `separator.stl` is the
  removable third printed part, not another exterior half. The separator
  supports are integral to the rear; lift the separator out to access the
  compartment. `logo.stl` is the complementary inlay geometry, not a
  separately assembled insert. All STLs match the default parameters.
- `rear-u1.3mf`: one rear object containing two aligned parts, **Rear shell**
  and **Logo inlay**. `build-rear-3mf.py` regenerates it from those two STLs.
- `logo-preview.png`, `assembled.png`, `assembled-top.png`, `exploded.png`
  and `rear.png`: OpenSCAD renders, not photographs. The electronics and
  cable are intentionally omitted.

The rounded body and nominal assembled envelope are **114 x 68 x 38.4 mm**,
excluding screw heads and the USB cable. The rear and front each occupy
114 x 68 mm on the build plate. The rear logo is approximately 55.7 x
53.5 mm and occupies the first 0.8 mm of the 2.4 mm rear wall, leaving
1.6 mm of case material behind it. The inlay is mirrored in model coordinates
so it reads correctly from outside the assembled rear. The exterior surfaces
of both parts are flush.

If changing dimensions, recheck clearances and re-export the parts. In
particular, changing `logo_scale` or `logo_depth` requires exporting **both**
the rear and logo and regenerating the 3MF. The case is intended to rest flat
on its rear; an upright position is not validated for stability.

Below the separator, a conservative **90 x 44 x 14.5 mm** rectangular volume
is unobstructed. A 12 x 5 mm notch at the separator edge provides a possible
path for future wiring. The compartment is otherwise closed: design
ventilation, heat management, insulation, strain relief, service access and
protection around your actual components before use. The separator is an
insulating physical barrier, **not** a certified electrical or thermal safety
barrier; its notches and perimeter are open. Isolate all contacts, fasteners
and wiring independently. No particular chemistry, charging scheme or safe
operating condition is implied.

## Proposed all-in-one power module: not yet designed

The user selected [this all-in-one module](https://www.amazon.com/dp/B0HNH4B9Y6)
instead of the previously proposed separate cell, wireless receiver, TP4056
and boost converter. Wireless charging is no longer planned. The user reports
that the module charges while keeping its outputs powered. The
[NULLLAB PM11 documentation](https://github.com/nulllaborg/pm11-module)
also describes that behavior, but the actual unit has not been tested.
The requested case control is the PM11's integrated slide switch, not a
separate switch.

NULLLAB specifies a 56 x 40 mm PCB. Its supplied STEP model measures
approximately 57.32 x 40.11 x 18 mm overall, including modeled component
protrusions. The supplied product dimension image and STEP model show four
4.70 mm mounting holes on 48 x 32 mm centres; physical access around the
installed battery remains unverified. No battery-sized solid was identified in that model. The user
reports a total board-and-battery height of 11.5 mm and a 32.25 mm overall
dimension including a connector. The connector's direction relative to the
PCB is clarified by a side photo: the USB-A plug projects perpendicular to the
PCB and the flat cable bends back toward the CYD. This supports interpreting
32.25 mm as the plug-inclusive height. The user reports that the natural
ribbon arch reaches 45 mm from the PCB underside and extends approximately
15 mm laterally from the USB plug. These measurements and the STEP model do not
yet establish the complete installed envelope.

The STEP model alone exceeds the existing 14.5 mm clear compartment depth.
The existing printable parts have **no PM11 mount, charging-port opening or
integrated-switch access** and do not fit the documented model as-is.

NULLLAB describes a regulated 5 V output rated at up to 1.2 A shared between
the USB-A port and 5 V header, and a 5 V USB-C charge input. Its documentation
also says the PM11 has **no automatic low-voltage cutoff**; the indicator is
not a fuel gauge. With USB-C connected, outputs can remain powered even when
the switch is OFF; the user accepts that the CYD can stay active on USB power.
The switch is therefore not an unconditional system disconnect.
These are documentation claims, not verified behavior of the ordered unit.
The CYD's peak load and suitability of the module remain unverified.

The user is open to a side-mounted PM11 behind an angled desktop face. A
side-on 56 x 40 mm PCB with its reported 45 mm cable arch is a possible layout,
not a verified fit: the current separator crosses that PCB's prospective
volume and must be redesigned rather than simply removed without restoring
electrical isolation. The logo, charging port, switch, cable route, fasteners
and CYD board must also remain clear.

Confirm physical access to the mounting holes, switch location and travel, USB-C charging
plug and bend, the cable arch's direction, and the CYD's right-angle plug
envelope and cable exit. Confirm actual voltage and current ratings and battery
protection, and assess strain relief, insulation, clearance and temperatures
with the complete assembly.

Default modeled clearance from the PCB's rear surface to the separator is
9.4 mm, assuming a 1.6 mm PCB. This is **not** clearance to real component
tips: measure them. Increase `rear_depth` and/or reduce `separator_level` if
necessary, while retaining enough compartment space and avoiding the USB
opening. Re-export all four STLs and regenerate the 3MF after any parameter
change.

## Before printing: measure this exact board

The connected cable was visible on the right in the supplied front photo.
The defaults use **one** adjustable opening on that side. The photo does not
reveal the socket's exact position, depth, cable-plug envelope or the adjacent
port. The prototype cannot establish that the opening fits the current plug
or leaves the other port covered. Measure the following with calipers, or
provide an unplugged rear photo and straight-on right-edge photo with a ruler
when convenient; **do not disconnect the device just for this design**:

1. PCB width and height; horizontal and vertical centre-to-centre distances
   of all four mounting holes; hole diameter and safe insulating-pad areas.
2. With the board in landscape, offsets of the visible display rectangle
   from the PCB edges; overall display-module/glass width, height and height
   above the PCB. Include touch-sensitive edges. Adjust the window, relief,
   offsets and standoff height; the bezel must not press the touch glass.
3. Position of the **used** socket centre along the right PCB edge, measured
   from the board's lower edge, and its height relative to the glass/front.
   Measure the *plug housing*, not just the metal socket. Also measure the
   unused port so it remains covered; adjust the opening or revise the case
   if both cannot be satisfied.
4. Tallest rear component, connectors and antenna position, plus clear space
   around the hole pads. Check that the case and standoffs clear components
   and that plastic does not obstruct the USB plug. Leave radio/thermal space
   appropriate to the actual hardware.

The opening position is `usb_center_from_board_bottom` and
`usb_center_from_front`; its width and height refer respectively to its
vertical span along the right edge and depth into the case. The reference
dimensions are **not measurements of your particular unit**: generic board
dimensions of 86 x 50 mm and a 57.6 x 43.2 mm active display are reported by
the [DIYmalls manual](https://manuals.plus/asin/B0DNM4SKSJ.pdf); 3.2 mm
mounting holes and a dual-USB board are described in the
[TinyTronics listing](https://www.tinytronics.nl/en/development-boards/microcontroller-boards/with-wi-fi/jingcai-esp32-2432s028r-2.8-inch-tft-lcd-display-320*240-pixels-with-resistive-touchscreen-esp32).
The initial 86.7 x 50 mm board, 77.8 x 41.7 mm hole spacing and 4.6 mm
display height are taken as **sample-specific starting points** from a
[third-party case description](https://textocad.com/gallery/shopcam-case-esp32-2432s028-esp32-cam-2),
not a manufacturer drawing. The screen position and USB opening are estimates.
The [mechanical integration guide](https://github.com/AIDevelopersMonster/esp32-2432s028-lab/blob/main/docs/hardware/14-mechanical-integration-and-enclosure-system.md)
also recommends measuring the actual board.

## Snapmaker U1: two-color rear

1. In Snapmaker Orca, select the U1 and the actual nozzle and filament profiles.
   Import `rear-u1.3mf` as a model. It contains the rear and logo as two parts
   of one object, already aligned and with the exterior at Z = 0. Do not
   separately auto-arrange, center, rotate or drop the logo part.
2. In **Process settings > Objects**, select **Rear shell** and **Logo inlay**
   and assign each the desired filament/toolhead. The 3MF's colors are only
   visual placeholders; check the actual filament mapping before printing.
   Use compatible filaments, preferably the same material in two colors.
3. Keep the rear exterior flat on the build plate, with the hollow interior
   facing up. At 0.2 mm layer height, the inlay occupies the first four
   layers; the case closes over it. Slice and inspect the first four layers
   and the underside preview for the complete logo, correct colors, gaps and
   islands. The logo has very fine details: some may disappear or merge with
   a 0.4 mm nozzle. Use the slicer's thin-feature options or, if available,
   an appropriately profiled [0.2 mm U1 hotend](https://wiki.snapmaker.com/i/1209),
   and verify the resulting toolpaths. Fine islands also need reliable first
   layer adhesion. A small test is recommended before printing the full case.
4. Import and print `front.stl` and `separator.stl` separately in their
   existing flat orientations. Do not print `rear.stl` alone: its unfilled
   logo recess is intended to be filled by the other 3MF part.

If your slicer does not retain the 3MF's two parts, import `rear.stl` and
`logo.stl` **together as one object with multiple parts**, preserving their
original coordinates, then assign each part a filament. Confirm in preview
that the logo is centered in the rear, flush at Z = 0, and not shifted or
duplicated. `logo.stl` contains several disconnected islands; do not split
or print it by itself. See Snapmaker's
[multi-color guide](https://wiki.snapmaker.com/en/snapmaker_u1/printing_guides/multi-color_printing_guide).
The 3MF structure and alignment were checked independently, but this model
has not been sliced or printed in Snapmaker Orca.

## Print and assembly

1. Print the two-color rear as above, front exterior down, and separator flat.
   Start with a low-cost fit test. The
   rear USB opening has an approximately 17 mm bridge; use suitable bridging
   settings or carefully removed build-plate supports if needed. Inspect a
   slicer preview: no support should remain in the screen, USB opening,
   separator ledges or screw pilots. A typical 0.2 mm layer height and at
   least three perimeters are a starting point, not a guarantee of strength
   or fit.
2. Test the 0.3 mm per-side lip and separator clearances and pilot-hole sizes
   on your printer. Adjust `fit_clearance` and pilot diameters if needed.
   Clear print debris. Use nonconductive standoffs/washers and verify that
   they touch only safe mounting-pad areas, never exposed solder, tracks or
   components.
3. With power disconnected by the owner at a convenient time, place the
   display against the front opening and attach it through the four board
   holes to the plastic front standoffs. Candidate fasteners are four M2.5
   screws with approximately 4 mm maximum engagement into the blind 2.0 mm
   pilot holes; choose actual length using measured PCB/washer thickness.
   Nylon washers add electrical isolation and a little glass clearance.
   Check for a gap around glass and usable touch edges; do not tighten
   against glass or crush the PCB.
4. Place the separator on the two rear-shell ledges with its edge notch toward
   the desired cable route. Confirm it sits flat and cannot touch PCB parts.
   Place the front onto the rear without force. Four M2.5 screws about 10 mm
   long through the front into the rear's 8 mm deep 2.0 mm pilots are starting
   candidates; pilot sizing and screw length depend on fastener and printer.
   Avoid overtightening or bottoming out the screws. Recheck all clearances
   and the connected plug before energizing.

Export examples from a terminal with OpenSCAD installed:

```powershell
openscad -D 'part="front"' -o front.stl companion-case.scad
openscad -D 'part="rear"' -o rear.stl companion-case.scad
openscad -D 'part="logo"' -o logo.stl companion-case.scad
openscad -D 'part="separator"' -o separator.stl companion-case.scad
python build-rear-3mf.py
```

For the default dimensions, the front, rear and separator are each closed,
single solids; the inlay is a closed mesh with five disconnected islands.
Mesh intersection checks found no volumetric overlap between shell and inlay
or interference at the mating halves, separator, nominal board envelope and
conservative rear volume. The combined rear and inlay form one closed solid.
These checks establish modeled geometry only. A test print and physical
measurements are required to establish actual fit, strength and stability.
