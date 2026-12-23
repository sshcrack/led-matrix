#pragma once

#include <nlohmann/json.hpp>
#include <string>

#include "shared/matrix/halo/sampler.h"

namespace Halo {

/// Persisted in config.json under "halo".
struct Settings {
    /// Off by default: machines without the Pro Micro are untouched.
    bool enabled = false;
    /// "fixed" (one colour) or "match" (follow the display's edge colours).
    std::string mode = "match";
    /// Halo brightness 0..100 %, independent of the matrix brightness.
    int brightness = 50;
    /// Lifts dark display colours in "match" mode, 0..100 (0 = as dark as the panel).
    int boost = 50;
    /// "match" mode: scenes may add light beyond the display's edge colours (halo/layer.h).
    bool scene_lights = true;
    /// Colour of the "fixed" mode, "#rrggbb".
    std::string color = "#ffb070";
    /// LEDs on the strip (sent to the firmware, 1..200).
    int led_count = 40;
    /// Protocol version the Pro Micro understands. 2 needs firmware 2; older firmware
    /// ignores such frames and stays dark, so 1 is the default.
    int protocol = 1;
    /// Serial device wired to the Pro Micro (is_allowed_device()).
    std::string device = "/dev/serial0";
    /// Shift the colours clockwise by this many eighths of the loop (0..7), and/or
    /// reverse their direction, to fit where the strip starts and which way it
    /// runs. 0 is the middle of the left half of the top edge, seen from the front.
    int rotation = 0;
    bool reverse = false;
    /// Start another sixteenth of the loop further along the strip.
    bool start_between_zones = false;
    /// Clockwise slot of physical LED zero, from the upper-left corner.
    /// -1 keeps the legacy zone alignment.
    int first_led = -1;
    /// Samples per row in each edge zone, and inner row depth in display pixels.
    int sample_columns = kDefaultSampleColumns;
    int sample_depth = kDefaultSampleDepth;

    /// Clamps numbers and replaces unknown mode/colour with the defaults.
    void sanitize();
    /// Strict check used by the REST route: empty when valid, else the reason.
    [[nodiscard]] std::string validate() const;
};

/// True for serial device names the daemon may open: /dev/serial<N>, /dev/ttyAMA<N>,
/// /dev/ttyS<N>, /dev/ttyUSB<N>, /dev/ttyACM<N> and /dev/pts/<N> (tests). The device is
/// opened as root before the privilege drop, so it must never name an arbitrary file.
bool is_allowed_device(const std::string& path);

/// Parses "#rrggbb" (case-insensitive). False when malformed.
bool parse_color(const std::string& text, unsigned char& r, unsigned char& g, unsigned char& b);

void to_json(nlohmann::json& j, const Settings& s);
/// Lenient: missing or wrongly typed keys keep their defaults; the result is
/// sanitized.
void from_json(const nlohmann::json& j, Settings& s);

}  // namespace Halo
