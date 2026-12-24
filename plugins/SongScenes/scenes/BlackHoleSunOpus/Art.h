#pragma once

// Drawing helpers for the "Black Hole Sun" (Opus take) music video: a pen
// that draws through a camera and a local transform (so every prop can be
// moved, rotated and zoomed smoothly), the puppet the story follows, close-up
// faces and eyes, the black hole sun, rain, houses, trees and the snake.
// Everything is deterministic in its parameters; nothing allocates.

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "../kit/Video.h"

namespace SongScenes::BhsOpus {

using AudioKit::Buffer;
using AudioKit::Pi;
using AudioKit::RGB;
using AudioKit::Tau;

constexpr RGB hex(uint32_t v)
{
    return {static_cast<float>((v >> 16) & 0xFF), static_cast<float>((v >> 8) & 0xFF), static_cast<float>(v & 0xFF)};
}

inline float clamp01(float x)
{
    return std::clamp(x, 0.0f, 1.0f);
}
inline float mixf(float a, float b, float t)
{
    return a + (b - a) * t;
}
inline float fract(float x)
{
    return x - std::floor(x);
}
inline float hashf(uint32_t a, uint32_t b = 0)
{
    return AudioKit::hash(a * 0x9E3779B1u + b * 0x85EBCA77u + 0x27d4eb2fu);
}
/// Smooth 2D value noise, 0..1.
inline float noise(float x, float y)
{
    const float fx = std::floor(x), fy = std::floor(y);
    const auto ix = static_cast<uint32_t>(static_cast<int32_t>(fx)), iy = static_cast<uint32_t>(static_cast<int32_t>(fy));
    const float ux = x - fx, uy = y - fy;
    const float sx = ux * ux * (3 - 2 * ux), sy = uy * uy * (3 - 2 * uy);
    const float a = hashf(ix, iy), b = hashf(ix + 1, iy), c = hashf(ix, iy + 1), d = hashf(ix + 1, iy + 1);
    return mixf(mixf(a, b, sx), mixf(c, d, sx), sy);
}
inline float fbm(float x, float y)
{
    return noise(x, y) * 0.55f + noise(x * 2.1f + 5.3f, y * 2.1f + 1.7f) * 0.3f + noise(x * 4.3f + 9.1f, y * 4.3f + 3.1f) * 0.15f;
}
inline float luma(const RGB& c)
{
    return c.r * 0.299f + c.g * 0.587f + c.b * 0.114f;
}
inline RGB desat(const RGB& c, float amount)
{
    const float l = luma(c);
    return AudioKit::lerp(c, RGB{l, l, l}, amount);
}

/// A hit envelope: 0 before `at`, jumps up over `attack` and decays with `decay`.
inline float hit(float t, float at, float decay = 0.5f, float attack = 0.05f)
{
    if (t < at)
        return 0.0f;
    const float s = t - at;
    if (s < attack)
        return s / attack;
    return std::exp(-(s - attack) / decay);
}

/// Integral of a smoothstep ramp 0 -> 1 starting at t0 over `dur` seconds:
/// lets a moving thing reverse its speed smoothly (rain falling, then rising)
/// while its position stays a pure function of t.
inline float ramp_integral(float t, float t0, float dur)
{
    if (t <= t0)
        return 0.0f;
    const float u = (t - t0) / dur;
    if (u <= 1.0f)
        return dur * (u * u * u - u * u * u * u * 0.5f);
    return dur * (0.5f + (u - 1.0f));
}

/// Camera combined with a local transform: local -> screen is one similarity
/// transform sx = a*x - b*y + tx, sy = b*x + a*y + ty.
class Pen {
public:
    Pen(Buffer& buf, const Camera& cam) : buf_(buf), cam_(cam) { local(0, 0, 0, 1); }

    Buffer& buf() { return buf_; }
    const Camera& cam() const { return cam_; }

    /// Local frame: origin (ox, oy) in world, rotation, uniform scale.
    void local(float ox, float oy, float angle = 0.0f, float k = 1.0f)
    {
        // world = o + R(angle) * p * scale; screen = C + R(cam) * (world - cam) * zoom + shake
        const float ca = std::cos(angle) * k, sa = std::sin(angle) * k;
        const float cc = std::cos(cam_.angle) * cam_.zoom, sc = std::sin(cam_.angle) * cam_.zoom;
        a_ = cc * ca - sc * sa;
        b_ = sc * ca + cc * sa;
        const float wx = ox - cam_.x, wy = oy - cam_.y;
        tx_ = cam_.screen_w * 0.5f + cam_.shake_x + cc * wx - sc * wy;
        ty_ = cam_.screen_h * 0.5f + cam_.shake_y + sc * wx + cc * wy;
        scale_ = std::sqrt(a_ * a_ + b_ * b_);
    }
    void world() { local(0, 0, 0, 1); }

    [[nodiscard]] float scale() const { return scale_; }
    [[nodiscard]] float sx(float x, float y) const { return a_ * x - b_ * y + tx_; }
    [[nodiscard]] float sy(float x, float y) const { return b_ * x + a_ * y + ty_; }
    void to_local(float px, float py, float& x, float& y) const
    {
        const float dx = px - tx_, dy = py - ty_;
        const float inv = 1.0f / (scale_ * scale_);
        x = (a_ * dx + b_ * dy) * inv;
        y = (-b_ * dx + a_ * dy) * inv;
    }

    void disc(float x, float y, float r, const RGB& c, float alpha = 1.0f)
    {
        const float cx = sx(x, y), cy = sy(x, y), rs = r * scale_;
        const int x0 = std::max(0, static_cast<int>(std::floor(cx - rs - 1))), x1 = std::min(buf_.w - 1, static_cast<int>(cx + rs + 1));
        const int y0 = std::max(0, static_cast<int>(std::floor(cy - rs - 1))), y1 = std::min(buf_.h - 1, static_cast<int>(cy + rs + 1));
        for (int py = y0; py <= y1; ++py)
            for (int px = x0; px <= x1; ++px) {
                const float d = AudioKit::len(px + 0.5f - cx, py + 0.5f - cy);
                const float a = clamp01(rs + 0.5f - d) * alpha;
                if (a > 0.0f)
                    buf_.at(px, py) = AudioKit::lerp(buf_.at(px, py), c, a);
            }
    }

    /// Soft additive glow.
    void glow(float x, float y, float r, const RGB& c, float strength = 1.0f)
    {
        const float cx = sx(x, y), cy = sy(x, y), rs = std::max(0.5f, r * scale_);
        const int x0 = std::max(0, static_cast<int>(cx - rs * 2.5f)), x1 = std::min(buf_.w - 1, static_cast<int>(cx + rs * 2.5f));
        const int y0 = std::max(0, static_cast<int>(cy - rs * 2.5f)), y1 = std::min(buf_.h - 1, static_cast<int>(cy + rs * 2.5f));
        for (int py = y0; py <= y1; ++py)
            for (int px = x0; px <= x1; ++px) {
                const float d = AudioKit::len(px + 0.5f - cx, py + 0.5f - cy) / rs;
                const float k = std::exp(-d * d) * strength;
                if (k > 0.002f)
                    buf_.add(px, py, c * k);
            }
    }

    void ellipse(float x, float y, float rx, float ry, float rot, const RGB& c, float alpha = 1.0f)
    {
        const float cx = sx(x, y), cy = sy(x, y);
        const float reach = std::max(rx, ry) * scale_ + 1.5f;
        const int x0 = std::max(0, static_cast<int>(cx - reach)), x1 = std::min(buf_.w - 1, static_cast<int>(cx + reach));
        const int y0 = std::max(0, static_cast<int>(cy - reach)), y1 = std::min(buf_.h - 1, static_cast<int>(cy + reach));
        const float cr = std::cos(rot), sr = std::sin(rot);
        const float minr = std::max(0.3f, std::min(rx, ry)) * scale_;
        for (int py = y0; py <= y1; ++py)
            for (int px = x0; px <= x1; ++px) {
                float lx, ly;
                to_local(px + 0.5f, py + 0.5f, lx, ly);
                const float dx = lx - x, dy = ly - y;
                const float u = (dx * cr + dy * sr) / rx, v = (-dx * sr + dy * cr) / ry;
                const float q = std::sqrt(u * u + v * v);
                const float a = clamp01((1.0f - q) * minr + 0.5f) * alpha;
                if (a > 0.0f)
                    buf_.at(px, py) = AudioKit::lerp(buf_.at(px, py), c, a);
            }
    }

    /// Convex polygon (either winding), anti-aliased.
    void poly(const float* xs, const float* ys, int n, const RGB& c, float alpha = 1.0f, bool additive = false)
    {
        float px_[12], py_[12];
        n = std::min(n, 12);
        float minx = 1e9f, maxx = -1e9f, miny = 1e9f, maxy = -1e9f, area = 0.0f;
        for (int i = 0; i < n; ++i) {
            px_[i] = sx(xs[i], ys[i]);
            py_[i] = sy(xs[i], ys[i]);
            minx = std::min(minx, px_[i]);
            maxx = std::max(maxx, px_[i]);
            miny = std::min(miny, py_[i]);
            maxy = std::max(maxy, py_[i]);
        }
        for (int i = 0; i < n; ++i) {
            const int j = (i + 1) % n;
            area += px_[i] * py_[j] - px_[j] * py_[i];
        }
        if (std::fabs(area) < 1e-4f)
            return;
        const float sign = area > 0 ? 1.0f : -1.0f;
        float nx[12], ny[12], nd[12];
        for (int i = 0; i < n; ++i) {
            const int j = (i + 1) % n;
            const float ex = px_[j] - px_[i], ey = py_[j] - py_[i];
            const float l = std::max(1e-5f, AudioKit::len(ex, ey));
            nx[i] = -ey / l * sign;
            ny[i] = ex / l * sign;
            nd[i] = nx[i] * px_[i] + ny[i] * py_[i];
        }
        const int x0 = std::max(0, static_cast<int>(std::floor(minx - 1))), x1 = std::min(buf_.w - 1, static_cast<int>(maxx + 1));
        const int y0 = std::max(0, static_cast<int>(std::floor(miny - 1))), y1 = std::min(buf_.h - 1, static_cast<int>(maxy + 1));
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) {
                float d = 1e9f;
                for (int i = 0; i < n; ++i) d = std::min(d, nx[i] * (x + 0.5f) + ny[i] * (y + 0.5f) - nd[i]);
                const float a = clamp01(d + 0.5f) * alpha;
                if (a <= 0.0f)
                    continue;
                if (additive)
                    buf_.add(x, y, c * a);
                else
                    buf_.at(x, y) = AudioKit::lerp(buf_.at(x, y), c, a);
            }
    }
    void rect(float x, float y, float w, float h, const RGB& c, float alpha = 1.0f)
    {
        const float xs[4] = {x, x + w, x + w, x}, ys[4] = {y, y, y + h, y + h};
        poly(xs, ys, 4, c, alpha);
    }
    void tri(float x0, float y0, float x1, float y1, float x2, float y2, const RGB& c, float alpha = 1.0f)
    {
        const float xs[3] = {x0, x1, x2}, ys[3] = {y0, y1, y2};
        poly(xs, ys, 3, c, alpha);
    }

    /// Capsule line, width in local units.
    void line(float x0, float y0, float x1, float y1, float width, const RGB& c, float alpha = 1.0f, bool additive = false)
    {
        const float ax = sx(x0, y0), ay = sy(x0, y0), bx = sx(x1, y1), by = sy(x1, y1);
        const float half = std::max(0.35f, width * scale_ * 0.5f);
        const float dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy;
        const int minx = std::max(0, static_cast<int>(std::floor(std::min(ax, bx) - half - 1)));
        const int maxx = std::min(buf_.w - 1, static_cast<int>(std::ceil(std::max(ax, bx) + half + 1)));
        const int miny = std::max(0, static_cast<int>(std::floor(std::min(ay, by) - half - 1)));
        const int maxy = std::min(buf_.h - 1, static_cast<int>(std::ceil(std::max(ay, by) + half + 1)));
        for (int y = miny; y <= maxy; ++y)
            for (int x = minx; x <= maxx; ++x) {
                const float px = x + 0.5f - ax, py = y + 0.5f - ay;
                const float u = l2 > 0 ? std::clamp((px * dx + py * dy) / l2, 0.0f, 1.0f) : 0.0f;
                const float d = AudioKit::len(px - u * dx, py - u * dy);
                const float a = clamp01(half + 0.5f - d) * alpha;
                if (a <= 0.0f)
                    continue;
                if (additive)
                    buf_.add(x, y, c * a);
                else
                    buf_.at(x, y) = AudioKit::lerp(buf_.at(x, y), c, a);
            }
    }
    /// Arc of a circle from angle a0 to a1 (radians, y down).
    void arc(float cx, float cy, float r, float a0, float a1, float width, const RGB& c, float alpha = 1.0f, bool additive = false)
    {
        const int n = std::clamp(static_cast<int>(std::fabs(a1 - a0) * r * scale_ / 3.0f) + 2, 2, 48);
        float px = cx + std::cos(a0) * r, py = cy + std::sin(a0) * r;
        for (int i = 1; i <= n; ++i) {
            const float a = a0 + (a1 - a0) * static_cast<float>(i) / static_cast<float>(n);
            const float qx = cx + std::cos(a) * r, qy = cy + std::sin(a) * r;
            line(px, py, qx, qy, width, c, alpha, additive);
            px = qx;
            py = qy;
        }
    }

    /// Per-pixel layer over the whole buffer: f(local x, local y, current) -> new colour.
    template <typename F>
    void field(F&& f)
    {
        for (int y = 0; y < buf_.h; ++y)
            for (int x = 0; x < buf_.w; ++x) {
                float lx, ly;
                to_local(x + 0.5f, y + 0.5f, lx, ly);
                auto& p = buf_.at(x, y);
                p = f(lx, ly, p);
            }
    }

private:
    Buffer& buf_;
    Camera cam_;
    float a_ = 1, b_ = 0, tx_ = 0, ty_ = 0, scale_ = 1;
};

// ---- palette -----------------------------------------------------------------

namespace C {
constexpr RGB coat = hex(0xF2C230), coat_dark = hex(0xB88A12), skin = hex(0xF0C6A0), skin_dark = hex(0xC8946C);
constexpr RGB hair = hex(0x2A1C16), jeans = hex(0x34507A), shoe = hex(0xE8E8E0), mask = hex(0xF4F1E6), mask_shade = hex(0xC9C3B0);
constexpr RGB grin = hex(0xB0222A), black = hex(0x000000), white = hex(0xFFFFFF), corona = hex(0xFF8A1E), rim = hex(0xFFF2C0);
}  // namespace C

// ---- the puppet ----------------------------------------------------------------

/// A person ~24 units tall, feet at (x, y), drawn front-on with posable limbs.
struct Pose {
    float x = 64, y = 100, s = 1.0f;
    float angle = 0.0f;                ///< whole-body rotation (tumbling, floating)
    float arm_l = 0.2f, arm_r = 0.2f;  ///< 0 = hanging, pi/2 = sideways, pi = straight up
    float walk = 0.0f, stride = 0.0f;  ///< leg swing phase (radians) and amount
    float head_tilt = 0.0f;            ///< +1 hangs down, -1 looks up
    float look = 0.0f;                 ///< -1 left .. 1 right
    float mask = 0.0f;                 ///< 0 no mask .. 1 mask on
    float mask_melt = 0.0f;            ///< 0..1 the mask drips off
    float mask_tilt = 0.0f;            ///< radians, askew
    bool blank = false;                ///< no face features (after masks melt)
    float eyes_closed = 0.0f;
    float sit = 0.0f;  ///< 0 standing .. 1 sitting on the ground, legs forward
    RGB coat = C::coat, coat_dark = C::coat_dark, legs = C::jeans, hair = C::hair, skin = C::skin;
    bool dress = false;
    float alpha = 1.0f;
    bool silhouette = false;
    RGB sil = C::black;
};

inline void draw_person(Pen& pen, const Pose& p)
{
    pen.local(p.x, p.y, p.angle, p.s);
    const auto col = [&](const RGB& c) { return p.silhouette ? p.sil : c; };
    const float a = p.alpha;
    const float hip_y = mixf(-9.5f, -4.0f, p.sit);
    // legs
    for (int side = -1; side <= 1; side += 2) {
        const float hx = side * 1.4f;
        const float swing = std::sin(p.walk + (side > 0 ? Pi : 0.0f)) * p.stride;
        float fx, fy;
        if (p.sit > 0.01f) {
            fx = hx + side * mixf(std::sin(swing) * 9.0f, 4.5f, p.sit);
            fy = mixf(hip_y + std::cos(swing) * 9.0f, hip_y + 2.0f, p.sit);
        }
        else {
            fx = hx + std::sin(swing) * 9.0f;
            fy = hip_y + std::cos(swing) * 9.0f;
        }
        pen.line(hx, hip_y, fx, fy, 2.4f, col(p.legs), a);
        pen.ellipse(fx + side * 0.6f, fy, 1.7f, 0.9f, 0.0f, col(C::shoe), a);
    }
    // coat
    {
        const float hem = p.dress ? 1.0f : 0.0f;
        const float xs[4] = {-3.0f, 3.0f, 4.2f + hem * 1.5f, -4.2f - hem * 1.5f};
        const float ys[4] = {-16.8f, -16.8f, hip_y + 1.5f + hem * 3.0f, hip_y + 1.5f + hem * 3.0f};
        pen.poly(xs, ys, 4, col(p.coat), a);
        pen.line(0.0f, -16.0f, 0.0f, hip_y + 1.0f, 0.6f, col(p.coat_dark), a);
    }
    // arms
    for (int side = -1; side <= 1; side += 2) {
        const float ang = side < 0 ? p.arm_l : p.arm_r;
        const float shx = side * 3.0f, shy = -16.0f;
        const float ex = shx + side * std::sin(ang) * 4.2f, ey = shy + std::cos(ang) * 4.2f;
        const float hx = ex + side * std::sin(ang * 1.05f) * 4.0f, hy = ey + std::cos(ang * 1.05f) * 4.0f;
        pen.line(shx, shy, ex, ey, 2.2f, col(p.coat), a);
        pen.line(ex, ey, hx, hy, 2.0f, col(p.coat), a);
        pen.disc(hx, hy, 1.1f, col(p.skin), a);
    }
    // head
    const float tilt = p.head_tilt;
    const float hy = -20.6f + std::max(0.0f, tilt) * 1.8f;
    const float hx = p.look * 0.4f;
    pen.rect(-0.9f, -18.2f, 1.8f, 1.6f, col(p.skin), a);
    pen.disc(hx, hy - 0.4f, 3.9f, col(p.hair), a);
    pen.ellipse(hx + p.look * 0.4f, hy + 0.7f + tilt * 0.6f, 3.1f, 2.9f - std::max(0.0f, tilt) * 0.9f, 0.0f, col(p.skin), a);
    if (p.silhouette)
        return;
    const float fy = hy + 0.6f + tilt * 1.3f;
    const float fx = hx + p.look * 1.1f;
    if (p.mask > 0.01f) {
        const float drop = (1.0f - p.mask) * -7.0f;
        const float mk = std::min(1.0f, p.mask * 1.4f) * a * (1.0f - p.mask_melt * 0.3f);
        const float melt = p.mask_melt;
        pen.local(p.x, p.y, p.angle, p.s);
        pen.ellipse(fx, fy + drop + melt * 2.5f, 3.2f, 3.3f + melt * 2.5f, p.mask_tilt, C::mask, mk);
        if (melt > 0.05f)
            for (int i = 0; i < 4; ++i) {
                const float dx = -2.2f + i * 1.5f;
                pen.line(fx + dx, fy + 2.0f + drop, fx + dx, fy + 2.0f + melt * (4.0f + i % 2 * 3.0f) + drop, 0.9f, C::mask, mk);
            }
        if (melt < 0.6f) {
            const float k = mk * (1.0f - melt / 0.6f);
            const float sk = std::sin(p.mask_tilt) * 1.2f;
            pen.disc(fx - 1.2f, fy - 0.6f + drop - sk, 0.65f, C::black, k);
            pen.disc(fx + 1.2f, fy - 0.6f + drop + sk, 0.65f, C::black, k);
            pen.arc(fx, fy + drop - 0.2f, 1.9f, 0.35f, Pi - 0.35f, 0.8f, C::grin, k);
        }
        if (p.mask >= 0.99f && melt < 0.01f)
            return;
    }
    if (p.blank)
        return;
    const float ec = p.eyes_closed;
    for (int side = -1; side <= 1; side += 2) {
        const float ex = fx + side * 1.15f, ey = fy - 0.5f - std::min(0.0f, tilt) * 0.8f;
        if (ec > 0.5f)
            pen.line(ex - 0.5f, ey, ex + 0.5f, ey, 0.5f, hex(0x5A3A2A), a);
        else
            pen.disc(ex + p.look * 0.3f, ey, 0.5f, hex(0x1A1010), a);
    }
}

// ---- the close-up face ---------------------------------------------------------

struct Face {
    float mask = 1.0f;  ///< mask on
    float mask_dx = 0, mask_dy = 0, mask_rot = 0;
    float scream = 0.0f;    ///< mouth / grin opened into a scream
    float cracks = 0.0f;    ///< mask cracks
    float eyes_closed = 0;  ///< real eyes
    float look_x = 0, look_y = 0;
    float hands = 0.0f;  ///< hands cover the face
    float tired = 0.0f;
    float wet = 0.0f;
    float bow = 0.0f;  ///< head bows down
    RGB light = C::white;
    float light_amount = 0.0f;  ///< tint from a coloured light
};

/// Face of radius ~R (local units) centred at (0, 0) of the current local frame
/// set by the caller (so it can be zoomed and moved).
inline void draw_face(Pen& pen, float cx, float cy, float R, const Face& f)
{
    const auto tint = [&](RGB c) { return AudioKit::lerp(c, AudioKit::lerp(c, f.light, 0.6f), f.light_amount); };
    const float by = cy + f.bow * R * 0.18f;
    // shoulders / raincoat
    {
        const float xs[4] = {cx - R * 1.9f, cx + R * 1.9f, cx + R * 2.6f, cx - R * 2.6f};
        const float ys[4] = {cy + R * 1.15f, cy + R * 1.15f, cy + R * 3.0f, cy + R * 3.0f};
        pen.poly(xs, ys, 4, tint(C::coat));
        pen.ellipse(cx, cy + R * 1.2f, R * 0.95f, R * 0.35f, 0, tint(C::coat_dark));
        pen.rect(cx - R * 0.35f, cy + R * 0.7f, R * 0.7f, R * 0.5f, tint(C::skin_dark));
    }
    // hair back, head, ears
    pen.ellipse(cx, by - R * 0.15f, R * 1.08f, R * 1.15f, 0, tint(C::hair));
    pen.ellipse(cx - R * 0.98f, by + R * 0.1f, R * 0.16f, R * 0.25f, 0, tint(C::skin_dark));
    pen.ellipse(cx + R * 0.98f, by + R * 0.1f, R * 0.16f, R * 0.25f, 0, tint(C::skin_dark));
    pen.ellipse(cx, by + R * 0.08f, R * 0.92f, R * 1.0f, 0, tint(C::skin));
    // fringe
    for (int i = 0; i < 7; ++i) {
        const float u = -0.9f + i * 0.3f;
        const float wet = f.wet * 0.25f;
        pen.tri(cx + (u - 0.2f) * R, by - R * 0.85f, cx + (u + 0.25f) * R, by - R * 0.85f, cx + (u + 0.05f) * R,
                by - R * (0.42f - wet - (i % 2) * 0.1f), tint(C::hair));
    }
    pen.ellipse(cx, by - R * 0.88f, R * 0.95f, R * 0.3f, 0, tint(C::hair));
    // real features (under the mask)
    const float ey = by - R * 0.05f;
    for (int side = -1; side <= 1; side += 2) {
        const float ex = cx + side * R * 0.38f;
        if (f.eyes_closed > 0.6f) {
            pen.arc(ex, ey - R * 0.05f, R * 0.18f, 0.3f, Pi - 0.3f, R * 0.06f, tint(hex(0x4A2A20)));
        }
        else {
            const float open = 1.0f - f.eyes_closed;
            pen.ellipse(ex, ey, R * 0.2f, R * 0.12f * open + 0.3f, 0, tint(hex(0xF4F0EA)));
            pen.disc(ex + f.look_x * R * 0.08f, ey + f.look_y * R * 0.05f, R * 0.09f, tint(hex(0x3A2418)));
            pen.disc(ex + f.look_x * R * 0.08f - R * 0.03f, ey + f.look_y * R * 0.05f - R * 0.03f, R * 0.03f, C::white, 0.8f);
            pen.line(ex - R * 0.2f, ey - R * 0.12f * open, ex + R * 0.2f, ey - R * 0.12f * open, R * 0.05f, tint(hex(0x6A4030)));
        }
        if (f.tired > 0.0f)
            pen.arc(ex, ey + R * 0.05f, R * 0.2f, 0.4f, Pi - 0.4f, R * 0.05f, tint(hex(0xA87068)), f.tired);
        pen.line(ex - R * 0.22f, ey - R * 0.3f, ex + R * 0.2f, ey - R * (0.3f + side * 0.0f), R * 0.07f, tint(C::hair));
    }
    pen.line(cx, ey + R * 0.1f, cx + R * 0.06f, ey + R * 0.35f, R * 0.06f, tint(C::skin_dark));
    pen.line(cx - R * 0.22f, by + R * 0.55f, cx + R * 0.22f, by + R * 0.55f, R * 0.07f, tint(hex(0x9A5048)));
    // mask
    if (f.mask > 0.01f) {
        const float mx = cx + f.mask_dx, my = by + f.mask_dy;
        const float ma = clamp01(f.mask);
        const RGB mc = tint(C::mask);
        pen.ellipse(mx, my + R * 0.05f, R * 0.88f, R * 0.98f, f.mask_rot, mc, ma);
        pen.ellipse(mx + R * 0.35f, my + R * 0.35f, R * 0.4f, R * 0.55f, f.mask_rot, tint(C::mask_shade), ma * 0.35f);
        const float cr = std::cos(f.mask_rot), sr = std::sin(f.mask_rot);
        const auto at = [&](float u, float v, float& ox, float& oy) {
            ox = mx + (u * cr - v * sr) * R;
            oy = my + (u * sr + v * cr) * R;
        };
        float x, y;
        for (int side = -1; side <= 1; side += 2) {
            at(side * 0.36f, -0.1f, x, y);
            pen.ellipse(x, y, R * 0.17f, R * 0.09f * (1.0f + f.scream * 0.8f), f.mask_rot + side * 0.25f, C::black, ma);
            at(side * 0.36f, -0.32f, x, y);
            pen.arc(x, y + R * 0.1f, R * 0.18f, Pi + 0.5f, Tau - 0.5f, R * 0.04f, tint(hex(0x8A8070)), ma);
        }
        // grin -> scream
        const float s = f.scream;
        at(0, 0.38f + s * 0.1f, x, y);
        if (s < 0.05f) {
            float gx0, gy0, gx1, gy1;
            at(-0.5f, 0.28f, gx0, gy0);
            at(0.5f, 0.28f, gx1, gy1);
            // crescent grin: dark arc with teeth
            pen.arc(x, y - R * 0.3f, R * 0.52f, 0.45f + f.mask_rot, Pi - 0.45f + f.mask_rot, R * 0.16f, tint(C::grin), ma);
            pen.arc(x, y - R * 0.3f, R * 0.47f, 0.6f + f.mask_rot, Pi - 0.6f + f.mask_rot, R * 0.06f, tint(hex(0xF8F0E0)), ma);
            pen.disc(gx0, gy0, R * 0.06f, tint(hex(0xE0A0A0)), ma * 0.6f);
            pen.disc(gx1, gy1, R * 0.06f, tint(hex(0xE0A0A0)), ma * 0.6f);
        }
        else {
            pen.ellipse(x, y, R * (0.42f - s * 0.05f), R * (0.18f + s * 0.38f), f.mask_rot, tint(C::grin), ma);
            pen.ellipse(x, y, R * (0.34f - s * 0.06f), R * (0.12f + s * 0.34f), f.mask_rot, C::black, ma);
        }
        if (f.cracks > 0.0f) {
            for (int i = 0; i < 5; ++i) {
                float x0, y0, x1, y1, x2, y2;
                const float u = -0.6f + hashf(static_cast<uint32_t>(i), 3) * 1.2f;
                at(u, -0.9f, x0, y0);
                at(u + (hashf(static_cast<uint32_t>(i), 4) - 0.5f) * 0.4f, -0.9f + 0.6f * f.cracks, x1, y1);
                at(u + (hashf(static_cast<uint32_t>(i), 5) - 0.5f) * 0.6f, -0.9f + 1.2f * f.cracks, x2, y2);
                pen.line(x0, y0, x1, y1, R * 0.03f + 0.4f, hex(0x403830), ma);
                pen.line(x1, y1, x2, y2, R * 0.03f + 0.4f, hex(0x403830), ma);
            }
        }
    }
    // hands over the face
    if (f.hands > 0.0f) {
        for (int side = -1; side <= 1; side += 2) {
            const float hx = cx + side * R * mixf(1.4f, 0.42f, f.hands);
            const float hy = by + mixf(R * 2.6f, R * 0.05f, f.hands);
            pen.ellipse(hx, hy + R * 0.9f, R * 0.32f, R * 0.9f, side * 0.25f, tint(C::coat));
            pen.ellipse(hx, hy, R * 0.42f, R * 0.55f, side * 0.18f, tint(C::skin));
            for (int k = 0; k < 4; ++k) {
                const float fxk = hx + side * (-0.25f + k * 0.16f) * R;
                pen.line(fxk, hy - R * 0.25f, fxk + side * R * 0.02f, hy - R * 0.72f, R * 0.13f, tint(C::skin));
            }
            pen.line(hx - side * R * 0.05f, hy + R * 0.05f, hx - side * R * 0.05f, hy - R * 0.4f, R * 0.02f + 0.3f, tint(C::skin_dark),
                     0.6f);
        }
    }
}

/// The grin mask on its own (held, thrown, orbiting), radius ~R, centred at (x, y).
inline void draw_mask_prop(Pen& pen, float x, float y, float R, float rot, float alpha = 1.0f)
{
    const float cr = std::cos(rot), sr = std::sin(rot);
    const auto at = [&](float u, float v, float& ox, float& oy) {
        ox = x + (u * cr - v * sr) * R;
        oy = y + (u * sr + v * cr) * R;
    };
    pen.ellipse(x, y, R * 0.88f, R * 0.98f, rot, C::mask, alpha);
    float px, py;
    at(0.3f, 0.3f, px, py);
    pen.ellipse(px, py, R * 0.4f, R * 0.55f, rot, C::mask_shade, alpha * 0.35f);
    for (int side = -1; side <= 1; side += 2) {
        at(side * 0.36f, -0.15f, px, py);
        pen.ellipse(px, py, R * 0.17f, R * 0.09f, rot + side * 0.25f, C::black, alpha);
    }
    at(0.0f, 0.03f, px, py);
    pen.arc(px, py, R * 0.52f, 0.45f + rot, Pi - 0.45f + rot, R * 0.16f, C::grin, alpha);
    pen.arc(px, py, R * 0.47f, 0.6f + rot, Pi - 0.6f + rot, R * 0.06f, hex(0xF8F0E0), alpha);
}

// ---- the big eye ---------------------------------------------------------------

struct Eye {
    float open = 1.0f;  ///< 0 closed .. 1 open
    float look_x = 0, look_y = 0;
    float blood = 0.0f;
    float pupil = 0.35f;  ///< pupil radius relative to the iris
    RGB iris = hex(0x4E7A5A);
    float reflect = 0.0f;  ///< a black hole sun reflected in the iris
    float wet = 0.0f;
};

/// Eye of half-width W centred at (cx, cy) in screen pixels, filling the
/// whole buffer with skin around it. Returns nothing; the pupil sits at
/// (cx + look_x * W * 0.32, cy + look_y * W * 0.18).
inline void draw_eye(Buffer& b, float cx, float cy, float W, const Eye& e, float t)
{
    const float H = W * 0.52f;
    const float ix = cx + e.look_x * W * 0.32f, iy = cy + e.look_y * W * 0.18f;
    const float ir = H * 0.9f;
    for (int y = 0; y < b.h; ++y)
        for (int x = 0; x < b.w; ++x) {
            const float px = x + 0.5f, py = y + 0.5f;
            const float u = (px - cx) / W;
            const float shape = std::max(0.0f, 1.0f - u * u);
            const float top = cy - H * shape * (0.15f + 0.95f * e.open) + H * 0.12f;
            const float bot = cy + H * 0.8f * shape;
            const float closed_line = cy + H * 0.12f + H * 0.3f * shape;
            const float lid_top = std::min(top, closed_line);
            // skin with a soft crease
            const float crease = std::exp(-std::pow((py - (cy - H * 1.25f * shape - H * 0.1f)) / (H * 0.12f + 0.5f), 2.0f));
            RGB c = AudioKit::lerp(hex(0xE4B08C), hex(0xB07858), clamp01((std::fabs(u) - 0.7f) * 2.0f) * 0.4f + crease * 0.45f);
            const float shade = clamp01(1.0f - AudioKit::len(px - cx, (py - cy) * 1.6f) / (W * 1.6f));
            c = c * (0.6f + 0.4f * shade);
            const bool in_eye = std::fabs(u) < 1.0f && py > lid_top && py < bot;
            if (in_eye) {
                // sclera with corner shading and veins
                float edge = std::min(py - lid_top, bot - py) / (H * 0.6f);
                RGB s = AudioKit::lerp(hex(0xC8B8B0), hex(0xF8F4F0), clamp01(edge * 2.0f) * (1.0f - std::fabs(u) * 0.35f));
                const float vein = std::fabs(fbm(px * 0.12f, py * 0.12f + 3.0f) - 0.5f);
                const float veins = clamp01((0.035f - vein) * 30.0f) * clamp01(std::fabs(u) * 1.6f - 0.2f);
                s = AudioKit::lerp(s, hex(0xE07070), e.blood * 0.35f);
                s = AudioKit::lerp(s, hex(0xC01820), veins * (0.15f + e.blood * 0.85f));
                // iris
                const float d = AudioKit::len(px - ix, py - iy);
                if (d < ir + 0.5f) {
                    const float ang = std::atan2(py - iy, px - ix);
                    const float rr = d / ir;
                    const float streak = 0.75f + 0.25f * std::sin(ang * 23.0f + std::sin(ang * 7.0f) * 2.0f);
                    RGB ic = e.iris * (streak * (0.55f + 0.6f * rr));
                    ic = AudioKit::lerp(ic, e.iris * 0.3f, clamp01((rr - 0.88f) * 8.0f));
                    if (e.reflect > 0.0f) {
                        const float ring = std::exp(-std::pow((rr - e.pupil - 0.12f) / 0.06f, 2.0f));
                        const float rays = 0.6f + 0.4f * std::sin(ang * 9.0f + t * 0.8f);
                        ic = ic + (hex(0xFF9A30) * ((ring * 1.6f + clamp01(0.7f - rr) * 0.5f * rays) * e.reflect));
                    }
                    if (rr < e.pupil)
                        ic = AudioKit::lerp(C::black, hex(0x101010), rr / e.pupil * 0.3f);
                    s = AudioKit::lerp(s, ic, clamp01(ir + 0.5f - d));
                }
                // specular
                const float sp = AudioKit::len(px - (ix - ir * 0.35f), py - (iy - ir * 0.4f));
                s = s + C::white * (clamp01(ir * 0.16f + 0.5f - sp) * 0.9f);
                // lid shadow
                s = s * (0.55f + 0.45f * clamp01((py - lid_top) / (H * 0.35f)));
                c = AudioKit::lerp(c, s, clamp01(std::min(py - lid_top, bot - py) + 0.5f));
            }
            // lashes along the upper lid
            const float dl = std::fabs(py - lid_top);
            if (std::fabs(u) < 1.0f && dl < 1.6f + W * 0.02f)
                c = AudioKit::lerp(c, hex(0x1A0E0A), clamp01(1.6f + W * 0.02f - dl) * (0.6f + 0.4f * shape));
            if (std::fabs(u) < 0.95f && py < lid_top && py > lid_top - W * 0.08f * shape) {
                const float lash = std::sin(u * 40.0f);
                if (lash > 0.6f)
                    c = AudioKit::lerp(c, hex(0x1A0E0A), 0.8f);
            }
            b.at(x, y) = c;
        }
}

// ---- the black hole sun --------------------------------------------------------

struct SunLook {
    float heat = 1.0f;   ///< corona brightness 0..1 (0 = a dead black disc)
    float flare = 0.0f;  ///< momentary extra
    float rim = 1.0f;
    float spin = 0.0f;   ///< ray rotation
    float reach = 1.0f;  ///< corona size factor
};

/// The signature image: black disc, white-hot rim, ragged orange corona with
/// slow rays. Adds light over the whole buffer, then punches the black disc.
inline void draw_black_sun(Buffer& b, float cx, float cy, float r, const SunLook& s, float t)
{
    const float h = s.heat + s.flare;
    for (int y = 0; y < b.h; ++y)
        for (int x = 0; x < b.w; ++x) {
            const float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
            const float d = AudioKit::len(dx, dy);
            auto& p = b.at(x, y);
            if (d > r - 1.0f) {
                const float ang = std::atan2(dy, dx);
                const float out = (d - r) / std::max(1.0f, r);
                const float rays =
                    0.55f + 0.45f * noise(ang * 3.2f + s.spin, t * 0.35f) + 0.35f * noise(ang * 9.0f - s.spin * 1.7f, t * 0.6f);
                const float reach = 0.55f * s.reach * rays * (1.0f + s.flare * 0.8f);
                const float g = std::exp(-out / std::max(0.05f, reach)) * h;
                const float far = std::exp(-out / (1.6f * s.reach)) * h * 0.25f;
                RGB c = AudioKit::lerp(hex(0xFFE6A0), C::corona, clamp01(out / (reach + 0.01f)));
                c = AudioKit::lerp(c, hex(0xA02810), clamp01(out / (reach * 2.5f + 0.01f)));
                p = p + c * g + hex(0xFF6A20) * far;
                const float rim = std::exp(-std::pow((d - r) / 1.1f, 2.0f)) * s.rim * (0.4f + 0.8f * h);
                p = p + C::rim * rim;
            }
            const float inside = clamp01(r - d + 0.5f);
            if (inside > 0.0f)
                p = AudioKit::lerp(p, hex(0x020102), inside);
        }
}

// ---- rain ----------------------------------------------------------------------

/// Rain streaks. `pos` is the integrated fall distance in pixels (positive
/// falls); `up` 0..1 bends rising drops toward (tx, ty).
inline void draw_rain(Buffer& b, float pos, int count, float length, const RGB& c, float alpha, float slant, float up, float tx, float ty,
                      uint32_t seed = 1)
{
    const float span = b.h + 40.0f;
    for (int i = 0; i < count; ++i) {
        const auto k = static_cast<uint32_t>(i) + seed * 1000u;
        const float x0 = hashf(k, 1) * (b.w + 40) - 20;
        const float sp = 0.7f + hashf(k, 2) * 0.6f;
        const float y = fract(hashf(k, 3) + pos * sp / span) * span - 20.0f;
        float x = x0 + slant * y;
        // rising drops are drawn toward the sun as they climb
        if (up > 0.0f) {
            const float climb = clamp01(1.0f - (y - ty) / (b.h - ty + 20.0f));
            x = mixf(x, tx + (x - tx) * 0.25f, up * climb * climb);
        }
        const float a = alpha * (0.5f + 0.5f * hashf(k, 4));
        const float l = length * sp;
        const int steps = std::max(1, static_cast<int>(l));
        for (int s = 0; s < steps; ++s) {
            const float yy = y - s;
            const float xx = x - slant * s;
            const int ix = static_cast<int>(xx), iy = static_cast<int>(yy);
            if (b.inside(ix, iy))
                b.at(ix, iy) = b.at(ix, iy) + c * (a * (1.0f - static_cast<float>(s) / steps));
        }
    }
}

// ---- props ---------------------------------------------------------------------

struct HouseLook {
    RGB wall = hex(0xE8B4A0), roof = hex(0x6A4A5A), trim = hex(0xF8F0E8);
    float lit = 0.0f;  ///< window light
    RGB light = hex(0xFFD070);
};

/// House with its base centre at local (0, 0), w x h body, roof on top.
inline void draw_house(Pen& pen, float w, float h, const HouseLook& l, uint32_t seed, float alpha = 1.0f)
{
    pen.rect(-w * 0.5f, -h, w, h, l.wall, alpha);
    pen.tri(-w * 0.62f, -h, w * 0.62f, -h, 0, -h - w * 0.42f, l.roof, alpha);
    if (hashf(seed, 9) > 0.5f)
        pen.rect(w * 0.18f, -h - w * 0.36f, w * 0.12f, w * 0.2f, l.roof, alpha);
    pen.rect(-w * 0.08f, -h * 0.42f, w * 0.16f, h * 0.42f, l.trim * 0.55f, alpha);
    for (int side = -1; side <= 1; side += 2) {
        const float wx = side * w * 0.28f - w * 0.09f;
        const bool on = hashf(seed, static_cast<uint32_t>(side + 2)) < 0.35f + l.lit * 0.5f;
        RGB win = AudioKit::lerp(hex(0x2A3448), l.light, on ? l.lit : 0.0f);
        pen.rect(wx - 0.6f, -h * 0.78f - 0.6f, w * 0.18f + 1.2f, h * 0.28f + 1.2f, l.trim, alpha);
        pen.rect(wx, -h * 0.78f, w * 0.18f, h * 0.28f, win, alpha);
    }
}

inline void draw_tree(Pen& pen, float size, const RGB& leaf, const RGB& trunk, uint32_t seed, float alpha = 1.0f, float roots = 0.0f)
{
    pen.line(0, 0, 0, -size * 0.55f, size * 0.12f, trunk, alpha);
    if (roots > 0.0f)
        for (int i = 0; i < 4; ++i) {
            const float a = 0.5f + i * 0.7f;
            pen.line(0, 0, std::cos(a) * size * 0.3f * roots, size * 0.25f * roots + std::sin(a) * 2.0f, size * 0.05f, trunk, alpha);
        }
    for (int i = 0; i < 6; ++i) {
        const float ox = (hashf(seed, static_cast<uint32_t>(i)) - 0.5f) * size * 0.55f;
        const float oy = -size * 0.6f - hashf(seed, static_cast<uint32_t>(i + 10)) * size * 0.35f;
        const float r = size * (0.18f + hashf(seed, static_cast<uint32_t>(i + 20)) * 0.12f);
        pen.disc(ox, oy, r, leaf * (0.75f + 0.35f * hashf(seed, static_cast<uint32_t>(i + 30))), alpha);
    }
}

inline void draw_dead_tree(Pen& pen, float x, float y, float len, float ang, int depth, uint32_t seed, const RGB& c)
{
    const float x1 = x + std::sin(ang) * len, y1 = y - std::cos(ang) * len;
    pen.line(x, y, x1, y1, std::max(0.6f, len * 0.12f), c);
    if (depth <= 0)
        return;
    const float spread = 0.35f + hashf(seed, static_cast<uint32_t>(depth)) * 0.4f;
    draw_dead_tree(pen, x1, y1, len * 0.7f, ang - spread, depth - 1, seed * 3 + 1, c);
    draw_dead_tree(pen, x1, y1, len * 0.65f, ang + spread * 0.9f, depth - 1, seed * 7 + 2, c);
}

inline void draw_car(Pen& pen, const RGB& body, float alpha = 1.0f)
{
    pen.rect(-11, -7, 22, 5, body, alpha);
    const float xs[4] = {-6, 5, 8, -8}, ys[4] = {-11.5f, -11.5f, -7, -7};
    pen.poly(xs, ys, 4, body * 0.85f, alpha);
    pen.rect(-5.5f, -10.5f, 4.5f, 3.2f, hex(0x9AC8E0), alpha);
    pen.rect(0.0f, -10.5f, 5.0f, 3.2f, hex(0x9AC8E0), alpha);
    pen.disc(-6.5f, -2, 2.4f, hex(0x1A1A1A), alpha);
    pen.disc(6.5f, -2, 2.4f, hex(0x1A1A1A), alpha);
    pen.disc(-6.5f, -2, 1.0f, hex(0x8A8A8A), alpha);
    pen.disc(6.5f, -2, 1.0f, hex(0x8A8A8A), alpha);
    pen.rect(9.5f, -6.5f, 1.5f, 1.5f, hex(0xFFE080), alpha);
}

/// Snake along a path: `path(s)` gives the point s units behind the head.
template <typename Path>
inline void draw_snake(Pen& pen, Path&& path, float length, float thick, float tongue, const RGB& body, const RGB& belly,
                       float alpha = 1.0f)
{
    const int n = std::max(8, static_cast<int>(length / 1.2f));
    for (int i = n; i >= 0; --i) {
        const float s = length * static_cast<float>(i) / n;
        float x, y;
        path(s, x, y);
        const float taper = std::min(1.0f, (length - s) / (length * 0.35f) + 0.15f);
        const float r = thick * 0.5f * std::min(1.0f, taper) * (s < thick ? 0.85f + 0.15f * s / thick : 1.0f);
        const bool band = std::fmod(s, thick * 1.6f) < thick * 0.5f;
        pen.disc(x, y, r, band ? belly : body, alpha);
        if (!band)
            pen.disc(x - r * 0.2f, y - r * 0.35f, r * 0.35f, body * 1.35f, alpha * 0.6f);
    }
    float hx, hy, nx, ny;
    path(0, hx, hy);
    path(thick * 0.6f, nx, ny);
    const float dx = hx - nx, dy = hy - ny, l = std::max(0.01f, AudioKit::len(dx, dy));
    const float ux = dx / l, uy = dy / l;
    pen.ellipse(hx + ux * thick * 0.2f, hy + uy * thick * 0.2f, thick * 0.75f, thick * 0.5f, std::atan2(uy, ux), body, alpha);
    for (int side = -1; side <= 1; side += 2) {
        const float ex = hx + ux * thick * 0.35f - uy * side * thick * 0.28f, ey = hy + uy * thick * 0.35f + ux * side * thick * 0.28f;
        pen.disc(ex, ey, thick * 0.13f + 0.3f, hex(0xF8E040), alpha);
        pen.disc(ex, ey, thick * 0.06f + 0.2f, C::black, alpha);
    }
    if (tongue > 0.0f) {
        const float tx = hx + ux * thick * (0.9f + tongue * 0.8f), ty = hy + uy * thick * (0.9f + tongue * 0.8f);
        pen.line(hx + ux * thick * 0.8f, hy + uy * thick * 0.8f, tx, ty, std::max(0.5f, thick * 0.08f), hex(0xE02030), alpha);
        for (int side = -1; side <= 1; side += 2)
            pen.line(tx, ty, tx + (ux - uy * side * 0.6f) * thick * 0.3f, ty + (uy + ux * side * 0.6f) * thick * 0.3f,
                     std::max(0.5f, thick * 0.06f), hex(0xE02030), alpha);
    }
}

/// Vertical gradient sky in local coordinates: top colour at y0, bottom at y1.
inline RGB gradient(float y, float y0, float y1, const RGB& top, const RGB& bottom)
{
    return AudioKit::lerp(top, bottom, clamp01((y - y0) / (y1 - y0)));
}

}  // namespace SongScenes::BhsOpus
