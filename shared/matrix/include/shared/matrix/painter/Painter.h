#pragma once
// Painterly building blocks for scenery backdrops, in the style of the rainy
// street (`rain`): textured walls and roofs, trees made of leaf clumps, lit
// edges, haze with distance and warm light that falls on what is near it.
//
// Everything is painted in a fixed 128x128 design space with whole pixels, so
// brick joints and window bars stay crisp. A scene calls use_art_canvas() (see
// HobbyScene.h and AmbientMusicScene.h) and present() scales the picture to the panel.
#include <shared/matrix/environment/look.h>
#include <shared/matrix/environment/paint.h>

#include <array>
#include <vector>

#include "Draw.h"

namespace Painting {

inline Rgb tinted(Rgb a, Rgb b)
{
    return {a.r * b.r, a.g * b.g, a.b * b.b};
}

// Noise per whole pixel, 0..1.
inline float grain(int x, int y, uint32_t seed = 0)
{
    return hash01(static_cast<uint32_t>(x + 4096) * 73856093U ^ static_cast<uint32_t>(y + 4096) * 19349663U ^ seed * 83492791U);
}
// Smooth value noise, 0..1, one cell per unit.
inline float soft_noise(float x, float y, uint32_t seed = 0)
{
    const int ix = static_cast<int>(std::floor(x)), iy = static_cast<int>(std::floor(y));
    const float fx = x - ix, fy = y - iy;
    const float ux = fx * fx * (3 - 2 * fx), uy = fy * fy * (3 - 2 * fy);
    const float a = grain(ix, iy, seed), b = grain(ix + 1, iy, seed), c = grain(ix, iy + 1, seed), d = grain(ix + 1, iy + 1, seed);
    return (a + (b - a) * ux) + ((c + (d - c) * ux) - (a + (b - a) * ux)) * uy;
}

// Neutral daylight for painting plain surface colours: a scene that lights its
// picture itself (a fire, a desk lamp) multiplies them afterwards. Season and
// lying snow stay as they are.
inline Environment::Look studio(Environment::Look l)
{
    l.daylight = 1.0f;
    l.twilight = l.night = l.moon_light = l.lights = l.overcast = l.fog = l.storm = l.flash = 0.0f;
    l.ambient = {1.0f, 1.0f, 1.0f};
    return l;
}
// True when the look moved enough that a cached picture must be painted again
// (every frame during a cross-fade, otherwise rarely). Updates `key`.
inline bool look_changed(const Environment::Look& L, std::array<float, 13>& key)
{
    const std::array<float, 13> now{L.sun_elevation * 0.5f, L.sun_x * 40.0f,  L.overcast * 20.0f, L.fog * 20.0f,
                                    L.snow_cover * 20.0f,   L.winter * 20.0f, L.autumn * 20.0f,   L.spring * 20.0f,
                                    L.clouds * 10.0f,       L.storm * 20.0f,  L.rain * 10.0f,     L.moon_phase * 30.0f,
                                    L.wetness * 20.0f};
    bool changed = false;
    for (size_t i = 0; i < now.size(); ++i) changed |= std::fabs(now[i] - key[i]) > 0.5f;
    if (changed)
        key = now;
    return changed;
}

enum class Texture { Plaster, Brick, Stone, Planks };

class Painter {
public:
    Canvas& cv;
    const Environment::Look& look;
    float side;          // where the light comes from: -1 left, 1 right
    float depth = 0.0f;  // 0 foreground .. 1 horizon, for lit()
    Rgb fill{};          // light of the place itself (a lit square at night)

    Painter(Canvas& canvas, const Environment::Look& l) : cv(canvas), look(l), side(l.sun_x < 0.5f ? -1.0f : 1.0f) {}

    // Direct sun, 0..1: how hard edges and shadows are.
    [[nodiscard]] float sun() const { return look.daylight * (1.0f - look.overcast) * (1.0f - 0.7f * look.fog); }
    // Lamps and windows, 0..1: people switch them on while the sky still glows.
    [[nodiscard]] float lamps() const { return std::min(1.0f, look.lamp() * 1.6f); }
    // An albedo under the current light. Things in the foreground keep the
    // cool fill light of Look::subject(), so a night picture stays readable.
    [[nodiscard]] Rgb lit(Rgb albedo) const
    {
        const Environment::Rgb a{albedo.r, albedo.g, albedo.b};
        const auto away = look.lit(a, depth);
        const auto close = look.subject(a);
        const float t = std::clamp(depth * 3.0f, 0.0f, 1.0f);
        return {close.r + (away.r - close.r) * t + albedo.r * fill.r, close.g + (away.g - close.g) * t + albedo.g * fill.g,
                close.b + (away.b - close.b) * t + albedo.b * fill.b};
    }
    [[nodiscard]] Rgb snowy(Rgb albedo, float exposure) const
    {
        const auto c = look.ground({albedo.r, albedo.g, albedo.b}, exposure);
        return {c.r, c.g, c.b};
    }
    [[nodiscard]] Rgb leaves(Rgb summer, float strength = 1.0f) const
    {
        const auto c = look.foliage({summer.r, summer.g, summer.b}, strength);
        return {c.r, c.g, c.b};
    }
    [[nodiscard]] Rgb grass(Rgb summer) const
    {
        const auto c = look.grass({summer.r, summer.g, summer.b});
        return {c.r, c.g, c.b};
    }

    void dot(int x, int y, Rgb albedo) { cv.set(x, y, lit(albedo)); }
    void dot(int x, int y, Rgb albedo, float alpha) { cv.blend(x, y, lit(albedo), alpha); }
    void box(int x0, int y0, int x1, int y1, Rgb albedo)
    {
        const Rgb c = lit(albedo);
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) cv.set(x, y, c);
    }
    // A light of its own: haze only softens it.
    void lamp(int x, int y, Rgb color, float amount)
    {
        const Rgb haze{look.haze.r, look.haze.g, look.haze.b};
        cv.blend(x, y, mix(color, haze, std::clamp(depth * 0.3f + look.fog * depth * 0.5f, 0.0f, 0.7f)), amount);
    }
    // Warm light falling on what is already painted: brightens the surface in
    // its own colour and adds a little haze around the source.
    void shine(float cx, float cy, float rx, float ry, Rgb color, float strength)
    {
        if (strength <= 0.0f)
            return;
        for (int y = std::max(0, static_cast<int>(cy - ry)); y <= std::min(cv.h - 1, static_cast<int>(cy + ry)); ++y)
            for (int x = std::max(0, static_cast<int>(cx - rx)); x <= std::min(cv.w - 1, static_cast<int>(cx + rx)); ++x) {
                const float u = (x + 0.5f - cx) / rx, v = (y + 0.5f - cy) / ry;
                const float d = std::sqrt(u * u + v * v);
                if (d >= 1.0f)
                    continue;
                const float a = strength * (1 - d) * (1 - d);
                float* p = cv.at(x, y);
                p[0] = std::min(1.0f, p[0] + a * color.r * (2.3f * p[0] + 0.16f) * (1.0f - 0.62f * p[0]));
                p[1] = std::min(1.0f, p[1] + a * color.g * (2.3f * p[1] + 0.16f) * (1.0f - 0.62f * p[1]));
                p[2] = std::min(1.0f, p[2] + a * color.b * (2.3f * p[2] + 0.16f) * (1.0f - 0.62f * p[2]));
            }
    }

    // Texture factor of a wall pixel: courses, joints and worn patches.
    static float texture(Texture kind, int x, int y, uint32_t seed)
    {
        const float worn = 0.90f + 0.20f * soft_noise(x * 0.16f, y * 0.16f, seed + 5);
        switch (kind) {
            case Texture::Brick: {
                const int row = y >= 0 ? y / 3 : 0;
                const int shift = row % 2 ? 2 : 0;
                if (y % 3 == 2 || (x + shift) % 5 == 4)
                    return worn * 0.76f;
                return worn * (0.90f + 0.22f * grain((x + shift) / 5, row, seed));
            }
            case Texture::Stone: {
                const int row = y / 4;
                const int offset = static_cast<int>(6 * grain(row, 7, seed));
                const int width = 5 + static_cast<int>(3 * grain(row, 3, seed));
                const int stone = (x + offset) / width;
                if (y % 4 == 3 || (x + offset) % width == width - 1)
                    return worn * 0.66f;
                const float top = y % 4 == 0 ? 1.10f : 1.0f;
                return worn * top * (0.80f + 0.32f * grain(stone, row, seed));
            }
            case Texture::Planks:
                return worn * (x % 3 == 2 ? 0.62f : 0.88f + 0.20f * grain(x / 3, 1, seed) + 0.06f * grain(x, y / 3, seed));
            case Texture::Plaster:
            default:
                return worn * (0.95f + 0.09f * grain(x, y, seed));
        }
    }
    // A wall in inclusive pixel bounds: textured, darker below the eaves, with
    // a bright edge towards the light and a dark one away from it.
    void wall(int x0, int y0, int x1, int y1, Rgb albedo, Texture kind, uint32_t seed = 1)
    {
        const float hard = 0.10f + 0.22f * sun();
        for (int y = y0; y <= y1; ++y) {
            const float below = std::min(1.0f, 0.62f + 0.13f * (y - y0));
            const float foot = y1 - y < 3 ? 0.88f + 0.04f * (y1 - y) : 1.0f;
            for (int x = x0; x <= x1; ++x) {
                float f = texture(kind, x, y, seed) * below * foot;
                const float across = side * ((x - x0) / std::max(1.0f, static_cast<float>(x1 - x0)) - 0.5f);
                f *= 1.0f + 0.30f * hard * across * 2.0f;
                if (x == (side < 0 ? x0 : x1))
                    f *= 1.0f + hard;
                if (x == (side < 0 ? x1 : x0))
                    f *= 0.72f;
                dot(x, y, scale(albedo, f));
            }
        }
    }
    // A pitched roof seen from the front: rows y0 (ridge x0..x1) to y1 (eaves
    // e0..e1). Tiles catch the light one by one; the ridge and the edges shine.
    void roof(int y0, int x0, int x1, int y1, int e0, int e1, Rgb albedo, bool thatch, uint32_t seed = 2)
    {
        for (int y = y0; y <= y1; ++y) {
            const float t = static_cast<float>(y - y0) / std::max(1, y1 - y0);
            const float bow = thatch ? 1.5f * std::sin(t * kPi) : 0.0f;
            const int a = static_cast<int>(std::lround(x0 + (e0 - x0) * t + bow));
            const int b = static_cast<int>(std::lround(x1 + (e1 - x1) * t - bow));
            for (int x = a; x <= b; ++x) {
                float f;
                if (thatch) {
                    f = 0.72f + 0.42f * grain(x, y / 4, seed) * (0.6f + 0.4f * grain(x, y, seed));
                    f *= 0.92f + 0.16f * soft_noise(x * 0.2f, y * 0.35f, seed);
                    if ((y - y0) == 5 + ((x / 3) % 2))
                        f *= 0.62f;  // the trimmed ridge
                }
                else {
                    const int row = (y - y0) / 3, shift = row % 2 ? 2 : 0;
                    const float tile = 0.80f + 0.34f * grain((x + shift + 64) / 4, row, seed);
                    const int part = (y - y0) % 3;
                    f = tile * (part == 0 ? 1.14f : part == 1 ? 1.0f : 0.70f);
                    if ((x + shift + 64) % 4 == 3)
                        f *= 0.84f;
                    f *= 0.90f + 0.20f * soft_noise(x * 0.15f, y * 0.2f, seed);
                }
                f *= 1.12f - 0.30f * t;
                if (y == y0)
                    f *= 1.35f;
                if (x == (side < 0 ? a : b))
                    f *= 1.15f + 0.35f * sun();
                if (x == (side < 0 ? b : a))
                    f *= 0.75f;
                const float lies = look.snow_cover * (0.80f + 0.30f * soft_noise(x * 0.3f, y * 0.4f, seed + 9) - 0.20f * t);
                dot(x, y, mix(scale(albedo, f), scale({0.90f, 0.93f, 0.99f}, 0.86f + 0.14f * grain(x, y, seed)), lies));
            }
        }
    }
    // Snow along a horizontal edge, uneven, with a few icicles.
    void snow_ledge(int x0, int x1, int y, bool icicles = false)
    {
        if (look.snow_cover < 0.05f)
            return;
        const Rgb snow{0.95f, 0.97f, 1.0f};
        for (int x = x0; x <= x1; ++x) {
            dot(x, y, snow, look.snow_cover);
            if (soft_noise(x * 0.4f, static_cast<float>(y), 3) > 0.45f)
                dot(x, y - 1, snow, look.snow_cover * 0.9f);
            if (icicles && grain(x, y, 11) > 0.72f)
                for (int j = 1; j <= 1 + static_cast<int>(3 * grain(x, y, 12)); ++j)
                    dot(x, y + j, {0.82f, 0.90f, 1.0f}, look.snow_cover * 0.7f);
        }
    }

    // A window of w x h panes inside a frame: warm behind curtains once the
    // lamps are on, a dark mirror of the sky by day. `on` 0..1 is this room.
    void window(int x, int y, int w, int h, Rgb frame, Rgb light = {1.0f, 0.74f, 0.38f}, float on = 1.0f, bool bars = true)
    {
        box(x - 1, y - 1, x + w, y + h, frame);
        const float glow = lamps() * on;
        for (int j = 0; j < h; ++j)
            for (int i = 0; i < w; ++i) {
                const bool bar = bars && (i == w / 2 || j == h / 3);
                const float sheen = (i + j) % 7 < 2 ? 0.16f : 0.0f;  // a slanted reflection
                const auto sky = look.sky(0.35f + 0.4f * j / h);
                Rgb glass = mix({0.07f, 0.09f, 0.14f}, {sky.r, sky.g, sky.b}, 0.22f + sheen);
                if (bar) {
                    cv.set(x + i, y + j, mix(lit(scale(frame, 0.8f)), scale(light, 0.42f), glow));
                    continue;
                }
                cv.set(x + i, y + j, glass);
                const bool curtain = i == 0 || i == w - 1 || (j == 0 && w > 4);
                const float fall = 1.0f - 0.18f * j / h;
                lamp(x + i, y + j, scale(light, (curtain ? 0.70f : 1.0f) * fall * (0.94f + 0.10f * grain(x + i, y + j))), glow);
            }
        box(x - 1, y + h, x + w, y + h, scale(frame, 1.25f));
        snow_ledge(x - 1, x + w, y + h);
    }

    // Leaves as many small clumps, dark ones first and lit ones on top.
    // `cover` 0..1 thins them out (late autumn).
    void foliage(float cx, float cy, float rx, float ry, Rgb albedo, uint32_t seed, float cover = 1.0f, float grainy = 1.0f)
    {
        if (cover <= 0.02f)
            return;
        struct Clump {
            float x, y, r, light;
        };
        const int count = std::max(6, static_cast<int>(rx * ry * 0.42f));
        std::vector<Clump> clumps;
        clumps.reserve(static_cast<size_t>(count));
        for (int i = 0; i < count; ++i) {
            if (hash01(seed * 211U + i) > cover)
                continue;
            const float a = kTau * hash01(seed * 31U + i * 7U), d = std::sqrt(hash01(seed * 37U + i * 11U));
            const float u = std::cos(a) * d, v = std::sin(a) * d;
            const float rough = 1.0f + 0.18f * std::sin(a * 5.0f + seed) * d;
            const float light = 0.54f - 0.34f * v + side * 0.20f * u + 0.24f * (hash01(seed * 41U + i) - 0.5f);
            clumps.push_back(
                {cx + u * rx * rough, cy + v * ry * rough, 1.1f + 1.3f * hash01(seed * 43U + i) * std::min(1.4f, rx / 9.0f), light});
        }
        std::sort(clumps.begin(), clumps.end(), [](const Clump& a, const Clump& b) { return a.light < b.light; });
        const float contrast = (0.75f + 0.35f * sun()) * (1.0f - 0.55f * depth);
        for (const auto& c : clumps) {
            const float f = 1.0f + (c.light - 0.52f) * 1.9f * contrast;
            Rgb tone = scale(albedo, std::max(0.32f, f));
            // Shadows lean blue-green, lit leaves yellow.
            tone = f < 1.0f ? tinted(tone, mix({1, 1, 1}, {0.78f, 0.92f, 1.14f}, (1.0f - f) * 1.2f))
                            : tinted(tone, mix({1, 1, 1}, {1.16f, 1.08f, 0.80f}, (f - 1.0f) * 1.4f));
            const float lies = look.snow_cover * std::clamp((c.light - 0.50f) * 4.0f, 0.0f, 0.95f);
            cv.ellipse(c.x, c.y, c.r, c.r * 0.82f, 0, lit(mix(tone, {0.93f, 0.95f, 1.0f}, lies)), 1.0f);
        }
        // Single leaves break the outline and sparkle on the lit side.
        for (int i = 0; i < static_cast<int>(count * 0.9f * grainy * cover); ++i) {
            const float a = kTau * hash01(seed * 53U + i * 3U), d = std::sqrt(0.15f + 0.95f * hash01(seed * 59U + i * 5U));
            const float u = std::cos(a) * d, v = std::sin(a) * d;
            const float light = 0.62f - 0.45f * v + side * 0.25f * u;
            dot(static_cast<int>(cx + u * rx), static_cast<int>(cy + v * ry),
                mix(scale(albedo, 0.45f + light * 1.15f), {0.93f, 0.95f, 1.0f}, look.snow_cover * 0.5f), 0.75f);
        }
    }

    // One bough and its twigs, splitting until it is thin.
    void bough(float x, float y, float angle, float length, float radius, Rgb bark, uint32_t seed, int split)
    {
        const float x1 = x + std::cos(angle) * length, y1 = y - std::sin(angle) * length;
        cv.capsule(x, y, radius, x1, y1, radius * 0.66f, lit(bark));
        if (radius > 0.9f)  // light along the side facing the sun
            cv.capsule(x + side * radius * 0.45f, y, radius * 0.25f, x1 + side * radius * 0.3f, y1, radius * 0.2f, lit(scale(bark, 1.6f)),
                       0.7f);
        if (look.snow_cover > 0.05f && std::fabs(std::cos(angle)) > 0.3f)
            cv.capsule(x, y - radius * 0.8f, 0.35f, x1, y1 - radius * 0.7f, 0.3f, lit({0.94f, 0.96f, 1.0f}), look.snow_cover * 0.8f);
        if (split <= 0)
            return;
        const int arms = split > 1 ? 3 : 2;
        for (int i = 0; i < arms; ++i) {
            const float spread = (i - (arms - 1) * 0.5f) * 0.75f + (hash01(seed * 7U + i) - 0.5f) * 0.5f;
            const float up = (kPi * 0.5f - angle) * 0.12f;
            bough(x1, y1, angle + spread + up, length * (0.66f + 0.18f * hash01(seed * 11U + i)), std::max(0.35f, radius * 0.60f), bark,
                  seed * 3U + i + 1, split - 1);
        }
    }
    struct TreeStyle {
        Rgb crown{0.25f, 0.45f, 0.18f};
        Rgb bark{0.30f, 0.21f, 0.15f};
        float width = 0.36f;   // crown half width / height
        float leafage = 1.0f;  // season strength for the crown colour
        bool blossom = false;
    };
    // A broadleaf tree standing on (x, base): boughs in winter, clumps of
    // leaves in the season's colour, blossom in spring, snow when it lies.
    void tree(float x, float base, float height, uint32_t seed) { tree(x, base, height, seed, TreeStyle{}); }
    void tree(float x, float base, float height, uint32_t seed, const TreeStyle& style)
    {
        const float trunk = std::max(0.7f, height * 0.040f);
        const float cover = 1.0f - std::clamp(look.winter * 1.05f + look.autumn * 0.12f, 0.0f, 1.0f);
        const float fork = base - height * 0.36f;
        cv.capsule(x, base, trunk * 1.5f, x, fork, trunk, lit(style.bark));
        if (trunk > 1.0f) {
            for (int y = static_cast<int>(fork); y < static_cast<int>(base); ++y)
                for (int i = static_cast<int>(-trunk); i <= static_cast<int>(trunk); ++i)
                    if (grain(static_cast<int>(x) + i, y / 3, seed) > 0.62f)
                        dot(static_cast<int>(x) + i, y, scale(style.bark, 1.35f), 0.6f);
            cv.capsule(x + side * trunk * 0.8f, base, 0.45f, x + side * trunk * 0.6f, fork, 0.4f, lit(scale(style.bark, 1.7f)),
                       0.55f + 0.4f * sun());
        }
        const int split = height > 34 ? 3 : height > 16 ? 2 : 1;
        for (int i = 0; i < 3; ++i)
            bough(x, fork + height * 0.05f * i, kPi * 0.5f + (i - 1) * 0.55f + 0.15f * (hash01(seed + i) - 0.5f), height * 0.24f,
                  trunk * 0.75f, style.bark, seed * 17U + i, split);
        if (cover <= 0.02f)
            return;
        Rgb crown = leaves(style.crown, style.leafage);
        if (look.autumn > 0.05f) {  // not one orange: red, gold and rust side by side
            static constexpr Rgb tints[] = {{1.10f, 0.78f, 0.70f}, {1.08f, 1.10f, 0.60f}, {1.0f, 0.95f, 0.9f}};
            crown = mix(crown, tinted(crown, tints[seed % 3]), look.autumn);
        }
        if (style.blossom)
            crown = mix(crown, {0.93f, 0.66f, 0.76f}, look.spring * 0.8f);
        const float r = height * style.width;
        const float cy = base - height * 0.64f;
        // The gaps between the masses show boughs and sky.
        foliage(x - r * 0.52f, cy + r * 0.22f, r * 0.58f, r * 0.46f, scale(crown, 0.90f), seed * 5U + 1, cover);
        foliage(x + r * 0.54f, cy + r * 0.16f, r * 0.56f, r * 0.46f, scale(crown, 0.94f), seed * 5U + 2, cover);
        foliage(x + r * 0.06f, cy - r * 0.38f, r * 0.66f, r * 0.58f, crown, seed * 5U + 3, cover);
        foliage(x - r * 0.10f, cy + r * 0.30f, r * 0.50f, r * 0.34f, scale(crown, 0.82f), seed * 5U + 4, cover * 0.9f);
        if (look.spring > 0.05f && !style.blossom)
            for (int i = 0; i < static_cast<int>(r * r * 0.12f); ++i) {
                const float a = kTau * hash01(seed * 61U + i), d = std::sqrt(hash01(seed * 67U + i)) * r * 0.9f;
                dot(static_cast<int>(x + std::cos(a) * d), static_cast<int>(cy + std::sin(a) * d * 0.7f), {0.85f, 0.95f, 0.55f},
                    look.spring * 0.7f);
            }
    }
    // A conifer drawn row by row: drooping tiers, ragged edges, a lit side.
    void conifer(float x, float base, float height, uint32_t seed, Rgb albedo = {0.11f, 0.26f, 0.19f})
    {
        const int foot = static_cast<int>(std::floor(base));
        for (int y = static_cast<int>(base - 0.12f * height); y <= foot; ++y)
            for (int i = 0; i <= static_cast<int>(height * 0.03f); ++i) dot(static_cast<int>(x) + i, y, {0.24f, 0.17f, 0.12f});
        conifer_shape(x, base, height, seed, side, [&](int px, int y, float f, float tier) {
            const float lies = look.snow_cover * (tier < 0.45f ? 0.95f : 0.35f) * (0.6f + 0.4f * grain(px, y, seed + 3));
            dot(px, y,
                mix(scale(albedo, f), scale({0.93f, 0.95f, 1.0f}, std::min(1.0f, 0.55f + 0.42f * f)),
                    lies * std::min(1.0f, height / 9.0f)));
        });
    }

    // Meadow below top(x): lighter far away, in soft patches, with tufts that
    // grow towards the viewer. `flowers` 0..1 scatters blooms.
    template <typename F>
    void meadow(F&& top, Rgb distant, Rgb close, uint32_t seed, float far_depth = 0.3f)
    {
        const float keep = depth;
        const Rgb f = grass(distant), c = grass(close);
        for (int x = 0; x < cv.w; ++x) {
            const int y0 = std::max(0, static_cast<int>(top(x + 0.5f)));
            for (int y = y0; y < cv.h; ++y) {
                const float v = (y - y0) / std::max(1.0f, static_cast<float>(cv.h - y0));
                depth = far_depth * (1 - v) * (1 - v);
                const float patch = soft_noise(x * 0.07f, y * 0.16f, seed), fine = grain(x, y, seed);
                float tone = 0.78f + 0.34f * patch + 0.16f * (fine - 0.5f) * (0.4f + v);
                if (y == y0)
                    tone *= 1.18f;  // the crest catches the light
                const Rgb ground = scale(mix(f, c, std::sqrt(v)), tone);
                dot(x, y, snowy(ground, 0.90f + 0.12f * patch));
            }
        }
        const int tufts = 420;
        for (int i = 0; i < tufts; ++i) {
            const float v = std::sqrt(hash01(seed * 71U + i * 3U));
            const int x = static_cast<int>(hash01(seed * 73U + i * 5U) * cv.w);
            const int y0 = static_cast<int>(top(x + 0.5f)), y = y0 + 2 + static_cast<int>(v * (cv.h - y0));
            const int tall = 1 + static_cast<int>(2.2f * v * hash01(seed * 79U + i));
            depth = far_depth * (1 - v) * (1 - v);
            const float bury = 1.0f - 0.85f * look.snow_cover;
            const Rgb blade = scale(mix(f, c, v), 1.28f + 0.3f * hash01(seed * 83U + i));
            for (int j = 0; j < tall; ++j) dot(x, y - j, blade, bury * 0.8f);
            dot(x + (side < 0 ? 1 : -1), y, scale(c, 0.55f), bury * 0.5f);
        }
        depth = keep;
    }

    // Mist lying over rows y0..y1, thickest in the middle, in drifting banks.
    void mist(float y0, float y1, float amount, uint32_t seed, float shift = 0.0f)
    {
        if (amount <= 0.01f)
            return;
        const Rgb haze{look.haze.r, look.haze.g, look.haze.b};
        for (int y = std::max(0, static_cast<int>(y0)); y < std::min(cv.h, static_cast<int>(y1)); ++y) {
            const float v = (y - y0) / (y1 - y0), fall = std::sin(v * kPi);
            for (int x = 0; x < cv.w; ++x)
                cv.blend(x, y, haze, amount * fall * (0.55f + 0.9f * soft_noise((x + shift) * 0.035f, y * 0.12f, seed) - 0.2f));
        }
    }

    // Wet ground mirrors what stands above `line`: stretched, smeared sideways
    // and broken by ripples. `amount(x, y)` says how wet a pixel is.
    template <typename F>
    void mirror(int line, int bottom, const std::vector<float>& picture, F&& amount)
    {
        for (int y = line; y < bottom; ++y)
            for (int x = 0; x < cv.w; ++x) {
                const float a = amount(x, y);
                if (a <= 0.01f)
                    continue;
                const int from = std::clamp(line - 1 - static_cast<int>((y - line) * 1.35f), 0, cv.h - 1);
                const int shift = static_cast<int>(std::lround((grain(0, y, 77) - 0.5f) * 2.6f));
                Rgb sum;
                for (int i = -1; i <= 1; ++i) {
                    const float* p = &picture[static_cast<size_t>((from * cv.w + std::clamp(x + shift + i, 0, cv.w - 1)) * 3)];
                    sum = {sum.r + p[0], sum.g + p[1], sum.b + p[2]};
                }
                cv.blend(x, y, scale(sum, 0.30f), a);
            }
    }
};

}  // namespace Painting
