# Offline assembly guide

Generate the v0.8 assembly with `make-v08.py` first. From this directory run
`npm ci && npm run build`. Open `../exports/v08/v08-workshop.html` in a WebGL 2
browser. Geometry and viewer code are embedded. The PDF links need a connection.

The viewer reads original node names from the GLB and uses millimetres in rear view.
The Pi and socket pilot markers follow `pi_holes()` and the 19 mm socket flange pitch.
Cable routes are diagrams above the endpoint envelopes. Check the real bend radii,
header keys and pin labels before fitting. The exploded view separates layers for
identification and does not simulate the insertion path. Progress is local to the
browser and file location. If storage is unavailable it lasts until the page closes.
