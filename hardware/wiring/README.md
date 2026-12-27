# Wiring: power, Pi and halo

Bought modules wired by hand, no custom PCB. Display: 2 × 2 replacement P3 64 × 64 panels
(128 × 128) on a Raspberry Pi 3B with the Electrodragon MPC1119 (V2) HUB75 adapter,
`--led-chain=2 --led-parallel=2`. See the [illustrated workshop guide](https://github.com/sshcrack/led-matrix/releases/download/hardware-oak-panel/v08-workshop-A4.pdf) for the two HUB75 chains and terminal close-ups.

**Status (2026-12-11):** this page describes the **v0.8 layout**: five small 24→5.2 V boards
(one per panel, one for Pi + halo) on the inside of the plywood back
([`../oak-panel/`](../oak-panel/README.md), `v08.py`). The bench build of 2026-11-23 used two
20 A modules and an LM2596 and ran both panel groups and the halo.
Use the [v0.8 wiring diagram](schematic.html) with the tables below.
The [old bench diagram](bench-2026-11-23.html) is historical.
The five-board assembly has yet to be fitted, soak-tested or hot-plug-tested (checklist in
[#172](https://github.com/sshcrack/led-matrix/issues/172)).

```mermaid
flowchart LR
  brick["Mean Well GST160A24-R7B<br/>24 V brick (outside)"] -- "DIN plug (latching)" --> jack["Kycon KPJX-PM-4S-S<br/>in the Pi pod"]
  jack --> F0["7.5 A fuse"] --> W3["WAGO 221-413<br/>+24 V / return"]
  W3 -- jumper --> W5["WAGO 221-415<br/>+24 V / return"]
  W5 --> B1["Board 1"] --> P1["Panel top-left"]
  W5 --> B2["Board 2"] --> P2["Panel top-right"]
  W5 --> B3["Board 3"] --> P3["Panel bottom-left"]
  W5 --> B4["Board 4"] --> P4["Panel bottom-right"]
  W3 --> B5["Board 5"] --> S5["WAGO 221-413<br/>5 V / GND"]
  S5 --> ED["Electrodragon VIN"] --> Pi["Raspberry Pi 3B"]
  S5 --> FH["3 A fuse"] --> H["Halo +5 V<br/>+ Pro Micro RAW"]
  Pi -- "GPIO14 TX through 730 Ω" --> PM["Pro Micro<br/>ATmega32U4 5 V"] -- "pin 6 through 330 Ω" --> H
```

```
brick ─ DIN ─ jack ─ 7.5 A ─ 3-way ─┬─ jumper ─ 5-way ─┬─ board 1 ─ panel top-left
                                    │                  ├─ board 2 ─ panel top-right
                                    │                  ├─ board 3 ─ panel bottom-left
                                    │                  └─ board 4 ─ panel bottom-right
                                    └─ board 5 ─ 3-way ─┬─ Electrodragon VIN ─ Pi
                                                        └─ 3 A ─ halo strip + Pro Micro RAW
Pi GPIO14 ─ 730 Ω ─ Pro Micro RXI … Pro Micro pin 6 ─ 330 Ω ─ strip DIN
```

The return side is wired the same way (3-way, jumper, 5-way, board inputs). The mains part stays
outside in the brick; only 24 V enters the back.

## Loads

| Load | Worst case (all white, full brightness) | Supplied by |
|---|---|---|
| Each panel | 20 W, 4 A | its own board (5 A) |
| Halo, WS2812B 5 V strip (30 LEDs/m), ≈40 LEDs | 12 W, 2.4 A full white; firmware caps it at 2.5 A | board 5 |
| Pi 3B + Electrodragon, no USB devices | ≈3–6 W, 0.5–1.2 A | board 5 |
| **24 V input** | ≈102 W load, ≈116 W input at ≈88 % → **≈4.8 A** | brick 160 W (6.7 A) |

These are estimates for this configuration. Board 5 has no spare rated capacity if the Pi uses
its full [recommended 2.5 A supply budget](https://www.raspberrypi.com/documentation/computers/raspberry-pi.html#power-supply)
and the halo reaches its 2.5 A cap. Measure the combined load including the controller.
The five boards lose about 11–18 W together at full white inside the 19 mm cavity; the soak test
below checks their temperature.

## Converter boards

Hailege H-1-1543 (PCB marked HW-688). With the component side up, barrel jack left and USB right, upper screws are VIN+ and 5V, lower VIN− and GND (owner photos 53680/53681). Verify markings and meter readings on each board. Listing (amazon.de/dp/B07XFMMY1F): 9–36 V in, 5.2 V out, 5 A. Measured 2026-12-08:
63.3 × 27.6 × 11.8 mm, a screw terminal at each short end (VIN by the DC jack, 5 V by the USB-A
socket), 5.27 V out with no load on 24 V. The underside leads are clipped to 1.5 mm and the
boards sit on 2 mm double-sided foam tape plus two cable ties. Feed them through the VIN screw
terminal only and leave the DC jack and USB socket empty. Record every unloaded voltage before connecting loads. A reading of 5.27 V alone
does not qualify the board for direct connection to a Pi or panel.

## Protection

| Fault | Covered by |
|---|---|
| Short on the 24 V side (WAGOs, board inputs) | 7.5 A input fuse and the brick's own current limit |
| Short or overload after a panel board | Converter current limiting is unverified. Confirm protection for the thinnest branch conductor before relying on it. |
| Short in the halo lead or strip (thin wires, laid in the channel near screws) | 3 A blade fuse in the halo +5 V lead |
| Reverse polarity | keyed, latching DIN plug; meter-check the socket wiring once |
| Hot-plugging the brick | not tested with the five boards; plug the brick into the display first, then into mains |
| Overheating | boards' current limit and thermal shutdown (unverified); check in the soak test |

The halo, Pro Micro and the strip's GND return through the WAGO **GND Pi/halo**; the halo lead
leaves the pod through the hole in its top wall (left end), runs up between the left halo piece and
rail-left and enters the strip at the top-left corner gap, where the strip's data and power start.

## Connections

Wire: 1.5 mm² stranded (450/750 V) for the 24 V feed and the 5 V runs to the panels and Pi,
0.75 mm² or more for the 24 V board inputs, 0.14–0.25 mm² for signals. Join wires with WAGO 221
lever connectors (strip 11 mm).

### 24 V input

| From | To | Note |
|---|---|---|
| Two meter-verified +24 V cups | joined in a WAGO | Mean Well R7B plug drawing: 1 and 4 |
| Two meter-verified return cups | joined in a WAGO | Mean Well R7B plug drawing: 2 and 3. Return is tied to mains earth in the brick (Class I). |
| +24 V | 7.5 A blade fuse | inline holder under the plywood, bottom-left |
| fuse | WAGO **+24 V feed** (221-413) | ports: fuse in, jumper to the 5-way, board 5 VIN+ |
| jumper | WAGO **+24 V** (221-415) | ports: jumper in, boards 1–4 VIN+ |
| return | WAGO **24 V return feed** (221-413) → jumper → WAGO **24 V return** (221-415) | same pattern, board VIN− |

The [Mean Well R7B plug drawing](https://www.meanwell.com/Upload/PDF/GST160A/GST160A-SPEC.PDF#page=3)
and the [Kycon socket drawing](https://www.kycon.com/Pub_Eng_Draw/KPJX-PM-4S-S.pdf) number the
pins differently. **Meter-check all four cups on the actual mated socket before joining any
wires**: each positive cup reads about +24 V against each return cup. Unplug the brick before
soldering or changing connections.

Socket: solder one 0.75 mm² wire per cup (≈3.4 A each at the brick's full 6.7 A) with heat-shrink
over every cup before mounting it in the pod. Two M3 × 20 pan heads hold it through the flange
holes (opened to 3.5 mm) and the pod into M3 nuts on the inside. Screws cut into the plastic alone
broke out on the first build. Leave the two shield tabs free.

### Panels

| From | To |
|---|---|
| Board 1–4 OUT+ | VCC (red) of that panel's power cable |
| Board 1–4 OUT− | GND (black) of that panel's power cable |

With rear arrows up and right the replacement panel’s populated header reads VCC, VCC, GND, GND from top to bottom (photo 53678). Confirm the harness by continuity.

Which board sits where: `BOARDS` in `../oak-panel/v08.py`. Three boards (top-right panel, top-left
panel, Pi/halo) are stacked in the top-right quadrant, one board sits in each bottom quadrant.

### Pi and Electrodragon

| From | To | Note |
|---|---|---|
| Board 5 OUT+ | WAGO **5 V Pi/halo** (221-413) | ports: board in, Electrodragon VIN, halo fuse |
| Board 5 OUT− | WAGO **GND Pi/halo** (221-413) | ports: board in, Electrodragon GND, halo GND |
| WAGO 5 V Pi/halo | Electrodragon **VIN** screw terminal | max 5.5 V; the board gives 5.2–5.3 V |
| WAGO GND Pi/halo | Electrodragon **GND** screw terminal | use a separate verified HAT ground contact for Pro Micro GND |

- VIN feeds the Pi's 5 V rail past its micro-USB input protection, so the adapter limit alone
  cannot establish a safe Pi voltage. Raspberry Pi specifies a 5.1 V supply. Confirm the
  actual rail voltage and limits before connecting the Pi.
- Don't power the Pi from USB at the same time.

### Halo

The [MPC1119 map](https://w2.electrodragon.com/Board-dat/MPC/MPC1119-DAT/MPC1119-DAT.md) notes an IO12/IO14 misprint. Verify continuity to pin 8 with power off.

Controller: **Pro Micro (ATmega32U4, 5 V, 16 MHz)**, firmware in `firmware/halo-pro-micro/`. The
Pi's 3.3 V UART TX goes straight into the Pro Micro's RXI through a series resistor; the Pro
Micro drives the strip from its 5 V pin 6.

| From | To | Note |
|---|---|---|
| Electrodragon **IO14** (Pi GPIO14, header pin 8) | 730 Ω → Pro Micro **RXI** (pin 0, `Serial1`) | 3.3 V UART TX; leave the Pro Micro TX pin unconnected |
| Electrodragon **GND** | Pro Micro **GND** | common signal reference |
| Halo +5 V (after the 3 A fuse, 0.75 mm²) | strip +5 V; Pro Micro RAW from the same strip input pad (decided 2026-12-12) | unplug the RAW wire before connecting USB to flash. RAW at 5.2 V is below SparkFun's 6 V spec; it worked on the bench (2026-11-23), the Pro Micro then runs at about 4.9 V |
| Pro Micro **pin 6** | 330 Ω → strip **DIN** | 5 V data |
| — | 1000 µF / ≥ 10 V electrolytic across strip +5 V/GND at the strip input | absorbs the switch-on surge; solder it at the strip's feed pads in the halo corner gap and tape it to the plywood |

The WS2812 libraries turn interrupts off while sending (≈1.2 ms for 40 LEDs), so UART bytes
arriving then are lost. The firmware only updates the LEDs after a complete, checksummed frame,
and the Pi sends short frames at 15 Hz, so sending and receiving don't overlap.

Strip: four 10-LED segments (one per edge, uncut across the centre joint) facing the wall in the halo channels,
daisy-chained into one data loop, power fed at the start.

## Grounds

The 24→5 V boards are expected to be non-isolated (IN− = OUT−; check continuity with a meter).
Either way all grounds end up joined, because the HUB75 ribbons tie panel GND to the
Electrodragon and Pi GND. That is intended.

## Layout in the back

All power parts sit on the inside of the plywood (19 mm room above the panels), positions and
clearances in `../oak-panel/v08.py` and the drill plan:

- **Boards**: on 2 mm foam tape with two cable ties each, 20 mm free at each terminal end.
- **WAGOs**: the 24 V pairs (221-413 feed + 221-415) bottom right, the 5 V / GND split for the
  Pi and halo next to board 5 in the top-right quadrant. The levers open only with the sheet off
  the panels, so wire everything while the plywood lies free.
- **Fuse holders**: on their sides, 7.5 A bottom left, 3 A above the pod window (top left).
  Check that the caps open with the holders tied down.
- **Pi pod**: Pi upside down from the roof, Pro Micro beside it, DC socket in the pod wall.
- Anchor every cable within about 5 cm of each connection.

## Pi setup (halo)

- `/boot/firmware/config.txt`: `enable_uart=1` (TX on GPIO14). Remove `console=serial0,115200`
  from `cmdline.txt`.
- GPIO15 (UART RX) is the panels' E address line. The daemon turns the mini UART's receiver off
  and only holds the UART while the halo is on. Check that all 64 rows still show.
- Settings: Integrations page in the web UI, or `GET/POST /halo`. Details: `docs/HALO.md`.

## First power-up

Support the back open until step 6. Retain the HAT and relieve ribbon strain. Verify branch protection before connection. Never change wiring under power.

1. Brick → jack only: meter +24 V at both WAGO pairs, correct polarity.
2. With power off between changes, add boards one at a time. Verify polarity and voltage against each load’s input limits before attaching it.
3. Connect the Electrodragon and Pi to board 5.
4. Power down, connect all panel supplies and ribbons, and verify all four supplies before driving HUB75. Run a dim scene, then a bright one.
5. Add the halo and Pro Micro last, only once the [RAW input limits](https://learn.sparkfun.com/tutorials/pro-micro--fio-v3-hookup-guide/hardware-overview-pro-micro) are satisfied. Disconnect power, check all levers closed and tug-test before lowering the sheet.
6. Soak with the back closed and the display about 30 mm off a wall (or on its bumpers against a
   board): full white until the board temperatures stop rising, at least 30 minutes. Record the
   hottest board's temperature and the 5 V at a panel and at the Electrodragon. Do it at the
   workshop before carrying the display home.

## Troubleshooting

- **One panel group shows garbage or dim red**: its converter has no input or output (check its WAGO wires and the 7.5 A fuse). The Pi keeps driving
  the HUB75 data lines, and the unpowered panels then feed themselves through them, which
  stresses the adapter's buffers. Switch off and check the fuse before running it longer.
- **Rows missing or repeated after enabling the halo**: the E address line (GPIO15) is
  disturbed; check the UART setup above.

## Parts

v0.8: Mean Well GST160A24-R7B, Kycon KPJX-PM-4S-S, 5 × Hailege H-1-1543 24→5.2 V 5 A (6 with a
spare), 2 × TRU Components 1587493 inline blade fuse holders with 7.5 A and 3 A blade fuses,
1000 µF 35 V capacitor (halo), WAGO 221-415 (5-way) × 2 and 221-413 (3-way) × 4 plus the two
that join the socket leads, 2 × 16-pin HUB75 ribbon 30 cm (Pi to the two left panels; the CAD
estimates 163 and 127 mm straight runs, so the 15 cm jumpers that came with the panels are too
short).

Already owned: Raspberry Pi 3B, four panels, Electrodragon MPC1119, 15 cm HUB75 jumpers, panel power
cables, 1.5 mm² wire, Pro Micro 5 V, WS2812B strip (30/m, 5 m), resistors, heat-shrink, cable
ties, IEC C13 mains cord. From the bench build: 2 × Weishuo Y2-T2405 (24→5 V 20 A) and an
LM2596 HW-411, not used in v0.8.

Screws, washers and wood: see [`../oak-panel/`](../oak-panel/README.md) and #170.
