#include "RiverVillageScene.h"

#include <chrono>

#include "Backdrop.h"

namespace Hobbies {
namespace {
constexpr int River = 98;      // the waterline below the quay wall
constexpr float Walk = 93.0f;  // where people walk along the quay
constexpr int Rail = 69;       // top of the railway embankment
constexpr float BridgeL = 62.0f, BridgeR = 134.0f;
constexpr Rgb Amber{1.0f, 0.66f, 0.26f};

struct House {
    int x0, x1, eaves, ridge;
    bool upper;  // two storeys
};
constexpr std::array<House, 5> Houses{
    {{-6, 13, 80, 72, false}, {17, 41, 74, 63, true}, {46, 64, 80, 71, false}, {69, 93, 75, 64, true}, {98, 122, 79, 69, false}}};
struct Pane {
    int x, y, w, h;
};
// Paper windows; people come and go behind them.
constexpr std::array<Pane, 14> Panes{{{1, 84, 4, 6},
                                      {7, 84, 4, 6},
                                      {20, 77, 5, 5},
                                      {27, 77, 5, 5},
                                      {34, 77, 5, 5},
                                      {20, 86, 6, 5},
                                      {33, 86, 6, 5},
                                      {49, 84, 5, 6},
                                      {57, 84, 5, 6},
                                      {72, 78, 5, 5},
                                      {79, 78, 5, 5},
                                      {86, 78, 5, 5},
                                      {101, 83, 5, 6},
                                      {113, 83, 5, 6}}};
constexpr std::array<int, 6> Lanterns{{15, 30, 44, 66, 95, 124}};

float deck(float x)
{
    const float u = (x - BridgeL) / (BridgeR - BridgeL);
    return 112.0f - 13.0f * std::sin(std::clamp(u, 0.0f, 1.0f) * kPi);
}
}  // namespace

RiverVillageScene::RiverVillageScene()
{
    use_environment({Environment::TimeOfDay::Dusk, Environment::Weather::Clear, Environment::Season::Spring});
    use_music_layer();
}

void RiverVillageScene::initialize(int width, int height)
{
    HobbySceneBase::initialize(width, height);
    use_art_canvas();
    view_.clear();
    drift_.reset();
}

// ---------------------------------------------------------------- painting
void RiverVillageScene::paint_view()
{
    const auto& L = env();
    Canvas bg;
    bg.resize(128, 128);
    const Environment::Surface s{bg.px.data(), 128, 128, 1.0f};
    Environment::paint_sky(s, L, 70);
    Environment::paint_stars(s, L, 52, 1.3f, 31, 80);
    Environment::paint_sun(s, L, Environment::sun_point(L, 128, 66), 5.5f);
    Environment::paint_moon(s, L, Environment::moon_point(L, 128, 66), 4.5f);
    const std::vector<float> sky = bg.px;
    Painter p(bg, L);
    // The volcano, sweeping out at the foot, above hazy ridges.
    p.depth = 0.55f;
    RangeStyle cone;
    cone.snow_row = 33 + 14 * L.winter - 6 * L.summer;
    cone.haze = 0.50f;
    cone.curve = 0.011f;
    cone.rock = {0.36f, 0.35f, 0.50f};
    cone.seed = 23;
    paint_range(p, {{82, 11, 1.18f, 1.14f}}, 74, cone);
    p.depth = 0.42f;
    const std::array<float, 3> bases{{58, 63, 68}};
    for (size_t row = 0; row < bases.size(); ++row) {
        p.depth = 0.44f - 0.12f * row;
        const auto top = [&](float x) {
            const float hill_side = row == 2 ? 0.0f : 9.0f * smoothstep(52, 4, x);
            return bases[row] - hill_side + 2.6f * std::sin(x * 0.10f + row * 2.0f) + 1.6f * std::sin(x * 0.23f + row);
        };
        for (int x = 0; x < 128; ++x)
            for (int y = static_cast<int>(top(x + 0.5f)); y < 80; ++y)
                p.dot(x, y, p.snowy(scale(p.leaves({0.20f, 0.33f, 0.20f}, 0.6f), 0.7f + 0.6f * soft_noise(x * 0.2f, y * 0.3f, 7)), 0.8f));
        for (int i = 0; i < 40; ++i) {
            const auto id = static_cast<uint32_t>(row * 401 + i * 13);
            const float x = i * 3.3f + 2 * hash01(id), tall = (6 + 1.5f * row) * (0.8f + 0.5f * hash01(id + 1));
            if (hash01(id + 2) < 0.30f)
                p.tree(x, top(x) + 3, tall, id, {{0.34f, 0.46f, 0.20f}, {0.32f, 0.23f, 0.18f}, 0.42f, 1.0f, hash01(id + 3) < 0.6f});
            else
                p.conifer(x, top(x) + 3, tall, id, {0.12f, 0.28f, 0.20f});
        }
        if (L.rain < 0.5f)
            p.mist(bases[row] - 4, bases[row] + 9, 0.38f - 0.10f * row + 0.2f * L.twilight, 51 + static_cast<uint32_t>(row));
    }
    // The pagoda on its hill: roofs curl up at the corners.
    p.depth = 0.10f;
    bg.capsule(22, 15, 0.5f, 22, 27, 0.6f, p.lit({0.72f, 0.56f, 0.26f}));
    for (int y : {17, 20, 23}) p.box(21, y, 23, y, {0.80f, 0.62f, 0.28f});
    for (int i = 0; i < 4; ++i) {
        const int eave = 33 + i * 10, half = 8 + i * 2, body = 4 + i;
        p.wall(22 - body, eave + 1, 22 + body, eave + 7, {0.80f, 0.68f, 0.52f}, Texture::Plaster, 60 + i);
        for (int x : {22 - body, 22, 22 + body}) p.box(x, eave + 1, x, eave + 7, {0.56f, 0.16f, 0.12f});
        p.box(22 - body - 1, eave + 7, 22 + body + 1, eave + 7, {0.60f, 0.17f, 0.12f});
        for (int x : {22 - body + 2, 22 + 2}) {
            p.box(x, eave + 3, x + body - 3, eave + 5, {0.20f, 0.14f, 0.13f});
            for (int j = eave + 3; j <= eave + 5; ++j)
                for (int k = x; k <= x + body - 3; ++k) p.lamp(k, j, scale(Amber, j == eave + 3 ? 0.75f : 1.0f), p.lamps());
        }
        p.roof(eave - 4, 22 - body + 2, 22 + body - 2, eave, 22 - half, 22 + half, {0.26f, 0.32f, 0.42f}, false, 70 + i);
        for (int side : {-1, 1}) {
            p.dot(22 + side * (half + 1), eave - 1, {0.34f, 0.40f, 0.52f});
            p.dot(22 + side * (half + 2), eave - 2, {0.44f, 0.50f, 0.62f});
        }
        p.snow_ledge(22 - half, 22 + half, eave, true);
    }
    // The railway on its stone embankment.
    p.depth = 0.08f;
    for (int y = Rail; y < 84; ++y)
        for (int x = 0; x < 128; ++x)
            p.dot(x, y, scale(p.snowy({0.42f, 0.40f, 0.42f}, y < Rail + 2 ? 0.9f : 0.1f), Painter::texture(Texture::Stone, x, y, 9)));
    p.box(0, Rail, 127, Rail, p.snowy({0.24f, 0.20f, 0.20f}, 0.4f));
    open_ = open_sky(bg, sky);
    view_ = std::move(bg.px);
}

void RiverVillageScene::paint_town()
{
    const auto& L = env();
    town_ = bake(128, 128, [&](Canvas& cv) {
        Painter p(cv, L);
        const Rgb timber{0.30f, 0.17f, 0.12f}, tiles{0.27f, 0.33f, 0.44f};
        // Gardens between the houses.
        for (int y = 82; y < 92; ++y)
            for (int x = 0; x < 128; ++x)
                if (y > 83 + 2 * soft_noise(x * 0.2f, 1, 3))
                    p.dot(x, y, p.snowy(scale(p.grass({0.28f, 0.46f, 0.18f}), 0.6f + 0.6f * grain(x, y, 4)), 0.9f));
        for (const auto& [x, tall, seed] : {std::array{15, 25, 3}, {43, 27, 8}, {66, 24, 14}, {95, 29, 21}, {125, 34, 5}})
            p.tree(static_cast<float>(x), 92, static_cast<float>(tall), static_cast<uint32_t>(seed),
                   {{0.33f, 0.52f, 0.20f}, {0.30f, 0.20f, 0.16f}, 0.40f, 1.0f, true});
        for (size_t i = 0; i < Houses.size(); ++i) {
            const auto& h = Houses[i];
            const Rgb plaster = i % 2 ? Rgb{0.88f, 0.76f, 0.58f} : Rgb{0.74f, 0.52f, 0.36f};
            p.wall(h.x0, h.eaves, h.x1, 91, plaster, i % 2 ? Texture::Plaster : Texture::Planks, 20 + static_cast<uint32_t>(i));
            for (int x = h.x0; x <= h.x1; x += 6) p.box(x, h.eaves, x, 91, timber);
            p.box(h.x1, h.eaves, h.x1, 91, scale(timber, 0.8f));
            p.box(h.x0, 91, h.x1, 91, {0.36f, 0.33f, 0.34f});
            if (h.upper) {  // a small roof over the shop front
                p.roof(82, h.x0, h.x1, 84, h.x0 - 2, h.x1 + 2, scale(tiles, 1.1f), false, 30 + static_cast<uint32_t>(i));
                p.snow_ledge(h.x0 - 2, h.x1 + 2, 84, true);
                const int door = (h.x0 + h.x1) / 2;
                p.box(door - 3, 85, door + 3, 91, {0.16f, 0.10f, 0.09f});
                for (int x = door - 3; x <= door + 3; ++x)  // cloth over the door
                    for (int y = 85; y < 88; ++y)
                        p.dot(x, y,
                              (x - door + 3) % 3 == 2 ? Rgb{0.10f, 0.10f, 0.18f}
                              : i == 1                ? Rgb{0.20f, 0.36f, 0.66f}
                                                      : Rgb{0.78f, 0.22f, 0.18f});
            }
            const int in = (h.eaves - h.ridge) / 2;
            p.roof(h.ridge, h.x0 + in, h.x1 - in, h.eaves, h.x0 - 3, h.x1 + 3, tiles, false, 40 + static_cast<uint32_t>(i));
            p.box(h.x0 + in - 1, h.ridge - 1, h.x1 - in + 1, h.ridge - 1, mix({0.40f, 0.46f, 0.58f}, {0.94f, 0.96f, 1.0f}, L.snow_cover));
            for (int side : {0, 1}) p.dot(side ? h.x1 + 4 : h.x0 - 4, h.eaves - 1, {0.38f, 0.44f, 0.56f});
            p.snow_ledge(h.x0 - 3, h.x1 + 3, h.eaves, true);
        }
        for (const auto& w : Panes) {
            p.box(w.x - 1, w.y - 1, w.x + w.w, w.y + w.h, timber);
            for (int y = 0; y < w.h; ++y)
                for (int x = 0; x < w.w; ++x)
                    p.dot(w.x + x, w.y + y,
                          x == w.w / 2 || y == w.h / 2 ? scale(timber, 1.3f)
                                                       : mix({0.86f, 0.82f, 0.72f}, {0.52f, 0.54f, 0.60f}, 0.25f + 0.4f * p.lamps()));
        }
        // Shrubs, then the paved quay with its stone wall.
        for (int i = 0; i < 9; ++i) p.foliage(3 + i * 15.5f, 91, 3.6f, 2.2f, p.leaves({0.26f, 0.42f, 0.18f}), 80 + i, 1.0f);
        for (int y = 92; y < River; ++y)
            for (int x = 0; x < 128; ++x) {
                const bool flat = y < 95;
                Rgb c = flat ? scale({0.60f, 0.54f, 0.50f}, (x + y * 3) % 7 == 0 ? 0.72f : 0.88f + 0.2f * grain(x / 7, y, 5))
                             : scale({0.42f, 0.39f, 0.40f}, Painter::texture(Texture::Stone, x, y - 95, 6) * (y == 95 ? 1.3f : 0.9f));
                c = p.snowy(c, flat ? 0.75f : 0.2f);
                const auto up = L.sky(0.8f);
                p.cv.set(x, y,
                         mix(p.lit(c), {up.r, up.g, up.b},
                             flat ? 0.45f * L.wetness * (1 - L.snow_cover) * (0.4f + 0.6f * grain(x / 3, y, 7)) : 0.0f));
            }
        for (int x = 47; x < 56; ++x)  // steps down to the water
            for (int y = 95; y < River; ++y) p.dot(x, y, scale({0.62f, 0.57f, 0.54f}, (y + x / 3) % 2 ? 0.62f : 1.0f));
        for (int x : Lanterns) {
            p.box(x, 85, x, 93, scale(timber, 0.9f));
            p.box(x - 1, 84, x + 1, 84, {0.18f, 0.13f, 0.13f});
            p.box(x - 1, 85, x + 1, 88, {0.86f, 0.22f, 0.12f});
        }
    });
    // The red bridge, near enough to see its rails.
    bridge_ = bake(128, 40, [&](Canvas& cv) {
        Painter p(cv, L);
        constexpr int Off = 88;
        const Rgb red{0.86f, 0.17f, 0.11f};
        for (int x = static_cast<int>(BridgeL); x < 128; ++x) {
            const int y = static_cast<int>(deck(x + 0.5f)) - Off;
            for (int j = 0; j < 3; ++j) p.dot(x, y + j, scale(j == 0 ? p.snowy({0.58f, 0.36f, 0.24f}, 0.9f) : red, j == 2 ? 0.55f : 0.95f));
            const int under = static_cast<int>(1.5f + 9.0f * std::pow(std::fabs((x - 98) / 36.0f), 2.6f));
            for (int j = 3; j < 3 + under; ++j) p.dot(x, y + j, scale({0.52f, 0.13f, 0.10f}, 0.9f - 0.04f * j));
            p.dot(x, y - 5, mix(scale(red, 1.2f), {0.96f, 0.97f, 1.0f}, 0.9f * L.snow_cover));
            p.dot(x, y - 4, scale(red, 0.8f));
            p.dot(x, y - 2, scale(red, 0.9f));
        }
        for (int x = static_cast<int>(BridgeL); x < 128; x += 9) {
            const int y = static_cast<int>(deck(x + 0.5f)) - Off;
            p.box(x, y - 7, x + 1, y + 2, scale(red, 0.85f));
            p.box(x, y - 8, x + 1, y - 8, {0.92f, 0.72f, 0.30f});
        }
        for (int x : {80, 116})
            for (int y = static_cast<int>(deck(static_cast<float>(x))) - Off + 4; y < 38; ++y)
                p.box(x, y, x + 2, y, scale({0.50f, 0.13f, 0.10f}, 0.95f - 0.012f * y));
    });
    // A near bough hangs into the picture and wears the season.
    bough_ = bake(64, 44, [&](Canvas& cv) {
        Painter p(cv, L);
        p.side = L.sun_x < 0.5f ? -1.0f : 1.0f;
        const Rgb bark{0.26f, 0.17f, 0.14f};
        cv.capsule(64, 1, 2.2f, 38, 8, 1.3f, p.lit(bark));
        cv.capsule(38, 8, 1.3f, 14, 16, 0.6f, p.lit(bark));
        cv.capsule(48, 5, 1.0f, 40, 22, 0.5f, p.lit(bark));
        cv.capsule(28, 11, 0.8f, 20, 6, 0.4f, p.lit(bark));
        if (L.snow_cover > 0.05f)
            cv.capsule(62, 0, 0.8f, 16, 14, 0.5f, p.lit({0.95f, 0.97f, 1.0f}), L.snow_cover);
        const Rgb leaf =
            mix(mix(p.leaves({0.32f, 0.55f, 0.20f}), {0.98f, 0.68f, 0.80f}, 0.92f * L.spring), {0.90f, 0.26f, 0.12f}, 0.8f * L.autumn);
        const float cover = 1 - L.winter;
        for (const auto& [x, y, r] : {std::array{56.0f, 5.0f, 9.0f},
                                      {44.0f, 7.0f, 7.0f},
                                      {33.0f, 9.0f, 5.5f},
                                      {21.0f, 10.0f, 5.0f},
                                      {13.0f, 16.0f, 3.5f},
                                      {41.0f, 20.0f, 5.0f}})
            p.foliage(x, y, r, r * 0.62f, leaf, static_cast<uint32_t>(x), cover, 1.4f);
    });
}

// ---------------------------------------------------------------- drawing
void RiverVillageScene::draw_train(double seconds)
{
    // Two cream and vermilion cars pass behind the roofs every three minutes.
    const float front = static_cast<float>(std::fmod(seconds + 2.0, 180.0)) * 13;
    if (front > 190)
        return;
    const float lamp = env().lamp();
    for (int car = 0; car < 2; ++car) {
        const int x0 = static_cast<int>(front) - 26 - car * 28;
        for (int x = x0; x < x0 + 26; ++x)
            for (int y = Rail - 9; y < Rail; ++y) {
                const int in = x - x0, j = y - (Rail - 9);
                if ((in == 0 || in == 25) && j == 0)
                    continue;
                Rgb c = j == 0  ? Rgb{0.56f, 0.56f, 0.62f}
                        : j < 6 ? Rgb{0.96f, 0.86f, 0.66f}
                        : j < 8 ? Rgb{0.86f, 0.18f, 0.10f}
                                : Rgb{0.18f, 0.16f, 0.20f};
                Rgb paint = subject(scale(c, j == 1 ? 1.1f : 1.0f));
                if (j > 1 && j < 5 && in % 6 > 1 && in > 1 && in < 25)
                    paint = mix(lit({0.24f, 0.32f, 0.42f}), scale(Amber, j == 2 ? 0.8f : 1.05f), std::max(0.15f, lamp));
                if (j == 8 && in % 9 > 5)
                    paint = {0.05f, 0.05f, 0.07f};
                cv_.set(x, y, paint);
            }
    }
    cv_.set(static_cast<int>(front) - 1, Rail - 3, {1, 0.95f, 0.70f});
    cv_.glow(front + 1, Rail - 3, 9, {1, 0.88f, 0.56f}, 0.6f * lamp);
}

void RiverVillageScene::draw_windows(double seconds)
{
    const auto& L = env();
    const float evening = std::min(1.0f, L.lamp() * 1.6f);
    if (evening < 0.03f)
        return;
    Painter p(cv_, L);
    const auto cycle = static_cast<float>(std::fmod(seconds, 1200.0) / 1200.0);
    for (size_t i = 0; i < Panes.size(); ++i) {
        const auto& w = Panes[i];
        const float offset = hash01(static_cast<uint32_t>(i) * 117 + 3),
                    home = std::clamp(0.8f + 1.3f * std::sin(kTau * (cycle + offset)), 0.12f, 1.0f);
        const float on = std::clamp(evening * 1.8f - offset * 0.5f, 0.0f, 1.0f) * home;
        for (int y = 0; y < w.h; ++y)
            for (int x = 0; x < w.w; ++x) {
                const bool bar = x == w.w / 2 || y == w.h / 2;
                cv_.blend(w.x + x, w.y + y,
                          scale(i % 4 == 1 ? Rgb{1.0f, 0.58f, 0.24f} : Rgb{1.0f, 0.76f, 0.42f}, bar ? 0.55f : 1.05f - 0.05f * y), on);
            }
        cv_.glow(w.x + w.w * 0.5f, w.y + w.h * 0.5f, 8, Amber, 0.16f * on);
    }
    for (size_t i = 0; i < Lanterns.size(); ++i) {
        const float x = Lanterns[i] + 0.5f, flicker = 0.93f + 0.07f * std::sin(t_ * 5 + i * 2);
        p.shine(x, 91, 13, 8, {1.0f, 0.62f, 0.26f}, 0.9f * evening);
        for (int y = 85; y < 89; ++y)
            for (int k = -1; k < 2; ++k) cv_.blend(Lanterns[i] + k, y, k == 0 ? Rgb{1.0f, 0.82f, 0.44f} : Rgb{1.0f, 0.48f, 0.18f}, evening);
        cv_.glow(x, 87, 9, {1.0f, 0.50f, 0.20f}, 0.5f * evening * flicker);
    }
}

void RiverVillageScene::draw_river()
{
    const auto& L = env();
    const float stir = 1 + 1.2f * L.storm + 0.5f * L.rain + 0.4f * std::fabs(L.wind);
    const Rgb distant = mix(lit({0.12f, 0.34f, 0.42f}), from_env(L.sky(0.85f)), 0.30f),
              nearness = mix(lit({0.05f, 0.20f, 0.30f}), from_env(L.sky(0.2f)), 0.25f);
    for (int y = River; y < 128; ++y) {
        const float v = (y - River) / 30.0f;
        const float sway = (std::sin(y * 1.3f - t_ * 1.7f) * (0.4f + 1.6f * v) + 0.6f * std::sin(y * 0.41f + t_ * 0.9f)) * stir;
        const int from = std::max(0, River - 1 - static_cast<int>((y - River) * 1.75f)), shift = static_cast<int>(std::lround(sway));
        const Rgb deep = mix(distant, nearness, v);
        const float clear = 0.74f - 0.48f * v;
        for (int x = 0; x < 128; ++x) {
            const float* p = cv_.at(std::clamp(x + shift, 0, 127), from);
            cv_.set(x, y, {p[0] * clear + deep.r * (1 - clear), p[1] * clear + deep.g * (1 - clear), p[2] * clear + deep.b * (1 - clear)});
        }
    }
    // Glints run with the stream.
    const Rgb sheen = mix(from_env(L.sky(0.8f)), {1, 1, 1}, 0.25f);
    for (uint32_t i = 0; i < 42; ++i) {
        const float d = hash01(i * 5 + 1), y = River + 1 + 28 * d, wide = 2 + 6 * d;
        const float x = std::fmod(140 * hash01(i * 5 + 2) + t_ * (2.0f + 4 * d), 140.0f) - 8,
                    pulse = std::sin(t_ * (0.7f + hash01(i * 5 + 3)) + i);
        if (pulse > 0)
            for (int k = 0; k < static_cast<int>(wide); ++k)
                cv_.blend(static_cast<int>(x) + k, static_cast<int>(y), sheen, 0.36f * pulse * (0.4f + 0.6f * d));
    }
    // Lantern light trembles on the water.
    const float evening = std::min(1.0f, L.lamp() * 1.6f);
    if (evening > 0.03f)
        for (int x : Lanterns)
            for (int y = River + 1; y < 122; ++y) {
                const auto id = static_cast<uint32_t>(x * 131 + y * 17);
                const float tw = 0.5f + 0.5f * std::sin(t_ * (1.6f + 2 * hash01(id)) + 9 * hash01(id + 1)), fade = 1 - (y - River) / 26.0f;
                const float cx = x + 1.6f * std::sin(y * 0.8f + t_ * 1.8f + x);
                cv_.add(static_cast<int>(cx), y, {1.0f, 0.56f, 0.22f}, 0.75f * evening * fade * tw);
                cv_.add(static_cast<int>(cx) + (y % 2 ? 1 : -1), y, {1.0f, 0.50f, 0.20f}, 0.35f * evening * fade * tw);
            }
    if (L.rain > 0.05f)
        for (uint32_t i = 0; i < static_cast<uint32_t>(16 * L.rain); ++i) {
            const float beat = t_ * (1.1f + 0.6f * hash01(i)) + hash01(i + 40), u = fract(beat);
            const auto id = static_cast<uint32_t>(beat) * 97 + i * 131;
            const float x = 128 * hash01(id), y = River + 2 + 27 * hash01(id + 1), r = 0.6f + 3.2f * u;
            for (float side : {-1.0f, 1.0f}) {
                cv_.blend(static_cast<int>(x + side * r), static_cast<int>(y), sheen, 0.7f * (1 - u));
                cv_.blend(static_cast<int>(x + side * r * 0.5f), static_cast<int>(y + side * 0.3f * r), sheen, 0.6f * (1 - u));
            }
        }
}

void RiverVillageScene::draw_boat(double seconds)
{
    // A covered pleasure boat with lanterns under the eaves, poled downstream.
    const auto& L = env();
    const float x = static_cast<float>(std::fmod(seconds * 2.2 + 66.0, 190.0)) - 30, y = 121 + 0.5f * std::sin(t_ * 1.1f),
                rock = 0.4f * std::sin(t_ * 0.9f);
    const Rgb wood = subject({0.42f, 0.24f, 0.15f}), rail = subject({0.80f, 0.30f, 0.16f}),
              roof = from_env(L.subject(L.ground({0.30f, 0.34f, 0.44f}, 0.8f)));
    const float evening = std::min(1.0f, L.lamp() * 1.6f);
    for (int i = -15; i <= 15; ++i) {  // its reflection
        const int px = static_cast<int>(x + i + std::sin(t_ * 2 + i));
        for (int j = 0; j < 5; ++j) cv_.blend(px, static_cast<int>(y) + 1 + j, scale(wood, 0.5f), 0.55f - 0.10f * j);
    }
    for (int i = -17; i <= 17; ++i) {
        const float u = std::fabs(i) / 17.0f, sheer = y - 3 - 3.2f * u * u * u;
        for (int py = static_cast<int>(sheer); py <= static_cast<int>(y - 1.6f * u * u); ++py)
            cv_.set(static_cast<int>(x) + i, py,
                    py == static_cast<int>(sheer) ? rail : scale(wood, 0.8f + 0.3f * hash01(static_cast<uint32_t>(py * 7 + (i + 20) / 5))));
    }
    for (int i = -10; i <= 9; ++i)
        for (int j = 4; j < 10; ++j) {
            const bool post = (i + 10) % 5 == 0 || j == 9;
            cv_.set(static_cast<int>(x) + i, static_cast<int>(y + rock * 0.4f) - j,
                    post ? wood : mix(lit({0.34f, 0.26f, 0.22f}), {1.0f, 0.72f, 0.36f}, 0.92f * evening));
        }
    for (int i = -13; i <= 12; ++i) {
        const int top = static_cast<int>(y + rock * 0.4f) - 11 - (std::abs(i) < 9);
        for (int j = top; j < static_cast<int>(y + rock * 0.4f) - 9; ++j)
            cv_.set(static_cast<int>(x) + i, j, scale(roof, j == top ? 1.3f : (i + 20) % 3 ? 0.95f : 0.75f));
    }
    for (int k = 0; k < 4; ++k) {
        const float lx = x - 10.5f + k * 7, ly = y - 8 + 0.4f * std::sin(t_ * 2 + k);
        cv_.ellipse(lx, ly, 1.1f, 1.3f, 0, mix(subject({0.90f, 0.30f, 0.16f}), {1.0f, 0.70f, 0.34f}, evening));
        cv_.glow(lx, ly, 7, Amber, 0.35f * evening);
    }
    // The boatman leans into the pole.
    const float push = 0.5f + 0.5f * std::sin(t_ * 0.9f), bx = x - 14.5f;
    const Rgb coat = subject({0.20f, 0.32f, 0.56f}), straw = subject({0.88f, 0.72f, 0.40f});
    cv_.capsule(bx - 5 + 2 * push, y - 17, 0.4f, bx + 1.5f - 6 * push, y + 2, 0.4f, subject({0.66f, 0.52f, 0.30f}));
    cv_.capsule(bx, y - 5, 1.6f, bx + push, y - 11, 1.4f, coat);
    cv_.capsule(bx + push, y - 10.4f, 0.7f, bx - 2.6f + push, y - 9.4f, 0.6f, coat);
    cv_.ellipse(bx + 1.1f * push, y - 13, 1.4f, 1.5f, 0, subject({0.90f, 0.68f, 0.52f}));
    cv_.capsule(bx - 2.4f + 1.1f * push, y - 14, 0.5f, bx + 2.4f + 1.1f * push, y - 14, 0.5f, straw);
    cv_.ellipse(bx + 1.1f * push, y - 14.7f, 1.4f, 0.8f, 0, straw);
}

void RiverVillageScene::draw_stroller(float x, float ground, float size, float facing, uint32_t id)
{
    const auto& L = env();
    static constexpr std::array<Rgb, 6> robes{{{0.88f, 0.30f, 0.40f},
                                               {0.24f, 0.42f, 0.74f},
                                               {0.94f, 0.72f, 0.30f},
                                               {0.42f, 0.66f, 0.52f},
                                               {0.62f, 0.38f, 0.70f},
                                               {0.90f, 0.88f, 0.84f}}};
    static constexpr std::array<Rgb, 3> shades{{{0.94f, 0.22f, 0.20f}, {0.98f, 0.80f, 0.42f}, {0.36f, 0.56f, 0.86f}}};
    const Rgb robe = subject(robes[id % 6]), sash = subject(robes[(id + 2) % 6]), skin = subject({0.94f, 0.72f, 0.56f}),
              hair = subject({0.14f, 0.09f, 0.09f});
    const float step = std::sin(x * 1.5f / size), bob = 0.35f * std::fabs(step) * size, y = ground - bob;
    const Rgb rim{0.04f, 0.04f, 0.07f};
    cv_.ellipse(x, ground, 2.6f * size, 0.7f * size, 0, rim, 0.45f);
    cv_.capsule(x, y - 1.6f * size, 2.1f * size, x, y - 7 * size, 1.9f * size, rim, 0.45f);
    for (float side : {-1.0f, 1.0f})
        cv_.capsule(x + side * step * 1.2f * size, y - 1.2f * size, 0.55f * size, x + (side * step * 1.2f + 0.7f * facing) * size,
                    ground - 0.4f * size, 0.5f * size, hair);
    cv_.capsule(x + 0.2f * step * size, y - 1.8f * size, 1.75f * size, x, y - 6.6f * size, 1.25f * size, robe);
    cv_.capsule(x - 1.1f * size, y - 4.6f * size, 0.6f * size, x + 1.1f * size, y - 4.6f * size, 0.6f * size, sash);
    cv_.capsule(x + 0.2f * facing * size, y - 6.4f * size, 0.75f * size, x + (1.7f + 0.3f * step) * facing * size, y - 4.8f * size,
                0.65f * size, scale(robe, 0.82f));
    cv_.ellipse(x, y - 9 * size, 1.45f * size, 1.55f * size, 0, hair);
    cv_.ellipse(x + 0.5f * facing * size, y - 8.7f * size, 1.05f * size, 1.15f * size, 0, skin);
    cv_.ellipse(x - 0.7f * facing * size, y - 10.4f * size, 0.75f * size, 0.7f * size, 0, hair);
    const float wet = std::max(L.rain, L.snow);
    if (wet > 0.15f || id % 3 == 0) {  // a paper umbrella
        const Rgb paper = subject(shades[id / 2 % 3]);
        const float ux = x + 0.8f * facing * size, uy = y - 12.6f * size;
        cv_.capsule(x + 1.7f * facing * size, y - 5 * size, 0.3f, ux, uy, 0.3f, hair);
        for (int i = static_cast<int>(-4.6f * size); i <= static_cast<int>(4.6f * size); ++i) {
            const float u = i / (4.6f * size);
            const int top = static_cast<int>(uy - 1.9f * size * (1 - u * u)), low = static_cast<int>(uy + 0.6f * size);
            for (int py = top; py <= low; ++py)
                cv_.set(static_cast<int>(ux) + i, py, scale(paper, (std::abs(i) % 3 == 2 ? 0.74f : 1.0f) * (py == low ? 0.72f : 1.0f)));
        }
    }
    else if (L.lamp() > 0.1f && id % 3 == 1) {
        const float lx = x + 3.1f * facing * size, ly = y - 3.4f * size + 0.3f * step;
        cv_.ellipse(lx, ly, 1.0f * size, 1.2f * size, 0, {1.0f, 0.74f, 0.36f});
        cv_.glow(lx, ly, 8, Amber, 0.5f * L.lamp());
    }
}

void RiverVillageScene::draw_people(double seconds)
{
    const auto along = [&](double pace, double offset, float span, float from, bool back) {
        const auto u = static_cast<float>(std::fmod(seconds * pace + offset, span));
        return back ? from + span - u : from + u;
    };
    // In a storm most of them stay in.
    const bool storm = env().storm > 0.5f;
    if (!storm) {
        draw_stroller(along(3.1, 24, 150, -10, false), Walk, 0.78f, 1, 1);
        draw_stroller(along(3.1, 30, 150, -10, false), Walk, 0.74f, 1, 3);
        draw_stroller(along(2.6, 96, 164, -14, true), Walk + 0.6f, 0.78f, -1, 4);
    }
    bridge_.draw(cv_, 0, 88);
    for (const auto& [pace, offset, back, id] : {std::tuple{3.4, 62.0, false, 9u}, {2.8, 20.0, true, 7u}, {3.4, 69.5, false, 5u}}) {
        const float x = along(pace, offset, 130, 8, back);
        if (x < BridgeL + 3 || x > 134 || (storm && id != 9u))
            continue;
        draw_stroller(x, deck(x) + 0.6f, 1.08f, back ? -1.0f : 1.0f, id);
    }
    // The near rail hides their feet.
    const auto& L = env();
    const Rgb red = subject(from_env(L.ground({0.94f, 0.20f, 0.12f}, 0.0f)));
    for (int x = static_cast<int>(BridgeL); x < 128; ++x) {
        const int y = static_cast<int>(deck(x + 0.5f)) + 1;
        cv_.set(x, y - 2, mix(red, subject({0.95f, 0.97f, 1.0f}), 0.8f * L.snow_cover));
        if ((x - static_cast<int>(BridgeL)) % 9 < 2)
            for (int j = -3; j < 2; ++j) cv_.set(x, y + j, scale(red, 0.8f));
    }
}

bool RiverVillageScene::render(rgb_matrix::FrameCanvas* canvas)
{
    float dt = 0;
    begin_frame(dt);
    const auto& L = env();
    const auto& frame = frame_context();
    const float raw = std::clamp(static_cast<float>(frame.delta_seconds), 0.f, 0.1f);
    const double now = frame.deterministic ? frame.elapsed_seconds
                                           : std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count();
    const double seconds = now * speed_->get();
    if (environment_changed(key_) || view_.empty()) {
        paint_view();
        paint_town();
    }
    cv_.px = view_;
    paint_music_layer(&open_, music_bars(66, 52));
    paint_clouds_behind(cv_, view_, open_, L, t_, 66, 4, 34, 15);
    // A brief meteor on clear nights, once every eleven minutes.
    const float streak = static_cast<float>(std::fmod(seconds + 656.0, 660.0));
    if (streak < 1.f && L.night > 0.1f) {
        const float strength = L.night * (1 - L.overcast) * std::sin(streak * kPi);
        for (int i = 0; i < 12; ++i)
            cv_.add(static_cast<int>(108 - 47 * streak + i), static_cast<int>(6 + 18 * streak - 0.38f * i), {0.72f, 0.87f, 1.f},
                    strength * (1 - i / 12.f));
    }
    draw_train(seconds);
    town_.draw(cv_, 0, 0);
    // Smoke from two hearths.
    for (const auto& [sx, sy] : {std::pair{36.0f, 62.0f}, std::pair{116.0f, 68.0f}})
        for (int i = 0; i < 6; ++i) {
            const float u = fract(t_ * 0.08f + i / 6.0f + sx);
            cv_.puff(sx + (5 + 9 * L.wind) * u * u + std::sin(t_ * 0.5f + 5 * u), sy - 18 * u, 1.3f + 3.4f * u,
                     lit({0.84f, 0.84f, 0.88f}, 0.3f), 0.42f * (1 - u));
        }
    draw_windows(seconds);
    draw_river();
    // The bridge shows in the water below it.
    for (int y = 112; y < 128; ++y) {
        const int from = 2 * 113 - y - 88, shift = static_cast<int>(std::lround(1.3f * std::sin(y * 1.1f - t_ * 1.7f)));
        for (int x = static_cast<int>(BridgeL) + 2; x < 128; ++x) {
            const float* c = from >= 0 && from < bridge_.h
                                 ? &bridge_.px[static_cast<size_t>((from * 128 + std::clamp(x + shift, 0, 127)) * 4)]
                                 : nullptr;
            if (c && c[3] > 0.5f)
                cv_.blend(x, y, scale({c[0], c[1], c[2]}, 0.7f), 0.50f);
        }
    }
    if (L.fog > 0.02f)
        Environment::paint_fog(surface(), L, t_, 40, 120, -0.10f);
    draw_boat(seconds);
    draw_people(seconds);
    // Petals or leaves drift down and float away.
    const float litter = std::clamp(std::max(L.spring, L.autumn) - L.snow_cover, 0.0f, 1.0f);
    if (litter > 0.05f)
        for (uint32_t i = 0; i < 26; ++i) {
            const float y = River + 2 + 27 * hash01(i * 3 + 1),
                        x = std::fmod(134 * hash01(i * 3) + t_ * (2.2f + 2 * hash01(i * 3 + 2)), 134.0f) - 3;
            const Rgb c = L.autumn > L.spring ? (i % 3 ? Rgb{0.94f, 0.42f, 0.12f} : Rgb{0.80f, 0.18f, 0.10f})
                                              : (i % 2 ? Rgb{1.0f, 0.70f, 0.82f} : Rgb{1.0f, 0.88f, 0.92f});
            if (x < BridgeL || y > deck(x) + 5)
                cv_.blend(static_cast<int>(x), static_cast<int>(y), subject(c), 0.85f * litter);
        }
    const int sway = static_cast<int>(std::lround(0.7f * std::sin(t_ * 0.7f) * (1 + std::fabs(L.wind))));
    bough_.draw(cv_, 72, sway - 3);
    drift_.update(raw, L, 128, 128, [](float x) { return 100 + 26 * hash01(static_cast<uint32_t>(x * 31)); }, 0.8f);
    drift_.draw(surface(), L);
    paint_weather(raw, 66, [](float x) { return 94 + 32 * hash01(static_cast<uint32_t>(x * 53)); });
    present(canvas);
    wait_until_next_frame();
    return true;
}

Scenes::SceneDescriptor RiverVillageScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "village";
    d.tags = {"scenery", "landscape", "calm", "cozy", "home", "fits:dusk", "fits:night", "fits:spring", "fits:snow"};
    d.intensity = 0.16f;
    d.motion = 0.12f;
    d.music_affinity = 0.05f;
    d.performance_cost = 0.35f;
    environment_->add_variants(d);
    music_layer_->describe(d);
    return d;
}
}  // namespace Hobbies
