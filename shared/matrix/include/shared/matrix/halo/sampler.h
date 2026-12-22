#pragma once
// Edge colour sampling and smoothing for the halo's "match" mode. Header-only
// and free of hardware types so it is unit-testable.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace Halo {

constexpr int kEdgeZones = 16;  // four per edge, the most one protocol frame carries
constexpr int kZonesPerEdge = kEdgeZones / 4;
constexpr int kDefaultSampleColumns = 8;
constexpr int kMaxSampleColumns = 16;
constexpr int kOuterSampleDepth = 2;
constexpr int kDefaultSampleDepth = 6;
constexpr int kMaxSampleDepth = 24;

struct Rgb {
    std::uint8_t r = 0, g = 0, b = 0;
    bool operator==(const Rgb&) const = default;
};
using Zones = std::array<Rgb, kEdgeZones>;

// Keep coverage separate from hue. A white glint should not bleach a coloured
// background, and a single bright pixel should not light the entire zone.
struct EdgeColour {
    int r = 0, g = 0, b = 0, energy = 0, count = 0;
    int low = 255, high = 0;

    void add(Rgb c)
    {
        const int hi = std::max({c.r, c.g, c.b});
        const int chroma = hi - std::min({c.r, c.g, c.b});
        // Rec.709 luma proxy on the display's encoded RGB values. Retain some
        // peak contribution so saturated blue is not penalised as strongly.
        const int luma = (54 * c.r + 183 * c.g + 19 * c.b + 128) >> 8;
        low = std::min(low, chroma);
        high = std::max(high, chroma);
        const int weight = 64 + chroma;
        r += c.r * weight;
        g += c.g * weight;
        b += c.b * weight;
        energy += 3 * hi + luma;
        ++count;
    }

    Rgb result() const
    {
        const int peak = std::max({r, g, b});
        if (!peak)
            return {};
        const int luma = (54 * r + 183 * g + 19 * b + 128) >> 8;
        const float scale = std::min(255.f / peak, float(energy) / (count * (3 * peak + luma)));
        // Restore some chroma only for mixed samples. Leave flat fills and
        // greys alone, and never raise the peak above its coverage budget.
        const float stretch = 1.f + 0.32f * std::min(1.f, (high - low) / 96.f);
        auto channel = [=](int c) {
            return static_cast<std::uint8_t>(std::clamp((peak - (peak - c) * stretch) * scale + 0.5f, 0.f, 255.f));
        };
        return {channel(r), channel(g), channel(b)};
    }
};

/// Samples a sparse set of pixels along the display edge and returns the representative
/// colour of each of the 16 zones, clockwise from the top-left corner, seen from
/// the front: four per edge, top, right, bottom, left. Per zone it reads `along`
/// x 2 pixels (two rows inside the edge, middle 75 % of the zone), 16 by default,
/// i.e. 256 reads per call. `get(x, y)` returns an Rgb.
template <class GetPixel>
Zones sample_zones(int width, int height, GetPixel&& get, int along = kDefaultSampleColumns, int inner_depth = kDefaultSampleDepth)
{
    Zones zones{};
    if (width < 4 || height < 4 || along < 1)
        return zones;
    along = std::min(along, kMaxSampleColumns);
    const int depth_a = std::min(kOuterSampleDepth, width / 2 - 1), depth_b = std::min(inner_depth, width / 2 - 1);
    const int depth_h_a = std::min(kOuterSampleDepth, height / 2 - 1), depth_h_b = std::min(inner_depth, height / 2 - 1);

    for (int zone = 0; zone < kEdgeZones; ++zone) {
        const int edge = zone / kZonesPerEdge;  // 0 top, 1 right, 2 bottom, 3 left
        const int part = zone % kZonesPerEdge;  // in clockwise direction
        const int span = (edge % 2 == 0) ? width : height;
        const int part_len = span / kZonesPerEdge;
        EdgeColour colour;
        for (int i = 0; i < along; ++i) {
            // centre of the i-th of `along` equal slices of the middle 75 % of
            // this zone, so neighbours stay distinct
            const int offset = part_len / 8 + (2 * i + 1) * (3 * part_len / 4) / (2 * along);
            const int along_pos = part * part_len + offset;  // clockwise distance from the edge start
            for (int d = 0; d < 2; ++d) {
                int x = 0, y = 0;
                switch (edge) {
                    case 0:
                        x = along_pos;
                        y = d ? depth_h_b : depth_h_a;
                        break;
                    case 1:
                        x = width - 1 - (d ? depth_b : depth_a);
                        y = along_pos;
                        break;
                    case 2:
                        x = width - 1 - along_pos;
                        y = height - 1 - (d ? depth_h_b : depth_h_a);
                        break;
                    default:
                        x = d ? depth_b : depth_a;
                        y = height - 1 - along_pos;
                        break;
                }
                colour.add(get(x, y));
            }
        }
        zones[zone] = colour.result();
    }
    return zones;
}

/// Linear light, 0..1 per channel.
struct Light {
    float r = 0, g = 0, b = 0;
};

/// Converts a display colour to the light the WS2812B strip must emit. The panel
/// library applies a CIE1931 curve to its RGB values, the strip is linear, so
/// unconverted colours look washed out and dark scenes far too bright.
/// `boost` (0..100) lifts dark colours without changing their hue: 0 is the
/// panel's own light, higher values compress the brightness range.
inline Light to_light(Rgb c, int boost = 0)
{
    const auto cie = [](std::uint8_t v) {
        const float l = v * (100.f / 255.f);
        return l <= 8.f ? l / 902.3f : std::pow((l + 16.f) / 116.f, 3.f);
    };
    Light out{cie(c.r), cie(c.g), cie(c.b)};
    const float peak = std::max({out.r, out.g, out.b});
    if (peak <= 0)
        return {};
    const float gain = std::pow(peak, -0.006f * std::clamp(boost, 0, 100));
    return {out.r * gain, out.g * gain, out.b * gain};
}

/// Where the strip starts on the loop (0..1, clockwise from the top-left corner,
/// seen from the front) and which way it runs.
struct StripLayout {
    float start = 0;
    bool reverse = false;
};

/// Layout for LED 0 at one of `led_count` equal slots.
inline StripLayout layout_from_slot(int first_led, int led_count, bool reverse)
{
    return {float(first_led) / float(led_count), reverse};
}

/// Layout of the older rotation settings, which count in eighths of the loop.
inline StripLayout layout_from_rotation(int rotation, bool reverse, bool start_between_zones)
{
    const float eighths = float(reverse ? 7 + rotation : rotation) + 0.5f;
    return {(eighths + (start_between_zones ? (reverse ? -0.5f : 0.5f) : 0.f)) / 8.f, reverse};
}

/// Colour of the loop at position `index` of `count` evenly spaced ones, counted
/// from LED 0 along the strip. Blends neighbouring zones in linear light.
inline Light loop_light(const std::array<Light, kEdgeZones>& zones, StripLayout layout, int index, int count)
{
    const float along = float(index) / float(count);
    // Zone centres sit half a zone after the corner.
    float pos = (layout.start + (layout.reverse ? -along : along)) * kEdgeZones - 0.5f;
    pos -= std::floor(pos / kEdgeZones) * kEdgeZones;
    const int zone = int(pos) % kEdgeZones;
    const float f = pos - std::floor(pos);
    const Light &a = zones[zone], &b = zones[(zone + 1) % kEdgeZones];
    const auto blend = [f](float x, float y) { return x + (y - x) * f; };
    return {blend(a.r, b.r), blend(a.g, b.g), blend(a.b, b.b)};
}

/// Strip bytes for a light level: linear, or its square root (protocol format 1).
inline Rgb to_bytes(Light light, bool square_root)
{
    const auto byte = [=](float v) {
        v = std::clamp(v, 0.f, 1.f);
        return static_cast<std::uint8_t>((square_root ? std::sqrt(v) : v) * 255.f + 0.5f);
    };
    return {byte(light.r), byte(light.g), byte(light.b)};
}

/// The 16 linear strip colours of a version 1 frame.
inline Zones resample_loop(const std::array<Light, kEdgeZones>& zones, StripLayout layout)
{
    Zones out{};
    for (int i = 0; i < kEdgeZones; ++i) out[i] = to_bytes(loop_light(zones, layout, i, kEdgeZones), false);
    return out;
}

/// Patterns of the setup guide. Each step shows one thing, so markers never mix.
enum class TestStep : std::uint8_t {
    markers,    ///< LED 0, direction and corner together (requests without a step)
    count,      ///< every LED glows, the last one is orange
    start,      ///< only LED 0
    direction,  ///< a light runs along the strip from LED 0
    sides,      ///< one colour per side of the frame
};

/// Side colours of TestStep::sides, clockwise from the top. The web UI draws the same ones.
inline constexpr std::array<Rgb, 4> kSideColors{{{255, 0, 0}, {0, 255, 0}, {0, 0, 255}, {255, 140, 0}}};

/// Colour `index` of `count` evenly spaced ones along a strip of `led_count` LEDs. `first_led`
/// is the slot of LED 0, clockwise from the top-left corner; `tick` moves the running light.
inline Rgb test_color(TestStep step, int index, int count, int led_count, int first_led, bool reverse, unsigned tick)
{
    switch (step) {
        case TestStep::count:
            return index == count - 1 ? Rgb{255, 90, 0} : Rgb{50, 50, 50};
        case TestStep::start:
            return index == 0 ? Rgb{255, 255, 255} : Rgb{};
        case TestStep::direction: {
            constexpr int kLapTicks = 60;  // 4 s
            const float head = float(tick % kLapTicks) * float(count) / kLapTicks;
            float behind = head - float(index);
            if (behind < 0)
                behind += float(count);
            const float glow = std::max(0.f, 1.f - behind / std::max(1.f, float(count) / 6.f));
            const auto v = static_cast<std::uint8_t>(255.f * glow * glow);
            return {v, v, v};
        }
        case TestStep::sides: {
            // Whole numbers, so a colour changes exactly at the corner.
            const int loop = led_count * count;
            const int along = index * led_count;
            const int pos = ((first_led * count + (reverse ? -along : along)) % loop + loop) % loop;
            return kSideColors[4 * pos / loop];
        }
        case TestStep::markers:
            break;
    }
    return {};
}

/// Exponential smoothing towards the latest sample (called once per send tick).
class ZoneSmoother {
public:
    /// Channel change (0..255) treated as a full scene cut.
    static constexpr float kCutDelta = 96.f;
    /// alpha in (0,1]: share of the way to the target per step.
    explicit ZoneSmoother(float alpha = 0.35f, float responsiveness = 0) : alpha_(alpha), responsiveness_(responsiveness) {}

    /// The first call snaps to the target, so a restart does not fade in from black.
    const Zones& step(const Zones& target)
    {
        if (!primed_) {
            for (int i = 0; i < kEdgeZones; ++i) value_[i][0] = target[i].r, value_[i][1] = target[i].g, value_[i][2] = target[i].b;
            primed_ = true;
        }
        else {
            for (int i = 0; i < kEdgeZones; ++i) {
                const float t[3] = {float(target[i].r), float(target[i].g), float(target[i].b)};
                // One coefficient per zone keeps neutral fades neutral. Large cuts
                // settle faster than small fluctuations from neighbouring pixels.
                float delta = 0;
                for (int c = 0; c < 3; ++c) delta = std::max(delta, std::abs(t[c] - value_[i][c]));
                const float rate = alpha_ + responsiveness_ * (1 - alpha_) * std::min(1.f, delta / kCutDelta);
                for (int c = 0; c < 3; ++c) value_[i][c] += (t[c] - value_[i][c]) * rate;
            }
        }
        for (int i = 0; i < kEdgeZones; ++i) out_[i] = {to_byte(value_[i][0]), to_byte(value_[i][1]), to_byte(value_[i][2])};
        return out_;
    }

    void reset() { primed_ = false; }

private:
    static std::uint8_t to_byte(float v) { return static_cast<std::uint8_t>(std::clamp(v + 0.5f, 0.0f, 255.0f)); }
    float alpha_, responsiveness_;
    bool primed_ = false;
    float value_[kEdgeZones][3] = {};
    Zones out_{};
};

}  // namespace Halo
