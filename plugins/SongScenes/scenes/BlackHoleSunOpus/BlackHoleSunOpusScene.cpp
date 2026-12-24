#include "BlackHoleSunOpusScene.h"

#include <array>
#include <cmath>

#include "Art.h"

// Story: a boy in a yellow raincoat in a pastel suburb where everyone wears
// the same grinning mask. Verse 1 he wakes sick, puts on the mask, hides,
// watches a snake, a shamed sun, a heat wave and a dead sky, and screams;
// the black hole sun comes out of his scream (chorus 1). Verse 2 is cold
// and numb (stuttering TV, a dog losing its warmth, a clock running out, an
// endless snake, sleepwalking, a prayer for his childhood, heaven and hell, a
// record player dying). Chorus 2 he takes the mask off on a roof and lets it
// fly into the sun; chorus 3 the town lifts into it and so does he. The solo
// falls through the black hole into a lake; verse 3 he sits under water while
// his fears and the masked neighbours vanish; chorus 4 he surfaces alone;
// the outro is the world spiralling into the sun, he drifts into the corona
// and the sun becomes his pupil as his eye closes. Times are song seconds.

namespace SongScenes {

using namespace BhsOpus;

namespace {

// ---- song identity and timeline ----------------------------------------------

constexpr float kDuration = 318.586f;

SongInfo song_info()
{
    return {"song_black_hole_sun_opus", "Soundgarden", "Black Hole Sun", {"2EoOZnxNgtmZaD8uUmz2nD"}, kDuration};
}

Storyboard song_storyboard()
{
    return Storyboard(kDuration,
                      {
                          {0.0f, "intro", 0.25f},
                          {15.4f, "verse1", 0.6f},
                          {53.9f, "chorus1", 0.85f},
                          {74.7f, "verse2", 0.6f},
                          {113.1f, "chorus2", 0.85f},
                          {131.5f, "chorus3", 0.9f},
                          {173.0f, "solo", 1.0f},
                          {206.1f, "verse3", 0.6f},
                          {217.2f, "chorus4", 0.85f},
                          {235.3f, "outro", 0.95f},
                          {301.0f, "fade", 0.3f},
                      },
                      {
                          {54.16f, 1.0f, "sun_ignites"},
                          {113.27f, 1.0f, "sun_ignites"},
                          {131.71f, 1.0f, "sun_ignites"},
                          {217.40f, 1.0f, "sun_ignites"},
                          {235.46f, 1.0f, "sun_ignites"},
                          {122.41f, 5.0f, "unmask"},
                          {173.2f, 33.0f, "fall_through"},
                          {295.43f, 4.0f, "eye_closes"},
                      },
                      {
                          {0.0f, 105.0f, 4},
                          {15.4f, 105.0f, 4},
                          {54.0f, 105.0f, 4},
                          {74.7f, 105.0f, 4},
                          {113.1f, 105.0f, 4},
                          {131.6f, 105.0f, 4},
                          {173.0f, 105.0f, 4},
                          {206.2f, 105.0f, 4},
                          {217.3f, 105.0f, 4},
                          {235.3f, 107.4f, 4},
                      });
}

// ---- shared context -------------------------------------------------------------

struct Ctx {
    float T = 0;      ///< song seconds for this shot (also for the outgoing one)
    float local = 0;  ///< seconds into the shot
    float len = 1;
    float beat = 0;  ///< tempo-map pulse 1 -> 0 over each beat
    float kick = 0;  ///< live kick, 0 without audio
    Buffer* scratch = nullptr;
};

Camera cam_at(float x, float y, float zoom = 1.0f, float angle = 0.0f)
{
    Camera c;
    c.x = x;
    c.y = y;
    c.zoom = zoom;
    c.angle = angle;
    return c;
}

/// Exponential zoom between two values (feels like a constant-speed push).
float zoom_lerp(float a, float b, float e)
{
    return std::exp(mixf(std::log(a), std::log(b), e));
}

void vgrad(Buffer& b, float y0, float y1, const RGB& top, const RGB& bottom)
{
    for (int y = 0; y < b.h; ++y) {
        const RGB c = gradient(y + 0.5f, y0, y1, top, bottom);
        for (int x = 0; x < b.w; ++x) b.at(x, y) = c;
    }
}

void stars(Buffer& b, float t, int n, float alpha, uint32_t seed, float drift_x = 0, float drift_y = 0)
{
    for (int i = 0; i < n; ++i) {
        const auto k = static_cast<uint32_t>(i) + seed * 7919u;
        const float x = fract(hashf(k, 1) + drift_x / b.w) * b.w, y = fract(hashf(k, 2) + drift_y / b.h) * b.h;
        const float tw = 0.5f + 0.5f * std::sin(t * (1.0f + hashf(k, 3) * 3.0f) + hashf(k, 4) * Tau);
        b.splat(x, y, hex(0xE8E8FF) * (alpha * (0.3f + 0.7f * tw) * (0.4f + 0.6f * hashf(k, 5))));
    }
}

/// Fade the whole buffer.
void fade(Buffer& b, float k)
{
    for (auto& p : b.px) p = p * k;
}

RGB sample(const Buffer& b, float x, float y, bool black_outside = false)
{
    if (black_outside && (x < 0 || y < 0 || x >= b.w || y >= b.h))
        return {0, 0, 0};
    x = std::clamp(x - 0.5f, 0.0f, b.w - 1.001f);
    y = std::clamp(y - 0.5f, 0.0f, b.h - 1.001f);
    const int x0 = static_cast<int>(x), y0 = static_cast<int>(y);
    const int x1 = std::min(b.w - 1, x0 + 1), y1 = std::min(b.h - 1, y0 + 1);
    const float fx = x - x0, fy = y - y0;
    const auto at = [&](int xx, int yy) { return b.px[static_cast<size_t>(yy * b.w + xx)]; };
    return AudioKit::lerp(AudioKit::lerp(at(x0, y0), at(x1, y0), fx), AudioKit::lerp(at(x0, y1), at(x1, y1), fx), fy);
}

/// Displace the buffer by f(x, y) -> (dx, dy) using the scratch copy.
template <typename F>
void warp(Buffer& b, Buffer& scratch, F&& f)
{
    scratch.px = b.px;  // same size: no allocation
    for (int y = 0; y < b.h; ++y)
        for (int x = 0; x < b.w; ++x) {
            float dx = 0, dy = 0;
            f(x + 0.5f, y + 0.5f, dx, dy);
            b.at(x, y) = sample(scratch, x + 0.5f + dx, y + 0.5f + dy);
        }
}

/// Rain falling at `speed` px/s from t0 that reverses (rises) from `rev`.
float rain_pos(float T, float speed, float rev, float rev_len = 1.4f)
{
    return speed * T - 2.0f * speed * ramp_integral(T, rev, rev_len);
}

/// Hit envelopes summed over a list of times.
float hits(float T, std::initializer_list<float> at, float decay = 0.6f)
{
    float v = 0;
    for (float a : at) v += hit(T, a, decay);
    return v;
}

/// Steps 0, 1, 2, ... eased in at each time in `at`.
float steps(float T, std::initializer_list<float> at, float dur = 0.6f, EaseFn ease = Ease::out_cubic)
{
    float v = 0;
    for (float a : at) v += window(T, a, dur, ease);
    return v;
}

HouseLook house_look(uint32_t i, float lit, float dim = 1.0f)
{
    static constexpr std::array<RGB, 6> walls = {hex(0xE8B4A0), hex(0xA8D8C0), hex(0xF0D890), hex(0xC0B0E0), hex(0xF0A8B8), hex(0x98C0E0)};
    static constexpr std::array<RGB, 4> roofs = {hex(0x6A4A5A), hex(0x4A5A6A), hex(0x7A4A3A), hex(0x5A4A6A)};
    HouseLook l;
    l.wall = walls[i % walls.size()] * dim;
    l.roof = roofs[(i * 7 + 3) % roofs.size()] * dim;
    l.trim = hex(0xF8F0E8) * dim;
    l.lit = lit;
    return l;
}

/// A row of houses with bases on `ground`, x from x0 every `step`.
void house_row(Pen& pen, float x0, float step, int n, float ground, float w, float h, float lit, float dim, uint32_t seed)
{
    for (int i = 0; i < n; ++i) {
        const auto k = static_cast<uint32_t>(i) + seed;
        const float hw = w * (0.85f + 0.3f * hashf(k, 11)), hh = h * (0.85f + 0.3f * hashf(k, 12));
        pen.local(x0 + i * step, ground);
        draw_house(pen, hw, hh, house_look(k, lit, dim), k);
    }
    pen.world();
}

constexpr std::array<RGB, 5> kNeighbourCoats = {hex(0x4AA0A0), hex(0xE08AA8), hex(0x9A80C8), hex(0x8AA050), hex(0xD07A50)};

// ===================================================================================
// Intro
// ===================================================================================

void intro_sky(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    const float k = window(T, 0.6f, 6.9f, Ease::in_out_cubic);
    const Camera cam = cam_at(64, mixf(-96, 92, k), zoom_lerp(1.0f, 1.7f, window(T, 4.5f, 3.4f, Ease::in_out_cubic)));
    Pen pen(b, cam);
    pen.field([&](float, float wy, const RGB&) {
        if (wy < -60)
            return gradient(wy, -180, -60, hex(0x141432), hex(0x4A3E6E));
        return gradient(wy, -60, 112, hex(0x4A3E6E), hex(0xF4C08E));
    });
    // fading stars high up
    for (int i = 0; i < 46; ++i) {
        const auto ki = static_cast<uint32_t>(i);
        const float x = hashf(ki, 1) * 180 - 26, y = -200 + hashf(ki, 2) * 150;
        const float tw = 0.6f + 0.4f * std::sin(T * 2.0f + i);
        pen.disc(x, y, 0.5f, hex(0xE8E8FF), tw * (1.0f - window(T, 2.0f, 6.0f)));
    }
    // the pale sun with its growing black spot
    pen.glow(84, -118, 22, hex(0xFFD8A0), 0.5f);
    pen.disc(84, -118, 12, hex(0xFFF0C8));
    pen.disc(86 + std::sin(T * 0.3f), -120, 2.0f + T * 0.55f, hex(0x1A1010), 0.9f);
    // far layer (parallax)
    {
        Camera far = cam;
        far.y = 64 + (cam.y - 64) * 0.55f;
        far.zoom = 1 + (cam.zoom - 1) * 0.4f;
        Pen fp(b, far);
        for (int i = 0; i < 9; ++i) {
            fp.local(-8 + i * 18.0f, 92);
            draw_house(fp, 13, 10 + hashf(static_cast<uint32_t>(i), 3) * 6, HouseLook{hex(0x7A6890), hex(0x5A4A70), hex(0x8A78A0), 0.3f},
                       i);
        }
        fp.world();
        fp.rect(-80, 92, 300, 40, hex(0x5A4A70));
    }
    // mid layer
    {
        Camera mid = cam;
        mid.y = 64 + (cam.y - 64) * 0.8f;
        mid.zoom = 1 + (cam.zoom - 1) * 0.7f;
        Pen mp(b, mid);
        house_row(mp, -20, 30, 7, 104, 20, 14, 0.4f, 0.55f, 40);
        mp.rect(-80, 104, 300, 40, hex(0x3A3048));
        for (int i = 0; i < 6; ++i) {
            mp.local(-4 + i * 30.0f + 15, 104);
            draw_tree(mp, 16, hex(0x3A5048), hex(0x2A2028), 70 + static_cast<uint32_t>(i));
        }
        mp.world();
    }
    // near: the boy's house with the lit window
    pen.local(64, 120);
    draw_house(pen, 46, 40, HouseLook{hex(0xD8A890), hex(0x5A3A48), hex(0xF0E0D0), 0.0f}, 7);
    pen.world();
    const float lamp = 0.75f + 0.25f * std::sin(T * 1.3f);
    pen.rect(55, 84, 18, 15, hex(0xF0E0D0));
    pen.rect(57, 86, 14, 11, AudioKit::lerp(hex(0xFFC870), hex(0xFFE8A8), lamp));
    pen.line(64, 86, 64, 97, 1.0f, hex(0xF0E0D0));
    pen.glow(64, 91, 9, hex(0xFFB050), 0.35f * lamp);
    pen.rect(-60, 120, 260, 30, hex(0x2A2232));
}

void intro_bedroom(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    const float e = window(T, 8.6f, 6.4f, Ease::in_out_cubic);
    // the right eye of the face below sits at (67.4, 37.6)
    const Camera cam = cam_at(mixf(64, 67.4f, e), mixf(66, 37.6f, e), zoom_lerp(1.0f, 7.5f, e));
    Pen pen(b, cam);
    // floorboards
    pen.field([&](float wx, float wy, const RGB&) {
        const float plank = fract(wx / 9.0f);
        const RGB base = AudioKit::lerp(hex(0x22243A), hex(0x2C2E46), hashf(static_cast<uint32_t>(std::floor(wx / 9.0f)) + 400u, 1));
        return base * (plank < 0.06f ? 0.6f : 1.0f) * (0.85f + 0.15f * noise(wx * 0.3f, wy * 0.02f));
    });
    // bed
    pen.rect(26, 16, 76, 108, hex(0x4A3428));
    pen.rect(29, 19, 70, 102, hex(0xD8D4E0));
    // pillow and hair spread
    pen.ellipse(64, 36, 22, 10, 0, hex(0xF0F0F8));
    pen.ellipse(64, 30, 13, 6, 0, C::hair);
    Face f;
    f.mask = 0;
    f.eyes_closed = 1;
    f.tired = 0.3f;
    draw_face(pen, 64, 38, 9, f);
    // blanket breathing over him
    const float breath = 1.0f + 0.03f * std::sin(T * 1.6f);
    pen.local(64, 48, 0, 1);
    {
        const float xs[4] = {-33, 33, 33 * breath, -33 * breath}, ys[4] = {0, 0, 72, 72};
        pen.poly(xs, ys, 4, hex(0x3A5A8A));
        for (int i = 0; i < 6; ++i) pen.line(-32, 8.0f + i * 11, 32, 8.0f + i * 11, 1.2f, hex(0x5A7AAA), 0.7f);
        pen.rect(-33, 0, 66, 4, hex(0xE8E8F0));
    }
    pen.world();
    // the window light falling across the bed, curtains breathing
    const float sway = std::sin(T * 0.8f) * 3.0f;
    {
        const float xs[4] = {104, 128, 70, 40}, ys[4] = {-10, -10, 130, 130};
        pen.poly(xs, ys, 4, hex(0xFFB878), 0.16f, true);
    }
    pen.rect(102 + sway, -6, 10, 60, hex(0x6A3A5A));
    pen.rect(120 - sway * 0.5f, -6, 10, 60, hex(0x6A3A5A));
    for (int i = 0; i < 14; ++i) {
        const auto ki = static_cast<uint32_t>(i) + 300;
        const float px = 50 + hashf(ki, 1) * 60 + std::sin(T * 0.5f + i) * 3, py = fract(hashf(ki, 2) - T * 0.02f) * 128;
        pen.disc(px, py, 0.5f, hex(0xFFE0B0), 0.5f);
    }
}

// ===================================================================================
// Verse 1
// ===================================================================================

void eye_open(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    static const Keyframes look_x{{15.9f, 0.0f}, {16.35f, -1.0f}, {16.95f, 1.0f}, {17.5f, 0.15f}, {18.2f, 0.0f}};
    static const Keyframes look_y{{17.5f, 0.0f}, {18.2f, 0.35f}, {19.0f, 0.4f}, {19.6f, 0.0f}};
    Eye e;
    e.open = window(T, 15.45f, 0.5f, Ease::out_back) * mixf(1.0f, 0.55f, window(T, 17.88f, 0.9f, Ease::out_cubic));
    e.open *= 1.0f - 0.9f * std::max(0.0f, 1.0f - std::fabs(T - 16.75f) / 0.12f);  // a blink
    e.look_x = look_x.at(T);
    e.look_y = look_y.at(T);
    e.blood = window(T, 17.88f, 1.2f, Ease::out_cubic);
    e.pupil = 0.35f + 0.25f * window(T, 19.1f, 0.9f, Ease::in_out_cubic);
    const float W = 56.0f * (1.0f + 0.12f * window(T, 15.0f, 5.0f, Ease::smooth));
    draw_eye(b, 64, 66, W, e, T);
    // fever: warm wash and a sweat drop running down
    for (auto& p : b.px) p = p + hex(0x401000) * (e.blood * 0.25f);
    Pen pen(b, cam_at(64, 64));
    const float sd = T - 18.3f;
    if (sd > 0) {
        const float y = 8 + sd * sd * 14.0f;
        pen.ellipse(24, y, 2.2f, 3.0f, 0, hex(0xB8D0E0), 0.8f);
        pen.disc(23.2f, y - 1, 0.7f, C::white, 0.9f);
    }
}

void masks(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    const float e = window(T, 20.2f, 4.0f, Ease::in_out_cubic);
    const Camera cam = cam_at(64, mixf(70, 80, e), zoom_lerp(1.0f, 1.5f, e));
    Pen pen(b, cam);
    pen.field([&](float, float wy, const RGB&) { return gradient(wy, -40, 96, hex(0xC8D860), hex(0xF4E8A8)); });
    pen.glow(100, 10, 10, hex(0xFFF0A0), 0.8f);
    pen.disc(100, 10, 6, hex(0xFFF8D0));
    pen.disc(101, 9, 2.6f, hex(0x3A2010), 0.8f);
    house_row(pen, -10, 34, 6, 96, 26, 22, 0.0f, 1.0f, 3);
    pen.rect(-60, 96, 260, 10, hex(0xB0B0A8));
    pen.rect(-60, 106, 260, 40, hex(0x7AA050));
    static constexpr std::array<int, 4> order = {1, 3, 0, 2};
    const std::array<float, 4> xs = {14, 39, 89, 114};
    for (int i = 0; i < 4; ++i) {
        Pose p;
        p.x = xs[static_cast<size_t>(i)];
        p.y = 116;
        p.s = 1.6f;
        p.coat = kNeighbourCoats[static_cast<size_t>(i)];
        p.coat_dark = p.coat * 0.7f;
        p.dress = i % 2 == 1;
        p.hair = i == 2 ? hex(0xC8A060) : hex(0x4A3020);
        p.mask = window(T, 20.28f + order[static_cast<size_t>(i)] * 0.57f, 0.35f, Ease::out_back);
        p.arm_l = p.arm_r = 0.15f + 0.05f * std::sin(T * 2 + i);
        draw_person(pen, p);
    }
    // the boy lifts his own mask and puts it on
    Pose boy;
    boy.x = 64;
    boy.y = 116;
    boy.s = 1.6f;
    const float lift = window(T, 21.8f, 0.5f, Ease::out_cubic) * (1.0f - window(T, 22.55f, 0.5f, Ease::in_out_cubic));
    boy.arm_r = 0.2f + 2.3f * lift;
    boy.mask = window(T, 22.4f, 0.4f, Ease::out_back);
    boy.look = (1.0f - window(T, 21.5f, 0.6f)) * std::sin(T * 3.0f) * 0.6f;
    draw_person(pen, boy);
    if (lift > 0.05f && boy.mask < 0.05f) {
        pen.world();
        draw_mask_prop(pen, 64 + 3.0f * 1.6f + 5.0f, 116 - 26.0f * 1.6f + (1.0f - lift) * 10.0f, 3.6f * 1.6f, 0.3f, 1.0f);
    }
}

void hide(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    vgrad(b, 0, 128, hex(0xA8B850), hex(0xD8C890));
    Pen bg(b, cam_at(64, 64));
    for (int i = 0; i < 5; ++i) bg.glow(10.0f + i * 28, 70, 14, kNeighbourCoats[static_cast<size_t>(i)] * 0.5f, 0.6f);
    const float push = 1.0f + 0.06f * window(T, 24.2f, 2.4f);
    Pen pen(b, cam_at(64, 64, push));
    Face f;
    f.mask = 1;
    f.hands = window(T, 24.33f, 0.55f, Ease::out_cubic);
    f.bow = window(T, 24.6f, 1.0f, Ease::in_out_cubic);
    draw_face(pen, 64, 58, 30, f);
}

void snake(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    const float hx = -18 + (T - 26.45f) * 64.0f;
    const Camera cam = cam_at(64 + (hx - 64) * 0.2f, 64);
    Pen pen(b, cam);
    pen.field([&](float wx, float wy, const RGB&) {
        const float stripe = (static_cast<int>(std::floor((wx + wy * 0.3f) / 18.0f)) & 1) ? 1.0f : 0.88f;
        const float n = noise(wx * 0.25f, wy * 0.25f);
        return AudioKit::lerp(hex(0x4A8A30), hex(0x78B048), n) * stripe;
    });
    for (int i = 0; i < 14; ++i) {
        const auto ki = static_cast<uint32_t>(i) + 50;
        const float fx = hashf(ki, 1) * 200 - 36, fy = hashf(ki, 2) * 128;
        pen.disc(fx, fy, 1.3f, i % 3 == 0 ? hex(0xF0E060) : hex(0xF0F0F0));
        pen.disc(fx, fy, 0.5f, hex(0xE0A030));
    }
    const auto path = [&](float d, float& x, float& y) {
        const float px = hx - d * 0.93f;
        x = px;
        y = 66 + 12 * std::sin(px * 0.085f);
    };
    // shadow, then the snake
    const auto shadow = [&](float d, float& x, float& y) {
        path(d, x, y);
        x += 2;
        y += 3;
    };
    draw_snake(pen, shadow, 96, 11, 0, hex(0x1A3010), hex(0x1A3010), 0.4f);
    const float flick = std::sin(T * 2.6f) > 0.0f ? std::max(0.0f, std::sin(T * 14.0f)) : 0.0f;
    draw_snake(pen, path, 96, 11, flick, hex(0x2E7A2A), hex(0xD8C040));
    // grass blades in front
    for (int i = 0; i < 40; ++i) {
        const auto ki = static_cast<uint32_t>(i) + 90;
        const float gx = hashf(ki, 1) * 180 - 26, gy = 112 + hashf(ki, 2) * 20;
        pen.line(gx, gy, gx + std::sin(T * 2 + i) * 1.5f, gy - 6 - hashf(ki, 3) * 5, 1.0f, hex(0x2A6A20));
    }
}

void sun_disgrace(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    const float d = window(T, 29.3f, 3.2f, Ease::in_out_cubic);
    const float flinch = hit(T, 29.23f, 0.4f);
    Camera cam = cam_at(64, 64);
    cam.shake(1.5f * flinch, T);
    Pen pen(b, cam);
    pen.field([&](float, float wy, const RGB&) {
        const RGB top = AudioKit::lerp(hex(0xF09040), hex(0x5A3A30), d), bot = AudioKit::lerp(hex(0xF8D878), hex(0x9A6A40), d);
        return gradient(wy, 0, 112, top, bot);
    });
    const float cy = mixf(50, 62, d);
    pen.glow(64, cy, 30, hex(0xFFA040), 0.6f * (1.0f - d * 0.7f));
    // drooping rays
    for (int i = 0; i < 14; ++i) {
        const float a = i * Tau / 14 + T * 0.15f;
        const float len = (11 + 3 * std::sin(T * 3 + i)) * (1.0f - 0.45f * d);
        const float x0 = 64 + std::cos(a) * 24, y0 = cy + std::sin(a) * 24;
        // bend the ray tip toward the ground
        const float ta = a + std::sin(Pi * 0.5f - a) * 0.9f * d;
        const float x1 = x0 + std::cos(a) * len * 0.5f, y1 = y0 + std::sin(a) * len * 0.5f;
        const float x2 = x1 + std::cos(ta) * len * 0.6f, y2 = y1 + std::sin(ta) * len * 0.6f + d * 4;
        const RGB rc = AudioKit::lerp(hex(0xFFD040), hex(0x8A5A30), d);
        pen.line(x0, y0, x1, y1, 2.4f, rc);
        pen.line(x1, y1, x2, y2, 2.0f - d, rc);
    }
    pen.disc(64, cy, 20, AudioKit::lerp(hex(0xFFC040), hex(0xC08030), d * 0.6f));
    // the black stain spreading over the sun
    for (int y = 0; y < b.h; ++y)
        for (int x = 0; x < b.w; ++x) {
            const float wx = x + 0.5f - cam.shake_x, wy = y + 0.5f - cam.shake_y;
            const float r = AudioKit::len(wx - 64, wy - cy);
            if (r > 20.5f)
                continue;
            const float n = fbm(wx * 0.11f, wy * 0.11f + 7);
            const float seed = AudioKit::len(wx - 70, wy - (cy - 6)) / 26.0f;
            const float st = clamp01((d * 1.5f - seed - (n - 0.5f) * 0.8f) * 5.0f) * clamp01(20.5f - r);
            b.at(x, y) = AudioKit::lerp(b.at(x, y), hex(0x1A0A08), st * 0.95f);
        }
    // a cloud drifting over, rooftops below
    const float cxl = -30 + (T - 29) * 9;
    pen.ellipse(cxl, 40, 18, 5, 0, hex(0xC89070) * (1.0f - d * 0.5f), 0.8f);
    pen.ellipse(cxl + 10, 36, 12, 5, 0, hex(0xD8A080) * (1.0f - d * 0.5f), 0.8f);
    for (int i = 0; i < 6; ++i) {
        pen.local(-4 + i * 26.0f, 128);
        draw_house(pen, 22, 12, HouseLook{hex(0x3A2420), hex(0x2A1810), hex(0x3A2420), 0.0f}, 200 + static_cast<uint32_t>(i));
    }
}

void heat(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    const float pan = window(T, 35.3f, 1.0f, Ease::in_out_cubic);
    const Camera cam = cam_at(mixf(64, 188, pan), 66, 1.05f);
    Pen pen(b, cam);
    pen.field([&](float, float wy, const RGB&) {
        if (wy < 96)
            return gradient(wy, -10, 96, hex(0xFFF8D0), hex(0xF8D890));
        if (wy < 104)
            return hex(0xC8C0B0);
        return gradient(wy, 104, 140, hex(0x6A6468), hex(0x3A3840));
    });
    pen.glow(10, 4, 30, hex(0xFFFFE0), 1.0f);
    house_row(pen, -20, 40, 8, 96, 30, 22, 0.0f, 1.0f, 11);
    // mirage: the far road reflects the sky
    for (int x = -60; x < 300; x += 3) pen.line(static_cast<float>(x), 106, x + 2.0f, 106, 1.2f, hex(0xF8F0D0), 0.35f);
    // ice cream melting in a hand
    const float m = window(T, 33.8f, 2.6f, Ease::in_out_cubic);
    pen.line(150, 104, 70, 88, 10, C::coat);
    pen.ellipse(66, 86, 6, 5, 0.3f, C::skin);
    pen.tri(50, 62, 70, 62, 60, 94, hex(0xD8A060));
    for (int i = 0; i < 4; ++i) pen.line(52.0f + i * 4, 63, 59.0f + i * 1.2f, 92, 0.6f, hex(0xA87040));
    pen.ellipse(60, 62 - 4 * (1 - m), 10 + m * 2, 9 - m * 3.5f, 0, hex(0xF0A0B8));
    pen.disc(56, 57, 2.2f * (1 - m), C::white, 0.7f);
    for (int i = 0; i < 5; ++i) {
        const float dx = 51.0f + i * 4.5f;
        const float l = m * (6 + 7 * hashf(static_cast<uint32_t>(i), 77));
        pen.line(dx, 63, dx, 63 + l, 2.2f, hex(0xF0A0B8));
        pen.disc(dx, 63 + l, 1.4f, hex(0xF0A0B8));
        // drops fall off
        const float ph = fract(T * 0.9f + i * 0.37f);
        if (m > 0.4f)
            pen.disc(dx, 63 + l + ph * ph * 50, 1.0f, hex(0xF0A0B8), 1.0f - ph);
    }
    pen.ellipse(60, 108, 8 * m, 2 * m, 0, hex(0xF0A0B8), 0.9f);
    pen.ellipse(57, 84, 2.2f, 4, 0.3f, C::skin);
    // bins, stench, flies, wilting flowers
    for (int i = 0; i < 2; ++i) {
        const float bx = 172.0f + i * 22;
        pen.rect(bx - 8, 80, 16, 24, hex(0x5A6A5A));
        pen.ellipse(bx, 80, 9.5f, 2.5f, 0, hex(0x6A7A6A));
        for (int r = 0; r < 4; ++r) pen.line(bx - 7, 85.0f + r * 5, bx + 7, 85.0f + r * 5, 0.6f, hex(0x4A5A4A));
    }
    const float st = window(T, 36.0f, 0.8f);
    for (int i = 0; i < 6; ++i) {
        const float fx = 168.0f + i * 6;
        for (int k = 0; k < 10; ++k) {
            const float y0 = 78 - k * 4.0f - fract(T * 0.6f + i * 0.2f) * 4;
            const float y1 = y0 - 4;
            const float w0 = std::sin(y0 * 0.25f + T * 3 + i) * 3, w1 = std::sin(y1 * 0.25f + T * 3 + i) * 3;
            pen.line(fx + w0, y0, fx + w1, y1, 1.6f, hex(0x90B030), st * 0.55f * (1.0f - k / 10.0f));
        }
    }
    for (int i = 0; i < 7; ++i) {
        const float a = T * (5 + i) + i * 1.7f;
        pen.disc(183 + std::cos(a) * (8 + i * 1.5f), 66 + std::sin(a * 1.3f) * 7, 0.9f, hex(0x101010), st);
    }
    const float wilt = window(T, 36.1f, 1.8f, Ease::out_cubic);
    pen.rect(214, 94, 14, 10, hex(0xA05A3A));
    for (int i = 0; i < 3; ++i) {
        const float x0 = 217.0f + i * 4;
        const float bend = (0.2f + 1.9f * wilt) * (i == 1 ? 1.0f : 0.85f) * (i == 2 ? -1.0f : 1.0f);
        const float x1 = x0 + std::sin(bend * 0.4f) * 6, y1 = 94 - std::cos(bend * 0.4f) * 8;
        const float x2 = x1 + std::sin(bend) * 7, y2 = y1 - std::cos(bend) * 7;
        pen.line(x0, 94, x1, y1, 1.0f, AudioKit::lerp(hex(0x40A040), hex(0x8A7A30), wilt));
        pen.line(x1, y1, x2, y2, 1.0f, AudioKit::lerp(hex(0x40A040), hex(0x8A7A30), wilt));
        pen.disc(x2, y2, 2.5f, AudioKit::lerp(hex(0xE03040), hex(0x7A3A30), wilt));
    }
    // heat shimmer
    warp(b, *s.scratch, [&](float, float y, float& dx, float& dy) {
        const float amp = (0.6f + 1.8f * clamp01((y - 40) / 88)) * (0.6f + 0.4f * m);
        dx = std::sin(y * 0.45f + T * 9) * amp + std::sin(y * 0.13f - T * 4) * amp * 0.5f;
        dy = std::sin(y * 0.3f + T * 6) * amp * 0.3f;
    });
}

void dead_sky(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    const Camera cam = cam_at(64, mixf(70, 54, window(T, 38.4f, 4.4f, Ease::in_out_cubic)));
    Pen pen(b, cam);
    pen.field([&](float wx, float wy, const RGB&) {
        if (wy < 100)
            return gradient(wy, -20, 100, hex(0x6A6A6C), hex(0xA8A8A2)) * (0.92f + 0.08f * fbm(wx * 0.03f + T * 0.05f, wy * 0.05f));
        return hex(0x4A4A46) * (0.8f + 0.2f * noise(wx * 0.4f, wy * 0.2f));
    });
    SunLook dead;
    dead.heat = 0.04f;
    dead.rim = 0.25f;
    dead.reach = 0.5f;
    const auto [sx, sy] = cam.to_screen(92, 30);
    draw_black_sun(b, sx, sy, 11, dead, T);
    draw_dead_tree(pen, 26, 101, 22, -0.05f, 5, 3, hex(0x1E1C1A));
    for (int i = 0; i < 20; ++i) {
        const float gx = static_cast<float>(i) * 7 - 8;
        pen.line(gx, 101, gx + 1.5f, 96 - hashf(static_cast<uint32_t>(i), 4) * 3, 0.8f, hex(0x3A3A36));
    }
    // birds stop flying and drop
    for (int i = 0; i < 6; ++i) {
        const auto ki = static_cast<uint32_t>(i);
        const float x0 = 10 + hashf(ki, 1) * 60, y0 = 20 + hashf(ki, 2) * 25;
        const float t_die = 38.54f + 0.5f + i * 0.33f;
        const float fly = std::min(T, t_die) - 38.4f;
        float x = x0 + fly * 22, y = y0 + std::sin(fly * 3 + i) * 2;
        float wing = std::sin(T * 14 + i) * 0.8f, rot = 0;
        if (T > t_die) {
            const float dt = T - t_die;
            x += dt * 10;
            y += 30 * dt * dt + dt * 4;
            wing = 0.1f;
            rot = dt * 3.0f;
        }
        pen.local(x, y, rot, 1);
        pen.line(0, 0, -3, -2.5f * wing - 0.5f, 1.0f, hex(0x1A1A1A));
        pen.line(0, 0, 3, -2.5f * wing - 0.5f, 1.0f, hex(0x1A1A1A));
        pen.disc(0, 0, 0.9f, hex(0x1A1A1A));
    }
    pen.world();
}

void call(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    const Camera cam = cam_at(64, 64, 1.0f + 0.05f * window(T, 42.4f, 5.0f));
    Pen pen(b, cam);
    pen.field([&](float, float wy, const RGB&) {
        if (wy < 92)
            return gradient(wy, 0, 92, hex(0x2A2848), hex(0x6A4A68));
        return hex(0x1E1A28);
    });
    pen.local(34, 96);
    draw_house(pen, 58, 44, HouseLook{hex(0x4A4060), hex(0x2A2238), hex(0x5A5070), 1.0f}, 14);
    pen.world();
    pen.rect(24, 64, 20, 32, hex(0xFFC870));
    pen.glow(34, 80, 16, hex(0xFFA040), 0.6f);
    Pose mom;
    mom.x = 34;
    mom.y = 96;
    mom.s = 1.25f;
    mom.dress = true;
    mom.silhouette = true;
    mom.sil = hex(0x2A1A20);
    mom.arm_r = 0.4f + 0.6f * window(T, 42.4f, 0.3f);
    draw_person(pen, mom);
    // calls travel toward him
    for (int i = 0; i < 9; ++i) {
        const float t0 = 42.54f + i * 0.55f;
        const float age = T - t0;
        if (age < 0 || age > 3.0f)
            continue;
        const float r = 4 + age * 34;
        pen.arc(34, 76, r, -1.0f, 0.7f, 2.6f, hex(0xFFD090), (1.0f - age / 3.0f) * 1.3f, true);
    }
    Pose boy;
    boy.x = 98;
    boy.y = 140;
    boy.s = 2.8f;
    boy.mask = 1;
    boy.look = -window(T, 42.9f, 0.6f, Ease::out_cubic);
    draw_person(pen, boy);
    // through the cream: a creamy swirl rolls in and the calls ripple it
    const float cr = window(T, 44.74f, 1.1f, Ease::in_out_cubic);
    if (cr > 0) {
        for (int y = 0; y < b.h; ++y)
            for (int x = 0; x < b.w; ++x) {
                const float n = fbm(x * 0.035f + std::sin(T * 0.4f + y * 0.03f) * 0.8f, y * 0.04f - T * 0.25f);
                float ring = 0;
                for (int i = 0; i < 9; ++i) {
                    const float age = T - (42.54f + i * 0.55f);
                    if (age < 0 || age > 3.0f)
                        continue;
                    const float d = AudioKit::len(x - 34.0f, y - 76.0f) - (4 + age * 34);
                    ring += std::exp(-d * d / 6.0f) * (1.0f - age / 3.0f);
                }
                const float a = cr * clamp01(0.35f + 0.55f * n - ring * 0.5f);
                b.at(x, y) = AudioKit::lerp(b.at(x, y), AudioKit::lerp(hex(0xF4E4C4), hex(0xC8B090), ring), a);
            }
    }
}

void scream(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    const float sc = window(T, 47.15f, 0.45f, Ease::out_back);
    const float push = window(T, 52.5f, 1.6f, Ease::in_cubic);
    Camera cam = cam_at(64, mixf(64, 73.4f, push), zoom_lerp(1.0f, 5.0f, push));
    cam.shake(3.0f * hit(T, 47.21f, 0.9f) + 0.7f * sc * (1.0f - push), T);
    for (int y = 0; y < b.h; ++y)
        for (int x = 0; x < b.w; ++x) {
            const float d = AudioKit::len(x - 64.0f, y - 64.0f) / 90.0f;
            b.at(x, y) = AudioKit::lerp(hex(0x6A2018), hex(0x140808), d) * (1.0f + 0.3f * s.beat * sc);
        }
    Pen pen(b, cam);
    // shock rings from the mouth
    for (int i = 0; i < 12; ++i) {
        const float t0 = 47.21f + i * 0.571f;
        const float age = T - t0;
        if (age < 0 || age > 1.6f || t0 > 52.4f)
            continue;
        pen.arc(64, 73, 16 + age * 60, 0, Tau, 2.0f, hex(0xFF8050), (1.0f - age / 1.6f) * 0.6f, true);
    }
    Face f;
    f.mask = 1;
    f.scream = sc;
    f.cracks = window(T, 48.4f, 3.5f, Ease::out_cubic);
    draw_face(pen, 64, 58, 32, f);
}

// ===================================================================================
// Chorus 1: the street
// ===================================================================================

/// Shared street-under-the-black-sun painter.
void street_world(const Ctx& s, Buffer& b, const Camera& cam, float sun_x, float sun_y, float sun_r, const SunLook& look, float rain,
                  float up)
{
    const float T = s.T;
    Pen pen(b, cam);
    pen.field([&](float wx, float wy, const RGB&) {
        if (wy < 96)
            return gradient(wy, -40, 96, hex(0x101C28), hex(0x34485A)) * (0.9f + 0.1f * fbm(wx * 0.04f + T * 0.1f, wy * 0.06f));
        return hex(0x1A1E26);
    });
    const auto [sx, sy] = cam.to_screen(sun_x, sun_y);
    draw_black_sun(b, sx, sy, sun_r * cam.zoom, look, T);
    house_row(pen, -14, 32, 6, 98, 24, 20, 0.8f, 0.55f, 21);
    pen.rect(-80, 98, 300, 6, hex(0x5A5A60));
    pen.rect(-80, 104, 300, 60, hex(0x22252E));
    // wet street reflects the corona
    for (int i = 0; i < 8; ++i)
        pen.ellipse(sun_x + std::sin(T * 3 + i) * 1.5f, 106.0f + i * 3, 7.0f - i * 0.5f, 0.8f, 0, hex(0xFF9040),
                    0.3f * (look.heat + look.flare) * (1.0f - i / 8.0f));
    for (int i = 0; i < 6; ++i) pen.rect(-60.0f + i * 40, 116, 16, 1.5f, hex(0xC8C0A0), 0.5f);
    draw_rain(b, rain, 90, 6, hex(0x8AA8C8), 0.55f, 0.08f, up, sx, sy, 3);
}

void ch1_street(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    const float e = window(T, 53.7f, 2.4f, Ease::in_out_cubic);
    const float drift = window(T, 56.0f, 7.0f, Ease::in_out_cubic);
    const Camera cam = cam_at(64, mixf(40, mixf(64, 86, drift), e), zoom_lerp(6.0f, 1.0f, e) * (1.0f + 0.35f * drift));
    SunLook look;
    look.heat = 0.05f + 0.95f * window(T, 54.16f, 0.9f, Ease::out_cubic);
    look.flare = 0.7f * hit(T, 54.16f, 0.8f) + 0.5f * hit(T, 56.38f, 0.7f) + 0.4f * hit(T, 59.36f, 0.8f) + 0.12f * s.beat;
    look.spin = T * 0.2f;
    const float rain = rain_pos(T, 150, 59.36f);
    street_world(s, b, cam, 64, 40, 18, look, rain, window(T, 59.4f, 1.6f));
    Pen pen(b, cam);
    Pose boy;
    boy.x = 64;
    boy.y = 118;
    boy.s = 1.0f;
    boy.mask = 1;
    boy.head_tilt = -window(T, 56.38f, 0.5f, Ease::out_cubic);
    boy.arm_l = boy.arm_r = 0.2f;
    draw_person(pen, boy);
}

void ch1_reach(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    const float st = steps(T, {63.19f, 65.47f, 67.75f, 70.39f}, 0.6f);
    Camera cam = cam_at(64, 64 + 4 * st, 1.0f + 0.11f * st, 0.03f * std::sin(st * 2.2f));
    SunLook look;
    look.heat = 1.0f - 0.75f * window(T, 72.4f, 1.2f);
    look.flare = 0.6f * hits(T, {63.19f, 65.47f, 67.75f, 70.39f}, 0.7f) + 0.12f * s.beat;
    look.spin = T * 0.25f;
    look.reach = 1.2f;
    vgrad(b, 0, 128, hex(0x0E1822), hex(0x2A3A4A));
    const auto [sx, sy] = cam.to_screen(64, 40);
    draw_black_sun(b, sx, sy, 28 * cam.zoom, look, T);
    draw_rain(b, -70 * (T - 62.9f), 80, 6, hex(0x8AA8C8), 0.45f, 0.0f, 1.0f, sx, sy, 5);
    Pen pen(b, cam);
    // more masked people join him, reaching up line by line
    for (int i = 0; i < 4; ++i) {
        static constexpr std::array<float, 4> joins = {65.47f, 65.9f, 67.75f, 68.2f};
        const float j = window(T, joins[static_cast<size_t>(i)], 0.7f, Ease::out_back);
        if (j <= 0)
            continue;
        Pose p;
        p.x = i % 2 ? 108.0f + (i / 2) * 18 : 20.0f - (i / 2) * 18;
        p.y = 140 + (i / 2) * 6;
        p.s = 2.0f - (i / 2) * 0.3f;
        p.silhouette = true;
        p.sil = hex(0x0A0E14);
        p.head_tilt = -1;
        p.arm_l = p.arm_r = 0.3f + 2.4f * j;
        p.y += (1.0f - std::min(1.0f, j)) * 30;
        draw_person(pen, p);
    }
    Pose boy;
    boy.x = 64;
    boy.y = 156;
    boy.s = 3.0f;
    boy.mask = 1;
    boy.head_tilt = -1;
    static const Keyframes arm{{62.9f, 0.3f},
                               {63.19f, 0.3f},
                               {63.8f, 1.5f, Ease::out_back},
                               {65.47f, 1.5f},
                               {66.0f, 2.1f, Ease::out_back},
                               {67.75f, 2.1f},
                               {68.3f, 2.6f, Ease::out_back},
                               {70.39f, 2.6f},
                               {71.0f, 3.0f, Ease::out_back}};
    boy.arm_r = arm.at(T);
    boy.arm_l = 0.3f + 2.3f * window(T, 70.39f, 0.6f, Ease::out_back);
    const float dark = 0.55f;
    boy.coat = C::coat * dark;
    boy.coat_dark = C::coat_dark * dark;
    boy.skin = C::skin * dark;
    boy.legs = C::jeans * dark;
    draw_person(pen, boy);
}

// ===================================================================================
// Verse 2
// ===================================================================================

void stutter(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    vgrad(b, 0, 128, hex(0x0C0A14), hex(0x18141E));
    const bool active = T >= 74.84f;
    const float beatT = std::floor((T - 74.84f) / 0.5714f);
    const bool hold = active && hashf(static_cast<uint32_t>(beatT + 500), 1) < 0.55f;
    const float tq = hold ? std::floor(T * 4) / 4 : T;
    const float jump = active ? (hashf(static_cast<uint32_t>(std::floor(T * 8)), 2) < 0.2f ? 4.0f : 0.0f) : 0.0f;
    Pen pen(b, cam_at(64, 64));
    pen.glow(64, 58, 40, hex(0x4060A0), 0.35f);
    pen.rect(24, 26, 80, 64, hex(0x4A3020));
    pen.rect(26, 28, 76, 60, hex(0x5A3A28));
    pen.rect(30, 88, 6, 8, hex(0x2A1A10));
    pen.rect(92, 88, 6, 8, hex(0x2A1A10));
    const int x0 = 32, y0 = 32, w = 58, h = 50;
    for (int y = y0; y < y0 + h; ++y) {
        const float tear = active && hashf(static_cast<uint32_t>(y / 3) + static_cast<uint32_t>(std::floor(T * 10)) * 131u, 3) < 0.12f
                               ? (hashf(static_cast<uint32_t>(y), 4) - 0.5f) * 14
                               : 0.0f;
        for (int x = x0; x < x0 + w; ++x) {
            const float u = (x - x0 + tear) / w, v = fract((y - y0 + jump) / h);
            const float dx = u - 0.5f, dy = (v - 0.45f) * h / w;
            const float d = AudioKit::len(dx, dy) * w;
            RGB c = gradient(v * h, 0, h, hex(0x203040), hex(0x405060));
            const float g = std::exp(-std::max(0.0f, d - 9) / 5.0f) * (0.8f + 0.2f * std::sin(tq * 3));
            c = c + hex(0xFF9030) * g;
            if (d < 9)
                c = hex(0x050505);
            const float scan = (y & 1) ? 0.75f : 1.0f;
            const float roll = std::exp(-std::pow(fract(v - tq * 0.4f) - 0.5f, 2.0f) * 60.0f) * (active ? 0.5f : 0.15f);
            const float vig = 1.0f - 1.6f * (dx * dx + dy * dy);
            c = (c + hex(0x80A0C0) * roll) * (scan * vig);
            if (active && hashf(static_cast<uint32_t>(x * 7 + y * 131) + static_cast<uint32_t>(std::floor(T * 15)) * 977u, 6) < 0.04f)
                c = c + hex(0x808080);
            b.at(x, y) = c;
        }
    }
    // the boy watching from the couch, lit by the screen
    pen.ellipse(64, 126, 34, 14, 0, hex(0x1A1620));
    pen.disc(64, 112, 9, hex(0x0E0C12));
    pen.ellipse(64, 106, 8, 4, 0, hex(0x3A4A6A), 0.5f);
    pen.rect(30, 118, 68, 12, hex(0x2A2030));
}

void cold(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    vgrad(b, 0, 128, hex(0x3A4A5A), hex(0x2A3440));
    Pen pen(b, cam_at(64, 64));
    // inside the window
    pen.rect(14, 10, 100, 106, hex(0x1A2436));
    pen.glow(84, 40, 26, hex(0x6080A0), 0.35f);
    const float shiver = T > 77.02f ? std::sin(T * 47.0f) * 0.8f : 0.0f;
    pen.local(64 + shiver, 106);
    {
        const float xs[4] = {-26, 26, 18, -18}, ys[4] = {0, 0, -40, -40};
        pen.poly(xs, ys, 4, hex(0x6A7A90));
        pen.line(-10, -36, 4, -2, 1.0f, hex(0x5A6A80));
        pen.line(12, -30, 16, -4, 1.0f, hex(0x5A6A80));
    }
    pen.world();
    Pose boy;
    boy.x = 64 + shiver;
    boy.y = 118;
    boy.s = 2.6f;
    boy.mask = 1;
    boy.mask_tilt = 0.12f;
    boy.head_tilt = 0.4f;
    // only the head shows above the blanket
    {
        Pen hp(b, cam_at(64, 64));
        hp.local(boy.x, boy.y, 0, boy.s);
        hp.disc(0, -20.6f - 0.4f, 3.9f, C::hair);
        hp.ellipse(0, -19.6f, 3.1f, 2.6f, 0, C::skin);
        hp.ellipse(0, -19.2f, 3.2f, 3.3f, 0.12f, C::mask);
        hp.disc(-1.2f, -19.9f, 0.65f, C::black);
        hp.disc(1.2f, -19.7f, 0.65f, C::black);
        hp.arc(0, -19.4f, 1.9f, 0.35f, Pi - 0.35f, 0.8f, C::grin);
    }
    pen.world();
    // breath puffs
    for (int i = 0; i < 4; ++i) {
        const float age = T - (77.1f + i * 0.8f);
        if (age < 0 || age > 1.4f)
            continue;
        pen.disc(70 + age * 8, 66 - age * 10, 2 + age * 5, hex(0xC0D0E0), 0.4f * (1.0f - age / 1.4f));
    }
    // rain on the glass
    for (int i = 0; i < 26; ++i) {
        const auto ki = static_cast<uint32_t>(i) + 600;
        const float x = 16 + hashf(ki, 1) * 96;
        const float y = 10 + fract(hashf(ki, 2) + T * (0.08f + hashf(ki, 3) * 0.15f)) * 106;
        pen.line(x, y - 8, x, y, 0.8f, hex(0x9AB0C8), 0.35f);
        pen.disc(x, y, 1.2f, hex(0xB8D0E8), 0.8f);
    }
    // the frame
    pen.rect(10, 6, 108, 5, hex(0xD8D8D0));
    pen.rect(10, 116, 108, 6, hex(0xD8D8D0));
    pen.rect(10, 6, 5, 116, hex(0xD8D8D0));
    pen.rect(113, 6, 5, 116, hex(0xD8D8D0));
    pen.rect(62, 10, 4, 106, hex(0xC8C8C0));
    pen.rect(14, 60, 100, 4, hex(0xC8C8C0));
    draw_rain(b, 160 * T, 60, 7, hex(0xA0B8D0), 0.4f, 0.15f, 0, 0, 0, 9);
}

void wind(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    const float warm = 1.0f - 0.9f * window(T, 79.6f, 2.8f, Ease::in_out_cubic);
    const float gust = window(T, 79.52f, 0.4f);
    vgrad(b, 0, 128, AudioKit::lerp(hex(0x5A6070), hex(0x8A5A38), warm), AudioKit::lerp(hex(0x3A4050), hex(0x6A4428), warm));
    Pen pen(b, cam_at(64, 64));
    for (int i = 0; i < 9; ++i) pen.line(0, 8.0f + i * 9, 128, 8.0f + i * 9, 0.8f, hex(0x2A2420), 0.5f);
    pen.rect(92, 10, 26, 78, hex(0x3A2A22));
    pen.rect(94, 12, 22, 76, hex(0x5A4030) * (0.6f + 0.4f * warm));
    pen.rect(0, 88, 128, 40, AudioKit::lerp(hex(0x4A4A50), hex(0x7A5838), warm));
    for (int i = 0; i < 5; ++i) pen.line(0, 92.0f + i * 8, 128, 92.0f + i * 8, 0.7f, hex(0x2A2420), 0.6f);
    // the old dog in its warm glow
    pen.glow(60, 96, 26, hex(0xFF9040), 0.7f * warm);
    const RGB fur = AudioKit::lerp(hex(0x6A7080), hex(0xA0703A), warm);
    const float curl = 1.0f - warm;
    pen.ellipse(56, 100, 20, 8, 0, fur);
    pen.ellipse(40 + curl * 4, 98, 4, 2, -0.6f - curl, fur * 0.85f);
    pen.disc(76 - curl * 4, 96 + curl * 3, 7, fur);
    pen.ellipse(72 - curl * 4, 97 + curl * 3, 3, 6, 0.3f, fur * 0.7f);
    pen.ellipse(82 - curl * 4, 99 + curl * 3, 4, 3, 0, fur * 0.9f);
    pen.disc(84.5f - curl * 4, 98 + curl * 3, 1.2f, hex(0x1A1010));
    pen.line(76 - curl * 4, 95 + curl * 3, 79 - curl * 4, 95 + curl * 3, 0.6f, hex(0x1A1010));
    // the warm glow is pulled away in streaks
    const float pull = window(T, 79.6f, 0.6f) * (1.0f - window(T, 82.2f, 1.2f));
    for (int i = 0; i < 26; ++i) {
        const auto ki = static_cast<uint32_t>(i) + 700;
        const float ph = fract(hashf(ki, 1) + T * 0.9f);
        const float x = 64 - ph * 110, y = 92 + (hashf(ki, 2) - 0.5f) * 20 + std::sin(ph * 6 + i) * 4;
        pen.line(x, y, x + 8, y, 1.4f, hex(0xFF9850), pull * (1.0f - ph) * 0.8f, true);
    }
    // leaves and wind
    for (int i = 0; i < 22; ++i) {
        const auto ki = static_cast<uint32_t>(i) + 800;
        const float ph = fract(hashf(ki, 1) + (T - 79.5f) * (0.7f + hashf(ki, 2) * 0.5f));
        const float x = 150 - ph * 190, y = 30 + hashf(ki, 3) * 90 + std::sin(ph * 9 + i) * 6;
        pen.ellipse(x, y, 2.2f, 1.1f, T * 6 + i, i % 2 ? hex(0xC86A28) : hex(0x8A5A20), gust);
    }
    for (int i = 0; i < 8; ++i) {
        const auto ki = static_cast<uint32_t>(i) + 900;
        const float ph = fract(hashf(ki, 1) + T * 1.4f);
        const float x = 140 - ph * 180, y = 20 + hashf(ki, 2) * 100;
        pen.line(x, y, x + 20, y, 0.7f, hex(0xC8D0E0), gust * 0.25f, true);
    }
}

void clock_shot(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    const Camera cam = cam_at(mixf(62, 70, window(T, 83.5f, 4.6f)), 64);
    Pen pen(b, cam);
    pen.field([&](float wx, float wy, const RGB&) {
        if (wy > 100)
            return hex(0x2A1E18);
        return (static_cast<int>(std::floor(wx / 6.0f)) & 1) ? hex(0x34432F) : hex(0x3A4A36);
    });
    pen.rect(-40, 98, 220, 4, hex(0x4A3A2A));
    // the clock
    const float cx = 44, cy = 58;
    pen.disc(cx, cy, 28, hex(0x5A3A20));
    pen.disc(cx, cy, 24, hex(0xF0E6D0));
    for (int i = 0; i < 12; ++i) {
        const float a = i * Tau / 12;
        pen.line(cx + std::cos(a) * 19, cy + std::sin(a) * 19, cx + std::cos(a) * 22, cy + std::sin(a) * 22, i % 3 ? 1.0f : 2.0f,
                 hex(0x2A2018));
    }
    const float spin = 0.25f * (T - 83.5f) + 24.0f * ramp_integral(T, 83.58f, 1.0f);
    const float drop = window(T, 86.3f, 0.3f);
    const float fall_t = std::max(0.0f, T - 86.6f);
    const float ma = mixf(spin, Pi * 0.5f, drop), ha = mixf(spin / 12.0f + 1.0f, Pi * 0.5f + 0.3f, drop);
    const float fy = 40 * fall_t * fall_t;
    pen.line(cx, cy + fy, cx + std::cos(ma) * 19, cy + std::sin(ma) * 19 + fy, 1.4f, hex(0x1A1410));
    pen.line(cx, cy + fy * 1.2f, cx + std::cos(ha) * 12, cy + std::sin(ha) * 12 + fy * 1.2f, 2.2f, hex(0x1A1410));
    pen.disc(cx, cy, 1.8f, hex(0x1A1410));
    pen.glow(cx, cy, 20, hex(0xFFE0A0), 0.2f * window(T, 83.58f, 0.6f) * (1 - drop));
    // portrait of an old man fading and cracking
    const float px = 100, py = 54;
    pen.rect(px - 20, py - 26, 40, 52, hex(0xB08A30));
    pen.rect(px - 16, py - 22, 32, 44, hex(0x3A2A20));
    const float fd = window(T, 85.67f, 1.5f, Ease::in_out_cubic);
    const float k = 1.0f - fd * 0.8f;
    pen.ellipse(px, py + 18, 14, 9, 0, desat(hex(0x2A2A3A), fd) * k + hex(0x3A2A20) * (1 - k));
    pen.ellipse(px, py - 2, 7, 8.5f, 0, desat(hex(0xE0B090), fd) * k + hex(0x3A2A20) * (1 - k));
    pen.rect(px - 11, py - 10, 22, 2.5f, desat(hex(0x1A1A1A), fd) * k + hex(0x3A2A20) * (1 - k));
    pen.rect(px - 6, py - 19, 12, 10, desat(hex(0x1A1A1A), fd) * k + hex(0x3A2A20) * (1 - k));
    pen.ellipse(px, py + 2.5f, 4, 1.4f, 0, desat(hex(0x7A7A7A), fd) * k + hex(0x3A2A20) * (1 - k));
    pen.disc(px - 2.8f, py - 3, 0.9f, hex(0x1A1A1A) * k);
    pen.disc(px + 2.8f, py - 3, 0.9f, hex(0x1A1A1A) * k);
    const float crack = window(T, 85.8f, 0.4f, Ease::out_cubic);
    for (int i = 0; i < 6; ++i) {
        const float a = i * 1.1f + 0.3f;
        const float l = crack * (10 + hashf(static_cast<uint32_t>(i), 9) * 14);
        const float mx = px + 4 + std::cos(a) * l * 0.5f + 2, my = py - 6 + std::sin(a) * l * 0.5f;
        pen.line(px + 4, py - 6, mx, my, 0.7f, hex(0xE8E8E8), 0.8f);
        pen.line(mx, my, px + 4 + std::cos(a + 0.3f) * l, py - 6 + std::sin(a + 0.3f) * l, 0.7f, hex(0xE8E8E8), 0.7f);
    }
}

void long_snake(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    const float dt = T - 88.1f;
    const Camera cam = cam_at(64 + dt * 40, 64);
    Pen pen(b, cam);
    pen.field([&](float wx, float wy, const RGB&) {
        const float n = fbm(wx * 0.06f, wy * 0.06f);
        return AudioKit::lerp(hex(0x2A2414), hex(0x4A4024), n) * (0.85f + 0.15f * noise(wx * 0.5f, wy * 0.5f));
    });
    for (int i = 0; i < 30; ++i) {
        const auto ki = static_cast<uint32_t>(i) + 1000;
        pen.ellipse(hashf(ki, 1) * 400 - 40, hashf(ki, 2) * 128, 3 + hashf(ki, 3) * 3, 2, hashf(ki, 4) * 3, hex(0x5A5A50));
    }
    const float head = 196 + dt * 22;
    const auto path = [&](float d, float& x, float& y) {
        const float px = head - d * 0.62f;
        x = px;
        y = 64 + 38 * std::sin(px * 0.045f);
    };
    const auto shadow = [&](float d, float& x, float& y) {
        path(d, x, y);
        x += 3;
        y += 4;
    };
    draw_snake(pen, shadow, 520, 12, 0, hex(0x14100A), hex(0x14100A), 0.45f);
    const float flick = dt > 3.2f ? std::max(0.0f, std::sin(T * 12.0f)) : 0.0f;
    draw_snake(pen, path, 520, 12, flick, hex(0x3A6A2A), hex(0xC8A838));
}

void shoes(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    const float scroll = (T - 92.9f) * 46;
    vgrad(b, 0, 128, hex(0x1A2030), hex(0x2A3040));
    Pen pen(b, cam_at(64, 64));
    pen.rect(0, 30, 128, 40, hex(0x30303A));
    for (int i = -1; i < 6; ++i) {
        const float x = i * 26 - std::fmod(scroll * 0.5f, 26.0f);
        pen.rect(x, 30, 1.5f, 40, hex(0x20202A));
    }
    pen.rect(0, 92, 128, 36, hex(0x6A6A70));
    for (int i = -1; i < 5; ++i) {
        const float x = i * 40 - std::fmod(scroll, 40.0f);
        pen.rect(x, 92, 1.5f, 36, hex(0x3A3A40));
        const auto ki = static_cast<uint32_t>(std::floor((scroll + i * 40) / 40.0f) + 50);
        pen.line(x + 8, 96, x + 16 + hashf(ki, 1) * 8, 104 + hashf(ki, 2) * 10, 0.8f, hex(0x3A3A40));
        if (hashf(ki, 3) < 0.4f)
            pen.ellipse(x + 26, 114, 9, 2.5f, 0, hex(0x4A5A80), 0.8f);
    }
    // two legs walking, side view
    const float ph = (T - 92.9f) * Tau * 0.95f;
    for (int leg = 0; leg < 2; ++leg) {
        const float p = ph + leg * Pi;
        const float fx = 64 + std::sin(p) * 20;
        const float lift = std::max(0.0f, std::cos(p)) * 9;
        const float fy = 96 - lift;
        const RGB jc = leg ? C::jeans : C::jeans * 0.75f;
        pen.line(64 + std::sin(p) * 6, -10, fx - 2, fy - 8, 11, jc);
        pen.line(fx - 2, fy - 8, fx - 2, fy - 4, 10, jc);
        pen.local(fx, fy, std::max(0.0f, std::cos(p)) * -0.25f, 1);
        pen.rect(-8, -5, 18, 6, leg ? hex(0xF0F0EA) : hex(0xC8C8C0));
        pen.ellipse(9, -2, 4, 3, 0, leg ? hex(0xF0F0EA) : hex(0xC8C8C0));
        pen.rect(-8, 0, 21, 2, hex(0xB02028));
        pen.line(-2, -3, 6, -3, 1.0f, hex(0xB02028));
        pen.world();
    }
}

void sleepwalk(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    const float scroll = (T - 95.3f) * 36;
    vgrad(b, 0, 128, hex(0x080C1C), hex(0x1C2440));
    stars(b, T, 30, 0.5f, 7);
    Pen pen(b, cam_at(64, 64));
    SunLook dim;
    dim.heat = 0.12f;
    dim.rim = 0.4f;
    draw_black_sun(b, 22, 22, 8, dim, T);
    // houses drift past slowly, lamps faster
    for (int i = -1; i < 6; ++i) {
        const float x = i * 30 - std::fmod(scroll * 0.4f, 30.0f);
        pen.local(x, 92);
        draw_house(pen, 22, 18, house_look(static_cast<uint32_t>(i + 100), 0.5f, 0.3f), static_cast<uint32_t>(i + 100));
    }
    pen.world();
    pen.rect(0, 92, 128, 36, hex(0x1A1C26));
    for (int i = -1; i < 3; ++i) {
        const float x = i * 70 + 40 - std::fmod(scroll, 70.0f);
        const float xs[4] = {x - 2, x + 2, x + 20, x - 20}, ys[4] = {40, 40, 120, 120};
        pen.poly(xs, ys, 4, hex(0xFFD080), 0.12f, true);
        pen.line(x, 40, x, 112, 1.6f, hex(0x2A2A30));
        pen.disc(x, 40, 2.2f, hex(0xFFE0A0));
        pen.glow(x, 40, 5, hex(0xFFC060), 0.6f);
        pen.ellipse(x, 116, 22, 4, 0, hex(0xFFD080), 0.15f);
    }
    Pose boy;
    boy.x = 64;
    boy.y = 118 + std::fabs(std::sin(T * 3.0f)) * 1.5f;
    boy.s = 2.3f;
    boy.arm_l = boy.arm_r = 1.25f + 0.05f * std::sin(T * 2);
    boy.walk = T * 6.0f;
    boy.stride = 0.25f;
    boy.mask = 0.72f;
    boy.mask_tilt = 0.45f;
    boy.eyes_closed = 1;
    draw_person(pen, boy);
    // dream bubbles drift up
    for (int i = 0; i < 5; ++i) {
        const float ph = fract(T * 0.4f + i * 0.2f);
        pen.disc(74 + ph * 14 + std::sin(ph * 8) * 2, 66 - ph * 40, 1 + ph * 2.5f, hex(0xA0B0FF), 0.5f * (1 - ph));
    }
}

void memory(Buffer& m, float T)
{
    vgrad(m, 0, 128, hex(0x90C8F0), hex(0xE8F0D0));
    Pen pen(m, cam_at(64, 64));
    pen.glow(96, 20, 10, hex(0xFFF0B0), 1.0f);
    pen.disc(96, 20, 6, hex(0xFFF4C0));
    pen.ellipse(64, 100, 90, 28, 0, hex(0x6AB050));
    pen.local(40, 80);
    draw_tree(pen, 50, hex(0x4A9A40), hex(0x6A4A2A), 9);
    pen.world();
    pen.line(40, 50, 74, 48, 3, hex(0x6A4A2A));
    const float sw = std::sin(T * 2.4f) * 0.6f;
    const float px = 64, py = 49;
    const float sx = px + std::sin(sw) * 26, sy = py + std::cos(sw) * 26;
    pen.line(px - 3, py, sx - 3, sy, 0.8f, hex(0x4A3A2A));
    pen.line(px + 3, py, sx + 3, sy, 0.8f, hex(0x4A3A2A));
    pen.rect(sx - 5, sy, 10, 2, hex(0x8A5A30));
    Pose kid;
    kid.x = sx;
    kid.y = sy + 6;
    kid.s = 0.75f;
    kid.sit = 0.8f;
    kid.coat = hex(0xE04040);
    kid.coat_dark = hex(0xA02828);
    kid.arm_l = kid.arm_r = 2.6f;
    kid.angle = -sw * 0.5f;
    draw_person(pen, kid);
}

void pray(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    vgrad(b, 0, 128, hex(0x141030), hex(0x2A1A40));
    // the memory inside the bubble
    Buffer& m = *s.scratch;
    memory(m, T);
    const float r = 30 * window(T, 98.0f, 0.7f, Ease::out_back);
    const float fadeout = window(T, 100.2f, 1.6f);
    const float flicker = fadeout > 0 ? 0.75f + 0.25f * std::sin(T * 31) : 1.0f;
    const float keep = (1.0f - 0.65f * fadeout) * flicker;
    for (int y = 0; y < b.h; ++y)
        for (int x = 0; x < b.w; ++x) {
            const float d = AudioKit::len(x + 0.5f - 64, y + 0.5f - 46);
            const float a = clamp01(r - d + 0.5f) * keep;
            if (a > 0) {
                const RGB c = sample(m, 64 + (x + 0.5f - 64) * 1.15f, 50 + (y + 0.5f - 46) * 1.15f);
                b.at(x, y) = AudioKit::lerp(b.at(x, y), c, a);
            }
        }
    Pen pen(b, cam_at(64, 64));
    pen.arc(64, 46, r, 0, Tau, 1.4f, hex(0xFFE8C0), 0.7f * keep, true);
    pen.glow(64, 46, r * 0.9f, hex(0xFFD8A0), 0.25f * keep);
    // the praying hands rise into frame
    const float up = window(T, 97.84f, 0.6f, Ease::out_cubic);
    const float hy = mixf(150, 104, up);
    pen.line(30, 140, 56, hy + 16, 14, C::coat);
    pen.line(98, 140, 72, hy + 16, 14, C::coat);
    pen.ellipse(60, hy, 6, 16, -0.12f, C::skin);
    pen.ellipse(68, hy, 6, 16, 0.12f, C::skin_dark);
    pen.line(64, hy - 15, 64, hy + 14, 0.8f, hex(0x8A5A40));
    pen.ellipse(57, hy + 8, 3, 5, -0.4f, C::skin);
    for (int i = 0; i < 10; ++i) {
        const auto ki = static_cast<uint32_t>(i) + 1100;
        const float ph = fract(hashf(ki, 1) + T * 0.15f);
        pen.disc(20 + hashf(ki, 2) * 88, 128 - ph * 130, 0.6f, hex(0xFFE8C0), 0.6f * (1 - ph));
    }
}

void clouds(Buffer& b, float T, float gap, float dark)
{
    for (int y = 0; y < b.h; ++y)
        for (int x = 0; x < b.w; ++x) {
            const float n = fbm(x * 0.03f + T * 0.05f, y * 0.05f);
            float c = clamp01(n * 1.6f - 0.25f);
            const float open = clamp01((gap - std::fabs(x - 64.0f) - y * 0.15f) / 8.0f);
            c *= 1.0f - open;
            b.at(x, y) = AudioKit::lerp(b.at(x, y), AudioKit::lerp(hex(0x3A3450), hex(0x16121E), n) * dark, c);
        }
}

void heaven(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    vgrad(b, 0, 128, hex(0xF8E8B0), hex(0x2A2438));
    const float gap = 30 * window(T, 101.9f, 0.9f, Ease::out_cubic);
    clouds(b, T, gap, 1.0f);
    Pen pen(b, cam_at(64, 64));
    pen.rect(0, 112, 128, 16, hex(0x1A1620));
    const float reach = 130 * window(T, 101.95f, 0.8f, Ease::out_cubic);
    const float bw = 0.3f + 0.7f * window(T, 101.9f, 0.9f);
    {
        const float xs[4] = {64 - 10 * bw, 64 + 10 * bw, 64 + 24 * bw, 64 - 24 * bw}, ys[4] = {0, 0, reach, reach};
        pen.poly(xs, ys, 4, hex(0xFFD070), 0.45f, true);
        const float xi[4] = {64 - 4 * bw, 64 + 4 * bw, 64 + 10 * bw, 64 - 10 * bw};
        pen.poly(xi, ys, 4, hex(0xFFF0C0), 0.4f, true);
    }
    for (int i = 0; i < 18; ++i) {
        const auto ki = static_cast<uint32_t>(i) + 1200;
        const float ph = fract(hashf(ki, 1) + T * 0.25f);
        const float y = 120 - ph * 120;
        if (y < reach)
            pen.disc(64 + (hashf(ki, 2) - 0.5f) * 30 * (y / 128 + 0.3f), y, 0.7f, hex(0xFFF0C0), 0.8f * (1 - ph));
    }
    Pose boy;
    boy.x = 64;
    boy.y = 116;
    boy.s = 1.3f;
    boy.mask = 1;
    boy.head_tilt = -window(T, 102.0f, 0.5f);
    boy.arm_l = boy.arm_r = 0.2f + 0.9f * window(T, 102.4f, 0.8f, Ease::out_cubic);
    draw_person(pen, boy);
}

void hell(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    const float open = window(T, 104.16f, 0.6f, Ease::out_cubic);
    const float seal = window(T, 105.15f, 0.9f, Ease::in_out_cubic);
    Camera cam = cam_at(64, 64);
    cam.shake(2.0f * hit(T, 104.16f, 0.5f), T);
    vgrad(b, 0, 70, hex(0x2A2438), hex(0x3A2A30));
    Pen pen(b, cam);
    pen.rect(-10, 70, 150, 70, hex(0x2A1E1A));
    const float glow = open * (1.0f - seal);
    pen.glow(64, 100, 50, hex(0xFF3010), 0.5f * glow);
    for (int i = 0; i < 9; ++i) {
        const float a = Pi * (0.05f + 0.9f * i / 8.0f) + (hashf(static_cast<uint32_t>(i), 1) - 0.5f) * 0.3f;
        float x = 64, y = 104;
        const float L = (28 + hashf(static_cast<uint32_t>(i), 2) * 30) * open * (1.0f - seal * 0.8f);
        const int segs = 6;
        for (int k = 0; k < segs; ++k) {
            const float aa = a + (hashf(static_cast<uint32_t>(i * 10 + k), 3) - 0.5f) * 0.9f;
            const float nx = x + std::cos(aa) * L / segs * 1.6f, ny = y + std::sin(aa) * L / segs * 0.45f + (k == 0 ? 0.0f : 0.0f);
            pen.line(x, y, nx, ny, 2.2f, hex(0xFF5020), glow, true);
            pen.line(x, y, nx, ny, 0.8f, hex(0xFFE080), glow, true);
            if (k % 2 == 0) {
                const float fl = 3 + 3 * std::fabs(std::sin(T * 13 + i + k));
                pen.tri(nx - 1.5f, ny, nx + 1.5f, ny, nx, ny - fl * 1.8f, hex(0xFF7020), glow);
            }
            x = nx;
            y = ny;
        }
    }
    // the beam presses down from above
    const float bw = 1.0f + seal * 0.5f;
    const float xs[4] = {64 - 10 * bw, 64 + 10 * bw, 64 + 22 * bw, 64 - 22 * bw}, ys[4] = {-10, -10, 108, 108};
    pen.poly(xs, ys, 4, hex(0xFFD070), 0.3f + 0.3f * seal, true);
    Pose boy;
    boy.x = 64;
    boy.y = 104;
    boy.s = 1.7f;
    boy.mask = 1;
    boy.head_tilt = 0.6f * open * (1 - seal) - 0.5f * seal;
    boy.arm_l = boy.arm_r = 0.5f * open;
    draw_person(pen, boy);
}

void record(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    const float push = window(T, 110.6f, 2.3f, Ease::in_out_cubic);
    const Camera cam = cam_at(mixf(64, 60, push), 64, zoom_lerp(1.0f, 1.45f, push));
    Pen pen(b, cam);
    pen.field([&](float wx, float wy, const RGB&) {
        const float g = std::sin(wy * 0.6f + fbm(wx * 0.05f, wy * 0.05f) * 6.0f) * 0.5f + 0.5f;
        return AudioKit::lerp(hex(0x5A3418), hex(0x7A4A28), g);
    });
    pen.disc(60, 64, 44, hex(0x8A8A90));
    pen.disc(60, 64, 42, hex(0x3A3A40));
    const float ang = 3.5f * (T - 106.3f) - 3.5f * ramp_integral(T, 106.31f, 3.3f);
    const float labeldark = window(T, 110.6f, 2.0f);
    for (int y = 0; y < b.h; ++y)
        for (int x = 0; x < b.w; ++x) {
            const auto [wx, wy] = cam.to_world(x + 0.5f, y + 0.5f);
            const float dx = wx - 60, dy = wy - 64;
            const float r = AudioKit::len(dx, dy);
            if (r > 40.5f)
                continue;
            const float a = std::atan2(dy, dx);
            RGB c = hex(0x0A0A0C);
            if (r > 13) {
                const float groove = 0.5f + 0.5f * std::sin(r * 2.6f);
                const float sheen = std::pow(std::max(0.0f, std::cos(a - 0.8f)), 8.0f) + std::pow(std::max(0.0f, std::cos(a + 2.3f)), 8.0f);
                c = c + hex(0x606070) * (sheen * groove * 0.35f * (1.0f - labeldark));
            }
            else {
                const float half = std::sin(a - ang) > 0 ? 1.0f : 0.8f;
                c = AudioKit::lerp(hex(0xC02828) * half, hex(0x0A0A0C), labeldark);
                if (r < 1.5f)
                    c = AudioKit::lerp(hex(0xC0C0C8), hex(0x0A0A0C), labeldark);
            }
            b.at(x, y) = AudioKit::lerp(b.at(x, y), c, clamp01(40.5f - r));
        }
    // a dust speck shows the turning
    pen.disc(60 + std::cos(ang) * 30, 64 + std::sin(ang) * 30, 0.6f, hex(0xC0C0C0), 0.8f * (1 - labeldark));
    // tonearm lifts away
    const float lift = window(T, 109.8f, 0.9f, Ease::in_out_cubic);
    const float aa = mixf(2.1f, 1.55f, lift);
    const float tipx = 112 + std::cos(aa) * 50, tipy = 18 + std::sin(aa) * 50;
    pen.line(112 + 2 + lift * 2, 18 + 3 + lift * 3, tipx + 2 + lift * 4, tipy + 3 + lift * 5, 3, hex(0x000000), 0.35f);
    pen.disc(112, 18, 6, hex(0xA0A0A8));
    pen.line(112, 18, tipx, tipy, 2.2f, hex(0xD0D0D8));
    pen.rect(tipx - 3, tipy - 2, 6, 5, hex(0x2A2A30));
    // notes float up and fall apart
    for (int i = 0; i < 9; ++i) {
        const float t0 = 106.31f + i * 0.4f;
        const float age = T - t0;
        if (age < 0 || age > 2.6f)
            continue;
        const float strength = 1.0f - static_cast<float>(i) / 9.0f;
        const float nx = tipx - 4 + age * 6 + std::sin(age * 3 + i) * 4, ny = tipy - 4 - age * 22 * strength - age * 4;
        const float a = (1.0f - age / 2.6f) * (0.4f + 0.6f * strength);
        pen.ellipse(nx, ny, 2.2f, 1.6f, -0.4f, hex(0xFFE8B0), a);
        pen.line(nx + 1.8f, ny, nx + 1.8f, ny - 8, 0.8f, hex(0xFFE8B0), a);
        if (i % 2)
            pen.line(nx + 1.8f, ny - 8, nx + 4.5f, ny - 5, 0.8f, hex(0xFFE8B0), a);
    }
}

// ===================================================================================
// Chorus 2: the roof and the mask
// ===================================================================================

void ch2_roof(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    const float e = window(T, 113.0f, 2.0f, Ease::in_out_cubic);
    const Camera cam = cam_at(mixf(70, 64, e), mixf(38, 64, e), zoom_lerp(3.6f, 1.0f, e));
    Pen pen(b, cam);
    pen.field([&](float, float wy, const RGB&) { return gradient(wy, -20, 100, hex(0x2A1238), hex(0xB04870)); });
    SunLook look;
    look.heat = 0.05f + 0.95f * window(T, 113.27f, 0.9f, Ease::out_cubic);
    look.flare = 0.7f * hit(T, 113.27f, 0.8f) + 0.5f * hits(T, {115.63f, 118.78f}, 0.7f) + 0.12f * s.beat;
    look.spin = T * 0.2f;
    const auto [sx, sy] = cam.to_screen(70, 38);
    draw_black_sun(b, sx, sy, 16 * cam.zoom, look, T);
    for (int i = -1; i < 7; ++i) {
        pen.local(i * 24.0f, 104);
        draw_house(pen, 18, 12, HouseLook{hex(0x3A1A38), hex(0x2A1028), hex(0x4A2A48), 0.8f}, 300 + static_cast<uint32_t>(i));
    }
    pen.world();
    {
        const float xs[4] = {-40, 170, 170, -40}, ys[4] = {104, 92, 160, 160};
        pen.poly(xs, ys, 4, hex(0x4A2838));
        for (int i = 0; i < 7; ++i) pen.line(-40, 110.0f + i * 7, 170, 98.0f + i * 7, 0.8f, hex(0x2A1420));
        pen.line(-40, 104, 170, 92, 1.6f, hex(0x6A3A50));
    }
    Pose boy;
    boy.x = 40;
    boy.y = 103;
    boy.s = 1.4f;
    boy.mask = 1;
    boy.sit = 1.0f - window(T, 115.63f, 0.8f, Ease::out_cubic);
    boy.head_tilt = -0.8f;
    boy.arm_l = boy.arm_r = 0.2f + 0.3f * (1 - boy.sit);
    draw_person(pen, boy);
    draw_rain(b, rain_pos(T, 150, 118.78f), 90, 6, hex(0xC090C0), 0.5f, 0.06f, window(T, 118.8f, 1.6f), sx, sy, 11);
}

void ch2_unmask(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    vgrad(b, 0, 128, hex(0x1A0A28), hex(0x6A2A58));
    SunLook look;
    look.heat = 1.0f;
    look.flare = 0.5f * hits(T, {122.41f, 124.74f, 127.02f}, 0.7f) + 1.2f * hit(T, 129.2f, 0.9f) + 0.1f * s.beat;
    look.spin = T * 0.2f;
    draw_black_sun(b, 64, 2, 22, look, T);
    draw_rain(b, -80 * (T - 122), 60, 5, hex(0xC090C0), 0.4f, 0.0f, 1.0f, 64, 2, 13);
    const float push = 1.0f + 0.08f * window(T, 122.2f, 9.0f);
    Pen pen(b, cam_at(64, 64, push));
    Face f;
    f.light = hex(0xFF9040);
    f.light_amount = 0.25f;
    f.wet = 1;
    const float off = window(T, 122.41f, 0.7f, Ease::out_back);
    f.mask = off > 0.0f ? 0.0f : 1.0f;
    f.tired = 0.6f;
    f.look_y = -window(T, 124.5f, 0.6f);
    f.look_x = 0.2f * f.look_y;
    draw_face(pen, 64, 72, 26, f);
    if (off > 0.0f) {
        // the mask: pulled off, held up, then let go into the sun
        const float held = window(T, 124.74f, 0.7f, Ease::out_cubic);
        float mx = 64 + 30 * off - 8 * held, my = 74 - 20 * off - 22 * held, rot = 0.5f * off - 0.3f * held;
        float size = 26, alpha = 1;
        const float fly = T - 127.02f;
        if (fly > 0) {
            const float q = clamp01(fly / 2.2f);
            const float e = Ease::in_cubic(q);
            mx = mixf(mx, 64, e);
            my = mixf(my, 4, e);
            rot += fly * 3.5f;
            size = mixf(26, 3, Ease::in_out_cubic(q));
            alpha = 1.0f - window(T, 128.9f, 0.4f);
        }
        draw_mask_prop(pen, mx, my, size * 0.9f, rot, alpha);
        if (fly <= 0) {
            pen.ellipse(mx + 18, my + 8, 6, 8, -0.4f, C::skin);
            pen.line(mx + 22, my + 14, 110, 140, 10, C::coat);
        }
    }
}

// ===================================================================================
// Chorus 3: the town answers the sun
// ===================================================================================

void red_sky(Buffer& b, const Camera& cam, float horizon)
{
    Pen pen(b, cam);
    pen.field([&](float, float wy, const RGB&) { return gradient(wy, -60, horizon, hex(0x14060C), hex(0x6A2A1A)); });
}

void ch3_town(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    const Camera cam = cam_at(mixf(58, 70, window(T, 131.6f, 9.0f)), 64, 1.0f + 0.12f * window(T, 131.6f, 9.0f));
    red_sky(b, cam, 76);
    SunLook look;
    look.heat = 1.0f;
    look.flare = 0.8f * hit(T, 131.71f, 0.9f) + 0.5f * hits(T, {133.56f, 136.86f}, 0.7f) + 0.14f * s.beat;
    look.spin = T * 0.2f;
    look.reach = 1.3f;
    const auto [sx, sy] = cam.to_screen(64, 34);
    draw_black_sun(b, sx, sy, 30 * cam.zoom, look, T);
    Pen pen(b, cam);
    pen.ellipse(64, 140, 120, 64, 0, hex(0x1A1012));
    for (int row = 0; row < 5; ++row) {
        const float y = 80.0f + row * 10 + row * row * 1.5f;
        const float sc = 0.7f + row * 0.28f;
        const int n = 8 - row;
        for (int i = 0; i < n; ++i) {
            const auto ki = static_cast<uint32_t>(row * 30 + i) + 2000;
            const float x = -10 + (i + (row % 2) * 0.5f) * (150.0f / n) + (hashf(ki, 1) - 0.5f) * 6;
            pen.local(x, y, 0, sc);
            draw_house(pen, 18, 14, house_look(ki, 0.9f, 0.35f + row * 0.08f), ki);
        }
    }
    pen.world();
    draw_rain(b, rain_pos(T, 120, 136.86f), 70, 5, hex(0xC08070), 0.45f, 0.05f, window(T, 136.9f, 1.6f), sx, sy, 17);
}

void neighbours_up(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    const Camera cam = cam_at(64, mixf(70, 62, window(T, 140.3f, 4.6f)), 1.15f);
    red_sky(b, cam, 96);
    SunLook look;
    look.heat = 1.0f;
    look.flare = 0.4f * hits(T, {140.55f, 142.81f}, 0.7f) + 0.1f * s.beat;
    const auto [sx, sy] = cam.to_screen(64, -8);
    draw_black_sun(b, sx, sy, 30 * cam.zoom, look, T);
    Pen pen(b, cam);
    house_row(pen, -14, 34, 6, 98, 26, 20, 0.0f, 0.35f, 31);
    pen.rect(-60, 98, 260, 60, hex(0x2A1A18));
    for (int i = 0; i < 5; ++i) {
        Pose p;
        p.x = 16.0f + i * 24;
        p.y = 120 - (i % 2) * 6;
        p.s = 1.7f;
        p.coat = kNeighbourCoats[static_cast<size_t>(i)] * 0.8f;
        p.coat_dark = p.coat * 0.7f;
        p.dress = i % 2 == 1;
        p.head_tilt = -1;
        p.mask_melt = window(T, 140.55f + i * 0.18f, 2.2f, Ease::in_out_cubic);
        p.mask = 1.0f - window(T, 142.81f + i * 0.14f, 0.5f, Ease::in_cubic);
        p.blank = true;
        p.arm_l = p.arm_r = 0.2f + 0.2f * p.mask_melt;
        draw_person(pen, p);
        // the fallen mask lands at their feet
        const float fallen = window(T, 142.81f + i * 0.14f, 0.5f, Ease::out_bounce);
        if (fallen > 0)
            pen.ellipse(p.x + 4, mixf(p.y - 30, p.y - 1, fallen), 4, 2.2f, 0.3f, C::mask, fallen);
    }
    pen.world();
}

void lift_trees(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    const Camera cam = cam_at(64, mixf(64, 40, window(T, 146.0f, 5.5f, Ease::in_out_cubic)));
    red_sky(b, cam, 100);
    SunLook look;
    look.flare = 0.6f * hit(T, 145.23f, 0.9f) + 0.1f * s.beat;
    const auto [sx, sy] = cam.to_screen(64, -20);
    draw_black_sun(b, sx, sy, 22, look, T);
    Pen pen(b, cam);
    pen.rect(-40, 100, 220, 60, hex(0x1E2A16));
    static constexpr std::array<float, 5> xs = {14, 38, 64, 90, 114};
    static constexpr std::array<int, 5> order = {2, 0, 4, 1, 3};
    for (int i = 0; i < 5; ++i) {
        const float t0 = 145.23f + order[static_cast<size_t>(i)] * 0.55f;
        const float dt = std::max(0.0f, T - t0);
        const float rise = dt * dt * 5 + dt * 4;
        const float x = xs[static_cast<size_t>(i)];
        pen.world();
        pen.ellipse(x, 101, 7, 2, 0, hex(0x0E0A08), clamp01(dt * 3));
        pen.local(x + std::sin(dt * 0.8f + i) * dt * 2, 101 - rise, (i % 2 ? 1 : -1) * 0.12f * dt, 1);
        draw_tree(pen, 26 + (i % 3) * 5.0f, hex(0x2A4A20), hex(0x3A2418), 400 + static_cast<uint32_t>(i), 1.0f, clamp01(dt * 2));
        pen.world();
        for (int k = 0; k < 5; ++k) {
            const float age = fract(dt * 0.7f + k * 0.2f);
            if (dt > 0.1f)
                pen.disc(x + (k - 2) * 2.0f, 101 - rise + 4 + age * 30, 0.8f, hex(0x4A3020), 1.0f - age);
        }
    }
}

void lift_cars(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    const Camera cam = cam_at(64, 64, 1.0f - 0.08f * window(T, 151.5f, 6.7f));
    red_sky(b, cam, 96);
    SunLook look;
    look.flare = 0.6f * hit(T, 151.72f, 0.9f) + 0.1f * s.beat;
    const auto [sx, sy] = cam.to_screen(64, -2);
    draw_black_sun(b, sx, sy, 24 * cam.zoom, look, T);
    Pen pen(b, cam);
    house_row(pen, -20, 36, 6, 96, 28, 22, 0.6f, 0.35f, 51);
    pen.rect(-60, 96, 260, 8, hex(0x4A3A38));
    pen.rect(-60, 104, 260, 60, hex(0x1E1A1C));
    for (int i = 0; i < 6; ++i) pen.rect(-40.0f + i * 34, 118, 14, 1.6f, hex(0xC0A060), 0.6f);
    static constexpr std::array<RGB, 3> bodies = {hex(0xC03030), hex(0x30A0A0), hex(0xE8E0D0)};
    for (int i = 0; i < 3; ++i) {
        const float t0 = 151.72f + i * 0.7f;
        const float dt = std::max(0.0f, T - t0);
        const float rise = dt * dt * 3.5f + dt * 3;
        const float x = 24.0f + i * 40;
        pen.ellipse(x, 113, 12, 2, 0, hex(0x0A0808), 0.6f * (1.0f - clamp01(rise / 40)));
        pen.local(x, 112 - rise, (i == 1 ? -0.2f : 0.25f) * dt * 0.6f, 1.2f);
        draw_car(pen, bodies[static_cast<size_t>(i)] * 0.85f);
        pen.world();
    }
}

void lift_houses(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    const Camera cam = cam_at(64, mixf(64, 52, window(T, 158.2f, 6.7f)));
    red_sky(b, cam, 104);
    SunLook look;
    look.flare = 0.6f * hit(T, 158.5f, 0.9f) + 0.1f * s.beat;
    look.reach = 1.3f;
    const auto [sx, sy] = cam.to_screen(64, 4);
    draw_black_sun(b, sx, sy, 22, look, T);
    Pen pen(b, cam);
    pen.rect(-40, 106, 220, 60, hex(0x241A16));
    for (int i = 0; i < 4; ++i) {
        const float t0 = 158.5f + i * 0.75f;
        const float dt = std::max(0.0f, T - t0);
        const float rise = dt * dt * 3.2f + dt * 2;
        const float x = 18.0f + i * 31;
        pen.ellipse(x, 107, 14, 2.5f, 0, hex(0x100808), clamp01(dt * 3));
        pen.local(x, 106 - rise, (i % 2 ? 0.1f : -0.1f) * dt * 0.5f, 1);
        draw_house(pen, 26, 22, house_look(static_cast<uint32_t>(i) + 60, 0.9f, 0.6f), static_cast<uint32_t>(i) + 60);
        pen.world();
        for (int k = 0; k < 6; ++k) {
            const float age = fract(dt * 0.8f + k * 0.17f);
            if (dt > 0.05f)
                pen.rect(x - 12 + k * 5, 106 - rise + age * age * 40, 2, 2, hex(0x6A4A3A), 1.0f - age);
        }
    }
}

void boy_rises(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    const float e = window(T, 165.0f, 8.0f, Ease::in_out_cubic);
    const Camera cam = cam_at(64, mixf(64, -40, e));
    red_sky(b, cam, 104);
    SunLook look;
    look.flare = 0.6f * hit(T, 165.23f, 0.9f) + 0.15f * s.beat;
    look.reach = 1.2f;
    const auto [sx, sy] = cam.to_screen(64, -58);
    draw_black_sun(b, sx, sy, 30, look, T);
    Pen pen(b, cam);
    pen.rect(-40, 106, 220, 60, hex(0x241A16));
    for (int i = 0; i < 6; ++i) pen.ellipse(-10.0f + i * 28, 108, 9, 2, 0, hex(0x100808));
    const float up = window(T, 165.23f, 7.9f, Ease::in_out_cubic);
    Pose boy;
    boy.x = 64 + std::sin(T * 0.9f) * 2;
    boy.y = mixf(106, -10, up) + std::sin(T * 1.7f) * 1.5f;
    boy.s = 1.5f;
    boy.arm_l = boy.arm_r = 0.3f + 1.6f * window(T, 165.6f, 1.2f, Ease::out_cubic);
    boy.head_tilt = -0.7f;
    boy.angle = std::sin(T * 0.8f) * 0.08f;
    draw_person(pen, boy);
    pen.world();
    // the wet street drips off him
    for (int k = 0; k < 6; ++k) {
        const float age = fract(T * 0.8f + k * 0.17f);
        pen.disc(boy.x - 4 + k * 1.6f, boy.y + age * 30, 0.6f, hex(0xA0A0C0), (1 - age) * clamp01(up * 6));
    }
}

// ===================================================================================
// Solo: falling through the black hole
// ===================================================================================

void solo_tunnel(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    const float cx = 64 + std::sin(T * 0.7f) * 10, cy = 64 + std::cos(T * 0.5f) * 8;
    const float twist = 0.25f * std::sin(T * 0.4f);
    const float flash = 0.6f * s.beat + 0.5f * s.kick;
    for (int y = 0; y < b.h; ++y)
        for (int x = 0; x < b.w; ++x) {
            const float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
            const float r = AudioKit::len(dx, dy) + 0.5f;
            const float a = std::atan2(dy, dx);
            const float depth = 22.0f / r;
            const float u = depth + T * 1.9f;
            const float v = a / Tau + twist * depth + T * 0.05f;
            const float ring = std::pow(std::fabs(std::sin(u * Pi)), 6.0f);
            const float rays = 0.5f + 0.5f * std::sin(v * Tau * 8.0f);
            const float hue = 20.0f + 25.0f * std::sin(u * 0.35f + T * 0.3f) + 12 * rays - 60.0f * (std::fmod(std::floor(u), 3.0f) == 0.0f);
            RGB c = AudioKit::hsv(hue, 0.8f, 1.0f) * ((0.12f + 0.75f * ring + 0.15f * rays * ring) * (1.0f + flash));
            c = c * clamp01((r - 4.0f) / 26.0f);
            b.at(x, y) = c;
        }
    Pen pen(b, cam_at(64, 64));
    Pose boy;
    boy.x = cx;
    boy.y = cy + 12;
    boy.s = 1.1f + 0.2f * std::sin(T * 0.5f);
    boy.angle = T * 1.3f;
    boy.arm_l = 1.5f + std::sin(T * 3) * 0.6f;
    boy.arm_r = 1.5f + std::cos(T * 3) * 0.6f;
    boy.walk = T * 2;
    boy.stride = 0.5f;
    boy.s = 1.6f + 0.2f * std::sin(T * 0.5f);
    pen.glow(cx, cy, 16, hex(0xFFC060), 0.35f + 0.3f * s.beat);
    Pose rim = boy;
    rim.silhouette = true;
    rim.sil = hex(0xFFE0A0);
    rim.s *= 1.1f;
    draw_person(pen, rim);
    draw_person(pen, boy);
}

RGB town_tex(float x, float y, float T)
{
    // a strip of town folded into the kaleidoscope: sky, sun, houses, lawn
    const float tx = x + T * 7, ty = y;
    if (ty < 18) {
        const float d = AudioKit::len(fract(tx / 60.0f) * 60 - 30, ty - 6);
        if (d < 5)
            return hex(0x050505);
        return gradient(ty, 0, 18, hex(0x2A0A40), hex(0xC04870)) + hex(0xFF8030) * std::exp(-std::max(0.0f, d - 5) / 3.0f);
    }
    const float col = std::floor(tx / 16.0f);
    const float lx = tx - col * 16;
    const float h = 10 + hashf(static_cast<uint32_t>(static_cast<int>(col) + 5000), 1) * 14;
    const float base = 50;
    if (ty > base)
        return (static_cast<int>(std::floor(tx / 8)) & 1) ? hex(0x2A8A40) : hex(0x3AA050);
    const float roof_top = base - h - 6 + std::fabs(lx - 8) * 0.75f;
    if (ty > base - h && lx > 2 && lx < 14) {
        const bool win = (static_cast<int>(lx) % 5 < 2) && (static_cast<int>(ty) % 6 < 3);
        static constexpr std::array<RGB, 4> walls = {hex(0xF0A8B8), hex(0xA8D8C0), hex(0xF0D890), hex(0x98C0E0)};
        return win ? hex(0xFFE080) : walls[static_cast<size_t>(static_cast<int>(col) & 3)];
    }
    if (ty > roof_top && ty <= base - h && lx > 0 && lx < 16)
        return hex(0x6A3A5A);
    return gradient(ty, 18, base, hex(0xC04870), hex(0xF0C080));
}

void solo_kaleido(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    const float rot = T * 0.35f;
    const float seg = Tau / 8.0f;
    const float zoom = 1.0f + 0.25f * std::sin(T * 0.5f);
    const float flash = 0.35f * s.beat + 0.4f * s.kick;
    for (int y = 0; y < b.h; ++y)
        for (int x = 0; x < b.w; ++x) {
            const float dx = x + 0.5f - 64, dy = y + 0.5f - 64;
            const float r = AudioKit::len(dx, dy) * zoom;
            float a = std::atan2(dy, dx) + rot;
            a = a - seg * std::floor(a / seg);
            a = std::fabs(a - seg * 0.5f);
            const float px = r * std::cos(a), py = r * std::sin(a);
            RGB c = town_tex(px * 0.9f, 60 - py * 1.1f, T);
            c = desat(c, -0.2f) * (1.0f + flash);
            b.at(x, y) = c * (0.35f + 0.65f * clamp01(r / 20.0f));
        }
    // the ouroboros circling the centre
    Pen pen(b, cam_at(64, 64));
    const float R = 44 + 3 * std::sin(T * 1.2f);
    const float head = -T * 0.9f;
    const auto path = [&](float d, float& px, float& py) {
        const float a = head + d / R;
        px = 64 + std::cos(a) * R;
        py = 64 + std::sin(a) * R;
    };
    pen.disc(64, 64, 15, hex(0x050505));
    pen.arc(64, 64, 15.5f, 0, Tau, 1.4f, hex(0xFFD080), 0.9f, true);
    draw_snake(pen, path, Tau * R * 0.94f, 8, 0, hex(0x2E7A2A), hex(0xD8C040));
    Pose boy;
    boy.x = 64;
    boy.y = 73;
    boy.s = 0.75f;
    boy.angle = -T * 1.1f;
    boy.arm_l = 1.7f + std::sin(T * 3) * 0.5f;
    boy.arm_r = 1.7f + std::cos(T * 3) * 0.5f;
    draw_person(pen, boy);
}

void solo_fall(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    const float dt = T - 195.2f;
    vgrad(b, 0, 128, hex(0x0A0620), hex(0x2A1848));
    // streaking stars rush upward
    Pen pen(b, cam_at(64, 64));
    for (int i = 0; i < 60; ++i) {
        const auto ki = static_cast<uint32_t>(i) + 3000;
        const float sp = 60 + hashf(ki, 1) * 120;
        const float x = hashf(ki, 2) * 128, y = 140 - fract(hashf(ki, 3) + dt * sp / 160) * 160;
        pen.line(x, y, x, y + sp * 0.08f, 0.8f, hex(0xD0D0FF), 0.6f, true);
    }
    // cloud layers
    for (int layer = 0; layer < 2; ++layer) {
        const float sp = layer ? 70.0f : 40.0f;
        for (int y = 0; y < b.h; ++y) {
            const float wy = y + dt * sp;
            for (int x = 0; x < b.w; ++x) {
                const float n = fbm(x * 0.03f + layer * 5, wy * 0.03f);
                const float c = clamp01((n - 0.55f) * 3.0f) * (layer ? 0.5f : 0.35f);
                if (c > 0)
                    b.at(x, y) = AudioKit::lerp(b.at(x, y), layer ? hex(0x6A5A9A) : hex(0x4A3A7A), c);
            }
        }
    }
    // the water surface rises to meet him
    const float wy = 140 - window(T, 202.4f, 3.4f, Ease::in_cubic) * 150;
    for (int y = std::max(0, static_cast<int>(wy)); y < b.h; ++y)
        for (int x = 0; x < b.w; ++x) {
            const float d = y - wy;
            RGB c = gradient(d, 0, 40, hex(0x2A8AA0), hex(0x0A3A4A));
            if (d < 2.0f + std::sin(x * 0.3f + T * 4))
                c = hex(0xC0F0FF);
            b.at(x, y) = c;
        }
    Pose boy;
    boy.x = 64 + std::sin(T * 0.7f) * 6;
    boy.y = 76;
    boy.s = 1.7f;
    boy.angle = T * 1.6f;
    boy.arm_l = 1.8f + std::sin(T * 5) * 0.7f;
    boy.arm_r = 1.8f + std::cos(T * 5) * 0.7f;
    boy.walk = T * 4;
    boy.stride = 0.6f;
    draw_person(pen, boy);
    pen.world();
    const float sp = T - 205.4f;
    if (sp > 0)
        for (int i = 0; i < 24; ++i) {
            const auto ki = static_cast<uint32_t>(i) + 3100;
            const float a = -Pi * (0.1f + 0.8f * hashf(ki, 1));
            const float v = 40 + hashf(ki, 2) * 50;
            const float x = 64 + std::cos(a) * v * sp, y = 70 + std::sin(a) * v * sp + 120 * sp * sp;
            pen.disc(x, y, 1.2f, hex(0xE0F8FF), clamp01(1.0f - sp * 1.5f));
        }
}

// ===================================================================================
// Verse 3: under water
// ===================================================================================

void water_bg(Buffer& b, float T)
{
    for (int y = 0; y < b.h; ++y)
        for (int x = 0; x < b.w; ++x) {
            RGB c = gradient(y + 0.5f, 0, 128, hex(0x0A5060), hex(0x02141C));
            const float shaft = std::pow(0.5f + 0.5f * std::sin(x * 0.12f + y * 0.05f + std::sin(T * 0.6f) * 2), 6.0f);
            c = c + hex(0x60C0C0) * (shaft * 0.18f * clamp01(1.0f - y / 110.0f));
            b.at(x, y) = c;
        }
}

void underwater(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    water_bg(b, T);
    Pen pen(b, cam_at(64, 64));
    for (int y = 104; y < 128; ++y)
        for (int x = 0; x < 128; ++x) {
            const float ca = std::pow(0.5f + 0.5f * std::sin(x * 0.3f + std::sin(y * 0.4f + T) * 2 + T * 1.5f), 4.0f);
            b.at(x, y) = hex(0x3A3A2A) + hex(0x40A0A0) * (ca * 0.3f);
        }
    // fears circle him, then sink and dissolve
    for (int i = 0; i < 4; ++i) {
        const float t0 = 208.87f + i * 0.28f;
        const float sink = window(T, t0, 1.6f, Ease::in_quad);
        const float a = i * Tau / 4 + T * 0.4f;
        const float x = 64 + std::cos(a) * 36, y = 70 + std::sin(a) * 18 + sink * 70;
        const float alpha = 1.0f - window(T, t0 + 0.6f, 1.2f);
        for (int k = 0; k < 5; ++k)
            pen.disc(x + std::sin(T * 2 + k * 1.3f + i) * 4, y + std::cos(T * 1.7f + k) * 3, 6 - k * 0.6f, hex(0x020608), alpha * 0.85f);
        pen.disc(x - 2, y - 1, 0.9f, hex(0xE0F0A0), alpha);
        pen.disc(x + 2, y - 1, 0.9f, hex(0xE0F0A0), alpha);
        if (sink > 0)
            for (int k = 0; k < 6; ++k) {
                const float age = fract(T * 0.9f + k * 0.17f);
                pen.disc(x + (k - 3) * 2.0f, y - age * 30, 0.8f + age, hex(0xA0E0F0), 0.6f * (1 - age) * clamp01(sink * 3));
            }
    }
    Pose boy;
    boy.x = 64;
    boy.y = 110;
    boy.s = 1.7f;
    boy.sit = 1;
    boy.arm_l = boy.arm_r = 0.5f;
    boy.head_tilt = 0.2f + 0.8f * window(T, 206.32f, 0.9f, Ease::out_cubic);
    boy.coat = C::coat * 0.75f + hex(0x001A1A);
    boy.legs = C::jeans * 0.7f;
    draw_person(pen, boy);
    pen.world();
    for (int k = 0; k < 7; ++k) {
        const float age = fract(T * 0.35f + k * 0.143f);
        pen.disc(66 + std::sin(age * 9 + k) * 3, 72 - age * 80, 0.8f + age * 1.2f, hex(0xC0F0FF), 0.7f * (1 - age));
    }
}

void disappear(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    vgrad(b, 0, 128, hex(0x3A2030), hex(0x6A3A3A));
    Pen pen(b, cam_at(64, 64));
    pen.rect(0, 100, 128, 28, hex(0x2A2020));
    static constexpr std::array<int, 5> order = {2, 0, 4, 1, 3};
    for (int i = 0; i < 5; ++i) {
        const float t0 = 211.29f + order[static_cast<size_t>(i)] * 0.86f;
        const float gone = window(T, t0, 0.5f, Ease::in_cubic);
        Pose p;
        p.x = 14.0f + i * 25;
        p.y = 106 - (i % 2) * 4;
        p.s = 2.1f;
        p.coat = kNeighbourCoats[static_cast<size_t>(i)];
        p.coat_dark = p.coat * 0.7f;
        p.dress = i % 2 == 1;
        p.mask = 1;
        p.alpha = 1.0f - gone;
        if (p.alpha > 0.01f)
            draw_person(pen, p);
        pen.world();
        const float age = T - t0;
        if (age > 0 && age < 3.0f)
            for (int k = 0; k < 24; ++k) {
                const auto ki = static_cast<uint32_t>(i * 50 + k) + 4000;
                const float px = p.x + (hashf(ki, 1) - 0.5f) * 10 + age * (hashf(ki, 2) - 0.3f) * 14;
                const float py = p.y - hashf(ki, 3) * 50 - age * (6 + hashf(ki, 4) * 10);
                pen.disc(px, py, 0.6f, k % 3 ? p.coat : C::mask, (1 - age / 3.0f));
            }
    }
    // seen through the water: ripple and a teal veil
    warp(b, *s.scratch, [&](float x, float y, float& dx, float& dy) {
        dx = std::sin(y * 0.18f + T * 2.2f) * 2.2f + std::sin(x * 0.05f + T) * 1.0f;
        dy = std::sin(x * 0.15f + T * 1.8f) * 1.6f;
    });
    for (auto& p : b.px) p = AudioKit::lerp(p, hex(0x0A4A5A), 0.35f);
    for (int x = 0; x < 128; ++x) {
        const float y = 4 + std::sin(x * 0.2f + T * 2) * 1.5f;
        pen.disc(x + 0.5f, y, 0.9f, hex(0x9AE0F0), 0.5f);
    }
}

// ===================================================================================
// Chorus 4: from under water, then surfacing
// ===================================================================================

void ch4_under(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    vgrad(b, 0, 128, hex(0x1A1030), hex(0x2A2048));
    SunLook look;
    look.heat = 0.05f + 0.95f * window(T, 217.4f, 0.9f, Ease::out_cubic);
    look.flare = 0.6f * hit(T, 217.4f, 0.8f) + 0.45f * hits(T, {219.71f, 222.92f}, 0.7f) + 0.12f * s.beat;
    look.spin = T * 0.2f;
    draw_black_sun(b, 64, 26, 16, look, T);
    // seen through the rippling surface
    warp(b, *s.scratch, [&](float x, float y, float& dx, float& dy) {
        const float k = y < 46 ? 0.45f : 1.0f + y / 40.0f;
        dx = (std::sin(y * 0.2f + T * 2.5f) + std::sin(x * 0.11f - T * 1.7f)) * 1.8f * k;
        dy = std::sin(x * 0.16f + T * 2.1f) * 1.5f * k;
    });
    for (int y = 0; y < b.h; ++y)
        for (int x = 0; x < b.w; ++x) {
            const float surface = 44 + std::sin(x * 0.12f + T * 1.6f) * 2.5f;
            auto& p = b.at(x, y);
            if (y > surface) {
                const float depth = (y - surface) / 84.0f;
                RGB w = gradient(depth, 0, 1, hex(0x0E4A5A), hex(0x021218));
                const float dx = x + 0.5f - 64, dy = y - 26.0f;
                const float ang = std::atan2(dx, dy);
                const float ray = std::pow(0.5f + 0.5f * std::sin(ang * 26 + std::sin(T * 0.7f) * 2), 5.0f) * clamp01(1 - depth);
                w = w + hex(0xFF9040) * (ray * 0.3f * look.heat);
                p = w;
            }
            else {
                p = AudioKit::lerp(p, hex(0x3A8A9A), 0.3f);
                if (std::fabs(y - surface) < 1.2f)
                    p = p + hex(0x80C0D0) * 0.6f;
            }
        }
    Pen pen(b, cam_at(64, 64));
    // raindrops dimple the surface, then stop and lift away
    const float stop = window(T, 222.92f, 0.8f);
    for (int i = 0; i < 14; ++i) {
        const auto ki = static_cast<uint32_t>(i) + 5000;
        const float period = 1.1f + hashf(ki, 1);
        const float ph = fract(hashf(ki, 2) + T / period);
        const float x = hashf(ki, 3) * 128;
        const float sy = 44 + std::sin(x * 0.12f + T * 1.6f) * 2.5f;
        pen.ellipse(x, sy + 1, 1 + ph * 8, 0.5f + ph * 2, 0, hex(0xC0F0FF), (1 - ph) * 0.5f * (1 - stop));
        if (stop > 0) {
            const float up = fract(hashf(ki, 4) + T * 0.5f);
            pen.disc(mixf(x, 64, up * 0.6f), sy - up * 30, 0.8f, hex(0xC0F0FF), stop * (1 - up));
        }
    }
    for (int k = 0; k < 6; ++k) {
        const float age = fract(T * 0.3f + k * 0.167f);
        pen.disc(30 + k * 14 + std::sin(age * 8 + k) * 2, 128 - age * 80, 0.8f + age, hex(0xA0E0F0), 0.5f * (1 - age));
    }
    // on the second line he swims up from below; then he treads water at the surface, legs kicking
    const float swim = window(T, 219.71f, 2.6f, Ease::out_cubic);
    if (swim > 0) {
        Pose boy;
        boy.x = mixf(96, 70, swim);
        boy.y = mixf(170, 84, swim) + std::sin(T * 2.2f) * 1.2f;
        boy.s = 1.8f;
        boy.angle = mixf(-0.5f, 0.0f, swim);
        boy.walk = T * 7;
        boy.stride = 0.45f;
        boy.arm_l = 1.4f + std::sin(T * 5) * 0.4f;
        boy.arm_r = 1.4f - std::sin(T * 5) * 0.4f;
        boy.silhouette = true;
        boy.sil = hex(0x04161C);
        draw_person(pen, boy);
        pen.world();
        for (int k = 0; k < 4; ++k) {
            const float age = fract(T * 0.8f + k * 0.25f);
            pen.disc(boy.x + std::sin(age * 7 + k) * 2, boy.y - 30 - age * 10, 0.7f + age * 0.6f, hex(0xC0F0FF), 0.6f * (1 - age));
        }
    }
}

void lake_sky(Buffer& b, Buffer& m, float T, float horizon, float sun_x, float sun_y, float sun_r, const SunLook& look)
{
    // sky into m, then mirror it into the lake
    for (int y = 0; y < m.h; ++y) {
        const RGB c = gradient(y + 0.5f, 0, horizon, hex(0x0E0618), hex(0x4A1A38));
        for (int x = 0; x < m.w; ++x) m.at(x, y) = c;
    }
    stars(m, T, 30, 0.4f, 21);
    draw_black_sun(m, sun_x, sun_y, sun_r, look, T);
    for (int y = 0; y < b.h; ++y)
        for (int x = 0; x < b.w; ++x) {
            if (y < horizon) {
                b.at(x, y) = m.at(x, y);
                continue;
            }
            const float d = y - horizon;
            const float rx = x + std::sin(y * 0.7f + T * 3) * d * 0.06f;
            const float ry = horizon - d * 1.2f - 1;
            b.at(x, y) = sample(m, rx, std::max(0.0f, ry)) * 0.5f + hex(0x061018);
        }
}

void ch4_surface(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    SunLook look;
    look.flare = 0.55f * hits(T, {226.42f, 228.8f, 230.99f}, 0.7f) + 0.12f * s.beat;
    look.spin = T * 0.2f;
    const float st = steps(T, {226.42f, 228.8f, 230.99f}, 0.7f);
    const float zoom = 1.0f + 0.07f * st;
    lake_sky(b, *s.scratch, T, 76, 64, 64 - (64 - 32) * zoom, 22 * zoom, look);
    Pen pen(b, cam_at(64, 64, zoom));
    // ripple rings around him
    for (int i = 0; i < 4; ++i) {
        const float ph = fract(T * 0.4f + i * 0.25f);
        const int n = 40;
        for (int k = 0; k < n; ++k) {
            const float a = k * Tau / n;
            pen.disc(64 + std::cos(a) * (8 + ph * 40), 101 + std::sin(a) * (2 + ph * 6), 0.5f, hex(0xA0C0E0), (1 - ph) * 0.35f);
        }
    }
    Face f;
    f.mask = 0;
    f.wet = 1;
    f.tired = 0.4f;
    f.look_y = -1;
    f.light = hex(0xFF8030);
    f.light_amount = 0.3f;
    const float bob = std::sin(T * 1.4f) * 0.8f;
    Buffer& lake = *s.scratch;
    lake.px = b.px;
    draw_face(pen, 64, 86 + bob, 14, f);
    // the water line cuts across his neck; his reflection darkens below
    for (int y = 0; y < 128; ++y) {
        const float wy = 64 + (y + 0.5f - 64) / zoom;
        for (int x = 0; x < 128; ++x) {
            const float wx = 64 + (x + 0.5f - 64) / zoom;
            const float wave = std::sin(wx * 0.5f + T * 3) * 0.6f;
            if (wy > 99.5f + wave + bob * 0.3f)
                b.at(x, y) = lake.at(x, y);
        }
    }
    pen.world();
    for (int x = 0; x < 128; x += 2) pen.disc(64 + (x - 64) * 0.5f, 64 + (99.5f - 64) * zoom, 0.6f, hex(0xA0C0E0), 0.4f);
}

// ===================================================================================
// Outro: the world goes into the sun
// ===================================================================================

void ch5_column(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    SunLook look;
    look.flare = 0.5f * hits(T, {235.46f, 237.86f}, 0.7f) + 0.9f * hit(T, 240.84f, 1.0f) + 0.12f * s.beat;
    look.spin = T * 0.25f;
    look.reach = 1.2f;
    const float horizon = 76 + 6 * window(T, 235.4f, 9.0f);
    lake_sky(b, *s.scratch, T, horizon, 64, 30, 24, look);
    const float grow = window(T, 235.46f, 1.6f, Ease::out_cubic);
    const float surge = 1.0f + 0.7f * hit(T, 240.84f, 1.4f);
    const float top = mixf(horizon, 54, grow);
    for (int y = static_cast<int>(top); y < static_cast<int>(horizon) + 3; ++y) {
        const float q = (y - 54.0f) / (horizon - 54.0f);
        const float w = mixf(5.0f, 14.0f, q * q) * surge;
        const float cxp = 64 + std::sin(y * 0.15f - T * 4) * 3 * q;
        for (int x = static_cast<int>(cxp - w - 1); x <= static_cast<int>(cxp + w + 1); ++x) {
            if (!b.inside(x, y))
                continue;
            const float u = (x + 0.5f - cxp) / w;
            if (std::fabs(u) > 1)
                continue;
            const float stripe = 0.5f + 0.5f * std::sin(y * 0.6f + T * 9 + u * 3);
            const RGB c = AudioKit::lerp(hex(0x2A7A90), hex(0xC0F0FF), stripe * (1 - std::fabs(u)) * 0.8f) * surge;
            b.at(x, y) = AudioKit::lerp(b.at(x, y), c, clamp01((1 - std::fabs(u)) * 3));
        }
    }
    Pen pen(b, cam_at(64, 64));
    for (int i = 0; i < 20; ++i) {
        const float ph = fract(i * 0.05f + T * 0.3f);
        const float a = ph * Tau * 3 + i;
        const float y = mixf(horizon, 56, ph);
        pen.disc(64 + std::cos(a) * (12 * (1 - ph) + 4), y, 0.8f, hex(0xC0F0FF), (1 - ph) * grow);
    }
    pen.ellipse(24, horizon + 3, 14, 4, 0, hex(0x2A2028));
    Pose boy;
    boy.x = 24;
    boy.y = horizon + 1;
    boy.s = 1.5f;
    boy.head_tilt = -0.8f;
    boy.arm_r = 0.3f + 1.6f * window(T, 240.84f, 0.8f, Ease::out_back);
    draw_person(pen, boy);
}

void ch5_planet(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    const float z = 1.0f + 0.08f * window(T, 244.4f, 11.0f);
    vgrad(b, 0, 128, hex(0x04020A), hex(0x0A0618));
    for (int y = 0; y < b.h; ++y)
        for (int x = 0; x < b.w; ++x) b.at(x, y) = b.at(x, y) + hex(0x301848) * (std::pow(fbm(x * 0.03f, y * 0.03f + 9), 3.0f) * 0.6f);
    stars(b, T, 70, 0.7f, 31);
    const float pulse = hits(T, {244.51f, 246.87f, 248.91f}, 0.7f);
    const auto P = [&](float x, float y, float& ox, float& oy) {
        ox = 64 + (x - 64) * z;
        oy = 64 + (y - 64) * z;
    };
    float sx, sy, ex, ey;
    P(84, 42, sx, sy);
    const float pull = steps(T, {244.51f, 246.87f, 248.91f, 252.2f}, 0.9f) / 4.0f;
    P(mixf(32, 46, pull), mixf(92, 78, pull), ex, ey);
    const float sr = 17 * z, er = 22 * z * (1.0f - 0.2f * pull);
    SunLook look;
    look.flare = 0.5f * pulse + 0.1f * s.beat;
    look.spin = T * 0.3f;
    draw_black_sun(b, sx, sy, sr, look, T);
    // the earth, lit from the corona's side
    for (int y = 0; y < b.h; ++y)
        for (int x = 0; x < b.w; ++x) {
            const float dx = x + 0.5f - ex, dy = y + 0.5f - ey;
            const float d = AudioKit::len(dx, dy);
            if (d > er + 3)
                continue;
            auto& p = b.at(x, y);
            if (d < er) {
                const float u = dx / er, v = dy / er;
                const float w = std::sqrt(std::max(0.0f, 1 - u * u - v * v));
                const float lon = std::atan2(u, w) + T * 0.1f;
                const float land = fbm(lon * 2.5f + 3, v * 3.0f);
                RGB c = land > 0.55f ? hex(0x3A8A40) : hex(0x1A4A9A);
                const float cloud = fbm(lon * 4 + T * 0.05f, v * 5 + 2);
                c = AudioKit::lerp(c, hex(0xF0F0F0), clamp01((cloud - 0.55f) * 3));
                const float lit = clamp01((u * 0.7f - v * 0.6f + w * 0.4f) * 1.4f + 0.2f);
                p = AudioKit::lerp(p, c * (0.15f + 0.85f * lit), clamp01(er - d + 0.5f));
            }
            p = p + hex(0x60B0FF) * (std::exp(-std::pow((d - er) / 1.5f, 2.0f)) * 0.6f);
        }
    // its atmosphere streams into the sun
    Pen pen(b, cam_at(64, 64));
    const float D = AudioKit::len(ex - sx, ey - sy), A = std::atan2(ey - sy, ex - sx);
    for (int i = 0; i < 160; ++i) {
        const auto ki = static_cast<uint32_t>(i) + 6000;
        const float q = fract(hashf(ki, 1) + T * (0.1f + 0.05f * hashf(ki, 2)));
        const float rad = mixf(D - er * 0.6f, sr + 1.5f, std::pow(q, 0.7f));
        const float ang = A + q * Tau * 0.85f + (hashf(ki, 3) - 0.5f) * 0.5f * (1 - q);
        const float x = sx + std::cos(ang) * rad, y = sy + std::sin(ang) * rad;
        const RGB c = AudioKit::lerp(hex(0x80C0FF), hex(0xFFA040), q);
        pen.disc(x, y, 0.6f + 0.3f * pulse, c, (0.4f + 0.4f * pulse) * std::sin(q * Pi));
    }
}

void draw_record_prop(Pen& pen)
{
    pen.disc(0, 0, 7, hex(0x0A0A0C));
    pen.arc(0, 0, 5, 0, Tau, 0.4f, hex(0x404048));
    pen.disc(0, 0, 2.2f, hex(0xC02828));
}

void draw_clock_prop(Pen& pen, float t)
{
    pen.disc(0, 0, 7, hex(0x5A3A20));
    pen.disc(0, 0, 6, hex(0xF0E6D0));
    pen.line(0, 0, std::cos(t * 4) * 5, std::sin(t * 4) * 5, 0.8f, hex(0x1A1410));
    pen.line(0, 0, std::cos(t * 0.4f) * 3, std::sin(t * 0.4f) * 3, 1.2f, hex(0x1A1410));
}

void ch5_spiral(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    const float pulse = hits(T, {255.62f, 262.34f}, 0.8f);
    for (int y = 0; y < b.h; ++y)
        for (int x = 0; x < b.w; ++x) {
            const float dx = x + 0.5f - 64, dy = y + 0.5f - 64;
            const float r = std::max(1.0f, AudioKit::len(dx, dy));
            const float a = std::atan2(dy, dx);
            const float arm = 0.5f + 0.5f * std::sin(a * 2 + std::log(r) * 6 - T * 2.2f);
            const float fall = std::exp(-(r - 14) / 30.0f);
            RGB c = AudioKit::lerp(hex(0x3A1060), hex(0xFF8030), arm * fall);
            c = c * (std::pow(arm, 2.0f) * fall * (0.8f + 0.4f * pulse) + 0.04f);
            b.at(x, y) = c;
        }
    stars(b, T, 40, 0.4f, 41);
    SunLook look;
    look.flare = 0.6f * pulse + 0.1f * s.beat;
    look.spin = T * 0.4f;
    look.reach = 0.8f;
    draw_black_sun(b, 64, 64, 14, look, T);
    Pen pen(b, cam_at(64, 64));
    // the things of his story spiral in, one more on each line
    static constexpr std::array<float, 7> starts = {255.62f, 256.3f, 257.0f, 262.34f, 263.0f, 263.7f, 264.4f};
    for (int k = 0; k < 7; ++k) {
        const float age = T - starts[static_cast<size_t>(k)];
        if (age < 0)
            continue;
        const float rad = 62 - age * 5.2f;
        if (rad < 12)
            continue;
        const float ang = k * 2.1f + age * (26.0f / rad);
        const float x = 64 + std::cos(ang) * rad, y = 64 + std::sin(ang) * rad * 0.8f;
        const float pop = window(age, 0, 0.5f, Ease::out_back);
        const float scale = pop * clamp01((rad - 12) / 10) * 1.5f;
        const float spin = age * (0.6f + k * 0.15f);
        pen.local(x, y, spin, scale);
        switch (k) {
            case 0: {
                pen.local(x, y + 8 * scale, spin, scale);
                draw_house(pen, 14, 11, house_look(3, 0.8f, 0.9f), 3);
                break;
            }
            case 1:
                pen.local(x, y + 10 * scale, spin, scale);
                draw_tree(pen, 20, hex(0x3A7A30), hex(0x4A3020), 5);
                break;
            case 2:
                draw_mask_prop(pen, 0, 0, 7, 0);
                break;
            case 3:
                draw_record_prop(pen);
                break;
            case 4: {
                const auto path = [&](float d, float& px, float& py) {
                    const float a = d / 6.0f;
                    px = std::cos(a) * 6;
                    py = std::sin(a) * 6;
                };
                draw_snake(pen, path, 32, 3.5f, 0, hex(0x2E7A2A), hex(0xD8C040));
                break;
            }
            case 5:
                draw_clock_prop(pen, T);
                break;
            default: {
                Pose p;
                p.mask = 1;
                p.coat = kNeighbourCoats[1];
                pen.world();
                p.x = x;
                p.y = y + 12 * scale;
                p.s = scale;
                p.angle = spin;
                draw_person(pen, p);
                break;
            }
        }
        pen.world();
    }
}

void ch5_drift(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    vgrad(b, 0, 128, hex(0x0A0410), hex(0x2A0A1A));
    stars(b, T, 40, 0.5f, 51);
    SunLook look;
    look.flare = 0.7f * hits(T, {268.94f, 275.61f}, 0.9f) + 0.12f * s.beat;
    look.spin = T * 0.2f;
    look.reach = 1.3f;
    draw_black_sun(b, 64, 40, 34, look, T);
    Pen pen(b, cam_at(64, 64));
    for (int i = 0; i < 30; ++i) {
        const auto ki = static_cast<uint32_t>(i) + 7000;
        const float q = fract(hashf(ki, 1) + T * 0.08f);
        const float a = hashf(ki, 2) * Tau;
        const float r = mixf(90, 36, q);
        pen.disc(64 + std::cos(a) * r, 40 + std::sin(a) * r, 0.6f, hex(0xFFC080), std::sin(q * Pi) * 0.7f);
    }
    const float q = 0.5f * window(T, 268.94f, 5.5f, Ease::in_out_cubic) + 0.5f * window(T, 275.61f, 6.0f, Ease::in_out_cubic);
    Pose boy;
    boy.x = 64 + std::sin(T * 0.6f) * 3;
    boy.y = mixf(150, 100, q) + std::sin(T * 1.3f) * 1.5f;
    boy.s = mixf(2.6f, 1.3f, q);
    boy.arm_l = boy.arm_r = 1.9f + std::sin(T * 0.9f) * 0.1f;
    boy.angle = std::sin(T * 0.5f) * 0.06f;
    Pose rim = boy;
    rim.silhouette = true;
    rim.y -= 0.6f;
    rim.s *= 1.06f;
    rim.sil = hex(0xFFB050);
    draw_person(pen, rim);
    // on the second line he lets the raincoat go: only his dark shape drifts on
    const float shed = T - 275.61f;
    if (shed < 0) {
        boy.coat = C::coat * 0.7f;
        boy.coat_dark = C::coat_dark * 0.7f;
        boy.head_tilt = -0.6f;
        draw_person(pen, boy);
    }
    else {
        boy.silhouette = true;
        boy.sil = hex(0x050208);
        draw_person(pen, boy);
        const float cxp = boy.x + shed * 9, cyp = boy.y - 12 * boy.s + shed * shed * 5 + shed * 6;
        pen.local(cxp, cyp, shed * 1.6f, boy.s * (1.0f + shed * 0.1f));
        const float xs[4] = {-3.0f, 3.0f, 4.6f, -4.2f}, ys[4] = {-4.5f, -4.0f, 5.0f, 4.6f};
        pen.poly(xs, ys, 4, C::coat, clamp01(1.0f - shed / 6.0f));
        pen.line(-3.0f, -4.0f, -6.0f, 1.0f, 2.0f, C::coat, clamp01(1.0f - shed / 6.0f));
        pen.line(3.0f, -4.0f, 6.0f, 2.0f, 2.0f, C::coat, clamp01(1.0f - shed / 6.0f));
        pen.world();
    }
}

void ch5_merge(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    const float settle = window(T, 284.2f, 4.0f, Ease::in_out_cubic);
    const float cx = 64, cy = mixf(26, 64, settle), r = mixf(46, 22, settle);
    vgrad(b, 0, 128, hex(0x0A0410), hex(0x1A0814));
    stars(b, T, 40, 0.5f * settle, 61);
    const float touch = hit(T, 282.9f, 1.4f, 0.1f);
    SunLook look;
    look.flare = 1.4f * touch + 0.1f * s.beat;
    look.rim = 1.0f + 2.5f * touch;
    look.spin = T * 0.2f;
    look.reach = mixf(1.3f, 1.0f, settle);
    draw_black_sun(b, cx, cy, r, look, T);
    Pen pen(b, cam_at(64, 64));
    // he rises into the rim and becomes light
    const float rise = window(T, 282.0f, 0.95f, Ease::in_out_cubic);
    const float gone = window(T, 282.85f, 0.4f);
    Pose boy;
    boy.x = 64;
    boy.y = mixf(120, 26 + 46 + 22, rise);
    boy.s = 1.3f;
    boy.arm_l = boy.arm_r = 1.9f;
    boy.silhouette = true;
    boy.sil = hex(0x050208);
    boy.alpha = 1.0f - gone;
    if (boy.alpha > 0.01f)
        draw_person(pen, boy);
    pen.world();
    const float age = T - 282.85f;
    if (age > 0 && age < 3.5f)
        for (int i = 0; i < 40; ++i) {
            const auto ki = static_cast<uint32_t>(i) + 8000;
            const float a = -Pi * 0.5f + (hashf(ki, 1) - 0.5f) * 2.4f * std::min(1.0f, age);
            const float rr = r + 2 + hashf(ki, 2) * 3;
            const float px = cx + std::cos(a) * rr, py = cy + std::sin(a) * rr;
            pen.disc(px, py, 0.8f, hex(0xFFF0C0), (1 - age / 3.5f));
        }
}

void outro_eye(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    static const Keyframes look_x{{289.2f, 0.0f}, {290.8f, -0.55f}, {292.6f, 0.5f}, {294.4f, 0.0f}};
    Eye e;
    e.iris = hex(0x4E7A5A);
    e.open = 1.0f - window(T, 295.43f, 3.6f, Ease::in_out_cubic);
    e.look_x = look_x.at(T);
    e.look_y = -0.1f * window(T, 290, 2);
    e.pupil = mixf(0.47f, 0.36f, window(T, 288.7f, 3.0f));
    e.reflect = 1.0f - 0.5f * window(T, 296.0f, 4.0f);
    const float W = zoom_lerp(104, 54, window(T, 288.7f, 3.2f, Ease::in_out_cubic));
    draw_eye(b, 64, 64, W, e, T);
    // a tear runs from the corner
    Pen pen(b, cam_at(64, 64));
    const float td = T - 293.2f;
    if (td > 0) {
        const float y = 64 + W * 0.3f + td * td * 6;
        pen.ellipse(64 - W * 0.85f, y, 1.6f, 2.2f, 0, hex(0xC0E0F0), clamp01(1.5f - td * 0.2f));
    }
    // the warm wash of the sun fades with the closing lid
    for (auto& p : b.px) p = p * (1.0f - 0.35f * window(T, 297.5f, 3.5f));
}

void outro_collapse(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    // behind his closed eye the black sun burns on, pulsing with the last
    // repeats, and shrinks to a point; it implodes as the band stops (~313)
    const float shrink = window(T, 300.8f, 12.2f, Ease::in_cubic);
    const float r = mixf(26, 0.8f, shrink);
    const float in = window(T, 300.6f, 1.4f);
    for (int y = 0; y < b.h; ++y)
        for (int x = 0; x < b.w; ++x) {
            const float dx = x + 0.5f - 64, dy = y + 0.5f - 64;
            const float rr = std::max(1.0f, AudioKit::len(dx, dy));
            const float arm = 0.5f + 0.5f * std::sin(std::atan2(dy, dx) * 3 + std::log(rr) * 7 - T * (3.0f + 6.0f * shrink));
            b.at(x, y) = hex(0x6A1A40) * (std::pow(arm, 3.0f) * std::exp(-rr / 40.0f) * in);
        }
    SunLook look;
    look.heat = in;
    look.flare = 0.6f * s.beat + 0.4f * s.kick + 0.8f * shrink;
    look.spin = T * (0.3f + shrink);
    look.reach = 1.0f + shrink * 2.0f;
    draw_black_sun(b, 64, 64, r, look, T);
    Pen pen(b, cam_at(64, 64));
    // a shock ring on every beat
    const auto beat = static_cast<int>(std::floor((T - 235.3f) / (60.0f / 107.4f)));
    for (int k = 0; k < 4; ++k) {
        const float t0 = 235.3f + (beat - k) * (60.0f / 107.4f);
        const float age = T - t0;
        if (age < 0 || t0 < 300.8f)
            continue;
        pen.arc(64, 64, r + 2 + age * 70, 0, Tau, 1.6f, hex(0xFFA050), clamp01(1.0f - age / 1.6f) * 0.7f * in, true);
    }
}

void outro_dawn(const Ctx& s, Buffer& b)
{
    const float T = s.T;
    const float horizon = 80;
    const float rise = 0.3f + 0.7f * window(T, 312.9f, 3.5f, Ease::smooth);
    vgrad(b, 0, horizon, AudioKit::lerp(hex(0x101828), hex(0x5A7AA8), rise), AudioKit::lerp(hex(0x3A2A3A), hex(0xF8C8A0), rise));
    Pen pen(b, cam_at(64, 64));
    const float sy = horizon + 6 - rise * 18;
    pen.glow(64, sy, 16, hex(0xFFD8A0), 0.5f * rise);
    pen.disc(64, sy, 8, hex(0xFFF0C8));
    for (int y = static_cast<int>(horizon); y < 128; ++y)
        for (int x = 0; x < 128; ++x) {
            const float d = y - horizon;
            RGB c = AudioKit::lerp(hex(0x0A1020), hex(0x4A5A78), rise) * (1.0f - d / 120.0f);
            const float streak = std::exp(-std::pow((x - 64 + std::sin(y * 0.8f + T * 2) * 1.5f) / (3 + d * 0.15f), 2.0f));
            c = c + hex(0xFFD0A0) * (streak * rise * 0.6f * (0.6f + 0.4f * std::sin(y * 1.3f + T * 3)));
            b.at(x, y) = c;
        }
    pen.rect(0, horizon - 1, 128, 1, hex(0x2A2030), 0.5f);
    const float f = (0.45f + 0.55f * window(T, 312.9f, 1.2f)) * (1.0f - window(T, 315.8f, 2.4f, Ease::in_out_cubic));
    fade(b, f);
}

// ===================================================================================
// The edit
// ===================================================================================

enum class Auth { None, ZoomCross, Slide, Glare, Desat, Fly };

using Painter = void (*)(const Ctx&, Buffer&);

struct ShotDef {
    float start;
    std::string_view id;
    Transition in;
    float in_len;
    Painter paint;
    Auth auth = Auth::None;
    float p0 = 0, p1 = 0;                     ///< ZoomCross: zoom of the outgoing, start zoom of the incoming; Slide: dx, dy
    float fx = 64.0f, fy = 64.0f, fr = 6.0f;  ///< focus (ZoomThrough, ZoomCross)
};

using T_ = Transition;

const std::array<ShotDef, 47> kShots = {{
    {0.0f, "intro_sky", T_::Cut, 0, intro_sky},
    {8.0f, "intro_bedroom", T_::Authored, 1.6f, intro_bedroom, Auth::Fly, 0, 0, 64, 64, 7},
    {15.0f, "eye", T_::Authored, 0.6f, eye_open, Auth::ZoomCross, 1.8f, 1.0f, 64, 64},
    {20.0f, "masks", T_::Authored, 1.2f, masks, Auth::Fly, 0, 0, 64, 66, 16},
    {24.2f, "hide", T_::Authored, 0.35f, hide, Auth::ZoomCross, 3.0f, 1.3f, 64, 64},
    {26.4f, "snake", T_::Authored, 0.7f, snake, Auth::Slide, 0, 128},
    {29.1f, "sun_disgrace", T_::Authored, 0.7f, sun_disgrace, Auth::Slide, 0, -128},
    {33.6f, "heat", T_::Authored, 0.6f, heat, Auth::Glare},
    {38.4f, "dead_sky", T_::Authored, 0.9f, dead_sky, Auth::Desat},
    {42.4f, "call", T_::Morph, 1.0f, call},
    {47.1f, "scream", T_::Crossfade, 0.5f, scream},
    {53.6f, "ch1_street", T_::Authored, 0.8f, ch1_street, Auth::ZoomCross, 1.6f, 1.0f, 64, 64},
    {62.9f, "ch1_reach", T_::Authored, 0.8f, ch1_reach, Auth::ZoomCross, 2.5f, 1.0f, 64, 100},
    {73.6f, "stutter", T_::Glitch, 0.7f, stutter},
    {77.0f, "cold", T_::Cut, 0, cold},
    {79.4f, "wind", T_::WipeLeft, 0.6f, wind},
    {83.5f, "clock", T_::Authored, 0.7f, clock_shot, Auth::ZoomCross, 1.6f, 1.25f, 64, 96},
    {88.1f, "long_snake", T_::Cut, 0, long_snake},
    {92.9f, "shoes", T_::Cut, 0, shoes},
    {95.3f, "sleepwalk", T_::Authored, 0.7f, sleepwalk, Auth::Slide, 0, -128},
    {97.8f, "pray", T_::Iris, 0.8f, pray},
    {101.8f, "heaven", T_::LumaKey, 0.8f, heaven},
    {104.1f, "hell", T_::Cut, 0, hell},
    {106.3f, "record", T_::Crossfade, 0.6f, record},
    {112.9f, "ch2_roof", T_::Crossfade, 1.0f, ch2_roof},
    {122.2f, "ch2_unmask", T_::Authored, 0.4f, ch2_unmask, Auth::ZoomCross, 2.5f, 1.3f, 40, 76},
    {131.6f, "ch3_town", T_::Authored, 0.9f, ch3_town, Auth::ZoomCross, 3.0f, 1.5f, 64, 4},
    {140.3f, "ch3_neighbours", T_::Authored, 0.4f, neighbours_up, Auth::ZoomCross, 2.2f, 1.3f, 64, 100},
    {144.9f, "lift_trees", T_::Authored, 0.8f, lift_trees, Auth::ZoomCross, 1.6f, 1.2f, 64, 20},
    {151.5f, "lift_cars", T_::Morph, 1.0f, lift_cars},
    {158.2f, "lift_houses", T_::LumaKey, 0.8f, lift_houses},
    {164.9f, "boy_rises", T_::Crossfade, 0.8f, boy_rises},
    {173.2f, "solo_tunnel", T_::Authored, 1.6f, solo_tunnel, Auth::Fly, 0, 0, 64, 46, 26},
    {184.2f, "solo_kaleido", T_::Cut, 0, solo_kaleido},
    {195.2f, "solo_fall", T_::Authored, 1.0f, solo_fall, Auth::ZoomCross, 0.3f, 1.0f, 64, 64},
    {206.1f, "underwater", T_::Flash, 0.5f, underwater},
    {211.1f, "disappear", T_::Cut, 0, disappear},
    {217.2f, "ch4_under", T_::Crossfade, 0.8f, ch4_under},
    {226.3f, "ch4_surface", T_::Authored, 0.9f, ch4_surface, Auth::ZoomCross, 1.8f, 1.3f, 64, 44},
    {235.4f, "ch5_column", T_::Authored, 1.0f, ch5_column, Auth::ZoomCross, 1.4f, 1.2f, 64, 30},
    {244.4f, "ch5_planet", T_::Authored, 1.2f, ch5_planet, Auth::ZoomCross, 0.25f, 1.0f, 64, 50},
    {255.5f, "ch5_spiral", T_::Crossfade, 1.0f, ch5_spiral},
    {268.8f, "ch5_drift", T_::Authored, 1.0f, ch5_drift, Auth::ZoomCross, 1.6f, 1.0f, 64, 64},
    {282.0f, "ch5_merge", T_::LumaKey, 0.8f, ch5_merge},
    {288.7f, "outro_eye", T_::Crossfade, 1.2f, outro_eye},
    {300.4f, "outro_collapse", T_::Crossfade, 1.2f, outro_collapse},
    {312.9f, "outro_dawn", T_::Crossfade, 0.6f, outro_dawn},
}};

const ShotDef* find_shot(std::string_view id)
{
    for (const auto& d : kShots)
        if (d.id == id)
            return &d;
    return nullptr;
}

ShotList song_shots()
{
    std::vector<Shot> shots;
    shots.reserve(kShots.size());
    for (const auto& d : kShots) {
        Shot sh;
        sh.start = d.start;
        sh.id = d.id;
        sh.in = d.in;
        sh.in_length = d.in_len;
        sh.focus_x = d.fx;
        sh.focus_y = d.fy;
        sh.focus_r = d.fr;
        shots.push_back(sh);
    }
    return ShotList(kDuration, std::move(shots));
}

// ---- authored transitions -------------------------------------------------------

/// The camera keeps pushing: the outgoing shot zooms (exponentially) about the
/// focus while the incoming one settles from `zin` to 1 and dissolves in.
void zoom_cross(Buffer& out, const Buffer& from, const Buffer& to, float fx, float fy, float Z, float zin, float p)
{
    const float e = Ease::in_out_cubic(p);
    const float z = std::pow(Z, e), zi = std::pow(zin, 1.0f - e);
    const float m = Ease::smooth((p - 0.2f) / 0.6f);
    for (int y = 0; y < out.h; ++y)
        for (int x = 0; x < out.w; ++x) {
            const RGB a = sample(from, fx + (x + 0.5f - fx) / z, fy + (y + 0.5f - fy) / z, true);
            const RGB b = sample(to, 64 + (x + 0.5f - 64) / zi, 64 + (y + 0.5f - 64) / zi);
            out.at(x, y) = AudioKit::lerp(a, b, m);
        }
}

/// Camera pan: the incoming shot sits next to the outgoing one at (dx, dy)
/// and the view slides over with a little motion blur.
void slide(Buffer& out, const Buffer& from, const Buffer& to, float dx, float dy, float p)
{
    const float e = Ease::in_out_cubic(p);
    const float speed = std::sin(p * Pi);
    const float len = AudioKit::len(dx, dy);
    const float ux = len > 0 ? dx / len : 0, uy = len > 0 ? dy / len : 0;
    for (int y = 0; y < out.h; ++y)
        for (int x = 0; x < out.w; ++x) {
            RGB acc{0, 0, 0};
            for (int k = 0; k < 4; ++k) {
                const float blur = (k - 1.5f) * speed * 2.5f;
                // view position in the combined strip: from at 0, to at (dx, dy)
                const float vx = x + 0.5f + dx * e + ux * blur, vy = y + 0.5f + dy * e + uy * blur;
                const float tx = vx - dx, ty = vy - dy;
                const bool in_to = tx >= 0 && ty >= 0 && tx < to.w && ty < to.h;
                acc = acc + (in_to ? sample(to, tx, ty) : sample(from, vx, vy)) * 0.25f;
            }
            out.at(x, y) = acc;
        }
}

/// Fly into the opening (fx, fy, fr) of the outgoing shot and come out in the
/// incoming one: the kit's ZoomThrough path, sampled smoothly.
void fly_through(Buffer& out, const Buffer& from, const Buffer& to, float fx, float fy, float fr, float p)
{
    const int w = out.w, h = out.h;
    fr = std::max(1.0f, fr);
    const float e = Ease::in_out_cubic(p);
    const float reach = AudioKit::len(std::max(fx, w - fx), std::max(fy, h - fy)) + 2.0f;
    const float z = std::pow(reach * 1.6f / fr, e);
    const float cx = fx + (w * 0.5f - fx) * e, cy = fy + (h * 0.5f - fy) * e;
    const float scale = std::min(1.0f, fr * z / (w * 0.5f));
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
            const float sx = fx + dx / z, sy = fy + dy / z;
            const float d = AudioKit::len(sx - fx, sy - fy);
            const float inside = clamp01((fr - d) * z * 0.6f + 0.5f);
            const RGB a = sample(from, sx, sy);
            const RGB c = sample(to, w * 0.5f + dx / scale, h * 0.5f + dy / scale);
            out.at(x, y) = AudioKit::lerp(a, c, std::max(inside, Ease::smooth((p - 0.85f) / 0.15f)));
        }
}

void glare(Buffer& out, const Buffer& from, const Buffer& to, float p)
{
    const RGB white = hex(0xFFF4D8);
    for (size_t i = 0; i < out.px.size(); ++i) {
        if (p < 0.45f) {
            const float k = Ease::in_quad(p / 0.45f);
            out.px[i] = AudioKit::lerp(from.px[i] + from.px[i] * k, white, k);
        }
        else {
            const float k = Ease::out_cubic((p - 0.45f) / 0.55f);
            out.px[i] = AudioKit::lerp(white, to.px[i], k);
        }
    }
}

void desaturate_into(Buffer& out, const Buffer& from, const Buffer& to, float p)
{
    const float d = Ease::smooth(p / 0.6f), m = Ease::smooth((p - 0.35f) / 0.65f);
    for (size_t i = 0; i < out.px.size(); ++i) out.px[i] = AudioKit::lerp(desat(from.px[i], d), to.px[i], m);
}

}  // namespace

BlackHoleSunOpusScene::BlackHoleSunOpusScene() : SongScene(song_info(), song_storyboard(), song_shots()) {}

void BlackHoleSunOpusScene::initialize(int width, int height)
{
    SongScene::initialize(width, height);
    scratch_.resize(width, height);
}

void BlackHoleSunOpusScene::paint_shot(const SongFrame& frame, std::string_view shot, float local, float length, AudioKit::Buffer& target)
{
    if (scratch_.w != target.w || scratch_.h != target.h)
        scratch_.resize(target.w, target.h);
    const ShotDef* d = find_shot(shot);
    if (!d) {
        target.fill({0, 0, 0});
        return;
    }
    Ctx c;
    c.T = d->start + local;
    c.local = local;
    c.len = length;
    c.beat = std::exp(-storyboard().beat_at(c.T).phase * 5.0f);
    c.kick = frame.kick;
    c.scratch = &scratch_;
    d->paint(c, target);
}

void BlackHoleSunOpusScene::paint_transition(const SongFrame& frame, const ShotList::State& state, const AudioKit::Buffer& from,
                                             const AudioKit::Buffer& to, AudioKit::Buffer& out)
{
    const ShotDef* d = find_shot(state.shot->id);
    if (!d || d->auth == Auth::None || state.shot->in != Transition::Authored) {
        SongScene::paint_transition(frame, state, from, to, out);
        return;
    }
    const float p = state.transition;
    switch (d->auth) {
        case Auth::ZoomCross:
            zoom_cross(out, from, to, d->fx, d->fy, d->p0, d->p1, p);
            break;
        case Auth::Slide:
            slide(out, from, to, d->p0, d->p1, p);
            break;
        case Auth::Glare:
            glare(out, from, to, p);
            break;
        case Auth::Desat:
            desaturate_into(out, from, to, p);
            break;
        case Auth::Fly:
            fly_through(out, from, to, d->fx, d->fy, d->fr, p);
            break;
        case Auth::None:
            break;
    }
}

void BlackHoleSunOpusScene::describe(Scenes::SceneDescriptor& d) const
{
    d.family = "song";
    d.intensity = 0.7f;
    d.motion = 0.75f;
    d.performance_cost = 0.7f;
}

}  // namespace SongScenes
