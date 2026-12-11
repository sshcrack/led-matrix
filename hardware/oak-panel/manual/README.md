# Offline assembly guide

Generate the v0.8 assembly with make-v08.py first. From this directory run
`npm ci && npm run build`. Open `../exports/v08/v08-workshop.html` locally.
The scrollable guide works offline without WebGL. Use 3D + checks for the
WebGL 2 model. Progress is local to this browser and file location.

Print the pictures from Chromium at 100%, A4 portrait, CSS paper size and
background graphics enabled, headers and footers off. Save as
`pictures.pdf`. Append the German A4 drill guide with
`pdfunite pictures.pdf v08-anleitung-A4.pdf v08-workshop-A4.pdf`. The numbered pictures refer to the sections of
the four-page German drill guide. Only the two separate A3 sheets are 1:1.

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
