#pragma once
// The painted parts of the weather scene: a cottage in the current weather, a
// drifting cloud layer and one small window per forecast day.

#include <cstdint>
#include <vector>

#include "shared/matrix/environment/look.h"
#include "shared/matrix/painter/Draw.h"

namespace WeatherPicture {

inline constexpr int kSize = 128;
inline constexpr int kGround = 76;  // rows of the landscape; the shelf starts here
inline constexpr float kHorizon = 56.0f;
inline constexpr float kChimneyX = 106.0f, kChimneyY = 41.0f;

/// Colour grade of the whole picture (the scene's colour theme).
struct Grade {
    Painting::Rgb tint{1, 1, 1};
    float amount = 0.0f;
    [[nodiscard]] Painting::Rgb operator()(Painting::Rgb c) const;
};

/// Sky with sun or moon, hills, trees and the cottage. `open_sky` gets one byte
/// per pixel of the landscape: 1 where clouds, stars and rain-bows may show.
/// Without `land` only the sky and a soft meadow edge are painted.
void paint_landscape(Painting::Canvas& cv, std::vector<uint8_t>& open_sky, const Environment::Look& look, bool land);

/// Where paint_landscape() puts the sun.
[[nodiscard]] Painting::Point sun_position(const Environment::Look& look);

/// Clouds painted once and then only shifted: rows of a tile that repeats.
struct CloudLayer {
    static constexpr int kWidth = 256, kHeight = 58;
    std::vector<float> rgba;  // straight alpha

    void paint(const Environment::Look& look, uint32_t seed);
    /// Blends the layer, shifted left by `scroll` pixels, over the open sky.
    void draw(Painting::Canvas& cv, const std::vector<uint8_t>& open_sky, float scroll) const;
};

/// A forecast day as a small landscape in inclusive bounds.
void paint_day(Painting::Canvas& cv, int x0, int y0, int x1, int y1, const Environment::Look& look, uint32_t seed);

}  // namespace WeatherPicture
