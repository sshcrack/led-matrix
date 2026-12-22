// Rear halo light: WS2812B strip on pin 6, messages from the Pi on Serial1
// (RXI, 115200 8N1) or from a PC on the USB port. See README.md, the protocol
// header and engine.h (fades, colours, status picture).
//
// - Only complete messages with a valid checksum change anything.
// - show() disables interrupts (~30 us per LED, ~1.2 ms for 40) and UART bytes
//   arriving meanwhile are lost. So the strip is only updated while the sender
//   has promised silence after a frame, or once the line has gone silent.
// - The total current estimate is capped regardless of what the Pi sends.
// - No valid frame for a while (3 s by default): fade to off.
// - A hung sketch is reset by the watchdog after 1 s; setup() then blanks the strip.
#include <Adafruit_NeoPixel.h>
#include <Arduino.h>
#include <avr/wdt.h>

#include "engine.h"

#ifndef HALO_LED_PIN
#define HALO_LED_PIN 6
#endif
#ifndef HALO_DEFAULT_LEDS
#define HALO_DEFAULT_LEDS 40
#endif
#ifndef HALO_MAX_LEDS
#define HALO_MAX_LEDS 200
#endif
#ifndef HALO_MAX_MILLIAMPS
#define HALO_MAX_MILLIAMPS 2500UL
#endif
#ifndef HALO_MA_PER_LED
#define HALO_MA_PER_LED 60UL  // one WS2812B at full white
#endif

static const uint8_t kTickMs = 8;                // strip updates while the line is quiet
static const unsigned long kSilentMs = 150;      // line silent this long: frames have stopped
static const unsigned long kBrokenFrameMs = 20;  // pause inside a frame: the rest is not coming
static const unsigned long kRefreshMs = 500;     // re-send an unchanged picture now and then

static Adafruit_NeoPixel strip(HALO_DEFAULT_LEDS, HALO_LED_PIN, NEO_GRB + NEO_KHZ800);
static Halo::Parser parser;
static Halo::Engine engine(HALO_DEFAULT_LEDS, HALO_MAX_LEDS, HALO_MAX_MILLIAMPS);

static unsigned long last_byte_ms = 0, last_tick_ms = 0, last_show_ms = 0, quiet_until_ms = 0;
static uint8_t strip_order = 0;
static uint32_t frames = 0;
static uint16_t render_us = 0;
static uint8_t update_ms = 5;  // duration of the last strip update

// Answers a status request on USB, the only connection that can reply.
static void print_status()
{
    Serial.print(F("halo firmware "));
    Serial.print(Halo::kFirmwareVersion);
    Serial.print(F(" leds "));
    Serial.print(engine.led_count);
    Serial.print(F(" max_ma "));
    Serial.print(engine.max_ma());
    Serial.print(F(" frames "));
    Serial.print(frames);
    Serial.print(F(" errors "));
    Serial.print(parser.errors());
    Serial.print(F(" render_us "));
    Serial.println(render_us);
}

static void receive(Stream& port, bool usb)
{
    while (port.available() > 0) {
        last_byte_ms = millis();
        if (!parser.feed((uint8_t)port.read()))
            continue;
        const Halo::Frame& f = parser.frame;
        const uint8_t quiet = engine.accept(f, last_byte_ms);
        quiet_until_ms = last_byte_ms + quiet;
        if (f.type == Halo::kColors)
            ++frames;
        else if (f.type == Halo::kStatus && usb)
            print_status();
    }
}

static void update_strip(bool status)
{
    const uint8_t n = engine.led_count;
    if (strip.numPixels() != n) {
        // Shorter strip: blank the LEDs that drop out once, then resize.
        strip.clear();
        strip.show();
        strip.updateLength(n);
    }
    if (strip_order != engine.order()) {
        strip_order = engine.order();
        strip.updateType((strip_order == 1 ? NEO_RGB : NEO_GRB) + NEO_KHZ800);
    }
    const unsigned long start = micros();
    const auto set = [](uint8_t i, uint8_t r, uint8_t g, uint8_t b) { strip.setPixelColor(i, r, g, b); };
    if (status)
        engine.render_status(parser.errors(), set);
    else
        engine.render(set);
    Halo::apply_current_cap(strip.getPixels(), 3u * n, engine.max_ma(), HALO_MA_PER_LED);
    render_us = (uint16_t)(micros() - start);
    const uint8_t show_ms = (n * 30UL) / 1000 + 1;
    update_ms = render_us / 1000 + 1 + show_ms;
    strip.show();
    // millis() stands still during show(): end the quiet time earlier instead.
    quiet_until_ms -= show_ms;
    last_show_ms = millis();
}

// The Arduino core starts a USB upload by shortening the watchdog to 120 ms and
// letting it expire. Feeding it then would block the reset into the bootloader,
// so only feed it while it still has the timeout set in setup().
static void feed_watchdog()
{
    const uint8_t prescaler = _BV(WDP3) | _BV(WDP2) | _BV(WDP1) | _BV(WDP0);
    if ((WDTCSR & prescaler) == (_BV(WDP2) | _BV(WDP1)))  // WDTO_1S
        wdt_reset();
}

void setup()
{
    // After a watchdog reset the watchdog stays on until WDRF is cleared.
    MCUSR &= ~_BV(WDRF);
    wdt_disable();
    strip.begin();
    strip.clear();
    strip.show();
    Serial.begin(115200);
    Serial1.begin(Halo::kBaud);
    wdt_enable(WDTO_1S);
}

void loop()
{
    feed_watchdog();
    receive(Serial1, false);
    receive(Serial, true);

    const unsigned long now = millis();
    if (parser.pending() > 0) {
        if (now - last_byte_ms < kBrokenFrameMs)
            return;
        parser.reset();
    }
    const bool status = engine.status_active(now);
    if (!engine.have_frame() && !status && last_show_ms == 0)
        return;  // stay dark until the first valid message
    const bool quiet = (long)(quiet_until_ms - now) > update_ms;
    if ((!quiet && now - last_byte_ms < kSilentMs) || now - last_tick_ms < kTickMs)
        return;
    last_tick_ms = now;
    const bool last = quiet && (long)(quiet_until_ms - now) <= 2 * update_ms + kTickMs;
    if (engine.tick(now, last) || now - last_show_ms >= kRefreshMs)
        update_strip(status);
}
