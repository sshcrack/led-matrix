#include "AlpineLakeScene.h"

#include "Backdrop.h"

using namespace Hobbies;

namespace {
constexpr int Water = 67;  // the far waterline
constexpr float RockX = 94.0f, Feet = 113.0f;
constexpr float FallX = 57.0f;  // the waterfall
constexpr float LanternX = 107.0f, LanternY = 104.0f;

// Upper edge of the near shore.
float shore(float x)
{
    return 109.0f - 9.0f * smoothstep(60, 124, x) + 1.8f * std::sin(x * 0.09f + 0.6f) + 0.8f * std::sin(x * 0.31f);
}
// Wooded slopes on either side of the valley.
float left_slope(float x)
{
    return 40.0f + 0.42f * x + 2.2f * std::sin(x * 0.17f) + 1.2f * std::sin(x * 0.41f);
}
float right_slope(float x)
{
    return 78.0f - 0.33f * std::max(0.0f, x - 32) + 2.0f * std::sin(x * 0.14f + 2) + 1.2f * std::sin(x * 0.37f);
}
}  // namespace

AlpineLakeScene::AlpineLakeScene()
{
    use_environment({Environment::TimeOfDay::Day, Environment::Weather::Clear, Environment::Season::Summer, 13.0f, 0.24f});
}

void AlpineLakeScene::initialize(int width, int height)
{
    AudioHobbyScene::initialize(width, height);
    use_art_canvas();
    view_.clear();
    ripples_.clear();
    hops_.clear();
    stone_ = act_ = fish_ = -1.0f;
    nextThrow_ = 2.0f + 2 * rnd();
    nextFish_ = 1.0f;
}

// ---------------------------------------------------------------- painting
void AlpineLakeScene::paint_view()
{
    const auto& L = env();
    Canvas bg;
    bg.resize(128, 128);
    const Environment::Surface s{bg.px.data(), 128, 128, 1.0f};
    Environment::paint_sky(s, L, Water);
    Environment::paint_stars(s, L, 48, 1.7f, 23, 80);
    Environment::paint_sun(s, L, Environment::sun_point(L, 128, Water), 5.5f);
    Environment::paint_moon(s, L, Environment::moon_point(L, 128, Water), 4.5f);
    const std::vector<float> sky = bg.px;
    Painter p(bg, L);
    const float cold = 10.0f * (L.winter + L.snow_cover) - 7.0f * L.summer;
    p.depth = 0.70f;
    RangeStyle distant;
    distant.snow_row = 46 + cold;
    distant.haze = 0.62f;
    distant.rock = {0.50f, 0.51f, 0.62f};
    distant.seed = 3;
    paint_range(p, {{8, 26, 0.6f, 0.7f}, {48, 34, 0.7f, 0.6f}, {118, 27, 0.7f, 0.6f}}, Water, distant);
    p.depth = 0.35f;
    RangeStyle main;
    main.snow_row = 37 + cold;
    main.haze = 0.42f;
    main.rock = {0.42f, 0.40f, 0.44f};
    main.seed = 17;
    paint_range(p, {{84, 11, 1.25f, 1.05f}, {101, 26, 0.9f, 0.75f}, {66, 33, 0.8f, 0.9f}, {26, 31, 0.75f, 0.85f}}, Water, main);
    if (L.fog < 0.9f)
        p.mist(44, Water + 4, 0.35f + 0.25f * L.twilight, 41);

    // Wooded slopes, rows of firs from far to near, a few birches between.
    for (int side = 0; side < 2; ++side) {
        const auto top = [&](float x) { return side ? right_slope(x) : left_slope(x); };
        for (int row = 0; row < 5; ++row) {
            p.depth = 0.30f - 0.05f * row;
            const float low = row * 5.0f;
            for (int x = 0; x < 128; ++x)
                for (int y = static_cast<int>(top(x + 0.5f) + low); y < Water; ++y)
                    p.dot(x, y, p.snowy(scale(p.grass({0.24f, 0.36f, 0.19f}), 0.75f + 0.5f * soft_noise(x * 0.2f, y * 0.4f, 7)), 0.85f));
            for (int i = 0; i < 46; ++i) {
                const auto id = static_cast<uint32_t>(side * 5003 + row * 307 + i * 17);
                const float x = i * 2.9f + 2.0f * hash01(id),
                            base = std::min(static_cast<float>(Water), top(x) + low + 3 + 2 * hash01(id + 1));
                if (top(x) + low > Water + 1 || std::fabs(x - FallX) < 4 || hash01(id + 2) < 0.12f)
                    continue;
                const float tall = (6.5f + 1.1f * row) * (0.75f + 0.6f * hash01(id + 3));
                if (hash01(id + 4) < 0.14f && row > 1) {
                    p.tree(x, base, tall * 0.85f, id, {{0.36f, 0.50f, 0.18f}, {0.70f, 0.68f, 0.64f}, 0.34f, 1.0f, false});
                    continue;
                }
                p.conifer(x, base, tall, id, mix({0.09f, 0.24f, 0.17f}, {0.15f, 0.31f, 0.17f}, hash01(id + 5)));
            }
        }
    }
    // The cliff the waterfall drops over.
    p.depth = 0.22f;
    for (int y = 50; y < Water; ++y) {
        const int half = 3 + (y - 50) / 5;
        for (int x = static_cast<int>(FallX) - half; x <= static_cast<int>(FallX) + half; ++x)
            p.dot(x, y, scale(p.snowy({0.40f, 0.39f, 0.40f}, 0.4f), 0.62f + 0.6f * grain(x / 2, y / 3, 9)));
    }
    // A log cabin with its own little jetty.
    p.depth = 0.12f;
    p.wall(100, 58, 113, 65, {0.50f, 0.30f, 0.17f}, Texture::Planks, 4);
    p.window(103, 60, 3, 3, {0.32f, 0.19f, 0.11f});
    p.window(109, 60, 2, 3, {0.32f, 0.19f, 0.11f}, {1.0f, 0.66f, 0.30f}, 0.9f, false);
    p.box(110, 49, 111, 54, {0.46f, 0.40f, 0.38f});
    p.roof(52, 104, 109, 58, 98, 115, {0.40f, 0.22f, 0.17f}, false, 6);
    p.snow_ledge(98, 115, 58, true);
    p.box(92, 66, 99, 66, {0.46f, 0.36f, 0.26f});
    // A pale rim of stones along the far shore.
    for (int x = 0; x < 128; ++x)
        if (grain(x, 1, 13) > 0.25f)
            p.dot(x, Water - 1, scale(p.snowy({0.62f, 0.60f, 0.54f}, 0.8f), 0.7f + 0.5f * grain(x, 2, 13)));
    open_ = open_sky(bg, sky);

    // The water: deep blue-green far out, clear over stones near the shore.
    p.depth = 0.05f;
    Canvas bed;
    bed.resize(128, 128);
    Painter b(bed, L);
    for (int y = Water; y < 128; ++y)
        for (int x = 0; x < 128; ++x) {
            const float nearness = std::clamp((y - shore(static_cast<float>(x)) + 17) / 17, 0.0f, 1.0f), v = (y - Water) / 44.0f;
            Rgb c = mix({0.05f, 0.20f, 0.27f}, {0.09f, 0.38f, 0.42f}, std::min(1.0f, v));
            c = mix(c, {0.30f, 0.56f, 0.50f}, nearness * nearness);
            const float stone = grain((x + (y / 3 % 2) * 3) / 6, y / 3, 15);
            if (nearness > 0.35f)
                c = scale(c,
                          1.0f + (stone - 0.5f) * 0.9f * (nearness - 0.2f) * ((x + (y / 3 % 2) * 3) % 6 == 5 || y % 3 == 2 ? 0.0f : 1.0f));
            b.dot(x, y, mix(c, {0.70f, 0.80f, 0.88f}, 0.75f * L.snow_cover * L.winter * nearness));
        }
    bed_ = std::move(bed.px);
    view_ = std::move(bg.px);
}

void AlpineLakeScene::paint_bank()
{
    const auto& L = env();
    bank_ = bake(128, 128, [&](Canvas& cv) {
        Painter p(cv, L);
        const float green = (1 - L.snow_cover) * (1 - L.winter);
        // A strip of pebbles at the water, then turf in soft patches.
        for (int x = 0; x < 128; ++x) {
            const float top = shore(x + 0.5f), beach = 4.0f + 2.5f * std::sin(x * 0.13f) + 2 * smoothstep(80, 20, static_cast<float>(x));
            for (int y = static_cast<int>(top); y < 128; ++y) {
                const float d = y - top;
                Rgb c;
                if (d < beach) {
                    const int cell = (x + (y / 2 % 2) * 2) / 4;
                    c = scale(mix({0.50f, 0.47f, 0.43f}, {0.68f, 0.62f, 0.54f}, grain(cell, y / 2, 21)),
                              0.70f + 0.5f * grain(cell, y / 2, 22));
                    if (d < 1.2f)
                        c = scale(c, 0.62f);  // wet
                }
                else {
                    const float patch = soft_noise(x * 0.11f, y * 0.2f, 23);
                    c = scale(p.grass(mix({0.42f, 0.55f, 0.20f}, {0.20f, 0.37f, 0.15f}, std::min(1.0f, (d - beach) / 14))),
                              0.70f + 0.50f * patch + 0.2f * grain(x, y, 24));
                    if (d < beach + 1.3f)
                        c = scale(c, 1.25f);
                }
                p.dot(x, y, p.snowy(c, d < 1.2f ? 0.3f : 0.95f + 0.1f * soft_noise(x * 0.2f, y * 0.3f, 25)));
            }
        }
        // Tufts and flowers.
        for (int i = 0; i < 150; ++i) {
            const auto id = static_cast<uint32_t>(i * 41 + 5);
            const int x = static_cast<int>(128 * hash01(id)), y0 = static_cast<int>(shore(static_cast<float>(x))) + 8,
                      y = y0 + static_cast<int>((128 - y0) * hash01(id + 1));
            const int tall = 2 + static_cast<int>(3 * hash01(id + 2));
            const Rgb blade = p.grass(mix({0.40f, 0.56f, 0.18f}, {0.58f, 0.68f, 0.28f}, hash01(id + 3)));
            for (int j = 0; j < tall; ++j)
                p.dot(x + (j > 2 ? (i % 2 ? 1 : -1) : 0), y - j, scale(blade, 0.6f + 0.2f * j), 0.9f * (1 - 0.8f * L.snow_cover));
            if (i % 3 == 0 && green > 0.05f) {
                static constexpr std::array<Rgb, 4> blooms{
                    {{0.98f, 0.86f, 0.30f}, {0.95f, 0.95f, 0.98f}, {0.62f, 0.42f, 0.92f}, {0.95f, 0.38f, 0.50f}}};
                const Rgb c = mix(blooms[static_cast<size_t>(i / 3 % 4)], {0.86f, 0.46f, 0.16f}, L.autumn);
                p.dot(x, y - tall, c, green);
                p.dot(x + 1, y - tall, scale(c, 0.8f), green);
            }
        }
        // The boulder they sit on, mossy and lit from the sun's side.
        for (int y = 100; y < 121; ++y)
            for (int x = 82; x < 114; ++x) {
                const float u = (x + 0.5f - RockX - 3) / 13.5f, v = (y + 0.5f - 114) / 9.5f;
                const float edge = u * u + v * v + 0.18f * (soft_noise(x * 0.3f, y * 0.3f, 27) - 0.5f);
                if (edge > 1 || y > 119)
                    continue;
                const float light =
                    0.80f - 0.42f * v + 0.24f * p.side * u + 0.30f * (soft_noise(x * 0.25f + y * 0.2f, y * 0.35f, 28) - 0.5f);
                Rgb c = scale({0.52f, 0.51f, 0.54f}, light * (0.88f + 0.24f * grain(x, y, 29)));
                if (soft_noise(x * 0.22f, y * 0.3f, 30) > 0.60f && v < 0.1f)
                    c = scale(p.grass({0.36f, 0.46f, 0.18f}), light);
                p.dot(x, y, p.snowy(c, v < -0.35f ? 0.95f : 0.15f));
            }
        cv.ellipse(97, 119.5f, 14, 1.6f, 0, p.lit({0.10f, 0.14f, 0.10f}), 0.45f);
        // Rucksack and walking poles leaning on the rock.
        cv.capsule(120, 121, 0.45f, 114, 99, 0.45f, p.lit({0.72f, 0.74f, 0.80f}));
        cv.capsule(122, 121, 0.45f, 116.5f, 99, 0.45f, p.lit({0.52f, 0.54f, 0.62f}));
        cv.ellipse(117, 115, 4.6f, 6.2f, 0.08f, p.lit({0.52f, 0.20f, 0.10f}));
        cv.ellipse(116.4f, 114.5f, 3.8f, 5.4f, 0.08f, p.lit({0.90f, 0.42f, 0.14f}));
        cv.ellipse(116, 117, 2.6f, 2.2f, 0, p.lit({0.70f, 0.30f, 0.12f}));
        cv.capsule(113, 109, 1.5f, 120, 109, 1.5f, p.lit({0.24f, 0.44f, 0.62f}));
        // The lantern.
        p.box(static_cast<int>(LanternX) - 1, static_cast<int>(LanternY) - 1, static_cast<int>(LanternX) + 1,
              static_cast<int>(LanternY) + 2, {0.24f, 0.22f, 0.24f});
        p.box(static_cast<int>(LanternX), static_cast<int>(LanternY), static_cast<int>(LanternX), static_cast<int>(LanternY) + 1,
              {0.80f, 0.74f, 0.56f});
        // Tall firs frame the view on the left.
        p.conifer(14, 119, 44, 61, {0.17f, 0.38f, 0.21f});
        p.conifer(2, 125, 78, 64, {0.13f, 0.33f, 0.20f});
        p.tree(127, 112, 44, 71, {{0.30f, 0.46f, 0.16f}, {0.66f, 0.64f, 0.60f}, 0.30f, 1.0f, false});
    });
}

// ---------------------------------------------------------------- drawing
void AlpineLakeScene::draw_water()
{
    const auto& L = env();
    const float am = std::min(1.0f, audio_.amount), stir = 1.0f + 1.5f * audio_.treble * am + 1.2f * L.storm + 0.6f * L.rain;
    for (int y = Water; y < 120; ++y) {
        const float v = (y - Water) / 44.0f;
        const float sway = (std::sin(y * 0.9f - t_ * 1.6f) * (0.3f + 1.3f * v) + 0.5f * std::sin(y * 0.37f + t_ * 0.7f)) * stir;
        const int from = std::max(0, 2 * Water - y - 2), shift = static_cast<int>(std::lround(sway));
        const float clear = 0.80f - 0.42f * v;  // steeper looks see into the water
        for (int x = 0; x < 128; ++x) {
            const float* sky = cv_.at(std::clamp(x + shift, 0, 127), from);
            const float* bed = &bed_[static_cast<size_t>((y * 128 + x) * 3)];
            float* p = cv_.at(x, y);
            for (int c = 0; c < 3; ++c) p[c] = sky[c] * clear * 0.92f + bed[c] * (1.0f - clear);
        }
    }
    // Long glints travel over the calm surface.
    const Rgb sheen = mix(from_env(L.sky(0.7f)), {1, 1, 1}, 0.35f);
    for (uint32_t i = 0; i < 34; ++i) {
        const float d = hash01(i * 5 + 1), y = Water + 2 + 38 * d * d,
                    pulse = std::sin(t_ * (0.5f + 0.6f * hash01(i * 5 + 2)) * stir + 9 * hash01(i * 5 + 3));
        if (pulse < 0.1f)
            continue;
        const float x = 128 * hash01(i * 5 + 4) + 3 * std::sin(t_ * 0.3f + i), wide = 2 + 7 * d;
        for (int k = 0; k < static_cast<int>(wide); ++k) cv_.blend(static_cast<int>(x) + k, static_cast<int>(y), sheen, 0.34f * pulse);
    }
    // The path of the sun or the moon.
    const bool moon = L.night > 0.5f;
    const float at = moon ? Environment::moon_point(L, 128, Water).x : Environment::sun_point(L, 128, Water).x;
    const float seen =
        (moon ? 0.8f * L.moon_light + 0.15f : std::clamp((L.sun_elevation + 2) / 4, 0.0f, 1.0f)) * (1 - 0.95f * L.overcast) * (1 - L.fog);
    const Rgb color = moon ? Rgb{0.80f, 0.86f, 1.0f} : mix(from_env(L.sun_color), {1.0f, 0.95f, 0.85f}, 0.4f);
    if (seen > 0.03f)
        for (int y = Water + 1; y < 110; ++y) {
            const float half = 2.0f + 7.0f * (y - Water) / 44.0f;
            for (int j = 0; j < static_cast<int>(2 * half); ++j) {
                const auto id = static_cast<uint32_t>(y * 977 + j * 131);
                const float tw = std::sin(t_ * (1.2f + 1.8f * hash01(id)) * stir + kTau * hash01(id + 7));
                if (tw > 0.35f)
                    cv_.add(static_cast<int>(at - half + j + std::sin(y * 0.7f + t_)), y, color,
                            seen * (tw - 0.35f) * 0.95f * (1 - std::fabs(j - half) / half));
            }
        }
}

void AlpineLakeScene::draw_ripples(float dt)
{
    const Rgb light = mix(from_env(env().sky(0.8f)), {1, 1, 1}, 0.45f), dark = lit({0.05f, 0.16f, 0.22f});
    for (auto& r : ripples_) {
        r.r += dt * 6.5f;
        r.life -= dt * 0.42f;
        const int steps = 10 + static_cast<int>(r.r * 5);
        for (int i = 0; i < steps; ++i) {
            const float a = i * kTau / steps, x = r.x + std::cos(a) * r.r, y = r.y + std::sin(a) * r.r * 0.32f;
            if (y < Water || y > shore(x))
                continue;
            cv_.blend(static_cast<int>(x), static_cast<int>(y), light, 0.65f * r.life);
            if (r.r > 2.5f)
                cv_.blend(static_cast<int>(r.x + std::cos(a) * (r.r - 1.6f)), static_cast<int>(r.y + std::sin(a) * (r.r - 1.6f) * 0.32f),
                          dark, 0.35f * r.life);
        }
    }
    std::erase_if(ripples_, [](const Ripple& r) { return r.life <= 0; });
}

void AlpineLakeScene::draw_dog(float x, float ground)
{
    // Sitting, facing the lake; the tail wags and the head follows the stone.
    const Rgb coat = subject({0.80f, 0.50f, 0.22f}), pale = subject({0.97f, 0.88f, 0.72f}), dark = subject({0.42f, 0.24f, 0.12f});
    const float eager = act_ > 0.8f && act_ < 5.0f ? 1.0f : 0.0f, wag = std::sin(t_ * (4 + 8 * eager)) * (1 + eager);
    const float up = 0.4f * std::sin(t_ * 1.4f), hop = eager * std::max(0.0f, std::sin(t_ * 9)) * 1.0f;
    const Rgb rim{0.03f, 0.05f, 0.06f};
    const float y = ground - hop;
    cv_.ellipse(x + 1, ground + 0.3f, 6, 1.2f, 0, rim, 0.4f);
    cv_.capsule(x + 4, y - 1.5f, 1.0f, x + 7.5f, y - 3.5f + wag, 0.7f, coat);
    cv_.capsule(x + 2.5f, y - 2.6f, 3.4f, x - 1, y - 7.5f, 2.7f, rim, 0.45f);
    cv_.ellipse(x + 2.6f, y - 2.4f, 2.9f, 2.4f, 0, coat);
    cv_.capsule(x + 2, y - 3.4f, 2.4f, x - 1, y - 7.4f, 1.9f, coat);
    cv_.capsule(x - 1.6f, y - 6.5f, 1.2f, x - 1.2f, y - 3.8f, 1.0f, pale);
    cv_.capsule(x - 1.4f, y - 5, 0.8f, x - 1.8f, y - 0.6f, 0.7f, coat);
    cv_.capsule(x - 1.8f, y - 0.4f, 0.6f, x - 2.8f, y - 0.3f, 0.5f, pale);
    cv_.ellipse(x - 1.8f, y - 10 + up, 2.3f, 2.0f, 0, coat);
    cv_.capsule(x - 3, y - 9.5f + up, 1.0f, x - 4.8f, y - 9.2f + up, 0.7f, pale);
    cv_.set(static_cast<int>(x - 5.2f), static_cast<int>(y - 9.8f + up), rim);
    cv_.set(static_cast<int>(x - 2.6f), static_cast<int>(y - 10.6f + up), rim);
    cv_.capsule(x - 0.3f, y - 11.2f + up, 0.9f, x + 0.5f, y - 8.8f + up, 0.8f, dark);
    cv_.capsule(x - 2, y - 7.6f + up * 0.5f, 0.45f, x + 0.6f, y - 7.2f + up * 0.5f, 0.45f, subject({0.86f, 0.16f, 0.16f}));
}

void AlpineLakeScene::draw_hiker(float dt)
{
    const auto& L = env();
    const float am = std::min(1.0f, audio_.amount);
    nextThrow_ -= dt;
    if (act_ < 0 && stone_ < 0 && (nextThrow_ <= 0 || (audio_.dropHit && am > 0.2f)))
        act_ = 0;
    // Sitting, now and then a sip from the mug.
    const float breathe = 0.04f * std::sin(t_ * 1.6f), cycle = std::fmod(t_, 11.0f);
    const float sip = smoothstep(5.0f, 5.8f, cycle) * (1 - smoothstep(7.4f, 8.2f, cycle));
    Pose sit;
    sit.lean = 0.08f + breathe - 0.10f * sip;
    sit.thigh[0] = 1.42f;
    sit.thigh[1] = 1.32f;
    sit.shin[0] = 0.32f + 0.10f * std::sin(t_ * 1.1f);
    sit.shin[1] = 0.05f;
    sit.upperArm[0] = 0.55f;
    sit.foreArm[0] = 1.20f;
    sit.upperArm[1] = 0.40f + 0.65f * sip;
    sit.foreArm[1] = 1.45f + 1.05f * sip;
    sit.headTilt = 0.15f * sip;
    Pose pose = sit;
    float up = 0.0f;
    bool release = false;
    if (act_ >= 0) {
        const float before = act_;
        act_ += dt;
        up = smoothstep(0.0f, 0.9f, act_) * (1 - smoothstep(5.0f, 5.9f, act_));
        Pose stand;
        stand.lean = 0.05f;
        stand.thigh[0] = 0.28f;
        stand.shin[0] = 0.10f;
        stand.thigh[1] = -0.20f;
        stand.shin[1] = -0.30f;
        stand.upperArm[0] = 0.15f;
        stand.foreArm[0] = 0.45f;
        stand.upperArm[1] = -0.10f;
        stand.foreArm[1] = 0.30f;
        Pose wind = stand;  // reach back low, weight on the rear leg
        wind.lean = -0.16f;
        wind.thigh[0] = 0.60f;
        wind.shin[0] = 0.05f;
        wind.thigh[1] = -0.02f;
        wind.shin[1] = -0.45f;
        wind.upperArm[1] = -1.65f;
        wind.foreArm[1] = -1.05f;
        wind.upperArm[0] = 0.95f;
        wind.foreArm[0] = 1.25f;
        Pose sling = stand;  // step through, arm whips past the hip
        sling.lean = 0.42f;
        sling.thigh[0] = 0.72f;
        sling.shin[0] = 0.12f;
        sling.thigh[1] = -0.55f;
        sling.shin[1] = -0.95f;
        sling.upperArm[1] = 1.45f;
        sling.foreArm[1] = 1.60f;
        sling.upperArm[0] = -0.50f;
        sling.foreArm[0] = 0.10f;
        Pose move = blend(stand, wind, smoothstep(1.0f, 1.6f, act_));
        move = blend(move, sling, smoothstep(1.66f, 1.86f, act_));
        move = blend(move, stand, smoothstep(2.3f, 3.0f, act_));
        pose = blend(sit, move, up);
        release = before < 1.78f && act_ >= 1.78f;
        if (act_ > 5.9f) {
            act_ = -1;
            nextThrow_ = 14 + 14 * rnd();
        }
    }
    Outfit o;
    const bool cold = L.winter > 0.5f || L.snow_cover > 0.4f;
    o.top = subject(L.rain > 0.25f ? Rgb{0.98f, 0.76f, 0.14f} : cold ? Rgb{0.86f, 0.24f, 0.20f} : Rgb{0.10f, 0.60f, 0.62f});
    o.bottom = subject({0.36f, 0.30f, 0.24f});
    o.shoes = subject({0.40f, 0.22f, 0.12f});
    o.skin = subject({0.94f, 0.70f, 0.54f});
    o.hair = subject({0.36f, 0.18f, 0.10f});
    o.hat = cold ? Outfit::Hat::Beanie : Outfit::Hat::Cap;
    o.hat_color = subject({0.98f, 0.72f, 0.16f});
    const float s = 1.42f, x = RockX - 1 - 7.5f * up;
    cv_.ellipse(x - 4, Feet + 0.5f, 7, 1.4f, 0, {0.02f, 0.04f, 0.03f}, 0.4f);
    const FigureOut out = person(cv_, x, Feet, s, -1.0f, pose, o);
    if (up < 0.1f) {  // the mug, steaming on cold days
        const Rgb mug = subject({0.92f, 0.92f, 0.94f});
        cv_.ellipse(out.hand[1].x - 1.0f, out.hand[1].y - 0.6f, 1.1f, 1.3f, 0, mug);
        if (L.temperature < 14 || L.twilight > 0.3f)
            for (int i = 0; i < 4; ++i)
                cv_.puff(out.hand[1].x - 1 + std::sin(t_ * 1.5f + i), out.hand[1].y - 3 - i * 1.6f, 1.8f, {0.92f, 0.94f, 0.97f},
                         0.35f - 0.07f * i);
    }
    // The stone hops away over the lake, every hop shorter.
    if (release) {
        hops_.assign(1, out.hand[1]);
        float hx = 68 + 4 * rnd(), hy = 99, step = 17;
        for (int i = 0; i < 6 && hx > 24; ++i) {
            hops_.push_back({hx, hy});
            hx -= step;
            hy -= step * 0.26f;
            step *= 0.74f;
        }
        stone_ = 0;
    }
    if (stone_ >= 0) {
        const int leg = static_cast<int>(stone_);
        stone_ += dt / (leg == 0 ? 0.36f : 0.34f * std::pow(0.84f, static_cast<float>(leg)));
        if (static_cast<int>(stone_) > leg)
            ripples_.push_back({hops_[static_cast<size_t>(leg + 1)].x, hops_[static_cast<size_t>(leg + 1)].y, 0.5f, 1.0f});
        if (stone_ >= static_cast<float>(hops_.size() - 1)) {
            stone_ = -1;
        }
        else {
            const auto i = static_cast<size_t>(stone_);
            const float u = stone_ - i, arc = (i == 0 ? 2.0f : 6.0f * std::pow(0.72f, static_cast<float>(i))) * 4 * u * (1 - u);
            const Point a = hops_[i], b = hops_[i + 1];
            cv_.ellipse(a.x + (b.x - a.x) * u, a.y + (b.y - a.y) * u - arc, 1.2f, 1.0f, 0, {0.08f, 0.09f, 0.11f});
            if (i > 0 && u < 0.3f)
                for (int k = -1; k < 2; ++k)
                    cv_.add(static_cast<int>(a.x + k * (1 + 4 * u)), static_cast<int>(a.y - 5 * u), {1, 1, 1}, 0.8f - 2 * u);
        }
    }
}

bool AlpineLakeScene::render(rgb_matrix::FrameCanvas* canvas)
{
    float dt, raw;
    begin_audio_frame(dt, raw);
    const auto& L = env();
    const float am = std::min(1.0f, audio_.amount);
    if (environment_changed(key_) || view_.empty()) {
        paint_view();
        paint_bank();
    }
    cv_.px = view_;
    paint_clouds_behind(cv_, view_, open_, L, t_, Water, 3, 34, 5);
    // The waterfall, frozen quiet in deep winter.
    const float flow = 1 - 0.9f * L.winter * L.snow_cover;
    const Rgb foam = lit({0.92f, 0.96f, 1.0f}, 0.15f);
    for (int y = 50; y < Water; ++y)
        for (int i = -1; i <= 1 + (y > 58); ++i)
            cv_.blend(static_cast<int>(FallX) + i, y, foam, 0.62f + 0.38f * std::sin(y * 1.1f + i * 2.1f - t_ * 10 * flow));
    cv_.puff(FallX + 0.5f, Water - 1, 6 + std::sin(t_ * 2), foam, 0.55f * flow);
    // Smoke from the cabin.
    const float hearth = std::max({L.lamp(), L.winter, L.twilight, 0.35f});
    for (int i = 0; i < 6; ++i) {
        const float u = fract(t_ * 0.09f + i / 6.0f);
        cv_.puff(110.5f + (6 + 8 * L.wind) * u * u + std::sin(t_ * 0.6f + 5 * u), 48 - 17 * u, 1.4f + 3.6f * u,
                 lit({0.86f, 0.87f, 0.90f}, 0.3f), 0.5f * hearth * (1 - u));
    }
    draw_water();

    // Fish leap now and then, rain rings the water.
    nextFish_ -= dt;
    if (fish_ < 0 && (nextFish_ <= 0 || (audio_.beatHit && am > 0.3f && rnd() < 0.25f))) {
        fish_ = 0;
        fishAt_ = {26 + 48 * rnd(), 78 + 18 * rnd()};
        fishWay_ = rnd() < 0.5f ? -1.0f : 1.0f;
        nextFish_ = 5 + 7 * rnd();
        ripples_.push_back({fishAt_.x, fishAt_.y, 0.5f, 0.8f});
    }
    if (L.rain > 0.05f && ripples_.size() < 26 && rnd() < raw * 26 * L.rain)
        ripples_.push_back({128 * rnd(), Water + 3 + 36 * rnd(), 0.2f, 0.45f});
    draw_ripples(raw);
    if (fish_ >= 0) {
        fish_ += dt / 0.75f;
        const float a = (fish_ - 0.5f) * 2.2f, x = fishAt_.x + fishWay_ * 9 * fish_, y = fishAt_.y - 28 * fish_ * (1 - fish_);
        const Point way{std::cos(a) * fishWay_, std::sin(a)};
        cv_.capsule(x - 2.2f * way.x, y - 2.2f * way.y, 0.6f, x + 1.6f * way.x, y + 1.6f * way.y, 1.15f, subject({0.80f, 0.86f, 0.92f}));
        cv_.capsule(x - 2.2f * way.x, y - 2.2f * way.y, 0.4f, x - 3.6f * way.x, y - 3.6f * way.y, 0.9f, subject({0.92f, 0.50f, 0.36f}));
        if (fish_ >= 1) {
            ripples_.push_back({x, fishAt_.y, 0.5f, 1.0f});
            fish_ = -1;
        }
    }
    // Mist over the water: thick in the morning and in fog.
    Painter p(cv_, L);
    p.mist(Water - 8, Water + 16, 0.16f + 0.55f * (L.morning ? L.twilight : 0.0f) + 0.45f * L.fog, 43, t_ * 1.6f);
    if (L.fog > 0.02f)
        Environment::paint_fog(surface(), L, t_, 18, 122, -0.15f);
    bank_.draw(cv_, 0, 0);
    const float lamp = L.lamp() * (0.92f + 0.08f * std::sin(t_ * 9) * std::sin(t_ * 5.3f));
    if (lamp > 0.03f)
        p.shine(LanternX - 6, LanternY + 6, 42, 26, {1.0f, 0.66f, 0.30f}, 0.95f * lamp);
    draw_dog(75, 115);
    draw_hiker(dt);
    if (lamp > 0.03f) {
        cv_.glow(LanternX + 0.5f, LanternY + 1, 12, {1.0f, 0.62f, 0.26f}, 0.55f * lamp);
        for (int y = 0; y < 2; ++y) cv_.set(static_cast<int>(LanternX), static_cast<int>(LanternY) + y, {1.0f, 0.88f, 0.56f});
    }
    paint_weather(raw, Water, [](float x) { return shore(x) + 4; });
    present(canvas);
    wait_until_next_frame();
    return true;
}

Scenes::SceneDescriptor AlpineLakeScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "hiking";
    d.tags = {"hiking", "mountains", "lake", "scenery", "landscape", "morning", "fits:dawn", "fits:day", "calm", "audio-reactive"};
    d.intensity = 0.15f;
    d.motion = 0.2f;
    d.music_affinity = 0.35f;
    d.performance_cost = 0.5f;
    environment_->add_variants(d);
    return d;
}
