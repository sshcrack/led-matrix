# Offline assembly guide

Generate the v0.8 assembly with make-v08.py first, then the drill sheets with
`ply_drawing_v08.py --mixed` (it also writes `inside-layout.json`, the to-scale
inside plan the guide draws). From this directory run `npm ci && npm run build`. Open `../exports/v08/v08-workshop.html` locally.
The guide is one numbered list of steps in five chapters (A home, B wood,
C fitting and wiring, D closing, E home), one action and one picture each
(`guide.mjs`). Wiring is a single step holding the wire-by-wire stepper with
its five test stops (`plates.mjs`). It works offline without WebGL; the
"3D-Modell" button shows the WebGL 2 model. Wiring progress is local to this
browser and file location.

Print the pictures from Chromium at 100%, A4 portrait, CSS paper size and
background graphics enabled, headers and footers off. Save as
`pictures.pdf`. Append the German A4 drill guide with
`pdfunite pictures.pdf v08-anleitung-A4.pdf v08-workshop-A4.pdf`. The three-page
German drill guide adds the overview, shopping list and drill table. Only the two
separate A3 sheets are 1:1. In print, the wire stepper becomes a numbered list.

The panel and HW-688 drawings use the owner's photos 53678, 53680 and 53681.
The inside map mirrors the CAD centres left to right with the top edge fixed.
Wiring close-ups rotate components to put the DC jack on the left and the
Pro Micro USB at the top. Port numbering on the WAGO diagrams is local.
Check the [adapter map](https://w2.electrodragon.com/Board-dat/MPC/MPC1119-DAT/MPC1119-DAT.md)
and [controller pinout](https://learn.sparkfun.com/tutorials/pro-micro--fio-v3-hookup-guide/hardware-overview-pro-micro)
against the board revisions in hand. See the [power checks](../../wiring/README.md).

The CAD uses clearance envelopes and pilot markers. Neither the exploded
spacing nor the cable diagrams simulate insertion paths, slack or bend radii.
The socket joins and HAT restraint need a physical dry fit.
