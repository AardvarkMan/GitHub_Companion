# 30-degree desktop case: experimental fit prototype

The front leans **30 degrees back from vertical**. The PM11 PCB is modeled
vertically behind it, with its USB-C/switch edge at the left side and the
battery and USB-A cable facing forward. The case is rounded, without ears or
tail. The removable rear has the supplied logo as a flush two-color inlay.
The approximate exterior envelope is 114 mm wide, 112 mm deep and 66 mm high,
excluding cable plugs and screw heads.

**This is a geometry prototype, not a verified battery enclosure.** The
particular CYD, PM11, switch, connectors and cable have not been fitted or
tested. Do not energize an unverified assembly or force the cable, connectors
or battery. The geometry is not a thermal, electrical or fire-safety
assessment. In particular, check insulation, charging temperatures, battery
protection, cable strain relief and actual output/load compatibility before
operation. No engineered ventilation or thermal design is provided.

## Files

- `desktop-case.scad`: editable desktop geometry. It imports the original
  `../front.stl` and `../logo.stl`, so keep the enclosing `case` folder intact.
- `body.stl`: the hollow wedge, exported with its rear opening down on the
  build plate. Its nominal print footprint is 114 x 66 mm and height is
  109.6 mm. It has no internal separator. Inspect the slicer for overhangs,
  isolated features and any required removable supports, especially around
  the inclined front rim, USB openings and screw bosses.
- `front.stl`: the original CYD face, printed exterior-side down.
- `rear-u1.3mf`: one rear object containing aligned shell and logo parts;
  assign contrasting compatible filaments to **Rear shell** and
  **Logo inlay**. Print the rear exterior down. Inspect the first layers:
  the logo has fine details that may not survive a 0.4 mm nozzle.
- `rear.stl` and `logo.stl`: aligned components of that two-color rear.
  Do not auto-arrange them separately or print the logo alone.
- `preview.png`, `rear-preview.png`, `mounts-preview.png` and
  `print-orientation.png`: CAD visualizations, not photographs or fit
  guarantees. These show the assembled case, upright outside rear, inside of
  the rear cover and body print orientation respectively.

The files in this folder are distinct from the original flat case in the
parent folder. The original bundle is not PM11-compatible.
The rear cover now attaches at four corners; its four PM11 standoffs are
separate from those case fasteners.

![Desktop case CAD view](preview.png)

![Outside rear CAD view](rear-preview.png)

The [mount view](mounts-preview.png) and
[body print orientation](print-orientation.png) are also generated CAD views.

## Layout and important assumptions

The PCB uses NULLLAB's nominal 56 x 40 mm dimensions. Four rear-cover
standoffs match the supplied drawing's 48 x 32 mm hole centers and 4.70 mm
PCB holes. The standoffs have **2.2 mm blind pilots**, not 4.70 mm screw holes;
select screws and nonconductive washers to suit the PCB holes and printed
pilots. The standoffs are 7 mm in diameter; confirm their full contact areas
are clear of components and traces on the actual board's underside.

The two holes at the battery end were obscured in the supplied photograph:
access for screw heads, washers and a screwdriver is **unverified**. The
pilots accept screws from the component/battery side; they are not rear-entry
mounts. Do not press on, compress, puncture or move the battery to reach them.
If the cell or its leads obstruct a hole or fastener, this arrangement requires
revision before use; four modeled standoffs do not establish usable four-screw
retention.
The modeled PCB underside is 7 mm inward from the rear exterior. A nominal
11.5 mm board-and-battery thickness is reserved on its component side.

The user measured a 45 mm natural cable arch from the PCB underside and
approximately 15 mm lateral reach from the USB-A plug. The model reserves a
rectangular space in the hollow case for a *provisional* cable route. That
box is not a model of the actual cable, plug, battery lead or connector: the
full path, plug position, loop direction and flex radius must be checked on the
real assembly. There is **no insulating separator** between the boards.
Provide suitable independently assessed insulation wherever conductors,
fasteners or boards could contact each other, and arrange cable strain relief.
Do not allow any case, fastener or cable to press against the LiPo pouch.

A deliberately broad left-side window is provided for the PM11's USB-C input
and integrated switch. Their exact positions, switch travel and USB-C plug
housing are unmeasured, so the opening may need revision. It can expose
components and does not protect fingers or wiring. The right-side CYD USB
opening has been removed; there is no external access to that socket. The
original face's hole, screen and glass dimensions still require measurement
on this exact CYD. Confirm the right-angle CYD plug fits entirely inside the
closed side wall, reaches its socket and routes without sharp bending;
otherwise revise the case. Access to that socket for programming or a wired
data connection would require opening the case or a separately designed route.

The [NULLLAB PM11 documentation](https://github.com/nulllaborg/pm11-module)
specifies 5 V ±5% and up to 1.2 A shared between outputs, and describes
charging while powering the outputs. It says there is no automatic low-voltage
cutoff and that the indicator is not a fuel gauge. USB input can power the
outputs even when the switch is off, so the switch is not an unconditional
disconnect. These claims and actual load, thermal and protection behavior
have not been independently verified.

## Printing and assembly checks

1. Measure the actual CYD and PM11, including PCB holes, component heights,
   switch and USB-C locations, plug housings, the installed battery leads and
   the complete naturally bent cable. Adjust the model first if any clash.
2. Print the body in its exported orientation, rear opening down. Slice and
   inspect all layers, especially the inclined front rim, openings and screw
   bosses. A brim may help adhesion on the narrow rim. Removable supports or
   bridging may be needed, particularly over the left-side window; do not trap
   support material in the interior. Confirm your printer can accommodate the
   109.6 mm height.
3. Use nonconductive washers and appropriate fasteners only where the actual
   mounting pads are safe. Rear and front case screws use nominal 2 mm blind
   pilots; CYD and PM11 mounting pilots are nominal 2 mm and 2.2 mm respectively.
   The nominal PM11 pilot depth is 4.6 mm. Measure printed holes and choose
   screws and washers so the heads clear the 4.70 mm board holes without
   contacting the battery, and the screws cannot bottom out, reach components
   or damage the cover. Do not compress the screen glass.
4. With power disconnected by the owner at a suitable time, test the parts
   without forcing them. Verify accessibility, reliable mechanical retention,
   stability, wire isolation, ventilation and safe operating temperatures
   before use. The case provides no electrical or thermal separation; a
   prototype fit does not establish safety.

The exported body, rear and front are individually watertight single meshes;
the inlay has five separate islands. CAD checks found the nominal PM11
board/battery box and reserved cable box clear of the case, and the rear
inlay clear of both the shell and rear screw holes. The body is clipped to
its intended outer profile, and modeled material remains around all four
front screw pilots. The mating-parts
intersection produces numerical/coplanar contact artifacts, so it is not
proof of a printable clearance or physical fit. The rear-down body orientation
was inspected as a mesh, not sliced or printed; the side-window underside and
other overhangs require slicer review. Actual connector and battery shapes,
cable routing, tolerances, stability and thermal performance remain unverified.

To regenerate, run OpenSCAD from this folder for `part="body"`, `"front"`,
`"rear"` and `"logo"` and then run
`python ..\build-rear-3mf.py --directory .`. Keep the front and logo source
meshes and both rear exports consistent. A test print and physical assessment
are still required.
