#include "RailwayViaductScene.h"

#include "Backdrop.h"
#include "Draw.h"

namespace Hobbies {
namespace {

// Painted in the 128x128 art space of Painter.h.
constexpr int Portal = 27;     // right edge of the tunnel mouth
constexpr float MouthX = Portal - 8.5f, MouthRadius = 6.2f;
constexpr int Rail = 65;       // the rails run along the top of the deck
constexpr int WaterTop = 101;  // the far shore
constexpr int Horizon = 74;
constexpr int Pitch = 21, FirstPier = 40, PierHalf = 3;
constexpr float CycleSeconds = 40.0f;

float far_bank(float x)
{
    return 90 - 9 * hill(x, 1.7f);
}

}  // namespace

RailwayViaductScene::RailwayViaductScene()
{
    use_environment({Environment::TimeOfDay::Night, Environment::Weather::Clear, Environment::Season::Summer});
    use_music_layer();
}

void RailwayViaductScene::initialize(int width, int height)
{
    HobbySceneBase::initialize(width, height);
    use_art_canvas();
    smoke_.clear();
    backdrop_.clear();
    ripples_.clear();
    drift_.reset();
    cycle_ = 2.5f;  // the train is already leaving the tunnel
    steam_ = 0.0f;
}

void RailwayViaductScene::build_backdrop()
{
    const auto& L = env();
    Canvas bg;
    bg.resize(128, 128);
    const Environment::Surface s{bg.px.data(), 128, 128, 1.0f};
    Environment::paint_sky(s, L, Horizon);
    Environment::paint_stars(s, L, 52, 1.3f, 29, 80);
    Environment::paint_sun(s, L, Environment::sun_point(L, 128, Horizon), 6.0f);
    Environment::paint_moon(s, L, Environment::moon_point(L, 128, Horizon), 5.0f);
    const std::vector<float> skyStage = bg.px;
    Painter p(bg, L);
    // Moonlight and the glow of the sky keep the valley readable at night.
    p.fill = scale({0.15f, 0.17f, 0.24f}, L.night);
    const float lamp = p.lamps(), bare = 1.0f - L.snow_cover;

    // Mountains with rock and gullies, then wooded hills in the haze.
    p.depth = 0.95f;
    auto peak = [](float x) { return 54 - 27 * hill(x, 2.8f) - 5 * soft_noise(x * 0.13f, 1, 5) - 2.5f * soft_noise(x * 0.36f, 2, 5); };
    for (int x = 0; x < 128; ++x) {
        const float top = peak(static_cast<float>(x)), slope = peak(x + 1.5f) - peak(x - 1.5f);
        for (int y = static_cast<int>(top); y < 104; ++y) {
            const float gully = soft_noise(x * 0.24f + y * 0.13f, y * 0.08f, 7), high = 1.0f - std::clamp((y - top) / 16.0f, 0.0f, 1.0f);
            Rgb c = mix(p.leaves({0.30f, 0.44f, 0.36f}, 0.5f), {0.56f, 0.54f, 0.58f}, high * 0.8f);
            c = scale(p.snowy(c, 0.55f + 0.45f * high), 1.0f + std::clamp(slope * p.side * 0.10f, -0.22f, 0.22f) + 0.26f * (gully - 0.5f));
            p.dot(x, y, c);
        }
    }
    p.mist(48, 84, 0.34f + 0.30f * L.fog, 3);
    p.depth = 0.62f;
    for (int row = 0; row < 3; ++row)
        for (int i = 0; i < 27; ++i) {
            const uint32_t id = static_cast<uint32_t>(row * 64 + i);
            const float x = i * 5.0f + 4 * hash01(id), base = 78 + row * 5 - 8 * hill(x, 4.9f + row) + 5;
            if (hash01(id + 500) < 0.62f)
                p.conifer(x, base, 8 + 5 * hash01(id + 9) + row, id, {0.12f, 0.27f, 0.20f});
            else
                p.foliage(x, base - 4, 4.5f, 3.6f, p.leaves({0.24f, 0.40f, 0.18f}), id, 1.0f - 0.75f * L.winter);
        }
    p.mist(66, 92, 0.24f + 0.25f * L.fog + 0.10f * L.twilight, 6);

    // The far shore with a small village: church, houses, lights.
    p.depth = 0.32f;
    for (int x = 0; x < 128; ++x)
        for (int y = static_cast<int>(far_bank(static_cast<float>(x))), top = y; y < 104; ++y)
            p.dot(x, y,
                  scale(p.snowy(p.grass({0.28f, 0.42f, 0.22f}), 0.95f),
                        (y == top ? 1.22f : 0.86f + 0.26f * soft_noise(x * 0.12f, y * 0.3f, 4))));
    auto house = [&](int x, int base, int w, Rgb wall, Rgb tiles) {
        p.wall(x, base - 5, x + w, base, wall, Texture::Plaster, static_cast<uint32_t>(x));
        for (int j = 0; j < 4; ++j)
            for (int i = x - 1 + j; i <= x + w + 1 - j; ++i)
                p.dot(i, base - 6 - j, p.snowy(scale(tiles, j == 3 ? 1.35f : 0.85f + 0.25f * grain(i, j)), 0.95f));
        for (int i = x + 1; i < x + w - 1; i += 3) p.window(i, base - 4, 2, 2, scale(wall, 0.8f), {1.0f, 0.72f, 0.36f}, 1.0f, false);
    };
    house(47, 97, 7, {0.84f, 0.76f, 0.62f}, {0.54f, 0.26f, 0.20f});
    house(68, 98, 8, {0.74f, 0.60f, 0.48f}, {0.46f, 0.24f, 0.20f});
    house(108, 97, 8, {0.80f, 0.74f, 0.68f}, {0.50f, 0.28f, 0.22f});
    p.wall(87, 84, 91, 98, {0.74f, 0.71f, 0.68f}, Texture::Stone, 8);
    for (int j = 0; j < 7; ++j) p.box(87 + j / 3, 83 - j, 91 - j / 3, 83 - j, p.snowy({0.30f, 0.36f, 0.44f}, 0.5f));
    p.lamp(89, 87, {1.0f, 0.80f, 0.46f}, lamp);
    house(92, 98, 7, {0.76f, 0.72f, 0.68f}, {0.42f, 0.30f, 0.28f});
    Painter::TreeStyle sapling;
    sapling.crown = {0.26f, 0.42f, 0.17f};
    for (const auto& [x, height] : {std::pair{61.0f, 13.0f}, {80.0f, 11.0f}, {103.0f, 14.0f}, {123.0f, 12.0f}})
        p.tree(x, 99, height, static_cast<uint32_t>(x), sapling);
    p.mist(84, 104, 0.14f + 0.25f * L.fog, 11);

    // The viaduct: rusticated stone, arches lit on one side of the opening.
    p.depth = 0.06f;
    const Rgb stone{0.64f, 0.56f, 0.48f};
    for (int x = Portal - 2; x < 128; ++x) {
        const int from_pier = (x - FirstPier + 10 * Pitch) % Pitch;  // 0 at a pier's centre
        const float across = (from_pier - Pitch * 0.5f), radius = Pitch * 0.5f - PierHalf;
        const bool open = std::fabs(across) <= radius - 0.2f;
        const float crown = open ? 82 - std::sqrt(std::max(0.0f, radius * radius - across * across)) : 200.0f;
        for (int y = Rail + 1; y < 108; ++y) {
            if (open && y >= crown) {
                // The underside shows on the side turned to the viewer.
                const float inner = p.side < 0 ? radius - across : across + radius;
                if (inner < 1.6f && y < 106)
                    p.dot(x, y, scale(stone, 0.34f));
                else if (y - crown < 1.4f)
                    p.dot(x, y, scale(stone, 0.42f));
                continue;
            }
            float f = Painter::texture(Texture::Stone, x, y, 6);
            const float ring = open ? crown - y : 9.0f;
            if (ring < 2.6f)
                f = 1.12f * ((x + y) % 3 == 0 ? 0.72f : 1.0f);  // the arch ring of cut stones
            if (!open && y > 74) {
                const int at = from_pier > PierHalf ? from_pier - Pitch : from_pier;  // -PierHalf .. PierHalf
                f *= 1.0f + 0.09f * p.side * at;
                f *= 1.0f - 0.10f * std::max(0.0f, (y - 92) / 14.0f);
            }
            if (y > 102)
                f *= 0.70f;  // the wet foot
            Rgb c = scale(stone, f);
            c = mix(c, {0.28f, 0.34f, 0.20f}, 0.45f * smoothstep(0.58f, 0.80f, soft_noise(x * 0.18f, y * 0.10f, 15)) * bare);
            p.dot(x, y, c);
        }
    }
    p.box(Portal - 2, Rail + 5, 127, Rail + 5, scale(stone, 0.55f));
    p.box(Portal - 2, Rail + 4, 127, Rail + 4, scale(stone, 1.30f));
    p.box(Portal - 2, Rail + 1, 127, Rail + 1, scale(stone, 1.42f));
    p.box(Portal - 2, Rail, 127, Rail, {0.30f, 0.26f, 0.26f});
    for (int x = Portal; x < 128; x += 2) p.dot(x, Rail, {0.56f, 0.54f, 0.54f});
    p.snow_ledge(Portal - 2, 127, Rail + 1, false);

    // The river: what stands above it, stretched and broken by the current.
    p.depth = 0.10f;
    for (int y = WaterTop; y < 128; ++y) {
        const float v = (y - WaterTop) / static_cast<float>(128 - WaterTop);
        const Rgb deep = mix(from_env(L.sky(0.75f - 0.5f * v)), p.lit({0.10f, 0.22f, 0.28f}), 0.42f + 0.25f * v);
        for (int x = 0; x < 128; ++x) {
            const int from_pier = (x - FirstPier + 10 * Pitch) % Pitch;
            if (y < 108 && std::min(from_pier, Pitch - from_pier) <= PierHalf + (y > 105))
                continue;  // piers stand in the water
            bg.set(x, y, scale(deep, 0.94f + 0.10f * soft_noise(x * 0.06f, y * 0.5f, 13)));
        }
    }
    const std::vector<float> above = bg.px;
    p.mirror(108, 128, above, [&](int, int y) { return 0.66f - 0.32f * (y - 108) / 20.0f - 0.2f * L.fog; });
    for (int x = 0; x < 128; ++x) {  // foam round the piers
        const int from_pier = (x - FirstPier + 10 * Pitch) % Pitch;
        if (std::min(from_pier, Pitch - from_pier) <= PierHalf + 1)
            p.dot(x, 108, {0.70f, 0.80f, 0.84f}, 0.35f);
    }
    const std::vector<float> waterStage = bg.px;

    // The hillside with the tunnel on the left, trees on it and in front.
    p.depth = 0.0f;
    auto edge = [](int y) {
        return 17 + 12 * smoothstep(50, 66, static_cast<float>(y)) - 4 * smoothstep(70, 92, static_cast<float>(y)) +
               9 * smoothstep(100, 128, static_cast<float>(y));
    };
    for (int y = 46; y < 128; ++y) {
        const float to = edge(y) + 2.4f * soft_noise(1, y * 0.4f, 9);
        for (int x = 0; x < to; ++x) {
            const float top = 47 + 0.022f * x * x;
            if (y < top)
                continue;
            const float rock = soft_noise(x * 0.20f, y * 0.12f, 19), v = (y - 46) / 82.0f;
            Rgb c = mix(p.grass({0.27f, 0.42f, 0.18f}), {0.46f, 0.42f, 0.38f}, smoothstep(0.58f, 0.68f, rock));
            c = scale(p.snowy(c, y < 100 ? 0.95f : 0.80f),
                      (y - top < 1.5f ? 1.25f : 0.94f - 0.34f * v) * (0.80f + 0.36f * soft_noise(x * 0.3f, y * 0.3f, 20)));
            p.dot(x, y, c);
        }
    }
    for (int y = Rail - 16; y <= Rail; ++y)
        for (int x = Portal - 19; x <= Portal + 1; ++x) {  // the portal of cut stone
            const float u = x + 0.5f - MouthX, d = std::sqrt(u * u + std::pow(std::min(0.0f, y - (Rail - 7.0f)), 2.0f));
            if (d < MouthRadius)
                bg.set(x, y, scale({0.05f, 0.05f, 0.07f}, 0.4f + 0.5f * std::max(0.0f, u / 6)));
            else if (d < 8.4f)
                p.dot(x, y, scale(stone, 1.12f * ((x * 2 + y) % 4 == 0 ? 0.70f : 1.0f)));
            else if (std::fabs(u) < 9.6f && y > Rail - 14)
                p.dot(x, y, scale(stone, 0.86f * Painter::texture(Texture::Stone, x, y, 3)));
        }
    p.box(Portal - 19, Rail - 15, Portal + 1, Rail - 14, scale(stone, 1.25f));
    p.snow_ledge(Portal - 19, Portal + 1, Rail - 16, true);
    p.conifer(5, 53, 24, 3);
    p.conifer(14, 52, 17, 5);
    p.conifer(1, 82, 26, 7);
    Painter::TreeStyle near_tree;
    near_tree.crown = {0.26f, 0.44f, 0.16f};
    p.tree(10, 110, 34, 12, near_tree);
    for (int i = 0; i < 8; ++i)
        p.foliage(3.0f + i * 5.0f, 123 + (i % 3), 5.0f, 4.0f, p.leaves({0.16f, 0.32f, 0.12f}, 0.8f), 400U + i, 1.0f - 0.55f * L.winter);
    p.conifer(121, 133, 42, 17);
    p.conifer(109, 134, 27, 19);
    // The signal at the tunnel: a white post and a red lamp.
    p.box(Portal + 5, Rail - 13, Portal + 5, Rail - 1, {0.72f, 0.70f, 0.68f});
    p.box(Portal + 6, Rail - 13, Portal + 9, Rail - 12, {0.80f, 0.20f, 0.14f});
    bg.set(Portal + 5, Rail - 14, {1.0f, 0.26f, 0.16f});
    bg.glow(Portal + 5.5f, Rail - 13.5f, 6, {0.80f, 0.14f, 0.08f}, 0.20f + 0.30f * L.night);

    sky_ = open_sky(bg, skyStage);
    water_.assign(128 * 128, 0);
    for (size_t i = WaterTop * 128; i < water_.size(); ++i) {
        const int x = static_cast<int>(i % 128), y = static_cast<int>(i / 128), from_pier = (x - FirstPier + 10 * Pitch) % Pitch;
        water_[i] = unchanged(bg, waterStage, i) && (y > 108 || std::min(from_pier, Pitch - from_pier) > PierHalf + 1);
    }
    backdrop_ = std::move(bg.px);
}

void RailwayViaductScene::draw_water(float raw_dt, float front, bool train)
{
    const auto& L = env();
    const float sx = cv_.w / 128.0f, sy = cv_.h / 128.0f, W = static_cast<float>(cv_.w);
    const MaskedLight water(cv_, water_);
    const auto streak = [&](float x, float y, float length, Rgb color, float alpha) { water.streak(x, y, length, color, alpha); };
    const float calm = 1.0f - 0.6f * L.fog;

    // Slow ripples catch the sky.
    const Rgb sheen = mix(from_env(L.sky(0.55f)), {0.8f, 0.88f, 1.0f}, 0.2f + 0.3f * L.night);
    for (uint32_t i = 0; i < 48; ++i) {
        const float y = 103 + 25 * hash01(4 * i);
        const float x = 4 + 120 * hash01(4 * i + 1) + 2.5f * std::sin(t_ * 0.35f + i * 1.9f);
        const float pulse = 0.55f + 0.45f * std::sin(t_ * (0.8f + 0.5f * hash01(4 * i + 2)) + i * 2.3f);
        streak(x, y, 2 + 7 * hash01(4 * i + 3), sheen, (0.05f + 0.07f * L.night) * pulse * calm);
    }

    // The sun or moon leaves a glittering path below it.
    const bool moon = L.night > 0.5f;
    const float lightX = (moon ? Environment::moon_point(L, W, Horizon * sy).x : Environment::sun_point(L, W, Horizon * sy).x) / sx;
    const float pathVis = (moon ? 0.7f * L.moon_light + 0.25f * L.night : std::clamp((L.sun_elevation + 2.0f) / 4.0f, 0.0f, 1.0f)) *
                          (1.0f - 0.9f * L.overcast) * calm;
    const Rgb pathColor = moon ? Rgb{0.78f, 0.85f, 1.0f} : mix(from_env(L.sun_color), {1.0f, 0.95f, 0.85f}, 0.5f);
    water.light_path(t_, lightX, WaterTop, 103, 3.0f, 10.0f, pathColor, pathVis);

    // Lit carriage windows trail wavering reflections across the river.
    const float lamp = std::min(1.0f, L.lamp() * 1.6f);
    if (train && lamp > 0.03f)
        for (int car = 0; car < 3; ++car)
            for (int window = 0; window < 4; ++window) {
                const float x = front - 27 - car * 20 - window * 4;
                if (x < Portal)
                    continue;
                for (int y = 109; y < 128; ++y) {
                    const float shimmer = 0.5f + 0.5f * std::sin(t_ * 2.6f + y * 1.7f + window * 2.1f + car);
                    const float drift = 1.3f * std::sin(y * 0.8f + t_ * 1.7f);
                    water.soft(x + drift, static_cast<float>(y), {1.0f, 0.66f, 0.32f},
                               0.34f * lamp * shimmer * (1 - (y - 109) / 22.0f) * calm);
                }
            }

    // Raindrops ring the surface.
    for (auto& r : ripples_) {
        r.r += raw_dt * 5.0f;
        r.life -= raw_dt * 1.1f;
    }
    std::erase_if(ripples_, [](const Ripple& r) { return r.life <= 0.0f; });
    if (rnd() < raw_dt * 30.0f * L.rain && ripples_.size() < 30)
        ripples_.push_back({4 + 120 * rnd(), 108 + 19 * rnd(), 0.3f, 1.0f});
    const Rgb ring = mix(sheen, {1, 1, 1}, 0.3f);
    for (const auto& r : ripples_) {
        streak(r.x - r.r - 1, r.y, 1.5f, ring, 0.25f * r.life);
        streak(r.x + r.r, r.y, 1.5f, ring, 0.25f * r.life);
    }
}

void RailwayViaductScene::draw_train(float front)
{
    const auto& L = env();
    Painter p(cv_, L);
    const float lamp = p.lamps();
    const int nose = static_cast<int>(std::floor(front));
    // One pixel of the train, `back` behind the nose and `up` above the rail.
    // It comes out through the dark opening of the portal: clipped to the arch in its
    // left half, in front of the stones from the middle on, and shaded while inside.
    auto dot = [&](int back, int up, Rgb c) {
        const int x = nose - back, y = Rail - up;
        const float u = x + 0.5f - MouthX, rise = std::min(0.0f, y - (Rail - 7.0f));
        if (u < 0.0f && u * u + rise * rise >= MouthRadius * MouthRadius)
            return;
        cv_.set(x, y, scale(c, std::clamp((u + MouthRadius) / (2 * MouthRadius), 0.15f, 1.0f)));
    };
    auto part = [&](int back0, int back1, int up0, int up1, Rgb albedo) {
        const Rgb c = subject(albedo);
        for (int up = up0; up <= up1; ++up)
            for (int back = back0; back <= back1; ++back) dot(back, up, up == up1 ? scale(c, 1.35f) : up == up0 ? scale(c, 0.72f) : c);
    };
    const Rgb steel{0.20f, 0.22f, 0.26f}, green{0.13f, 0.34f, 0.24f}, brass{0.92f, 0.70f, 0.32f}, red{0.70f, 0.16f, 0.13f};
    // Engine: boiler with brass bands, funnel, dome, cab and tender.
    part(1, 12, 3, 7, green);
    part(0, 1, 3, 7, steel);
    part(0, 13, 2, 2, red);
    for (int back : {4, 8, 11})
        for (int up = 3; up <= 7; ++up) dot(back, up, subject(scale(brass, up == 7 ? 1.1f : 0.72f)));
    part(2, 3, 8, 10, steel);
    part(1, 4, 11, 11, steel);
    part(6, 7, 8, 8, brass);
    part(12, 16, 3, 10, green);
    part(11, 17, 11, 11, steel);
    for (int up : {7, 8, 9})
        for (int back : {13, 14, 15}) dot(back, up, mix(subject({0.22f, 0.24f, 0.28f}), {1.0f, 0.62f, 0.26f}, std::max(0.35f, lamp)));
    part(18, 23, 3, 7, green);
    part(18, 23, 8, 8, {0.09f, 0.08f, 0.09f});
    const float turn = front * 0.55f;
    for (int wheel : {3, 7, 11})
        for (int i = -1; i <= 1; ++i)
            for (int j = 0; j <= 2; ++j)
                dot(wheel + i, j, subject(i == 0 && j == 1 ? brass : scale(red, 0.55f + 0.25f * std::sin(turn + i * 1.6f + j))));
    for (int wheel : {15, 19, 22})
        for (int j = 0; j <= 1; ++j) dot(wheel, j, subject(steel));
    // The coupling rod goes round with the wheels.
    const int rod = 1 + static_cast<int>(std::lround(0.7f * std::sin(turn)));
    for (int back = 3; back <= 11; ++back) dot(back, rod, subject({0.72f, 0.72f, 0.74f}));

    // Three carriages, crimson and cream, their windows lit from dusk.
    const auto sky = L.sky(0.4f);
    const Rgb glass = mix(subject({0.20f, 0.26f, 0.32f}), {sky.r, sky.g, sky.b}, 0.4f);
    for (int car = 0; car < 3; ++car) {
        const int at = 25 + car * 20;
        part(at, at + 18, 2, 5, {0.62f, 0.15f, 0.16f});
        part(at, at + 18, 6, 9, {0.92f, 0.84f, 0.66f});
        part(at, at + 18, 10, 10, {0.40f, 0.38f, 0.42f});
        if (L.snow_cover > 0.3f)
            for (int back = at; back <= at + 18; ++back) dot(back, 11, subject({0.92f, 0.95f, 1.0f}));
        for (int w = 0; w < 5; ++w)
            for (int i = 0; i < 2; ++i)
                for (int up = 7; up <= 8; ++up)
                    dot(at + 1 + w * 4 - (w == 4) + i, up, mix(glass, scale({1.0f, 0.74f, 0.38f}, up == 8 ? 1.0f : 0.86f), lamp));
        for (int wheel : {3, 5, 13, 15})
            for (int j = 0; j <= 1; ++j) dot(at + wheel, j, subject(steel));
        dot(at + 19, 3, subject(steel));
    }
    // Light from the windows on the parapet, the lamp on the smokebox ahead.
    if (nose >= Portal) {
        for (int up : {5, 6}) dot(0, up, mix(subject(brass), {1.0f, 0.93f, 0.70f}, lamp));
        cv_.glow(front, Rail - 5.0f, 9 + 6 * L.fog, {1.0f, 0.84f, 0.54f}, lamp * (0.34f + 0.2f * L.fog));
        p.shine(front + 11, Rail + 1.0f, 18, 4, {1.0f, 0.78f, 0.46f}, 1.1f * lamp);
    }
    for (int car = 0; car < 3; ++car)
        if (const float x = front - 34 - car * 20; x > Portal)
            p.shine(x, Rail + 3.0f, 12, 6, {1.0f, 0.66f, 0.32f}, 0.75f * lamp);
}

bool RailwayViaductScene::render(rgb_matrix::FrameCanvas* canvas)
{
    float dt = 0.0f;
    begin_frame(dt);
    const float raw = std::clamp(static_cast<float>(frame_context().delta_seconds), 0.0f, 0.1f);
    const auto& L = env();
    if (environment_changed(backdropKey_) || backdrop_.empty())
        build_backdrop();
    cv_.px = backdrop_;
    paint_music_layer(&sky_, music_bars(Horizon - 14, 40.0f));
    // Clouds drift behind the ridges.
    paint_clouds_behind(cv_, backdrop_, sky_, L, t_, Horizon, 3, 42, 7);

    cycle_ = std::fmod(cycle_ + dt, CycleSeconds);
    const float front = 16 + 13 * cycle_;
    const bool train = front < 128 + 90;
    draw_water(raw, front, train);
    if (train)
        draw_train(front);
    // Steam from the funnel: born with the beat of the pistons, left behind
    // and thinning as the train moves on. It glows above the firebox at night.
    steam_ += dt * 5.0f;
    while (steam_ >= 1.0f) {
        steam_ -= 1.0f;
        if (train && front - 3 > Portal && front < 150)
            smoke_.push_back({front - 2.5f, Rail - 12.0f, 0.0f, rnd()});
    }
    const Rgb vapour = mix(subject({0.94f, 0.93f, 0.95f}), from_env(L.haze), 0.25f);
    for (auto& q : smoke_) {
        q.life += raw;
        q.x += (L.wind * 4.0f - 2.0f) * raw;
        const float y = q.y - 5.5f * q.life + 0.35f * q.life * q.life + 1.2f * std::sin(q.life * 1.5f + q.seed * 6);
        const Rgb lit_by_fire = mix(vapour, {1.0f, 0.66f, 0.38f}, 0.45f * L.lamp() * std::max(0.0f, 1.0f - q.life));
        cv_.puff(q.x, y, 1.9f + 1.5f * q.life, lit_by_fire, 0.62f * std::max(0.0f, 1.0f - q.life / 5.5f));
    }
    std::erase_if(smoke_, [](const Smoke& q) { return q.life > 5.5f; });

    Environment::paint_fog(surface(), L, t_, 52, 128, -0.40f * L.fog);
    drift_.update(raw, L, 128, 128, [](float) { return 116.0f; }, 0.7f);
    drift_.draw(surface(), L);
    paint_weather(raw, Horizon);
    present(canvas);
    wait_until_next_frame();
    return true;
}

Scenes::SceneDescriptor RailwayViaductScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "railway";
    d.tags = {"scenery", "landscape", "calm", "fits:dusk", "fits:night", "fits:fog", "fits:snow"};
    d.intensity = 0.16f;
    d.motion = 0.16f;
    d.music_affinity = 0.05f;
    d.performance_cost = 0.3f;
    environment_->add_variants(d);
    music_layer_->describe(d);
    return d;
}

}  // namespace Hobbies
