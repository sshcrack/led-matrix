#pragma once
// Pieces shared by the repainted landscape and sport scenes: pre-painted
// sprites, layers that repeat sideways, craggy mountain ranges, and people
// with proper clothes and an outline so they stay readable across a room.
// Everything works in the fixed 128x128 picture (use_art_canvas()).
#include <shared/matrix/painter/Painter.h>

#include <algorithm>
#include <array>
#include <vector>

#include "FigureDraw.h"

namespace Hobbies {

inline Rgb rgb(Environment::Rgb c)
{
    return {c.r, c.g, c.b};
}

// ---------------------------------------------------------------- sprites
// A picture with transparency, painted once and copied every frame.
struct Sprite {
    int w = 0, h = 0;
    std::vector<float> px;  // r, g, b, alpha

    // Copies the sprite with its top-left corner at (x, y).
    void draw(Canvas& cv, int x, int y, float alpha = 1.0f, bool flip = false) const
    {
        for (int j = std::max(0, -y); j < std::min(h, cv.h - y); ++j)
            for (int i = std::max(0, -x); i < std::min(w, cv.w - x); ++i) {
                const float* p = &px[static_cast<size_t>((j * w + (flip ? w - 1 - i : i)) * 4)];
                if (p[3] > 0.99f && alpha >= 1.0f)
                    cv.set(x + i, y + j, {p[0], p[1], p[2]});
                else if (p[3] > 0.01f)
                    cv.blend(x + i, y + j, {p[0], p[1], p[2]}, p[3] * alpha);
            }
    }
    // Draws a layer that repeats every `w` pixels, shifted left by `scroll`.
    void draw_loop(Canvas& cv, float scroll, int y) const
    {
        const int shift = static_cast<int>(std::floor(scroll)) % w;
        const int first = shift < 0 ? shift + w : shift;
        for (int j = std::max(0, -y); j < std::min(h, cv.h - y); ++j) {
            int i = first;
            for (int x = 0; x < cv.w; ++x) {
                const float* p = &px[static_cast<size_t>((j * w + i) * 4)];
                if (p[3] > 0.99f)
                    cv.set(x, y + j, {p[0], p[1], p[2]});
                else if (p[3] > 0.01f)
                    cv.blend(x, y + j, {p[0], p[1], p[2]}, p[3]);
                if (++i == w)
                    i = 0;
            }
        }
    }
};

// Paints once on black and once on white; the difference is the transparency.
// `paint(canvas)` may only set or blend pixels, not add light to them.
template <typename F>
Sprite bake(int w, int h, F&& paint)
{
    Canvas black, white;
    black.resize(w, h);
    white.resize(w, h);
    std::fill(white.px.begin(), white.px.end(), 1.0f);
    paint(black);
    paint(white);
    Sprite s;
    s.w = w;
    s.h = h;
    s.px.assign(static_cast<size_t>(w * h * 4), 0.0f);
    for (size_t i = 0; i < static_cast<size_t>(w * h); ++i) {
        const float a = std::clamp(1.0f - (white.px[i * 3 + 1] - black.px[i * 3 + 1]), 0.0f, 1.0f);
        for (size_t c = 0; c < 3; ++c) s.px[i * 4 + c] = a > 0.01f ? black.px[i * 3 + c] / a : 0.0f;
        s.px[i * 4 + 3] = a;
    }
    return s;
}

// Value noise that repeats every `period` cells sideways.
inline float loop_noise(float x, float y, int period, uint32_t seed)
{
    const int ix = static_cast<int>(std::floor(x)), iy = static_cast<int>(std::floor(y));
    const float ux = smoothstep(0, 1, x - ix), uy = smoothstep(0, 1, y - iy);
    const auto at = [&](int i, int j) { return grain(((i % period) + period) % period, j, seed); };
    const float top = at(ix, iy) + (at(ix + 1, iy) - at(ix, iy)) * ux, low = at(ix, iy + 1) + (at(ix + 1, iy + 1) - at(ix, iy + 1)) * ux;
    return top + (low - top) * uy;
}

// ---------------------------------------------------------------- mountains
struct Peak {
    float x, y;         // summit
    float left, right;  // how steeply it falls on either side (rows per column)
};

struct RangeStyle {
    Rgb rock{0.42f, 0.43f, 0.52f};
    float snow_row = 40.0f;  // snow lies above this row, ragged
    float haze = 0.45f;      // how far the foot melts into the air
    float curve = 0.0f;      // >0 sweeps the foot out like a volcano
    int loop = 0;            // repeats every `loop` columns (0 = does not)
    uint32_t seed = 1;
};

// The skyline of a range at column x: the highest peak there wins.
inline float range_top(const std::vector<Peak>& peaks, const RangeStyle& st, float x, size_t* which = nullptr, float* across = nullptr)
{
    float best = 1e9f;
    for (size_t i = 0; i < peaks.size(); ++i) {
        float dx = x - peaks[i].x;
        if (st.loop > 0)
            dx -= st.loop * std::round(dx / st.loop);
        const float away = std::fabs(dx), steep = dx < 0 ? peaks[i].left : peaks[i].right;
        const float y = peaks[i].y + steep * away / (1.0f + st.curve * away);
        if (y < best) {
            best = y;
            if (which)
                *which = i;
            if (across)
                *across = dx;
        }
    }
    return best;
}

// A mountain range down to row `bottom`: every summit has a bright and a
// shaded face along a crooked ridge, gullies run down both, snow lies on top
// and thins out in tongues.
inline void paint_range(Painter& p, const std::vector<Peak>& peaks, int bottom, const RangeStyle& st)
{
    const auto& L = p.look;
    const Rgb air = rgb(L.haze);
    const Rgb low_sun =
        mix({1, 1, 1}, {std::min(1.25f, 0.55f + 0.7f * L.sun_color.r), 0.45f + 0.6f * L.sun_color.g, 0.45f + 0.6f * L.sun_color.b},
            0.85f * L.twilight * (1.0f - L.overcast));
    const float hard = 0.45f + 0.55f * std::max(p.sun(), 0.8f * L.moon_light);
    const int cells = st.loop > 0 ? st.loop / 4 : 4096;
    for (int x = 0; x < p.cv.w; ++x) {
        size_t id = 0;
        float dx = 0;
        const float jag =
            2.6f * (loop_noise(x * 0.25f, 3.0f, cells, st.seed) - 0.5f) + 1.4f * (grain(st.loop > 0 ? x % st.loop : x, 1, st.seed) - 0.5f);
        const float top = range_top(peaks, st, x + 0.5f, &id, &dx) + jag;
        for (int y = std::max(0, static_cast<int>(top)); y < std::min(bottom, p.cv.h); ++y) {
            const float fall = y - peaks[id].y, d = y - top;
            const float crook =
                (soft_noise(fall * 0.17f, static_cast<float>(id) * 7.0f, st.seed + 1) - 0.5f) * std::min(13.0f, fall * 0.9f);
            const float face = std::clamp((dx - crook) * p.side * 0.55f, -1.0f, 1.0f);
            const float run = dx < 0 ? -1.0f : 1.0f;
            // Gullies lean outwards as they fall.
            const float gx = x * 0.25f - run * fall * 0.075f, gy = fall * 0.045f;
            const float gully = loop_noise(gx, gy, cells, st.seed + 2);
            const float cut = (loop_noise(gx + 0.35f * p.side, gy, cells, st.seed + 2) - gully) * 2.2f;
            const float fine = grain(x, y, st.seed + 3) - 0.5f;
            const float tone = 1.0f + hard * (0.27f * face + 0.85f * cut) + 0.09f * fine;
            const float line = st.snow_row + 24.0f * (gully - 0.5f) + 5.0f * fine;
            float white = smoothstep(2.0f, -2.0f, y - line) * (cut * p.side < -0.24f && face < 0.4f ? 0.25f : 1.0f);
            white = std::max(white, L.snow_cover * (0.62f + 0.3f * gully));
            Rgb rock = scale(
                mix(st.rock, tinted(st.rock, {1.12f, 1.0f, 0.86f}), loop_noise(x * 0.125f, y * 0.2f, std::max(1, cells / 2), st.seed + 4)),
                tone * (0.90f + 0.18f * grain(x, y / 2, st.seed + 5)));
            const Rgb snow = mix({0.56f, 0.67f, 0.92f}, {1.0f, 0.985f, 0.96f}, std::clamp(0.62f + (tone - 1.0f) * 1.5f, 0.0f, 1.0f));
            Rgb c = p.lit(mix(rock, snow, white));
            if (face > 0)
                c = mix(c, tinted(c, low_sun), face);
            const float foot = std::clamp(d / std::max(1.0f, bottom - peaks[id].y), 0.0f, 1.0f);
            p.cv.set(x, y, mix(c, air, st.haze * (0.15f + 0.85f * foot * foot)));
        }
    }
}

// ---------------------------------------------------------------- people
// Clothes of a person drawn by person(). Colours come in already lit.
struct Outfit {
    Rgb skin{0.86f, 0.62f, 0.46f}, hair{0.20f, 0.12f, 0.08f};
    Rgb top{0.80f, 0.20f, 0.18f}, bottom{0.16f, 0.20f, 0.32f}, socks{0.9f, 0.9f, 0.9f}, shoes{0.10f, 0.09f, 0.10f};
    bool sleeves = true;  // long sleeves
    bool shorts = false;
    enum class Hat { None, Cap, Beanie, Helmet } hat = Hat::None;
    Rgb hat_color{0.9f, 0.7f, 0.2f};
    bool goggles = false;
    bool pack = false;
    Rgb pack_color{0.85f, 0.40f, 0.14f};
    float rim = 0.55f;  // dark outline that lifts the figure off the ground
};

// A side-view person built like figure(), with an outline, two-tone cloth and
// clothes. `facing` may lie between -1 and 1 while they turn.
inline FigureOut person(Canvas& cv, float x, float ground, float s, float facing, const Pose& p, const Outfit& o, float lift = 0.0f)
{
    const auto dir = [&](float a) -> Point { return {std::sin(a) * facing, std::cos(a)}; };
    const auto along = [&](Point a, float angle, float length) -> Point {
        const Point d = dir(angle);
        return {a.x + d.x * length * s, a.y + d.y * length * s};
    };
    float drop = 0.0f;
    for (int i = 0; i < 2; ++i) drop = std::max(drop, std::cos(p.thigh[i]) * kThigh + std::cos(p.shin[i]) * kShin);
    FigureOut out;
    const Point hip{x, ground - (drop + 0.7f + lift) * s};
    const Point neck = along(hip, kPi - p.lean, kTorso);
    const Point shoulder{neck.x, neck.y + 0.8f * s};
    out.hip = hip;
    out.head = along(neck, kPi - p.lean * 0.6f, kHeadR + 0.35f);
    Point knee[2], ankle[2], elbow[2];
    for (int i = 0; i < 2; ++i) {
        knee[i] = along(hip, p.thigh[i], kThigh);
        ankle[i] = along(knee[i], p.shin[i], kShin);
        elbow[i] = along(shoulder, p.upperArm[i], kUpperArm);
        out.hand[i] = along(elbow[i], p.foreArm[i], kForeArm);
    }
    const auto cap = [&](Point a, float ra, Point b, float rb, Rgb c, float alpha = 1.0f) {
        cv.capsule(a.x, a.y, ra * s, b.x, b.y, rb * s, c, alpha);
    };
    const auto toe = [&](int i) -> Point { return {ankle[i].x + 1.5f * facing * s, ankle[i].y + 0.35f * s}; };
    if (o.rim > 0.0f) {
        const Rgb dark{0.03f, 0.04f, 0.07f};
        const float e = 0.75f / std::max(0.5f, s);
        for (int i = 0; i < 2; ++i) {
            cap(hip, 1.2f + e, knee[i], 0.95f + e, dark, o.rim * 0.6f);
            cap(knee[i], 0.9f + e, ankle[i], 0.7f + e, dark, o.rim * 0.6f);
            cap(elbow[i], 0.6f + e, out.hand[i], 0.6f + e, dark, o.rim * 0.5f);
        }
        cap(hip, 1.4f + e, neck, 1.5f + e, dark, o.rim);
        cv.ellipse(out.head.x, out.head.y, (kHeadR + 0.1f + e) * s, (kHeadR + 0.2f + e) * s, 0, dark, o.rim);
    }
    const auto leg = [&](int i, float shade) {
        const Rgb cloth = scale(o.bottom, shade), skin = scale(o.skin, shade);
        if (o.shorts) {
            const Point hem = along(hip, p.thigh[i], kThigh * 0.72f);
            cap(hip, 1.0f, knee[i], 0.85f, skin);
            cap(knee[i], 0.8f, ankle[i], 0.65f, scale(o.socks, shade));
            cap(hip, 1.25f, hem, 1.2f, cloth);
        }
        else {
            cap(hip, 1.2f, knee[i], 0.95f, cloth);
            cap(knee[i], 0.9f, ankle[i], 0.75f, cloth);
        }
        cap({ankle[i].x - 0.3f * facing * s, ankle[i].y + 0.3f * s}, 0.62f, toe(i), 0.55f, scale(o.shoes, shade));
    };
    const auto arm = [&](int i, float shade) {
        cap(shoulder, 0.85f, elbow[i], 0.72f, scale(o.top, shade));
        cap(elbow[i], 0.65f, out.hand[i], 0.58f, scale(o.sleeves ? o.top : o.skin, shade));
        cv.ellipse(out.hand[i].x, out.hand[i].y, 0.62f * s, 0.62f * s, 0, scale(o.skin, shade));
    };
    arm(0, 0.68f);
    leg(0, 0.66f);
    if (o.pack) {
        const Point mid = along(hip, kPi - p.lean, kTorso * 0.62f), back = along(mid, -kPi / 2 - p.lean, 2.0f);
        cv.ellipse(back.x, back.y, 1.7f * s, 2.9f * s, p.lean * facing, scale(o.pack_color, 0.78f));
        cv.ellipse(back.x, back.y - 0.6f * s, 1.3f * s, 1.9f * s, p.lean * facing, o.pack_color);
    }
    leg(1, 1.0f);
    // Torso: shaded towards the back, light on the chest.
    cap(hip, 1.35f, neck, 1.45f, scale(o.top, 0.80f));
    cap({hip.x + 0.5f * facing * s, hip.y - 0.6f * s}, 0.85f, {neck.x + 0.5f * facing * s, neck.y + 0.3f * s}, 1.0f, o.top);
    // Head: hair behind, face in front.
    const Point h = out.head;
    cv.ellipse(h.x - 0.25f * facing * s, h.y - 0.25f * s, (kHeadR + 0.1f) * s, (kHeadR + 0.1f) * s, 0, o.hair);
    cv.ellipse(h.x + 0.45f * facing * s, h.y + 0.35f * s, 1.25f * s, 1.35f * s, 0, o.skin);
    const float look_up = p.headTilt;
    if (o.goggles)
        cap({h.x - 0.2f * facing * s, h.y - 0.1f * s}, 0.45f, {h.x + 1.6f * facing * s, h.y}, 0.55f, {0.95f, 0.62f, 0.20f});
    if (o.hat == Outfit::Hat::Cap) {
        cv.ellipse(h.x - 0.1f * facing * s, h.y - 0.95f * s, 1.8f * s, 1.05f * s, 0, o.hat_color);
        cap({h.x + 0.8f * facing * s, h.y - 0.65f * s}, 0.42f, {h.x + 2.8f * facing * s, h.y - (0.45f + look_up) * s}, 0.36f,
            scale(o.hat_color, 0.8f));
    }
    else if (o.hat == Outfit::Hat::Beanie) {
        cv.ellipse(h.x - 0.2f * facing * s, h.y - 0.9f * s, 1.85f * s, 1.25f * s, 0, o.hat_color);
        cap({h.x - 1.6f * facing * s, h.y - 0.35f * s}, 0.4f, {h.x + 1.4f * facing * s, h.y - 0.45f * s}, 0.4f, scale(o.hat_color, 0.72f));
        cv.ellipse(h.x - 0.6f * facing * s, h.y - 2.3f * s, 0.7f * s, 0.7f * s, 0, mix(o.hat_color, {1, 1, 1}, 0.6f));
    }
    else if (o.hat == Outfit::Hat::Helmet) {
        cv.ellipse(h.x - 0.25f * facing * s, h.y - 0.6f * s, 2.05f * s, 1.6f * s, 0, o.hat_color);
        cv.ellipse(h.x - 0.5f * facing * s, h.y - 1.2f * s, 1.0f * s, 0.5f * s, 0, mix(o.hat_color, {1, 1, 1}, 0.45f));
    }
    arm(1, 0.94f);
    return out;
}

// A run cycle: `effort` 0 stands breathing, 1 sprints.
inline Pose run_pose(float phase, float effort)
{
    Pose p;
    p.lean = 0.04f + 0.24f * effort;
    const float swing = 0.12f + 0.78f * effort;
    for (int i = 0; i < 2; ++i) {
        const float a = kTau * (phase + 0.5f * i), forward = std::max(0.0f, std::cos(a));
        p.thigh[i] = swing * (std::sin(a) + 0.18f * effort);
        p.shin[i] = p.thigh[i] - (0.10f + 1.75f * effort * forward * forward);
        const float b = a + kPi;
        p.upperArm[i] = 0.95f * swing * std::sin(b) - 0.05f;
        p.foreArm[i] = p.upperArm[i] + 0.35f + 1.15f * effort;
    }
    return p;
}

}  // namespace Hobbies
