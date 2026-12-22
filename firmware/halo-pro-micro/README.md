# Halo firmware (Pro Micro)

Drives the rear WS2812B halo strip from colour frames the Raspberry Pi daemon sends over a
one-way UART. Wiring: `hardware/wiring/README.md` ("Halo"). Protocol and Pi setup:
`docs/HALO.md`.

- Board: Pro Micro, ATmega32U4, 5 V / 16 MHz (PlatformIO board `sparkfun_promicro16`).
- `Serial1` (RXI, pin 0) receives, pin 6 drives the strip through 330 Ω. TX is not connected.
- Library: Adafruit NeoPixel 1.12.3, platform `atmelavr` 5.0.0 (both pinned in `platformio.ini`).
- The frame parser is `shared/matrix/include/shared/matrix/halo/protocol.h`, the same header the
  daemon encodes with.

## Build and flash

```bash
pip install platformio==6.2.0 # once; the version CI uses
cd firmware/halo-pro-micro
pio run                       # build (RAM ~1.35 kB of 2.5 kB plus 3 bytes per LED, flash ~11.5 kB)
pio run -t upload             # flash over USB
python3 check.py              # ask the board for its version and test both protocols
```

**Unplug the RAW 5 V wire from the Pro Micro before connecting USB**, so the USB port and the
halo supply never feed each other. Reconnect RAW after unplugging USB. If the upload cannot find
the port, double-tap the reset pad (bootloader window is about 8 s) and run the upload again.

After flashing firmware 2, set **Halo firmware** to version 2 in the web UI's halo setup
(`"protocol": 2`). Until then the Pi sends version 1 frames, which firmware 2 also accepts.

Build flags (in `platformio.ini`): `HALO_LED_PIN`, `HALO_DEFAULT_LEDS` (before the first frame),
`HALO_MAX_LEDS` (200), `HALO_MAX_MILLIAMPS` (hard cap, 2500), `HALO_MA_PER_LED` (60). The LED count
in use comes from each frame (the daemon setting `led_count`), up to `HALO_MAX_LEDS`.

## Behaviour

- `src/engine.h` holds all decisions without hardware access; `tests/halo_smoke.cpp` runs it on a PC.
- Dark until the first valid frame. Boot noise, partial frames and bad checksums are ignored.
- Version 2 frames carry 1 to 60 colours. Up to 60 LEDs each get their own; longer strips blend between
  them. The frame sets the fade time. Version 1 frames fade over 60 ms.
- Colours are computed with 16 bits. What the strip's 8 bits cannot show carries over to the next LED,
  so dim colours keep their average hue without flickering.
- Estimated current (60 mA per LED at full white) is capped at 2.5 A by scaling all channels, no
  matter what the Pi sends. A config message can lower the limit, not raise it.
- No valid frame for 3 s (daemon stopped or crashed): fades to off.
- A hung sketch is reset by the watchdog after 1 s. The strip goes dark until the next valid frame.
  The watchdog is not fed while a USB upload is pending, so `pio run -t upload` can still reset the board.
- A status message shows green LEDs for the firmware version, a gap, then one blue LED for an error-free
  link or 1 to 8 red ones (1, 2–3, 4–7, … errors since power-on), for 10 s. Over USB it also replies in text.
- `show()` turns interrupts off (~30 µs per LED, ~1.2 ms for 40) and UART bytes arriving then are lost.
  Each version 2 frame states how long the sender stays quiet; the strip is only updated in that time
  (about 4 times per frame with 40 LEDs, 1 to 2 times with 200) or once the line has been silent for 150 ms.
