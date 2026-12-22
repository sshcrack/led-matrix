#pragma once
// Halo layer: light a scene adds behind the display on top of the edge colours of
// "match" mode. Header-only, no allocations, unit-testable without hardware.
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>

#include "shared/matrix/halo/sampler.h"

namespace Halo {

constexpr int kLayerSamples = 64;
/// Most light a layer may add per channel. The user's halo brightness still scales it.
constexpr float kMaxLayerLight = 0.6f;

/// Display colour from 0..1 channels, clamped.
inline Rgb unit_rgb(float r, float g, float b)
{
    const auto byte = [](float v) { return static_cast<std::uint8_t>(std::clamp(v, 0.f, 1.f) * 255.f + 0.5f); };
    return {byte(r), byte(g), byte(b)};
}

/// Point of the picture, 0..1 from its top-left corner.
struct FramePoint {
    float x = 0, y = 0;
};

/// Point on the frame at loop position `position` (clockwise from the top-left corner,
/// seen from the front: 0 top-left, 0.25 top-right, 0.5 bottom-right, 0.75 bottom-left).
inline FramePoint frame_point(float position)
{
    const float p = (position - std::floor(position)) * 4.f;
    const float along = p - std::floor(p);
    switch (static_cast<int>(p) % 4) {
        case 0:
            return {along, 0};
        case 1:
            return {1, along};
        case 2:
            return {1 - along, 1};
        default:
            return {0, 1 - along};
    }
}

/// Loop position where a ray from `from` (inside the picture) in direction (dx, dy) leaves it.
inline float ray_exit(FramePoint from, float dx, float dy)
{
    constexpr float kFar = 1e6f;
    const float tx = dx > 0 ? (1 - from.x) / dx : dx < 0 ? -from.x / dx : kFar;
    const float ty = dy > 0 ? (1 - from.y) / dy : dy < 0 ? -from.y / dy : kFar;
    const float t = std::min(tx, ty);
    const float x = std::clamp(from.x + dx * t, 0.f, 1.f), y = std::clamp(from.y + dy * t, 0.f, 1.f);
    if (tx < ty)
        return dx > 0 ? 0.25f + 0.25f * y : 1.f - 0.25f * y;
    return dy > 0 ? 0.75f - 0.25f * x : 0.25f * x;
}

/// Light around the frame, as linear light at evenly spaced loop positions. Positions are
/// relative to the frame, so a scene never needs to know the strip's length or layout.
/// `color` is a display colour, `level` its brightness 0..1.
class Layer {
public:
    /// The same light all around.
    void glow(Rgb color, float level)
    {
        const Light c = tone(color, level);
        for (auto& s : samples_) add(s, c, 1);
    }

    /// A light at loop position `position`, fading out over `reach` (part of the loop) to each side.
    void light(float position, float reach, Rgb color, float level)
    {
        const Light c = tone(color, level);
        if (reach <= 0)
            return;
        for (int i = 0; i < kLayerSamples; ++i) {
            float d = position_of(i) - position;
            d = std::abs(d - std::round(d));
            add(samples_[i], c, falloff(d / reach));
        }
    }

    /// A light at a point of the picture: the frame nearby catches it, fading out over
    /// `reach` (1 = the picture's width).
    void light_near(FramePoint point, float reach, Rgb color, float level)
    {
        const Light c = tone(color, level);
        if (reach <= 0)
            return;
        for (int i = 0; i < kLayerSamples; ++i) {
            const auto [x, y] = frame_point(position_of(i));
            const float dx = x - point.x, dy = y - point.y;
            add(samples_[i], c, falloff(std::sqrt(dx * dx + dy * dy) / reach));
        }
    }

    void clear() { samples_.fill({}); }
    [[nodiscard]] bool empty() const
    {
        return std::ranges::all_of(samples_, [](const Light& s) { return s.r <= 0 && s.g <= 0 && s.b <= 0; });
    }

    /// Filters every sample by a colour, e.g. the display's night warmth.
    void filter(Light by)
    {
        for (auto& s : samples_) s = {s.r * by.r, s.g * by.g, s.b * by.b};
    }

    /// Cross-fade: `from` at t = 0, this layer at t = 1.
    void fade_from(const Layer& from, float t)
    {
        t = std::clamp(t, 0.f, 1.f);
        for (int i = 0; i < kLayerSamples; ++i) {
            const Light &a = from.samples_[i], &b = samples_[i];
            samples_[i] = {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t};
        }
    }

    /// Light at any loop position, blended between samples.
    [[nodiscard]] Light at(float position) const
    {
        const float p = (position - std::floor(position)) * kLayerSamples;
        const int i = static_cast<int>(p) % kLayerSamples;
        const float f = p - std::floor(p);
        const Light &a = samples_[i], &b = samples_[(i + 1) % kLayerSamples];
        return {a.r + (b.r - a.r) * f, a.g + (b.g - a.g) * f, a.b + (b.b - a.b) * f};
    }

    [[nodiscard]] std::array<Light, kLayerSamples>& samples() { return samples_; }
    [[nodiscard]] const std::array<Light, kLayerSamples>& samples() const { return samples_; }

private:
    static float position_of(int sample) { return static_cast<float>(sample) / kLayerSamples; }
    static float falloff(float d)
    {
        const float k = std::max(0.f, 1 - d * d);
        return k * k;
    }
    static Light tone(Rgb color, float level)
    {
        const Light c = to_light(color);
        const float peak = std::max({c.r, c.g, c.b});
        const float gain = peak > 0 ? std::clamp(level, 0.f, 1.f) / peak : 0.f;
        return {c.r * gain, c.g * gain, c.b * gain};
    }
    static void add(Light& to, Light c, float k) { to = {to.r + c.r * k, to.g + c.g * k, to.b + c.b * k}; }

    std::array<Light, kLayerSamples> samples_{};
};

/// A lighthouse beam after it leaves the picture. `side` is its left/right part (-1..1, as
/// drawn) and `facing` the part towards the viewer. The light runs around the whole frame:
/// beside the lamp's height while the beam crosses the picture, over the top while it points
/// away and along the bottom while it comes towards the room.
inline void paint_beam(Layer& layer, FramePoint lamp, float side, float facing, float reach, Rgb color, float level)
{
    // Squared, so the light stays at the lamp's height while the drawn beam is long.
    layer.light(ray_exit(lamp, side, facing * std::abs(facing)), reach, color,
                level * (0.35f + 0.5f * std::abs(side) + 0.3f * std::max(0.f, facing)));
}

/// Fills the layer that belongs to a frame. Called only when the halo wants one.
using Painter = std::function<void(Layer&)>;

/// Follows the layer at a limited rate and caps it, so no scene can strobe the wall: a full
/// flash takes 4 ticks up and 10 down (about 1 per second), faster ones only ripple.
class LayerSmoother {
public:
    static constexpr float kRise = 0.15f, kFall = 0.06f;  ///< per tick (15 Hz)

    /// Returns false while there is nothing to add.
    bool step(const Layer& target)
    {
        lit_ = false;
        for (int i = 0; i < kLayerSamples; ++i) {
            Light goal = target.samples()[i];
            const float peak = std::max({goal.r, goal.g, goal.b});
            if (peak > kMaxLayerLight) {
                const float k = kMaxLayerLight / peak;
                goal = {goal.r * k, goal.g * k, goal.b * k};
            }
            Light& now = value_.samples()[i];
            const Light d{goal.r - now.r, goal.g - now.g, goal.b - now.b};
            const float change = std::max({std::abs(d.r), std::abs(d.g), std::abs(d.b)});
            // Move in a straight line, so a light keeps its hue while it fades.
            const float limit = peak < std::max({now.r, now.g, now.b}) ? kFall : kRise;
            const float k = change > limit ? limit / change : 1.f;
            now = k < 1.f ? Light{now.r + d.r * k, now.g + d.g * k, now.b + d.b * k} : goal;
            lit_ = lit_ || now.r > 0 || now.g > 0 || now.b > 0;
        }
        return lit_;
    }
    void reset()
    {
        value_.clear();
        lit_ = false;
    }
    [[nodiscard]] bool lit() const { return lit_; }
    [[nodiscard]] const Layer& value() const { return value_; }

private:
    Layer value_;
    bool lit_ = false;
};

/// What the strip shows in "match" mode: smoothed edge colours plus the smoothed layer.
/// The daemon and the preview generator share it.
class MatchMixer {
public:
    /// Once per tick (15 Hz).
    void step(const Zones& edge, const Layer& layer, int boost)
    {
        // Smooth the display's own (perceptual) values, convert afterwards.
        const auto& smoothed = edge_.step(edge);
        std::ranges::transform(smoothed, zones_.begin(), [boost](Rgb c) { return to_light(c, boost); });
        layer_.step(layer);
    }

    /// Light of position `index` of `count` evenly spaced ones along the strip.
    [[nodiscard]] Light at(StripLayout layout, int index, int count) const
    {
        Light c = loop_light(zones_, layout, index, count);
        if (!layer_.lit())
            return c;
        const float along = static_cast<float>(index) / static_cast<float>(count);
        const Light add = layer_.value().at(layout.start + (layout.reverse ? -along : along));
        c = {c.r + add.r, c.g + add.g, c.b + add.b};
        const float k = 1.f / std::max({1.f, c.r, c.g, c.b});  // too bright: keep the hue
        return {c.r * k, c.g * k, c.b * k};
    }

    void reset()
    {
        edge_.reset();
        layer_.reset();
    }
    [[nodiscard]] bool layer_lit() const { return layer_.lit(); }

private:
    ZoneSmoother edge_{0.24f, 0.9f};
    LayerSmoother layer_;
    std::array<Light, kEdgeZones> zones_{};
};

}  // namespace Halo
