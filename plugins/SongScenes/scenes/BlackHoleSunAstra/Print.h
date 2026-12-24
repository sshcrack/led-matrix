#pragma once

#include <shared/matrix/audio_kit.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <initializer_list>

namespace SongScenes::Astra {
using Color = AudioKit::RGB;
using AudioKit::lerp;
constexpr float tau = 6.2831853f;
constexpr Color ink{7, 5, 20}, plum{44, 17, 50}, wine{109, 22, 55}, red{228, 36, 49}, vermilion{255, 84, 38}, orange{255, 145, 27},
    gold{255, 215, 34}, cream{255, 249, 177}, paper{255, 255, 239}, deep{17, 26, 57}, blue{26, 65, 95}, teal{24, 135, 150},
    foam{110, 227, 217};

inline float sat(float x)
{
    return std::clamp(x, 0.f, 1.f);
}
inline float mix(float a, float b, float u)
{
    return a + (b - a) * u;
}
inline float unit(float a, float b, float x)
{
    return sat((x - a) / (b - a));
}
inline float ease(float a, float b, float x)
{
    float u = unit(a, b, x);
    return u * u * (3 - 2 * u);
}
inline float fract(float x)
{
    return x - std::floor(x);
}
inline float sq(float x)
{
    return x * x;
}
inline float rand01(uint32_t n)
{
    n ^= n >> 16;
    n *= 0x7feb352du;
    n ^= n >> 15;
    n *= 0x846ca68bu;
    n ^= n >> 16;
    return (n & 65535) / 65535.f;
}
inline float noise(float x, float y)
{
    uint32_t i = static_cast<int>(std::floor(x)) + 4099u * static_cast<int>(std::floor(y));
    float a = ease(0, 1, fract(x)), b = ease(0, 1, fract(y));
    return mix(mix(rand01(i), rand01(i + 1), a), mix(rand01(i + 4099), rand01(i + 4100), a), b);
}

struct P {
    float x, y;
    P operator+(P b) const { return {x + b.x, y + b.y}; }
    P operator-(P b) const { return {x - b.x, y - b.y}; }
    P operator*(float s) const { return {x * s, y * s}; }
    P perp() const { return {-y, x}; }
    float len() const { return std::sqrt(x * x + y * y); }
};
inline P dir(float a)
{
    return {std::cos(a), std::sin(a)};
}
inline P mix(P a, P b, float u)
{
    return a + (b - a) * u;
}

// A small cut-paper rasterizer. All the cutouts share a 128-unit stage.
// Work at twice panel resolution so thin moving lines keep their weight.
constexpr int side = 256;
struct Print {
    AudioKit::Buffer image;
    Print() { image.resize(side, side); }
    void finish(AudioKit::Buffer& out, float time, float flash, float exposure);
};

struct Pen {
    Print& page;
    P origin = {0, 0}, right = {1, 0}, down = {0, 1};
    P map(P p) const { return origin + right * p.x + down * p.y; }
    Pen at(P p, float scale = 1, float angle = 0, bool flip = false) const
    {
        P d = dir(angle) * scale;
        return {page, map(p), (right * d.x + down * d.y) * (flip ? -1.f : 1.f), down * d.x - right * d.y};
    }
    void poly(Color color, std::initializer_list<P> points) const
    {
        std::array<P, 48> v;
        if (points.size() < 3 || points.size() > v.size())
            return;
        int n = 0, lo = side, hi = 0;
        for (P p : points) {
            P a = map(p) * 2;
            v[n++] = a;
            lo = std::min(lo, int(std::ceil(a.y - .5f)));
            hi = std::max(hi, int(std::ceil(a.y - .5f)));
        }
        for (int y = std::max(0, lo); y < std::min(hi, side); ++y) {
            float scan = y + .5f;
            std::array<float, 48> xs;
            int count = 0;
            P a = v[n - 1];
            for (int i = 0; i < n; ++i) {
                P b = v[i];
                if ((a.y > scan) != (b.y > scan)) {
                    float x = a.x + (b.x - a.x) * (scan - a.y) / (b.y - a.y);
                    int j = count++;
                    while (j > 0 && xs[j - 1] > x) {
                        xs[j] = xs[j - 1];
                        --j;
                    }
                    xs[j] = x;
                }
                a = b;
            }
            for (int j = 1; j < count; j += 2) span(y, xs[j - 1], xs[j], color);
        }
    }
    void span(int y, float a, float b, Color c) const
    {
        int x0 = std::max(0, int(std::ceil(a - .5f))), x1 = std::min(side, int(std::ceil(b - .5f)));
        if (x1 > x0)
            std::fill_n(&page.image.at(x0, y), x1 - x0, c);
    }
    void oval(P p, float w, float h, Color c, float angle = 0) const
    {
        if (w <= 0 || h <= 0)
            return;
        P m = map(p) * 2, d = dir(angle), u = (right * d.x + down * d.y) * (2 * w), v = (down * d.x - right * d.y) * (2 * h);
        float r2 = u.y * u.y + v.y * v.y, r = std::sqrt(r2);
        if (r < .05f || m.y + r < 0 || m.y - r > side)
            return;
        float slope = (u.x * u.y + v.x * v.y) / r2, k = std::abs(u.x * v.y - u.y * v.x) / r2;
        for (int y = std::max(0, int(std::ceil(m.y - r - .5f))); y < std::min(side, int(std::ceil(m.y + r - .5f))); ++y) {
            float dy = y + .5f - m.y, x = m.x + dy * slope, dx = k * std::sqrt(std::max(0.f, r2 - dy * dy));
            span(y, x - dx, x + dx, c);
        }
    }
    void dot(P p, float r, Color c) const { oval(p, r, r, c); }
    void line(P a, P b, float w, Color c) const
    {
        P d = b - a;
        P v = d.perp() * (w * .5f / std::max(.001f, d.len()));
        poly(c, {a + v, b + v, b - v, a - v});
    }
    void path(Color c, float w, std::initializer_list<P> points) const
    {
        if (!points.size())
            return;
        P a = *points.begin();
        for (P b : points) {
            line(a, b, w, c);
            dot(b, w * .5f, c);
            a = b;
        }
    }
    void glow(P p, float r, Color c) const
    {
        p = map(p) * 2;
        r *= right.len() * 2;
        if (r < 1)
            return;
        for (int y = std::max(0, int(p.y - r)); y < std::min(side, int(p.y + r + 1)); ++y)
            for (int x = std::max(0, int(p.x - r)); x < std::min(side, int(p.x + r + 1)); ++x) {
                float f = sat(1 - (sq(x + .5f - p.x) + sq(y + .5f - p.y)) / (r * r));
                page.image.add(x, y, c * (f * f * f));
            }
    }
    void star(P p, float r, Color c) const
    {
        auto a = at(p, r);
        a.poly(c, {{0, -1}, {.12f, -.15f}, {.78f, 0}, {.12f, .15f}, {0, 1}, {-.12f, .15f}, {-.78f, 0}, {-.12f, -.15f}});
    }
};
}  // namespace SongScenes::Astra
