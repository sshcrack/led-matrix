#pragma once
// Everything the halo firmware decides, without any hardware access, so
// tests/halo_smoke.cpp runs the same code on a PC.
#include <stddef.h>
#include <stdint.h>

#include "shared/matrix/halo/protocol.h"

namespace Halo {

constexpr uint8_t kFirmwareVersion = 2;

/// Scales a strip buffer down when its estimated current (ma_per_led at full
/// white) exceeds the limit. The channel order does not matter.
inline void apply_current_cap(uint8_t* bytes, uint16_t n, uint32_t max_ma, uint32_t ma_per_led)
{
    uint32_t sum = 0;
    for (uint16_t i = 0; i < n; ++i) sum += bytes[i];
    const uint32_t ma = sum * ma_per_led / (3UL * 255UL);
    if (ma <= max_ma)
        return;
    const uint32_t scale = max_ma * 256UL / (ma + 1);  // one division, rounded down
    for (uint16_t i = 0; i < n; ++i) bytes[i] = uint8_t((bytes[i] * scale) >> 8);
}

class Engine {
public:
    Engine(uint8_t leds, uint8_t max_leds, uint16_t max_ma) : led_count(leds), max_leds_(max_leds), hard_max_ma_(max_ma), max_ma_(max_ma) {}

    uint8_t led_count;

    bool have_frame() const { return have_frame_; }
    uint16_t max_ma() const { return max_ma_; }
    uint8_t order() const { return order_; }
    bool status_active(uint32_t now) const { return status_ && now - status_since_ < kStatusMs; }

    /// Applies a message. Returns how long (ms) the line stays quiet after it.
    uint8_t accept(const Frame& f, uint32_t now)
    {
        if (f.type == kConfig) {
            failsafe_ms_ = uint16_t(f.failsafe < 5 ? 5 : f.failsafe) * 100;
            const uint16_t ma = uint16_t(f.max_current) * 100;
            max_ma_ = ma < hard_max_ma_ ? ma : hard_max_ma_;
            order_ = f.order;
            dirty_ = true;
            return 0;
        }
        if (f.type == kStatus) {
            status_ = true;
            status_since_ = now;
            return 0;
        }
        if (f.type != kColors)
            return 0;

        const uint8_t leds = f.led_count > max_leds_ ? max_leds_ : f.led_count;
        if (leds != led_count)
            dirty_ = true;
        led_count = leds;
        if (f.zones != colors_)
            remap(f.zones);
        for (uint8_t i = 0; i < 3 * f.zones; ++i) {
            const uint16_t v = f.rgb[i];
            // both reach 65535 at 255
            target_[i] = f.format == kSquareRoot ? uint16_t(v * v + 2 * v) : uint16_t(v * 257);
        }
        target_brightness_ = uint16_t(f.brightness * 257U);
        // Version 1 has no fade time: about one frame, the Pi smooths too.
        fade_ms_ = f.version == kVersion ? 60 : uint16_t(f.fade) * 10;
        if (!have_frame_) {
            // after power-up fade in from black, not from a wrong colour
            for (uint8_t i = 0; i < 3 * f.zones; ++i) current_[i] = target_[i];
        }
        last_tick_ = now;  // the fade starts now, not at the last strip update
        if (fade_ms_ == 0)
            finish_fade();
        have_frame_ = true;
        last_frame_ = now;
        // Version 1 senders pause about 60 ms between frames.
        return f.version == kVersion ? 45 : f.quiet;
    }

    /// Advances the fade. True when the strip needs an update. `last` marks the last
    /// update before the next frame: a fade that is nearly over then ends, so that
    /// frame after frame no rest of an old colour stays behind.
    bool tick(uint32_t now, bool last = false)
    {
        const uint32_t dt = now - last_tick_;
        last_tick_ = now;
        if (have_frame_ && target_brightness_ != 0 && now - last_frame_ > failsafe_ms_) {
            target_brightness_ = 0;
            fade_ms_ = 500;
        }
        bool update = dirty_;
        dirty_ = false;
        if (status_) {
            status_ = status_active(now);
            update = true;  // also once after it ends, to restore the picture
        }
        if (fade_ms_ == 0)
            return update;
        if (dt >= fade_ms_ || (last && fade_ms_ - dt <= kCatchUpMs)) {
            finish_fade();
            dirty_ = false;
            return true;
        }
        const int32_t share = int32_t(dt * 4096UL / fade_ms_);
        for (uint8_t i = 0; i < 3 * colors_; ++i) current_[i] = toward(current_[i], target_[i], share);
        brightness_ = toward(brightness_, target_brightness_, share);
        fade_ms_ -= uint16_t(dt);
        return true;
    }

    /// Calls set(led, r, g, b) for every LED. The part of a level the strip's 8 bits
    /// cannot show carries over to the next LED, so dim colours keep their average
    /// hue and brightness on the wall without flickering.
    template <class Set>
    void render(Set&& set) const
    {
        const uint32_t step = ((uint32_t(colors_) << 16) + led_count / 2) / led_count;
        uint32_t pos = 128;  // rounds the 8-bit blend factor below
        uint16_t carry[3] = {128, 128, 128};
        for (uint8_t i = 0; i < led_count; ++i, pos += step) {
            const uint8_t a = uint8_t(pos >> 16), b = uint8_t(a + 1) == colors_ ? 0 : uint8_t(a + 1);
            const uint16_t f = uint8_t(pos >> 8);
            uint8_t out[3];
            for (uint8_t c = 0; c < 3; ++c) {
                uint16_t v = current_[3 * a + c];
                if (f != 0)
                    v = uint16_t((uint32_t(v) * (256 - f) + uint32_t(current_[3 * b + c]) * f) >> 8);
                uint16_t level = uint16_t((uint32_t(v) * brightness_) >> 16);
                level = uint16_t(level - (level >> 8));  // 255.0 in 8.8 at the top
                const uint32_t sum = uint32_t(level) + carry[c];
                const uint16_t whole = uint16_t(sum >> 8);
                out[c] = whole > 255 ? 255 : uint8_t(whole);
                carry[c] = level == 0 ? 128 : uint16_t(sum & 0xFF);  // black stays black
            }
            set(i, out[0], out[1], out[2]);
        }
    }

    /// Status picture: one green LED per firmware version, a gap, then one blue LED
    /// for an error-free link or 1..8 red ones (1, 2-3, 4-7, ... 128 and more errors).
    template <class Set>
    void render_status(uint16_t errors, Set&& set) const
    {
        uint8_t red = 0;
        for (uint16_t e = errors; e != 0 && red < 8; e >>= 1) ++red;
        const uint8_t link = kFirmwareVersion + 1;
        for (uint8_t i = 0; i < led_count; ++i) {
            const bool is_red = i >= link && i < link + red;
            set(i, uint8_t(is_red ? 40 : 0), uint8_t(i < kFirmwareVersion ? 40 : 0), uint8_t(red == 0 && i == link ? 40 : 0));
        }
    }

private:
    static constexpr uint32_t kStatusMs = 10000;
    static constexpr uint32_t kCatchUpMs = 50;

    static uint16_t toward(uint16_t from, uint16_t to, int32_t share)
    {
        return uint16_t(from + (((int32_t(to) - int32_t(from)) * share) >> 12));
    }

    void finish_fade()
    {
        for (uint8_t i = 0; i < 3 * colors_; ++i) current_[i] = target_[i];
        brightness_ = target_brightness_;
        fade_ms_ = 0;
        dirty_ = true;
    }

    /// Changes the number of colours and keeps the picture (nearest neighbour, in place).
    void remap(uint8_t next)
    {
        if (next > colors_)
            for (uint8_t i = next; i-- > 0;) copy_color(i, uint8_t(uint16_t(i) * colors_ / next));
        else
            for (uint8_t i = 0; i < next; ++i) copy_color(i, uint8_t(uint16_t(i) * colors_ / next));
        colors_ = next;
    }
    void copy_color(uint8_t to, uint8_t from)
    {
        for (uint8_t c = 0; c < 3; ++c) current_[3 * to + c] = current_[3 * from + c];
    }

    // Linear light, 16 bits per channel.
    uint16_t current_[3 * kMaxColors] = {};
    uint16_t target_[3 * kMaxColors] = {};
    uint16_t brightness_ = 0, target_brightness_ = 0;
    uint16_t fade_ms_ = 0;
    uint8_t colors_ = 1;
    uint8_t max_leds_;
    uint8_t order_ = 0;
    uint16_t hard_max_ma_, max_ma_;
    uint16_t failsafe_ms_ = 3000;
    uint32_t last_frame_ = 0, last_tick_ = 0, status_since_ = 0;
    bool have_frame_ = false, status_ = false, dirty_ = false;
};

}  // namespace Halo
