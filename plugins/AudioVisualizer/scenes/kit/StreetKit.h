#pragma once

// Extra painting helpers for the hip hop places (HipHopScenes.h, audio_boombox):
// shaded polygons, painted clouds and sprites that are painted once and stamped
// every frame. Works on Painting::Canvas in the 128x128 design space.

#include <shared/matrix/audio_kit.h>
#include <shared/matrix/painter/Painter.h>

#include <initializer_list>
#include <span>
#include <vector>

namespace Painting {

// Hue in degrees to a 0..1 colour.
inline Rgb hue(float h, float s, float v)
{
    const auto c = AudioKit::hsv(h, s, v);
    return {c.r / 255.0f, c.g / 255.0f, c.b / 255.0f};
}
inline Rgb plus(Rgb a, Rgb b)
{
    return {a.r + b.r, a.g + b.g, a.b + b.b};
}
// Inclusive pixel box in a plain colour.
inline void fill(Canvas& cv, int x0, int y0, int x1, int y1, Rgb c)
{
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) cv.set(x, y, c);
}
inline float fbm(float x, float y, uint32_t seed)
{
    return 0.52f * soft_noise(x, y, seed) + 0.30f * soft_noise(x * 2.1f, y * 2.1f, seed + 1) +
           0.18f * soft_noise(x * 4.3f, y * 4.3f, seed + 2);
}

// Fills a polygon (even-odd, whole pixels); shade(x, y) gives the colour.
template <typename F>
void polygon(Canvas& cv, std::span<const Point> pts, F&& shade)
{
    float lo = 1e9f, hi = -1e9f;
    for (const auto& p : pts) lo = std::min(lo, p.y), hi = std::max(hi, p.y);
    const size_t n = pts.size();
    for (int y = std::max(0, static_cast<int>(lo)); y <= std::min(cv.h - 1, static_cast<int>(hi)); ++y) {
        std::array<float, 16> cross{};
        size_t count = 0;
        const float cy = y + 0.5f;
        for (size_t i = 0; i < n; ++i) {
            const Point a = pts[i], b = pts[(i + 1) % n];
            if ((a.y <= cy) != (b.y <= cy) && count < cross.size())
                cross[count++] = a.x + (cy - a.y) * (b.x - a.x) / (b.y - a.y);
        }
        std::sort(cross.begin(), cross.begin() + static_cast<std::ptrdiff_t>(count));
        for (size_t i = 0; i + 1 < count; i += 2)
            for (int x = static_cast<int>(std::ceil(cross[i] - 0.5f)); x + 0.5f < cross[i + 1]; ++x) cv.set(x, y, shade(x, y));
    }
}
template <typename F>
void polygon(Canvas& cv, std::initializer_list<Point> pts, F&& shade)
{
    polygon(cv, std::span<const Point>(pts.begin(), pts.size()), shade);
}

// Clouds between two rows: lit from below by `lit`, `shade` in their body.
inline void paint_cloud_bank(Canvas& cv, int y0, int y1, float cover, Rgb lit, Rgb shade, uint32_t seed, float opacity = 0.9f)
{
    for (int y = std::max(0, y0); y < std::min(cv.h, y1); ++y) {
        const float edge = std::sin(kPi * (y - y0 + 0.5f) / (y1 - y0));
        for (int x = 0; x < cv.w; ++x) {
            const float n = fbm(x * 0.028f, y * 0.075f, seed) + 0.03f * (grain(x, y, seed) - 0.5f);
            const float a = smoothstep(cover, cover + 0.13f, n * (0.75f + 0.25f * edge));
            if (a <= 0)
                continue;
            const float below = fbm(x * 0.028f, (y + 4) * 0.075f, seed);
            cv.blend(x, y, mix(shade, lit, 0.45f + (n - below) * 5.0f), a * opacity * std::min(1.0f, edge * 2.0f));
        }
    }
}

// A picture with soft edges, painted once and stamped every frame.
struct Sprite {
    int x = 0, y = 0, w = 0, h = 0;  // where it was painted
    std::vector<float> px;           // premultiplied r, g, b and the coverage

    [[nodiscard]] const float* at(int i, int j) const { return &px[static_cast<size_t>((j * w + i) * 4)]; }

    void stamp(Canvas& cv, int dx, int dy, Rgb tint = {1, 1, 1}, bool mirrored = false) const
    {
        for (int j = std::max(0, -(y + dy)); j < std::min(h, cv.h - y - dy); ++j)
            for (int i = std::max(0, -(x + dx)); i < std::min(w, cv.w - x - dx); ++i) {
                const float* s = at(mirrored ? w - 1 - i : i, j);
                if (s[3] <= 0.0f)
                    continue;
                float* p = cv.at(x + dx + i, y + dy + j);
                const float keep = 1.0f - s[3];
                p[0] = std::min(1.0f, s[0] * tint.r + p[0] * keep);
                p[1] = std::min(1.0f, s[1] * tint.g + p[1] * keep);
                p[2] = std::min(1.0f, s[2] * tint.b + p[2] * keep);
            }
    }
};

// Paints on black and on white; the difference is the coverage. paint(canvas)
// may use anything that sets or blends, but nothing that depends on the ground.
template <typename F>
Sprite cut_out(F&& paint, int width = 128, int height = 128)
{
    Canvas black, white;
    black.resize(width, height);
    white.resize(width, height);
    std::fill(white.px.begin(), white.px.end(), 1.0f);
    paint(black);
    paint(white);
    int x0 = width, y0 = height, x1 = -1, y1 = -1;
    auto cover = [&](int x, int y) { return std::clamp(1.0f - (white.at(x, y)[1] - black.at(x, y)[1]), 0.0f, 1.0f); };
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x)
            if (cover(x, y) > 0.004f)
                x0 = std::min(x0, x), y0 = std::min(y0, y), x1 = std::max(x1, x), y1 = std::max(y1, y);
    Sprite s;
    if (x1 < x0)
        return s;
    s.x = x0, s.y = y0, s.w = x1 - x0 + 1, s.h = y1 - y0 + 1;
    s.px.resize(static_cast<size_t>(s.w * s.h * 4));
    for (int j = 0; j < s.h; ++j)
        for (int i = 0; i < s.w; ++i) {
            const float* c = black.at(x0 + i, y0 + j);
            float* o = &s.px[static_cast<size_t>((j * s.w + i) * 4)];
            o[0] = c[0], o[1] = c[1], o[2] = c[2], o[3] = cover(x0 + i, y0 + j);
        }
    return s;
}

}  // namespace Painting
