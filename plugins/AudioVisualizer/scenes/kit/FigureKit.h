#pragma once

// Opaque pixel-art shapes and jointed figures for the music scenes that show
// people and instruments. Everything is drawn in a 128x128 design space and
// scaled to the buffer. Header-only and allocation-free.

#include <shared/matrix/audio_kit.h>

namespace AudioKit {

struct Vec {
    float x = 0, y = 0;
    Vec operator+(const Vec& o) const { return {x + o.x, y + o.y}; }
    Vec operator-(const Vec& o) const { return {x - o.x, y - o.y}; }
    Vec operator*(float s) const { return {x * s, y * s}; }
};

inline Vec mix(const Vec& a, const Vec& b, float t)
{
    return a + (b - a) * t;
}

// Tempo with a fallback: it is NaN until the analyser locks on, and
// std::clamp() would pass that through.
inline float tempo(const AudioState::Snapshot& a, float lo, float hi, float fallback)
{
    const float bpm = a.feature(AudioProtocol::Feature::Bpm);
    return std::isfinite(bpm) && bpm > 1.0f ? std::clamp(bpm, lo, hi) : fallback;
}

// Middle joint of a two-part limb from a to b (elbow, knee). side picks the
// direction it bends to; an out-of-reach target gives a straight limb.
inline Vec joint(const Vec& a, const Vec& b, float upper, float lower, float side)
{
    const Vec d = b - a;
    const float dist = std::max(len(d.x, d.y), 0.01f);
    const float along = std::clamp((dist * dist + upper * upper - lower * lower) / (2.0f * dist), 0.0f, dist);
    const float off = std::sqrt(std::max(0.0f, upper * upper - along * along)) * side;
    return {a.x + (d.x * along - d.y * off) / dist, a.y + (d.y * along + d.x * off) / dist};
}

class Pen {
    Buffer& b_;

public:
    float sx, sy;
    bool hard = false;          // no anti-aliasing: for cached sprites with a transparent key
    Vec light{-0.55f, -0.83f};  // direction towards the rim light
    float rimWidth = 100.0f;    // design px from the outline that rim light reaches on limbs

    // Limbs, discs and quads scale by zoom around origin. With outline set they
    // are drawn flat in outlineColor and grown by that many design px, so a
    // figure drawn twice gets a clean edge.
    Vec origin{};
    float zoom = 1.0f;
    float outline = 0.0f;
    RGB outlineColor{14, 8, 26};

    explicit Pen(Buffer& b) : b_(b), sx(b.w / 128.0f), sy(b.h / 128.0f) {}

    // f(x, y, colour) returns the coverage 0..1 of a pixel centre.
    template <typename F>
    void paint(float x0, float y0, float x1, float y1, F&& f)
    {
        const int ix0 = std::max(0, static_cast<int>(std::floor(x0 * sx))), ix1 = std::min(b_.w, static_cast<int>(std::ceil(x1 * sx)));
        const int iy0 = std::max(0, static_cast<int>(std::floor(y0 * sy))), iy1 = std::min(b_.h, static_cast<int>(std::ceil(y1 * sy)));
        const float ux = 1.0f / sx, uy = 1.0f / sy;
        for (int y = iy0; y < iy1; ++y)
            for (int x = ix0; x < ix1; ++x) {
                RGB c;
                const float a = f((x + 0.5f) * ux, (y + 0.5f) * uy, c);
                if (a >= 1.0f || (hard && a >= 0.5f))
                    b_.at(x, y) = c;
                else if (a > 0.0f && !hard)
                    b_.at(x, y) = lerp(b_.at(x, y), c, a);
            }
    }

    // Tapered round limb; rim is added on the side facing the light.
    void limb(const Vec& a, const Vec& b, float r0, float r1, const RGB& c, const RGB& rim = {})
    {
        if (outline > 0.0f)
            capsule(place(a), place(b), r0 * zoom + outline, r1 * zoom + outline, outlineColor, {});
        else
            capsule(place(a), place(b), r0 * zoom, r1 * zoom, c, rim);
    }
    void disc(const Vec& c, float r, const RGB& col, const RGB& rim = {}) { limb(c, c, r, r, col, rim); }
    void ellipse(float cx, float cy, float rx, float ry, const RGB& c)
    {
        const float soft = std::min(rx * sx, ry * sy);
        paint(cx - rx - 1.0f, cy - ry - 1.0f, cx + rx + 1.0f, cy + ry + 1.0f, [&](float x, float y, RGB& out) {
            out = c;
            const float nx = (x - cx) / rx, ny = (y - cy) / ry, d2 = nx * nx + ny * ny;
            return d2 > 1.6f ? 0.0f : std::clamp((1.0f - std::sqrt(d2)) * soft + 0.5f, 0.0f, 1.0f);
        });
    }
    void rect(float x0, float y0, float x1, float y1, const RGB& c)
    {
        paint(x0, y0, x1, y1, [&](float x, float y, RGB& out) {
            out = c;
            return x >= x0 && x < x1 && y >= y0 && y < y1 ? 1.0f : 0.0f;
        });
    }
    // Convex quad, any winding.
    void quad(const Vec& a, const Vec& b, const Vec& c, const Vec& d, const RGB& col, const RGB& rim = {})
    {
        const Vec p[4] = {place(a), place(b), place(c), place(d)};
        float ex[4], ey[4], eo[4], area = 0.0f;
        for (int i = 0; i < 4; ++i) {
            const Vec& q = p[(i + 1) % 4];
            area += p[i].x * q.y - q.x * p[i].y;
        }
        const float sign = area > 0.0f ? 1.0f : -1.0f;
        for (int i = 0; i < 4; ++i) {
            const Vec e = p[(i + 1) % 4] - p[i];
            const float l = sign / std::max(len(e.x, e.y), 0.001f);
            ex[i] = -e.y * l;
            ey[i] = e.x * l;
            eo[i] = outline - (p[i].x * ex[i] + p[i].y * ey[i]);
        }
        const float m = outline + 0.6f;
        paint(std::min({p[0].x, p[1].x, p[2].x, p[3].x}) - m, std::min({p[0].y, p[1].y, p[2].y, p[3].y}) - m,
              std::max({p[0].x, p[1].x, p[2].x, p[3].x}) + m, std::max({p[0].y, p[1].y, p[2].y, p[3].y}) + m,
              [&](float x, float y, RGB& out) {
                  float inside = 100.0f, lit = 0.0f;
                  for (int i = 0; i < 4; ++i) {
                      const float dist = x * ex[i] + y * ey[i] + eo[i];
                      inside = std::min(inside, dist);
                      if (dist < 1.2f)
                          lit = std::max(lit, -(ex[i] * light.x + ey[i] * light.y));
                  }
                  out = outline > 0.0f ? outlineColor : c_rim(col, rim, lit);
                  return std::clamp(inside * sx + 0.5f, 0.0f, 1.0f);
              });
    }
    // Soft additive ellipse, for pools of light and glows.
    void pool(float cx, float cy, float rx, float ry, const RGB& c)
    {
        const int x0 = std::max(0, static_cast<int>((cx - rx) * sx)), x1 = std::min(b_.w, static_cast<int>((cx + rx) * sx) + 1);
        const int y0 = std::max(0, static_cast<int>((cy - ry) * sy)), y1 = std::min(b_.h, static_cast<int>((cy + ry) * sy) + 1);
        for (int y = y0; y < y1; ++y) {
            const float ny = ((y + 0.5f) / sy - cy) / ry;
            for (int x = x0; x < x1; ++x) {
                const float nx = ((x + 0.5f) / sx - cx) / rx;
                const float a = 1.0f - nx * nx - ny * ny;
                if (a <= 0.0f)
                    continue;
                auto& p = b_.at(x, y);
                const float k = a * a;
                p.r += c.r * k;
                p.g += c.g * k;
                p.b += c.b * k;
            }
        }
    }

private:
    [[nodiscard]] Vec place(const Vec& p) const { return origin + (p - origin) * zoom; }
    void capsule(const Vec& a, const Vec& b, float r0, float r1, const RGB& c, const RGB& rim)
    {
        // Per row only the span the capsule can cover: the bounding box of a
        // diagonal limb is mostly empty.
        const float r = std::max(r0, r1) + 0.6f;
        const Vec d = b - a;
        const float l2 = d.x * d.x + d.y * d.y;
        const float inv = 1.0f / std::max(l2, 0.0001f);
        const float left = std::min(a.x, b.x) - r, right = std::max(a.x, b.x) + r;
        const bool slanted = std::fabs(d.y) > 0.01f;
        const float slope = slanted ? d.x / d.y : 0.0f, half = slanted ? r * std::sqrt(l2) / std::fabs(d.y) : 0.0f;
        const int iy0 = std::max(0, static_cast<int>(std::floor((std::min(a.y, b.y) - r) * sy)));
        const int iy1 = std::min(b_.h, static_cast<int>(std::ceil((std::max(a.y, b.y) + r) * sy)));
        const float ux = 1.0f / sx, uy = 1.0f / sy;
        const float edge = 0.5f * ux;  // half a pixel of anti-aliasing
        const bool rimmed = rim.r + rim.g + rim.b > 0.0f;
        const float invR0 = 1.0f / std::max(r0, 0.5f), invR1 = 1.0f / std::max(r1, 0.5f);
        for (int py = iy0; py < iy1; ++py) {
            const float y = (py + 0.5f) * uy, ry = y - a.y;
            float x0 = left, x1 = right;
            if (slanted) {
                const float mid = a.x + ry * slope;
                x0 = std::max(x0, mid - half);
                x1 = std::min(x1, mid + half);
            }
            const int ix0 = std::max(0, static_cast<int>(std::floor(x0 * sx))), ix1 = std::min(b_.w, static_cast<int>(std::ceil(x1 * sx)));
            for (int px = ix0; px < ix1; ++px) {
                const float rx = (px + 0.5f) * ux - a.x;
                const float t = std::clamp((rx * d.x + ry * d.y) * inv, 0.0f, 1.0f);
                const float ox = rx - d.x * t, oy = ry - d.y * t;
                const float rad = r0 + (r1 - r0) * t, d2 = ox * ox + oy * oy;
                const float outer = rad + edge, inner = rad - edge;
                if (d2 >= outer * outer)
                    continue;
                RGB& to = b_.at(px, py);
                const bool full = inner > 0.0f && d2 <= inner * inner;
                // Square roots only where the outline or a narrow rim needs the distance.
                const float core = rad - rimWidth - 0.5f;
                const float lit = !rimmed || (core > 0.0f && d2 < core * core)
                                      ? 0.0f
                                      : ((ox * light.x + oy * light.y) * (invR0 + (invR1 - invR0) * t) - 0.15f) * 1.8f;
                if (full && lit <= 0.0f) {
                    to = c;
                    continue;
                }
                const float inside = !full || rimWidth < rad ? rad - std::sqrt(d2) : 0.0f;
                const float cover = full ? 1.0f : inside * sx + 0.5f;
                if (hard && cover < 0.5f)
                    continue;
                const float k = std::min({lit, rimWidth - inside + 0.5f, 1.0f});
                const RGB col = k > 0.0f ? c + rim * k : c;
                to = cover >= 1.0f || hard ? col : lerp(to, col, cover);
            }
        }
    }
    static RGB c_rim(const RGB& c, const RGB& rim, float lit) { return c + rim * std::clamp(lit, 0.0f, 1.0f); }
};

// Copies the drawn pixels of a cached sprite; pixels with a negative red are transparent.
inline void overlay(Buffer& to, const Buffer& sprite)
{
    for (size_t i = 0; i < to.px.size(); ++i)
        if (sprite.px[i].r >= 0.0f)
            to.px[i] = sprite.px[i];
}

}  // namespace AudioKit
