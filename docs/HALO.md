# Rear halo light

Optional WS2812B strip behind the display. A Pro Micro (`firmware/halo-pro-micro/`) drives it;
the daemon talks to the Pro Micro over a one-way UART from the Pi (GPIO14 TX). Wiring and parts:
`hardware/wiring/README.md`. Requirements: issue #208.

## Settings

`config.json` → `halo`, `GET/POST /halo` (partial update, same cross-origin and token rules as
every route), and a card on the web UI Integrations page. **Set up halo strip** opens a guide.
Each step shows one thing on the strip, as seen from the front:

1. **LED count** (1–200; firmware version 1 stops at 120): every LED glows, the last one is orange.
2. **First LED**: only LED 0 is lit. Select the dot where it sits.
3. **Direction**: a light runs along the strip from LED 0.
4. **Check**: top red, right green, bottom blue, left yellow. The colours must change at the corners.

With protocol 2 (strips up to 60 LEDs) the patterns address exact LEDs. Protocol 1 and longer strips
blend neighbouring LEDs. **Advanced** holds the firmware version and the display sampling. Save to keep
the layout. The browser renews the test while the guide is open and stops it on close. If the browser
disconnects, the Pi restores normal output within 20 seconds.

| Key | Default | Meaning |
|---|---|---|
| `enabled` | `false` | Off sends a short burst of "off" frames, then nothing; the firmware is dark |
| `mode` | `match` | `fixed` (one colour) or `match` (follow the display's edge colours) |
| `brightness` | `50` | 0–100 %, independent of the matrix brightness |
| `boost` | `50` | 0–100, `match` only: lifts dark display colours without changing their hue. 0 follows the panel's own light, where dark scenes barely light the wall |
| `scene_lights` | `true` | `match` only: scenes may add their own light to the edge colours (**Scene light effects** in the web UI, see below) |
| `color` | `#ffb070` | Colour of `fixed`, `#rrggbb`, shown as the panel would show it |
| `led_count` | `40` | Strip length, 1–200, sent in every frame (no reflash needed) |
| `protocol` | `1` | Protocol the Pro Micro understands (**Halo firmware** in the setup). Set 2 only after flashing firmware 2: older firmware ignores version 2 frames and stays dark |
| `device` | `/dev/serial0` | UART device, 115200 8N1. Only `/dev/serial<N>`, `/dev/ttyAMA<N>`, `/dev/ttyS<N>`, `/dev/ttyUSB<N>`, `/dev/ttyACM<N>` (and `/dev/pts/<N>` for tests) are accepted, and the opened file must be a tty: the daemon opens it as root before the privilege drop |
| `rotation`, `reverse` | `0`, `false` | Shift the colours by eighths of the loop / reverse their direction to fit where the strip starts and which way it runs. 0 is the middle of the left half of the top edge, going clockwise seen from the front |
| `start_between_zones` | `false` | Start another sixteenth of the loop further along the strip |
| `first_led` | `-1` | Position of LED 0 among equally spaced slots, numbered clockwise from the top-left corner. `-1` uses the legacy zone alignment. Positions shift the 16 colours the Pi sends without a protocol or firmware change |
| `sample_columns` | `8` | 1–16 samples per row (2–32 pixels per zone, 16 zones) |
| `sample_depth` | `6` | Inner row depth in display pixels (3–24). The outer row is 2 pixels in. Depths are clamped on small displays |

`GET /halo` returns `{settings, error, device_open, frames_sent, last_frame, scene_lights_active}`. `scene_lights_active` is true while the running scene adds light of its own. `last_frame` holds the brightness
(0–255) and the colours last written to the UART, starting at LED 0. They are linear strip values, so they
look darker than the display. If they are colourful while the strip is white, look at the wiring, firmware or strip. The daemon works without any
UART: on the emulator and dev machines it logs `no UART at …` once and keeps the settings.
`POST /halo/test` accepts `{"led_count": 1..200}` to run a temporary setup pattern or
`{"led_count": 0}` to stop it. `step` picks the pattern (`count`, `start`, `direction` or `sides`), and
the drafts `first_led` (0 to count minus one), `reverse` (boolean) and `protocol` (1 or 2, default the
saved one) apply to it. Without `step`, the older combined markers are shown: LED 0, direction in green
and, with `first_led`, the top-left corner in blue. `GET /halo` includes `test_active`, `test_step`
(null when idle) and `test_first_led` (-1 when no position is under test). The test never writes the
configuration.

## How `match` works (and what it costs)

The sender thread ticks at 15 Hz and, in `match` mode, sets an atomic "sample wanted" flag. The
render path's single output point, `FrameSink::present()`, calls `Halo::Service::offer()` right after
`LiveFrame::SnapshotStore::capture_if_requested()`, on the composed canvas that is about to be
swapped in (post-processing and transitions included). `offer()` is one relaxed atomic load while
the halo is off or between ticks. When a sample is due it reads 256 pixels (16 zones × 8 positions
× 2 depths along the edge, middle 75 % of each zone) with `GetPixel` — at most 15 times a
second. Chroma weights favour colourful samples over white highlights. Average peak and
Rec.709 luma estimate coverage separately, so a lone bright pixel stays dim. Mixed colours
receive up to 32% chroma expansion. The filter follows small variations slowly (0.24) and
large cuts faster (up to 0.92 per tick, from a change of 96 out of 255). Fixed colour and alignment markers bypass sampling.

The panel library applies a CIE1931 brightness curve, but a WS2812B is linear. The daemon therefore converts
the smoothed colours with the same curve (`to_light()`), applies `boost` to the level only, and blends between
zones in linear light (`resample_loop()`). Without this, a half-value channel gave 50 % light on the strip and
19 % on the panel, so colours looked washed out. The firmware must not apply a second curve.

The daemon start, turning on and turning off are animated (`src_matrix/matrix_control/PowerAnimation.h`,
played by `FrameSink::play()` over one still copy of the picture, 30 frames a second):

| Moment | Length | Panel and wall |
|---|---|---|
| Daemon start | 2.7 s | Two lights race up both edges and meet at the top; a spark falls in and ignites the picture in a rainbow shockwave |
| Turning on (web UI, desktop app, schedule) | 0.5 s | The shockwave alone, from the middle |
| Turning off, orderly termination | 0.5 s | The picture is drawn into the spark, which flicks away over the top edge |

Up to eight black frames can precede the first two. Switching off meanwhile stops them at
the frame they reached. Anything else that restarts playback (the desktop app connects about half a second
after the daemon starts) lets the two lights finish their race; the spark falls when the new scene is ready. In `match` mode with scene lights the wall shows the animation's
own light; otherwise the halo's brightness follows it, including fixed mode, without persisting a
brightness change. Night warmth and the brightness schedule apply. Alignment tests still work in
standby. Live capture stays pull-only. A power cut cannot run an animation. Boot uses the existing
config recovery path.
If a desktop worker disconnects during a scene, the Pi renders locally and resumes the remote
session only after a fresh frame arrives.

## Scene lights

A scene can add light that is not in the picture: `Scene::paint_halo()` fills a `Halo::Layer`
(`shared/matrix/include/shared/matrix/halo/layer.h`), which is added to the edge colours. Scenes without
one look the same as before. How to write one: [Scene authoring → Halo light](SCENE_AUTHORING.md#halo-light).

| Scene | Light on the wall |
|---|---|
| `audio_lighthouse` | Both beams continue onto the wall at their visible exits. The lantern glows as either lens faces the viewer, and lightning lights the wall. |
| `harbour_dawn` | The beam runs around the frame after it leaves the picture; lightning lights the whole wall in storms |
| `new_year_rooftop` | Each burst lights the frame next to it in its colour |
| `audio_campfire` | The fire glows from below and swells with bass and beat; treble glints at the top |
| `spotify` | The glow around the cover carries on in the cover's colours: bass at the bottom, treble at the top |
| `music_director` | Whatever its current scene adds |
| `launch_reel` | Two lights race up the sides before the panel ignites, sweeps follow every cut, a rainbow afterglow ends it. For filming: `scripts/launch_reel.py` |

- **Positions** are relative to the frame, so strip length, start and direction do not matter. The layer has
  64 samples around the loop; the firmware and its protocol are unchanged.
- **Calm by construction:** `LayerSmoother` caps the layer at 60 % light and limits its change per tick, so a
  full flash takes about a second and anything above 3 flashes a second is left as a faint ripple.
- **Lifetime:** the layer is painted for the frame being presented, so it cannot outlive its scene.
  Transitions cross-fade it like the picture; after a hard cut it fades out within a second. Standby and wake
  scale it with the rest of the halo, and night warmth tints it.
- **Precedence:** off, `fixed`, the setup test and `scene_lights: false` never ask a scene for its layer.
- **Cost:** painted on the render thread at most 15 times a second, without allocations, only while it is shown.
- **Desktop rendering:** the worker sends the layer in a small UDP packet beside its frames when the matrix asks
  for it (`halo_layer`). An older desktop app sends none, and the halo then follows the edge colours.

`scripts/halo-preview/render_video.sh <out dir> <scene>...` renders videos of both versions side by side.

For an offline comparison, run `python scripts/halo-preview/build.py /path/to/assembly-v08.glb /tmp/halo.html`
with Pillow, a C++23 compiler and the scene preview GIFs present. Append `?scene=1&frame=20&level=35` to pause on a repeatable, zero-based scene and frame. The v0.8 strip centres, frame
edge and bumper plane come from the CAD export. The preview assumes a 30° outward tilt, 40 LEDs,
a diffuse wall and equal exposure. It compares the strip colours without and with the brightness curve, not
calibrated light output.

## Protocol

One-way, Pi → Pro Micro, 115200 8N1, ~15 frames/s, also as heartbeat. `protocol.h` has the exact layout.

**Version 1** (all firmware): `0xA5 0x5A LEN 1 BRIGHTNESS LED_COUNT ZONES (R G B)×ZONES CRC8`, up to 16
linear colours.
- `LEN` = 4 + 3·ZONES (7…52). `CRC8`: polynomial 0x07, init 0, over `LEN` and the payload
  (check value for `"123456789"` is `0xF4`).
- Fixture: brightness 128, 40 LEDs, zones red and `#00FF10` → `A5 5A 0A 01 80 28 02 FF 00 00 00 FF 10 DD`.

**Version 2** (firmware 2): `0xA5 0x5A LEN 2 TYPE BODY CRC16`, CRC-16/CCITT-FALSE (check value `0x29B1`).

| Type | Body | Meaning |
|---|---|---|
| 1 colours | brightness, LED count, colour count 1–60, format, fade (10 ms), quiet (ms), colours | One colour per LED up to 60 LEDs. Format 1 sends square roots, for fine steps in dark colours |
| 2 config | failsafe (100 ms), current limit (100 mA), colour order | Lost at power-off; can only lower the built-in 2.5 A limit. The daemon does not send it yet |
| 3 status | – | Shows firmware version and link errors on the strip: `POST /halo/firmware_status` |

Receivers ignore unknown types and extra bytes at the end of a body, so both can be extended without
reflashing. A 40-LED frame is 133 bytes: 11.5 ms on the wire, 2 kB/s. The daemon still samples 16 zones and
blends them per LED.

- Colours are spaced evenly around the LED loop from LED 0; the firmware interpolates between neighbours,
  the last blends into the first.
- The parser (`shared/matrix/include/shared/matrix/halo/protocol.h`) is the single definition the
  firmware and the daemon compile; it resynchronises inside failed frames, so garbage, partial
  frames and console boot messages on GPIO14 never light the strip.

## Tests

`tests/halo_smoke.cpp` covers the shared frame parser, the settings and `Halo::is_allowed_device`; `tests/halo_scene_smoke.cpp` covers the scene lights.

## Pi setup

1. `/boot/firmware/config.txt` (older images `/boot/config.txt`): `enable_uart=1`.
2. Remove `console=serial0,115200` from `cmdline.txt` and stop the login getty on the port:
   `sudo systemctl disable --now serial-getty@ttyS0` (or raspi-config → Interfaces → Serial Port:
   login shell **No**, hardware **Yes**). Otherwise Linux boot messages and a login prompt are
   written to the Pro Micro. They are ignored by the checksum, but the port must be free.
3. Reboot. `/dev/serial0` exists. On a Pi 3B it is the mini UART (`ttyS0`) unless you add
   `dtoverlay=disable-bt` (then PL011); 115200 baud works on both once `enable_uart=1` pins the
   core clock.
4. Enable the halo in the web UI or `curl -X POST localhost/halo -d '{"enabled":true}'`.

**Privileges.** The service starts as root and the matrix library then drops to `pi:pi` with
`setresgid/setresuid` only (no `initgroups`, `rpi-rgb-led-matrix/lib/led-matrix.cc`
`drop_privs`). Supplementary groups survive that, so the unit sets `SupplementaryGroups=dialout`
and the daemon can open the UART later. It holds the UART only while the halo is on or an alignment
test runs: switched off, it sends the off frames and then closes the device. With the halo enabled
in `config.json` at start, `Halo::Service::preopen` opens it before the privilege drop as well.

**GPIO14 / GPIO15 check (library source).** With `--led-parallel=2` and the `regular` mapping
(`lib/hardware-mapping.c`) the library only claims bits of the pins it uses: GPIO14 is `p2_r1`,
used only for `--led-parallel=3`, so TX is untouched. GPIO15 is the `e` address line, which
`Framebuffer` adds to its row mask for 64-row panels (`double_rows > 16`); `GPIO::RequestOutputs`
switches exactly those pins to output with a per-pin function-select write after the kernel set
up the UART. That takes GPIO15 away from the UART's RX and does not touch GPIO14's TX function.

**An open UART is not free.** With GPIO15 no longer routed to RX, the mini UART's receiver sees a
constant break: one interrupt per character time, about 12,000 per second at 115200 baud. Clearing
`CREAD` or setting `IGNBRK` does not stop them, because the driver keeps receive interrupts on while
the port is open. Measured on ledmat (Pi 3B, 2026-11-20, `digitalrain`): with the port open, the
daemon used about 105 % CPU instead of 87 %, and about 12 % of frames were late instead of 0.14 %.
That's why the daemon closes the port while the halo is off.

**The receiver is switched off.** The halo only transmits, so at start (still root, before the
library drops privileges) the daemon clears the receiver-enable bit (bit 0 of `AUX_MU_CNTL_REG`,
found from `/sys/class/tty/ttyS0/iomem_base`) of the mini UART behind `halo.device`
(`src_matrix/halo/mini_uart.cpp`). The 8250 driver only rewrites that register in RS485 mode, so
the receiver stays off until reboot, across closes and reopens, and the transmitter keeps working.
The daemon leaves PL011 UARTs and kernel consoles alone. Measured on ledmat (2026-11-20,
`digitalrain`, refresh timing from `/diagnostics` → `refresh`, 60 s windows):

| Halo on | ttyS0 interrupts/s | Refresh rate idle | Median refresh | During a 1 GiB scp |
|---|---:|---:|---:|---:|
| Receiver on | 11,968 | 66.7 Hz | 14.99 ms | 57.6 Hz |
| Receiver off | 60 | 94.7 Hz | 10.57 ms | 83.7 Hz |
| Halo off (reference) | 0 | 94.8 Hz | 10.56 ms | 84.2 Hz |

With the receiver on, the panel was about 30 % dimmer while the halo was on (brightness follows
the refresh rate). The TX rate was unchanged (496 vs 480 bytes/s).

Other options checked: the `uart1` overlay cannot move RX off GPIO15 (`rxd1_pin=41` fails because
GPIO41 belongs to the firmware mailbox, and GPIO33 is the Bluetooth UART's RX), and
`smp_affinity` cannot keep the interrupt off the refresh core on a Pi 3 (see
[REFRESH_FLICKER.md](REFRESH_FLICKER.md)). The hardware fix would be to wire the halo to a UART
whose RX is not a panel line, e.g. a USB serial adapter (`/dev/ttyUSB0`), but with the receiver off
there is nothing left to fix. The Pro Micro's own USB port does not work for this: the firmware only
reads `Serial1`. The v0.8 enclosure also leaves no room for a plug in the Pi's USB jacks.

## Not verified on hardware

Everything above the wire is unit/integration tested (`ctest -R halo`: protocol, parser
resync/fuzz, sampling, smoothing, scene lights, settings, the real sender service writing into a pty). Not yet
run on the Pi or the Pro Micro: UART electrical levels through the BSS138 converter, the strip
output timing, current cap against a meter, the zone
rotation/direction for the real strip start.
