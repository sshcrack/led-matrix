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
pio run                       # build (RAM ~1.6 kB of 2.5 kB, flash ~8.8 kB)
pio run -t upload             # flash over USB
```

**Unplug the RAW 5 V wire from the Pro Micro before connecting USB**, so the USB port and the
halo supply never feed each other. Reconnect RAW after unplugging USB. If the upload cannot find
the port, double-tap the reset pad (bootloader window is about 8 s) and run the upload again.

Build flags (in `platformio.ini`): `HALO_LED_PIN`, `HALO_DEFAULT_LEDS` (before the first frame),
`HALO_MAX_LEDS` (buffer size, 120), `HALO_MAX_MILLIAMPS` (hard cap, 2500),
`HALO_MA_PER_LED` (60), `HALO_FAILSAFE_MS` (3000). The LED count in use comes from each frame
(the daemon setting `led_count`), up to `HALO_MAX_LEDS`.

## Behaviour

- Dark until the first valid frame. Boot noise, partial frames and bad checksums are ignored.
- Colours and brightness move a quarter of the way towards the latest frame with every frame
  (about 0.25 s at the Pi's ~15 frames/s), so changes look soft.
- Estimated current (60 mA per LED at full white) is capped at 2.5 A by scaling all channels, no
  matter what the Pi sends.
- No valid frame for 3 s (daemon stopped or crashed): fades to off.
- A hung sketch is reset by the watchdog after 1 s. The strip goes dark until the next valid frame.
  The watchdog is not fed while a USB upload is pending, so `pio run -t upload` can still reset the board.
- `show()` turns interrupts off (~30 µs per LED, ~1.2 ms for 40) and UART bytes arriving then are
  lost. The strip is therefore updated right after each valid frame, in the ~60 ms quiet gap before
  the next one (the Pi sends one frame every ~66 ms, ~5 ms on the wire). Only when the line has been
  silent for 150 ms does the firmware tick on its own (50 Hz), to run the failsafe fade.
- The strip object is sized to the LED count in the frames, so `show()` never clocks out unused
  pixels; when the count shrinks, the dropped LEDs are blanked once.
