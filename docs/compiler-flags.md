# Compiler flags on the Pi

Dated measurement for [#356](https://github.com/sshcrack/led-matrix/issues/356). Result: the
cross-compile build keeps `-O2 -g`, without CPU tuning.

## Setup (2026-12-24)

- Raspberry Pi 3 Model B, 128×128 panel, `steady_brightness` on, about 60 °C, not throttled.
- Three builds of the same revision with GCC 12.2 from the cross toolchain. Only our own targets
  used the changed flags; vcpkg dependencies were the same in each. Debug info was stripped.
- Each scene ran for 7 s at a 30 fps target through Scene Lab with the desktop worker unable to
  connect, so everything rendered on the Pi. Order of the runs: A B C C B A, so slow drift affects each
  build alike.
- The numbers are the daemon's own render time per frame (`/diagnostics` → `scene_performance`).

## Render time per frame

Median in ms, first run / second run.

| Group | Scene | `-O2` (current) | `-O2 -mtune=cortex-a53` | `-O3 -mtune=cortex-a53` | `-O3` build against current |
|---|---|---|---|---|---|
| Landscapes | `harbour_dawn` | 12.60 / 12.59 | 12.66 / 12.60 | 12.54 / 12.51 | -0.6 % |
| Landscapes | `river_village` | 11.52 / 11.51 | 11.53 / 11.55 | 11.50 / 11.52 | -0.1 % |
| Landscapes | `growing_town:year_1` | 10.24 / 10.21 | 10.24 / 10.27 | 10.21 / 10.21 | -0.2 % |
| Landscapes | `desert_dunes` | 9.55 / 9.60 | 9.57 / 9.63 | 9.53 / 9.51 | -0.6 % |
| Landscapes | `aurora_lake` | 10.99 / 11.03 | 10.99 / 10.95 | 10.44 / 10.45 | -5.2 % |
| Animals and particles | `koi_pond` | 7.77 / 7.73 | 7.69 / 7.77 | 6.47 / 6.43 | -16.7 % |
| Animals and particles | `boids` | 14.97 / 11.92 | 12.37 / 11.14 | 12.33 / 11.50 | -11.4 % |
| Animals and particles | `starfield` | 4.93 / 4.93 | 4.93 / 4.92 | 4.89 / 4.90 | -0.7 % |
| Per-pixel simulations | `julia_set` | 19.09 / 19.11 | 19.06 / 19.82 | 18.91 / 18.68 | -1.6 % |
| Per-pixel simulations | `reaction_diffusion` | 18.36 / 18.36 | 18.86 / 18.64 | 19.68 / 18.75 | +4.7 % |

- `-mtune=cortex-a53` alone changes nothing that stands out from the run-to-run spread.
- The `-O3` build is clearly faster in `koi_pond` (about 17 %) and slightly in `aurora_lake` (about 5 %).
  Both already render in a third of the 33 ms frame budget.
- `boids` differs by up to 3 ms between two runs of the same build, so its average says nothing
  about the flags.
- `reaction_diffusion` was over budget with every build: the quality governor reduced it to
  0.64–0.67 and it showed 116–128 of about 210 frames. No flag helps; without a desktop worker this
  scene needs cheaper code. The medians are not at full quality, so compare them with care.

## Size and refresh

| | `-O2` (current) | `-O2 -mtune=cortex-a53` | `-O3 -mtune=cortex-a53` |
|---|---|---|---|
| Our binaries and plugins | 50.7 MB | 50.7 MB | 51.3 MB |
| Refresh rate (60 s window, two runs) | 81.0 Hz / 79.3 Hz | 79.0 Hz / 79.4 Hz | 79.1 Hz / 79.2 Hz |
| Late refreshes per 1000 | 0 / 20 | 23 / 20 | 23 / 21 |

The very first run had no late refreshes; all later ones, including the second run of the current
flags, had about 20 per 1000. The flags do not explain that difference.

## Decision

The gain is limited to two scenes that have time to spare, so the flags stay as they are. Repeat this
after a toolchain update, or if a scene that misses its budget turns out to be limited by code the
compiler could vectorise.
