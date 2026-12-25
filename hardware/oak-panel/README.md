# LED panel enclosure (v0.8)

Four P3 64 × 64 modules form a 128 × 128 display. A 383 × 383 × 6 mm poplar plywood back
carries the Pi pod, five converters, hanging rails and halo. Eight removable clamps retain
the black aluminium frame and the 399 mm diffuser. Use the [v0.8 wiring guide](../wiring/README.md).

This is a one-off hobby build. Sources are CadQuery/Python; generated files go to the ignored
`exports/` folder and are published on the
[`hardware-oak-panel` release](https://github.com/sshcrack/led-matrix/releases/tag/hardware-oak-panel).

Tracking: [#165](https://github.com/sshcrack/led-matrix/issues/165) (umbrella),
[#170](https://github.com/sshcrack/led-matrix/issues/170) (fit tests; its **Result status**
table is the one place for measured results), [#171](https://github.com/sshcrack/led-matrix/issues/171)
(enclosure and front), [#172](https://github.com/sshcrack/led-matrix/issues/172) (electronics),
[#208](https://github.com/sshcrack/led-matrix/issues/208) (halo).

## Status (2026-12-22)

The display is assembled. The Pi pod did not fit as designed and has been corrected in the CAD, see
[what did not fit](#first-build-what-did-not-fit). Clamps, hanging hardware and closed-back
temperatures have no recorded results yet. The earlier bench run
used different converters. See the [print files and drill plan](#workshop-files).

## Plywood back

`v08.py` / `make-v08.py` (checks and exports to `exports/v08/`), `ply_drawing_v08.py` (German
drill sheet `exports/v08/sperrholz-bohrplan.pdf`). This prototype replaces the carriers,
the pine box and the HDF.

- One 383 × 383 × 6 mm poplar plywood sheet on 16 printed spacer tubes (Ø9 × 19 mm), one per
  panel insert, held by 16 M3 × 30 through Ø6 holes. The panels are strapped together face down
  first; the ±1.3 mm play lets the sheet follow the closed seams. Each tube has a 3 mm M3 pilot
  at one end: the screws go through the sheet from the back, a tube is threaded onto each, and
  the sheet is lowered with them (the tubes cannot be placed blind under a wired sheet).
- Under the sheet (Z 16–34): five Hailege 24 V → 5.2 V buck boards (measured 63.3 × 27.6 ×
  11.8 mm, leads clipped to 1.5 mm; 67 × 30 × 13 mm envelope on 2 mm foam tape, two ties each),
  two fuse holders (7.5 A input with a tie-hole pair on the template; 3 A halo on foam tape), two WAGO 221-415 and four 221-413 plus two 221-413 socket joins to locate at dry fit (each 24 V polarity
  needs six ports; board 5's output splits to the Pi and the halo). Wiring:
  [`../wiring/README.md`](../wiring/README.md). `make-v08.py` keeps free: wire room at both board
  ends (20 mm), fuse leads (12 + 30 mm), WAGO wire entry (20 mm), the DC socket pigtail (25 mm),
  and paths between the quadrants along both seams and for the four HUB75 ribbons. WAGO levers
  only open with the sheet off the panels.
- Vents work as a chimney: a row of Ø10 holes near the bottom edge lets air in, a row near the top
  lets it out into the gap behind the display. The boards' PCBs lie flat on the wood, so holes
  over them would not help. `v08.vent_holes()` places the holes wherever nothing sits on either
  face of the sheet.
- On the back: a printed pod (Z 40–58) with the Pi hanging upside down from its roof through a
  135.5 × 76.5 mm window, the Pro Micro and the DC socket (stepped teardrop bore, two M3 × 20
  through the opened flange holes into metal nuts in the pod); halo pieces, keyhole rails and bumpers, all screwed on from the sheet's inner
  face. Eight of the panel screws pass through the halo pieces under the strip. ISO 7380 button
  heads or DIN 912 cylinder heads both fit (a 3 mm head leaves 0.7 mm to the strip at the side
  pieces; `make-v08.py` checks it).
- **Hanging**: each rail has a keyhole plate between screw head and wall (Ø11 entry, 6.5 mm slot,
  12 mm drop). Hold the display 13–14 mm high, push the heads through the entry holes and let
  it down; the slot tops rest on the shanks. It unhooks only after a lift of about 10 mm. The
  rail screws sit in Ø6 holes under DIN 9021 M4 washers, so each rail slides ±1.5 mm: screw the
  rails on loosely and set them to a paper strip pressed over both wall-screw heads at home (the
  display is assembled elsewhere and arrives finished), then tighten them. With the keyholes' own ±1 mm the screw
  spacing (`WALL_SCREW["spacing"]`, nominal 260 mm) may be off by about ±5 mm. The v0.7
  M5 keepers are gone: with the halo fitted they could not be inserted or turned.
- Halo pieces come in two mirror-image pairs per edge type (`halo-*-a` / `-b`, 2 of each),
  debossed TA/TB (top and bottom) and SA/SB (sides) on the bed face: the two types share their
  fixing pilots, so a swapped piece would screw on and cover a panel-screw hole. The
  panel screw under each piece and its 9 mm washer drop through a Ø12 bore and sit straight on
  the plywood like the other eight (±1.5 mm covers the plywood holes' ±1.3 mm play; where the bore
  breaks the inner face it is opened to a U-slot; a printed seat would
  span the Ø6 plywood hole unsupported). All 16 panel screws get the same 4.2 mm thread.
- Channel profile: the v6 coupon's 10.7 mm width (#170) stays full width up to 2.95 mm above the
  floor, so the measured 10.0 × 2.63 mm strip fits with its full rectangular section, and only
  above that the 1.0 mm lips get a 75° chamfer (45 + tilt, so the inner lip prints support-free at
  the 30° tilt). Opening 8.7 mm, channel 9.3 mm deep, 2.5 mm shield above the outer wall. The strip
  runs over the eight bores (locally no lips for 12 mm).
- Halo tilt and wall gap come from Blender renders with the aluminium frame (#208, 2026-12-09;
  LED flux, frame position and wall reflectance estimated): at a 22 mm gap almost all light stayed
  behind the panel (~4 cd/m² just outside the frame); at 30 mm with a 30° tilt the band reaches
  about 50 mm past the frame (~290 cd/m² at full cap, so plan 20–40 % drive). Steeper tilts gave
  no more light. The open corners stay darker; corner pieces were rejected (more parts and LEDs,
  dimmer edges under the 2.5 A cap). Instead each piece's corner end has a 1.6 mm cap and a fin
  toward the wall (3 mm short of it): the open channel ends threw faint streaks along the edge
  lines past the corners (render: 1.5 → 0.5 cd/m², below the room-lit wall). A full-width slot at
  strip height (10.7 × 3.5 mm) in each cap lets the strip slide in from a corner end after the panel
  screws are in, and passes its wires and, at the top left, the feed. The DC cable and the halo
  feed must pass through the corner gaps between the fins, not over a piece end.
- Hanging lift: 13–14 mm (at 12 mm a 1 mm offset can catch the rail; at 16 mm the left head reaches
  the pod). Test-hang at the workshop on two screws in a board, set from the paper strip.
- The DC plug goes in before hanging; its cable runs down the back to the bottom-left corner gap
  between the halo pieces (the gap behind a halo piece to the wall is 12 mm).
- Wall gap 30 mm: the rails and bumpers set it. The rail lip still bears on the wall-screw heads
  10 mm off the wall, so the wall screws stick out as before.
## First build: what did not fit

The first v0.8 build (December 2026) used the earlier pod and window. Three things failed. The
sources, drill sheets, guide and pod now contain the corrections:

| Fault | Cause | Correction |
|---|---|---|
| DC socket broke out | Two M3 × 16 screws cut into only 8 mm of plastic with a 1.1 mm wall | M3 × 20 through the pad into M3 nuts |
| DC socket did not sit flat | A leftover corner of the bore cut touched the socket body | Bore follows the socket body with 0.6 mm clearance |
| HAT hit the pod, HUB75 plugs hit the plywood | The CAD used one box for Pi and HAT. The MPC1119 **V2** has angled sockets: the plugs leave sideways over the board edge | Pi, HAT and plugs are separate parts; larger pod and window (was 133 × 62 mm) |

The corrected pod passes the CAD checks but **has not been printed or fitted**. HAT size and
overhang come from photos (about ±1 mm). The 17 mm for a plugged ribbon, from the HAT edge to
the outside of its bend, is an estimate (`HAT_PLUG`). Hold your HAT with both ribbons plugged in
against the paper window before sawing, and measure it before printing the pod. The older V1
HAT has upright sockets and was not checked.

## Workshop files

[Interactive assembly guide](https://github.com/sshcrack/led-matrix/releases/download/hardware-oak-panel/v08-workshop.html)
· [Illustrated A4 booklet + drill table](https://github.com/sshcrack/led-matrix/releases/download/hardware-oak-panel/v08-workshop-A4.pdf)

Download and open locally. Guide and booklet are in German. Scroll for assembly and terminal drawings. Select 3D for exploded CAD and checks. [Build instructions](manual/README.md).

Black PETG, 0.4 mm nozzle, four perimeters, gyroid, 0.20 mm first layer, no supports or raft.
Keep the supplied orientation and 100% scale in millimetres. The 3MFs contain geometry only.

1. [Rails, bumpers, ten shoes and 32 shims](https://github.com/sshcrack/led-matrix/releases/download/hardware-oak-panel/v08-prio1-must-rails-bumpers-clamp-shoes-0.20mm.3mf) · 0.20 mm, 25%.
2. [Pi pod and 20 tubes](https://github.com/sshcrack/led-matrix/releases/download/hardware-oak-panel/v08-prio2-pod-tubes-0.12mm.3mf) · 0.12 mm, 15%. Check the cable exit in the slice.
3. [Eight halo sections](https://github.com/sshcrack/led-matrix/releases/download/hardware-oak-panel/v08-prio3-optional-halo-0.20mm.3mf) · 0.20 mm, 15%. Can follow later.

**Print once in addition** · [16 extra 0.4 mm shims](https://github.com/sshcrack/led-matrix/releases/download/hardware-oak-panel/v08-extra-16-shims-0.4mm.3mf).
Two flat 0.20 mm layers. Add to a remaining 0.20 mm plate or print separately.
Keep the original three plates unchanged. Bag thin and thick shims separately.
The nominal eight clamps need 24 thin shims. Plate 1 includes 16 thin and 16 thick.

[A4 instructions, pages 1–4](https://github.com/sshcrack/led-matrix/releases/download/hardware-oak-panel/v08-anleitung-A4.pdf),
[A3 drilling templates, pages 5–6](https://github.com/sshcrack/led-matrix/releases/download/hardware-oak-panel/v08-bohrschablone-A3.pdf)
and [A3 inside templates, pages 7–8](https://github.com/sshcrack/led-matrix/releases/download/hardware-oak-panel/v08-innenschablone-A3.pdf)
(mirrored, true-size outlines of the converters, holders and WAGOs, lined up on the drilled holes).
The [combined PDF](https://github.com/sshcrack/led-matrix/releases/download/hardware-oak-panel/sperrholz-bohrplan-v08-A4-A3.pdf) contains both paper sizes.
Print the templates single-sided, landscape at 100% with scaling disabled.
Check both 100 mm bars on each sheet and align the 10 mm overlap before drilling.

Use only the A3 templates above for this pack. Keep the whole grey band on A1.

## Front

Frame: boesner Pears aluminium frame 40 × 40 cm, black satin, PE124040, glass 400 × 400 × 2 mm.
Profile measured by the owner (2026-12-09, calipers and depth rod; `FRAME` in `v08.py`): 18.8 mm
deep; the back flange has a hanging edge 4.7 mm in from the outside and 4.4 mm long over a
≈3 mm pocket; the front ridge (≈4 mm) is on the same line, so glass and diffuser sit between the
ridges (≈400.8 mm); the lip edge is 9.8 mm in (opening ≈390 mm, ≈3.6 mm outside the panels);
17 mm from the back face to the lip's inner face. With the diffuser on the lip and the LED tips
on the diffuser, the frame's back face is ≈14 mm behind the LED tips and ≈8.6 mm of gap is left
between the panels (383.6 mm) and the hanging edges.

Retention: eight screw clamps, two per edge at the middle of each panel (`build_clamp_shoe`,
picked over printed snaps, side-wall screws, the original clips, magnets and tape in a gpt-6.2-sol
comparison, 2026-12-09). Each one has three parts:
- a printed shoe (18 × 14 × 16 mm) whose foot presses the panel rim through a 1 mm pad (felt,
  rubber or a layer of foam tape) and whose cheeks sit against the panel edge;
- a steel tab 10 × 7 × 2 mm cut from 10 × 2 flat bar, with an M3 thread 2.6 mm from its inner end;
- an M3 × 16 pan-head screw (DIN 7985, head ≤ Ø6) in a 3.6 mm slot through the shoe.

Tightening pulls the tab's outer end up against the underside of the hanging edge, so the screw
takes up any depth error and nothing on the frame is drilled. A heel over the tab's inner end
limits tilt. The nominal 1.2 mm shim stack leaves a 0.2 mm gap before the felt compresses.
The cheeks keep the tab from turning. The head sits in a
recess at the outer end of the slot, so a tightened tab cannot slide back in. Clearances allow the
hanging edge to sit 1 mm further in, out or lower than measured (`make-v08.py` checks this and
the whole slide-in, lowering and slide-out path against frame, plywood, halo and panels). The
frame's own spring clips are unused: their rivet sits ≈45 mm in from the frame, over the panels.

Fitting (display face down in the frame), at the workshop for all eight before the trip home:
measure the panel rim height above the frame back at each clamp (d). Start with d + 0.2 mm
under the heel. At d = 1 mm, use three 0.4 mm U-shims. Measure cooled parts and dry-fit first.
Use measured hard sheet stock for missing thicknesses, e.g. 0.2 mm at d = 0. Check the head
sits flat, the tab slides freely and catches without tilting, and the felt compresses lightly.
Adjust before bonding. Glue the stack with its opening toward the outer end of the slot.
To assemble, screw the tab on, inner end toward the panel, until the screw tip is flush with its underside;
slide the shoe in flat over the frame's back edge and under the plywood (gap 20 mm); lower it onto
the panel rim; push the screw outward along its slot, so the tab slides under the hanging edge
and the head drops into its recess; tighten until the pad is lightly compressed (4–8 turns).
Snug, not hard: the clamp only has to hold the frame and keep the diffuser flat. Use a slim PH1
driver (shaft ≤ Ø5). Opening: loosen about 4 turns, lift the screw slightly out of its recess,
push it inward, lift the shoe out.

Diffuser (owner, 2026-11-26; #171): PLEXIGLAS GS LED black & white 9H04 SC, 3 mm, satin on one
side, from acrylglas-shop (SKU 61300). It softens each pixel slightly while the pixels stay
visible. Transparent tinted GS sheets (7C83, 7C82, 8C01, 7C22, unbranded black) only darkened the
colours, and the pixel grid was rejected (#170). One 399 × 399 mm sheet (saw tolerance ±0.5 mm)
replaces the 400 × 400 × 2 mm glass, satin side toward the room. The blur depends on the gap, so
the retention must hold the sheet flat against the LED tips across all four modules.

## Panel facts

Measured by the owner; details and confidence in `measurement-basis.json` and the #170 table.

- **Mounting**: four corner inserts on **174 × 158 mm** (official Waveshare DWG, confirmed on
  paper and with the printed carrier). Thread M3, a full M3 × 20 screws in. The intermediate
  inserts are not used.
- **Module**: ≈191 mm (CAD 191.6), glued seams ≤ 1 mm with no visible line.
- **Panel rear** (2026-11-15): LED tip to insert face ≈15 mm. Inside the PCB windows the board
  sits 12 mm below the frame top (≈3 mm behind the LED tips); the tallest parts in the
  connector-free half are two 220 µF electrolytics (≈5 mm). Plugged HUB75 connectors reach
  20 mm above the board (≈23 mm from the LED tips); the power cable bend reaches ≈32 mm.
- **Connectors** (rear view, connector half = +Y, `connectors_xy_mm`): HUB75 IN x −66…−53,
  power x 5…19, HUB75 OUT x 42…61, all at y 33…64 (±3 mm), only on the upper 64 × 32 board.
  All four panels hang the same way up. Check ribbon and power cable clearance before
  closing the plywood back. HUB75 IN is upper left seen from the back.
- **Halo strip** (owner's WS2812B 5 V, 30 LEDs/m, IP65): 10.0 × 2.63 mm; holds well in a
  10.7 mm channel with flat lips (v6 coupon; the v0.8 profile keeps that width up to the strip's
  top). Four 10-LED segments (333 mm), one per edge, uncut across the centre joint between the two
  pieces; the capped channel per edge is 335.8 mm, so about 1.2 mm is left at each corner end.

## Rebuild the files

```sh
uv venv --python 3.12 .venv
uv pip install --python .venv/bin/python -r requirements.lock
.venv/bin/python make-v08.py        # clears and regenerates exports/v08/
.venv/bin/python ply_drawing_v08.py # generate the PDF after the CAD export
.venv/bin/python ply_drawing_v08.py --mixed  # four A4 pages and two A3 sheets
```

On Windows use `.venv/Scripts/python.exe`. No application build is needed.

## Still to check

- After printing: fit the real harness, WAGO lever and fuse-cap access, the real screw head and
  washer stack.
- Converter and panel temperatures with the back closed (see the wiring guide).
- Both rails on the empty rear first, then the wall anchors under the full display.
- All 64 rows and no timing artefacts with the final harness (GPIO15 is the E line).
- Front: the 399 mm sheet fits between the ridges (owner, 2026-12-09: the delivered sheet drops in); the clamps hold the sheet flat
  on the LED tips without rattling (fit all eight at the workshop).

## History

<details><summary>Archived v0.7 deep box — superseded, do not order</summary>

## Layout

From the LED tips (Z = 0) toward the wall:

| Plane | Distance |
|---|---|
| Panel frame / insert faces | 15 mm |
| Carrier bosses 15–27, rim 21–27, rear web | 27–31 mm |
| Pine strips (inside of the box) | 31–61 mm |
| HDF rear face | 64 mm |
| Halo channel openings (LEDs face the wall) | 70.1 mm |
| Wall | 95.1 mm |

Seen from the wall: power plate bottom left, controller plate (Pi) bottom right, both lying in
their carriers' open middle on the connector-free half of the panel.

## Downloads

- [`led-matrix-v07-print-jobs.zip`](https://github.com/sshcrack/led-matrix/releases/download/hardware-oak-panel/led-matrix-v07-print-jobs.zip):
  four 3MF job layouts and the German order sheet. Order **4 × carrier** and **1 ×** each of the
  halo, power and controller jobs (27 parts), 100 % scale, millimetres. The 3MFs carry geometry
  only; the print service slices them.
- [`holz-zuschnitt-bohrplan.pdf`](https://github.com/sshcrack/led-matrix/releases/download/hardware-oak-panel/holz-zuschnitt-bohrplan.pdf):
  wood cut list, drill plan, 1:1 templates and a Bauhaus shopping list (German).
- [`assembly-v07-color.FCStd`](https://github.com/sshcrack/led-matrix/releases/download/hardware-oak-panel/assembly-v07-color.FCStd)
  (FreeCAD) and [`assembly-v07.step`](https://github.com/sshcrack/led-matrix/releases/download/hardware-oak-panel/assembly-v07.step).

Everything else on the release (v0.5/v0.6 bundles, mounting-check PDFs, the first-print kit,
`power-halo-board-revA-*`) is history; see [History](#history).

## Printed parts

Source `v07.py`, built and checked by `make-v07.py` (writes `exports/v07/`).

- **4 identical carriers** (191.6 × 191.6 mm, the trial carrier's outline and bosses): 3.4 mm
  bores for M3 × 20 into the panel's corner inserts, 8 M3 pilots with bosses for the joiners
  and the pine strips, low cable notches on every edge. One part fits every tile.
- **8 seam joiners**, M3 × 12, slotted for 0–1 mm seams.
- **8 halo channel pieces**, 10.7 mm inner width, 2.4 mm walls, two per edge on the HDF, held by
  countersunk 3 × 20 wood screws.
- **Power plate** with a removable WAGO deck (two M3 × 12): three 5-way and two 3-way WAGO
  221 seats, from left (rear view): A return, fused +24 V, 24 V return, B return, B +5 V. The
  two converters are strapped with 4.8 mm cable ties through raised tunnels; 20 mm is kept
  free at each converter's lead exit for the bend.
- **Controller plate**: Pi on 7 mm standoffs for M2.5 × 10, tie anchors for the LM2596 and the
  Pro Micro.
- **2 hanging rails** that hook behind the two existing wall screws (≈260 mm apart), fastened
  with six M3 × 40 through the HDF into the hardwood crossbar. One fully threaded M5 × 45 steel
  keeper per rail, driven from the side into a captive nut, stops the display lifting off;
  back both out to take it down. ±8 mm sideways tolerance.
- **2 bumpers**, M3 × 12 from inside through the HDF.

**Pilot holes** (chosen on the trial coupon with the bought screws, three re-insertions):
2.8 mm for M3, 2.4 mm for M2.5. Clearance for M3: 3.4 mm.

**Material.** Ordered in black HTPLA so the halo channels can be printed with supports that come
off cleanly. As printed, HTPLA softens like PLA (about 55–60 °C). It only gets its higher heat
resistance after annealing, and annealing shrinks the part, which would move the measured hole
patterns. The parts nearest to heat are the power plate (under the converters) and the carriers
(on the panel backs). Measure the converter case temperature in the bright-scene soak (#172)
before relying on unannealed HTPLA there.

**Print orientation**: carrier webs, plate floors and the rails' wall-facing faces on the bed.
Check the bridges over the halo lips, strap tunnels and keeper pockets in the slicer. Keep
supports out of the strip channels and tie tunnels.

`make-v07.py` checks: one valid solid and a watertight mesh per part; every job fits the
Prusa MK3S bed with 5 mm margin; no overlaps between printed parts, wood, panels, component
envelopes, the DC socket, the wall or the wall screws; M3 × 40 engage ≥ 8 mm and their tips
clear the plates and panels; M3 × 20 heads clear the pine; halo screws clear the socket bore and
crossbar bolts; tie tunnels pass a 4.8 × 2 mm tie; the keepers block lift-off.

## Wood

Cut and drilled by hand from `holz-zuschnitt-bohrplan.pdf` (`wood_drawings.py`).

- **Pine 19 × 30 mm**: 2 × 390 mm (top, bottom), 2 × 352 mm (sides, between them), standing on
  the carriers' outer bands, outer faces 3 mm outside the panel block. 22 M3 × 40 with
  3.2 × 7 mm washers go through 5 mm holes into the carrier pilots (16) and plate posts (6);
  Ø9 × 3.5 mm pockets at the back let the HDF lie flat, Ø8 × 3.5 mm reliefs at the front clear
  the panel screw heads.
- **DC socket** (Kycon KPJX-PM-4S-S) centred in the bottom strip, flange outside: 14 mm through,
  two 6 × 7 mm pockets for the plastic bosses behind the flange, flange holes opened to 3.5 mm
  for 3 × 16 pan-head wood screws in 2 mm pilots. Solder the wires to the cups before mounting:
  the cups end inside the hole.
- **Hardwood crossbar** 352 × 48 × 18 mm between the upper side strips, four M6 × 45 bolts into
  M6 cross dowels. It carries the rail load to the side strips.
- **HDF back** 3 mm, 390 × 390 mm, held by the halo channel screws and four corner screws, with
  holes for the rails, bumpers, halo cable and vents.
- Fuse holder tie holes are left unmarked on purpose: dry-fit the four holders and their
  ≈30 mm lead bends on the HDF first, then mark from the real parts.

Fasteners for the hardware store: 3.2 × 7 mm washers (28 + spares), 3 × 20 countersunk wood
screws (28 + spares), 3 × 16 pan-head wood screws (2 + spares). Full list in #170.

</details>


How the design got here, in short. Details stay in the issues and `measurement-basis.json`.

| Version | Change |
|---|---|
| v0.1–v0.4 | Packaging studies with an oak surround and a metal chassis; depth grew with measured connector heights |
| v0.5 | Printed carriers, joiners and split cover replace the metal chassis |
| v0.6 | Narrow black printed bezel replaces the oak; halo reservations and 25 mm wall gap |
| trial kit v6 | One carrier plus screw, halo channel, DC socket, pixel grid and cable coupons in one job; its results set v0.7 |
| v0.7 | Wood box instead of printed rear trays (≈460 cm³ less print), bought aluminium frame instead of printed bezels, electronics plates inside the carriers |

Mounting dead ends, all withdrawn: the six-hole pattern from the Adafruit 4732 drawing, and an
eight-hole pattern reconstructed from caliper readings (`measured-v1`), which assumed the
intermediate inserts were in line with the corners. The official Waveshare drawing settled it.
Do not print `single-panel-mounting-check*.pdf`, `mounting-check-measured-v1.zip` or
`oak-panel-first-print-kit.zip`. The paper calibration and comparison packs
(`make-comparison-pack.py`, printer route measured at 96 mm per 100 mm) were only for that
check. A custom power/halo PCB was designed and paused for cost on 2026-11-15 (branch
`t3/kicad-electronics-pcb-design`; do not fabricate it).

Older generators kept for reference: `enclosure.py` + `build.py` (v0.6, still stops before the
withdrawn eight-hole model), `trial_carrier.py` + `make-trial-carrier.py` (trial kit),
`electronics_plates.py` (plate study v3), `make-fit-kit.py`, `make-mounting-template.py`,
`make-quote-pack.py`, `make-comparison-pack.py`. Research notes:
`panel-mechanical-source-research.md`.
