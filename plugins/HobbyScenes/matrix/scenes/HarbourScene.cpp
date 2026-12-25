#include "HarbourScene.h"

#include "Backdrop.h"
#include "LandscapeKit.h"
#include "shared/matrix/halo/layer.h"

namespace Hobbies {
namespace {

// Layout in a 128×128 design space, scaled to the canvas.
constexpr float Horizon = 72.0f;
constexpr float QuayTop = 88.0f, QuayWater = 99.0f, QuayEnd = 65.0f;
constexpr float PierTop = 84.0f, PierWater = 90.0f, PierStart = 82.0f;
constexpr float LighthouseX = 107.0f, LampY = 38.0f;
constexpr std::array<int, 3> QuayLamps{{18, 40, 64}};
constexpr float Cycle = 120.0f;  // arrive, moor, depart, away

float water_line(float x)
{
    if (x < QuayEnd)
        return QuayWater;
    if (x >= PierStart)
        return PierWater;
    return Horizon;
}

float ease(float u)
{
    u = std::clamp(u, 0.0f, 1.0f);
    return u * u * (3.0f - 2.0f * u);
}

}  // namespace

HarbourScene::HarbourScene()
{
    use_environment({Environment::TimeOfDay::Dawn, Environment::Weather::Clear, Environment::Season::Summer, 4.0f, 0.22f});
    use_music_layer();
}

void HarbourScene::initialize(int width, int height)
{
    HobbySceneBase::initialize(width, height);
    use_art_canvas();
    backdrop_.clear();
    ripples_.clear();
    gulls_.clear();
    for (int i = 0; i < 3; ++i)
        gulls_.push_back(
            {20.0f + 40.0f * i, 20.0f + 14.0f * i + 8.0f * rnd(), (i % 2 ? -1.0f : 1.0f) * (6.0f + 4.0f * rnd()), rnd() * kTau, 0.0f});
    // Start shortly before a departure so the first minute shows the boat leave.
    voyage_ = 62.0f;
    beam_ = 0.0f;
}

void HarbourScene::build_backdrop()
{
    const auto& L = env();
    Canvas bg;
    bg.resize(128, 128);
    const Environment::Surface s{bg.px.data(), 128, 128, 1.0f};
    Painter p(bg, L);

    // Sky, stars, sun and moon over the open sea.
    Environment::paint_sky(s, L, Horizon);
    Environment::paint_stars(s, L, 60, 2.1f, 17, 70);
    Environment::paint_sun(s, L, Environment::sun_point(L, 128, Horizon), 6.0f);
    Environment::paint_moon(s, L, Environment::moon_point(L, 128, Horizon), 4.5f);
    const std::vector<float> sky_stage = bg.px;

    // Headlands across the bay, paler the further they are.
    for (int row = 0; row < 2; ++row) {
        p.depth = 0.85f - 0.25f * row;
        for (int x = 40; x < 128; ++x) {
            const float top = Horizon -
                              (row ? 1.0f + 5.5f * smoothstep(100, 128, static_cast<float>(x))
                                   : 2.0f + 6.0f * hill(x * 1.4f, 0.8f) * smoothstep(52, 90, static_cast<float>(x))) +
                              soft_noise(x * 0.35f, 1, 8 + row);
            for (int y = static_cast<int>(top); y < static_cast<int>(Horizon); ++y)
                p.dot(x, y, p.snowy(scale(p.leaves({0.26f, 0.38f, 0.30f}, 0.5f), 0.75f + 0.5f * soft_noise(x * 0.3f, y * 0.6f, 9)), 0.7f));
        }
    }

    // The sea: blue-green, taking on the colour of the sky far out.
    for (int y = static_cast<int>(Horizon); y < 128; ++y) {
        const float v = std::pow((y - Horizon) / (128 - Horizon), 0.7f);
        const Rgb own = mix(boat_color({0.16f, 0.46f, 0.54f}), boat_color({0.05f, 0.25f, 0.36f}), v);
        const Rgb c = mix(own, from_env(L.sky(0.95f - 0.6f * v)), 0.58f - 0.30f * v);
        for (int x = 0; x < 128; ++x) bg.set(x, y, scale(c, 0.94f + 0.13f * soft_noise(x * 0.09f, y * 0.7f, 10)));
    }
    const std::vector<float> sea_stage = bg.px;

    // The hill behind the harbour: gardens, small houses and the church.
    const auto hill_top = [](float x) {
        return 47.0f + 26.0f * smoothstep(10, 74, x) + 1.5f * std::sin(x * 0.21f) + std::sin(x * 0.47f) + 17.0f * smoothstep(64, 78, x);
    };
    p.depth = 0.24f;
    for (int x = 0; x < 78; ++x)
        for (int y = static_cast<int>(hill_top(x + 0.5f)); y < static_cast<int>(QuayTop); ++y)
            // Bare rock where the hill runs out into the sea.
            p.dot(x, y,
                  p.snowy(scale(x + 0.7f * (y - 72) > 68 + 4 * grain(x / 2, y / 2, 12) ? Rgb{0.46f, 0.43f, 0.42f}
                                                                                       : p.grass({0.32f, 0.48f, 0.22f}),
                                0.70f + 0.55f * soft_noise(x * 0.2f, y * 0.35f, 11)),
                          0.85f));
    static constexpr std::array<Rgb, 8> paints{{{0.80f, 0.33f, 0.26f},
                                                {0.95f, 0.84f, 0.60f},
                                                {0.36f, 0.56f, 0.72f},
                                                {0.94f, 0.92f, 0.88f},
                                                {0.50f, 0.68f, 0.50f},
                                                {0.92f, 0.62f, 0.32f},
                                                {0.86f, 0.58f, 0.62f},
                                                {0.46f, 0.50f, 0.66f}}};
    static constexpr std::array<Rgb, 3> tiles{{{0.62f, 0.27f, 0.19f}, {0.36f, 0.32f, 0.36f}, {0.52f, 0.24f, 0.20f}}};
    for (int i = 0; i < 8; ++i)
        p.tree(3.0f + 8.4f * i, hill_top(3.0f + 8.4f * i) + 3, 9 + 4 * hash01(static_cast<uint32_t>(i) + 5),
               static_cast<uint32_t>(i) * 7 + 3, {{0.26f, 0.44f, 0.18f}, {0.30f, 0.21f, 0.15f}, 0.40f, 1.0f, i % 3 == 0});
    // Church with a pointed spire.
    p.wall(20, 40, 26, 56, {0.86f, 0.80f, 0.70f}, Texture::Stone, 3);
    p.roof(27, 23, 23, 40, 19, 27, {0.34f, 0.46f, 0.46f}, false, 4);
    bg.set(23, 25, p.lit({0.9f, 0.74f, 0.36f}));
    bg.set(23, 26, p.lit({0.9f, 0.74f, 0.36f}));
    p.window(22, 43, 3, 3, {0.50f, 0.44f, 0.38f}, {1.0f, 0.86f, 0.56f}, 1.0f, false);
    for (int row = 0; row < 2; ++row)
        for (int i = 0; i < 6 - row; ++i) {
            const auto id = static_cast<uint32_t>(row * 31 + i * 7 + 2);
            const int x = 1 + i * 11 + row * 6, w = 8, foot = static_cast<int>(hill_top(x + 4.0f)) + 9 + row * 7, eaves = foot - 5;
            if (foot > 86 || (row == 0 && i == 2))
                continue;
            p.wall(x, eaves, x + w, foot + 3, paints[(id * 3) % 8], Texture::Plaster, id);
            for (int k = 0; k < 2; ++k)
                p.window(x + 2 + k * 4, eaves + 2, 2, 2, {0.44f, 0.36f, 0.32f}, {1.0f, 0.74f, 0.40f}, hash01(id + k) < 0.7f ? 1.0f : 0.2f,
                         false);
            p.roof(eaves - 4, x + 2, x + w - 2, eaves, x - 1, x + w + 1, tiles[id % 3], false, id);
            p.snow_ledge(x - 1, x + w + 1, eaves);
        }

    // Harbour houses shoulder to shoulder, gable to the water.
    p.depth = 0.06f;
    struct House {
        int x0, x1, eaves, paint;
        bool gable;
    };
    static constexpr std::array<House, 6> houses{{{-4, 7, 64, 0, true},
                                                  {8, 18, 69, 1, false},
                                                  {19, 29, 62, 2, true},
                                                  {30, 40, 67, 3, true},
                                                  {41, 51, 64, 5, false},
                                                  {52, 61, 70, 4, true}}};
    const int street = static_cast<int>(QuayTop) - 1;
    for (size_t i = 0; i < houses.size(); ++i) {
        const auto& h = houses[i];
        const Rgb wall = paints[static_cast<size_t>(h.paint)], tile = tiles[i % 3], frame{0.96f, 0.93f, 0.86f};
        const auto id = static_cast<uint32_t>(i * 17 + 3);
        p.wall(h.x0, h.eaves, h.x1, street, wall, i % 3 == 0 ? Texture::Brick : Texture::Plaster, id);
        const int mid = (h.x0 + h.x1) / 2, half = (h.x1 - h.x0 + 1) / 2;
        if (h.gable) {
            for (int r = 0; r <= half; ++r) {
                const int y = h.eaves - 1 - r, inside = half - r;
                for (int x = mid - inside; x <= mid + inside; ++x) p.dot(x, y, scale(wall, 0.94f + 0.12f * grain(x, y, id)));
                for (int side : {-1, 1})
                    for (int t = 0; t < 2; ++t)
                        p.dot(mid + side * (inside + t), y, p.snowy(scale(tile, side * p.side > 0 ? 1.25f : 0.75f), t ? 1.0f : 0.8f));
            }
            p.window(mid - 1, h.eaves - 4, 2, 3, frame, {1.0f, 0.78f, 0.42f}, i % 2 ? 1.0f : 0.3f, false);
        }
        else {
            p.roof(h.eaves - 7, h.x0 + 2, h.x1 - 2, h.eaves - 1, h.x0 - 1, h.x1 + 1, tile, false, id);
            p.box(h.x1 - 3, h.eaves - 10, h.x1 - 2, h.eaves - 5, {0.52f, 0.30f, 0.24f});
            p.box(h.x1 - 4, h.eaves - 10, h.x1 - 1, h.eaves - 10, p.snowy({0.66f, 0.42f, 0.34f}, 1.0f));
        }
        p.snow_ledge(h.x0, h.x1, h.eaves, true);
        for (int y = h.eaves + 2; y + 3 < street - 6; y += 7)
            for (int k = 0; k < 2; ++k) {
                const int x = h.x0 + 2 + k * (h.x1 - h.x0 - 5);
                p.window(x, y, 3, 4, frame, k ? Rgb{1.0f, 0.70f, 0.34f} : Rgb{1.0f, 0.80f, 0.50f},
                         hash01(id + y + k) < 0.72f ? 1.0f : 0.12f);
                // Boxes of tulips, then geraniums.
                const float bloom = std::clamp(L.spring + L.summer - L.snow_cover, 0.0f, 1.0f);
                if (bloom > 0.05f)
                    for (int f = -1; f < 4; ++f)
                        p.dot(x + f, y + 4,
                              (f + 1) % 2 ? mix({0.95f, 0.16f, 0.14f}, {1.0f, 0.60f, 0.72f}, L.spring) : Rgb{0.24f, 0.48f, 0.18f}, bloom);
            }
        // Shop front and door on the street.
        const bool shop = i == 1 || i == 3 || i == 4;
        const int door = shop ? h.x1 - 3 : mid - 1;
        if (shop) {
            p.window(h.x0 + 2, street - 4, 4, 3, scale(wall, 0.45f), {1.0f, 0.82f, 0.52f}, 1.0f, false);
            for (int x = h.x0; x <= h.x1 - 4; ++x)
                for (int y = 0; y < 2; ++y)
                    p.dot(x, street - 7 + y,
                          scale((x - h.x0) / 2 % 2 ? Rgb{0.96f, 0.93f, 0.86f}
                                : i == 1           ? Rgb{0.86f, 0.22f, 0.18f}
                                : i == 3           ? Rgb{0.18f, 0.44f, 0.62f}
                                                   : Rgb{0.20f, 0.52f, 0.38f},
                                y ? 0.75f : 1.0f));
        }
        p.box(door, street - 5, door + 2, street, i % 2 ? Rgb{0.20f, 0.38f, 0.40f} : Rgb{0.44f, 0.20f, 0.14f});
        p.dot(door + 2, street - 2, {0.95f, 0.80f, 0.40f});
    }
    // Ivy climbs the brick house, red in autumn.
    const float leafy = 1 - L.winter;
    if (leafy > 0.05f)
        for (int y = 66; y < street; ++y)
            for (int x = 0; x < 8; ++x)
                if (grain(x, y, 31) < 0.70f - 0.09f * x + 0.02f * (y - 66))
                    p.dot(
                        x, y,
                        scale(mix(p.leaves({0.20f, 0.44f, 0.16f}), {0.76f, 0.16f, 0.10f}, 0.8f * L.autumn), 0.7f + 0.6f * grain(x, y, 32)),
                        0.9f * leafy);

    // The quay: cobbles, a wall of big stones, weed at the waterline.
    p.depth = 0.02f;
    for (int y = static_cast<int>(QuayTop); y < static_cast<int>(QuayWater); ++y)
        for (int x = 0; x < static_cast<int>(QuayEnd); ++x) {
            const int d = y - static_cast<int>(QuayTop);
            Rgb c = d < 3 ? scale({0.62f, 0.56f, 0.50f}, (x + d * 2) % 4 == 3 ? 0.70f : 0.84f + 0.30f * grain((x + d * 2) / 4, d, 41))
                          : scale({0.46f, 0.42f, 0.40f}, Painter::texture(Texture::Stone, x, d - 3, 42) * (d == 3 ? 1.35f : 1.0f));
            if (y >= static_cast<int>(QuayWater) - 2)
                c = mix(c, {0.16f, 0.28f, 0.16f}, 0.70f);
            c = p.snowy(c, d < 3 ? 0.95f : 0.12f);
            p.dot(x, y, c);
            if (d < 3 && L.wetness > 0.02f)
                bg.blend(x, y, from_env(L.sky(0.7f)),
                         0.55f * L.wetness * (1 - L.snow_cover) * soft_noise(x * 0.3f, static_cast<float>(d), 43));
        }
    for (int x : {25, 47}) {  // ladders down to the boats
        for (int y = static_cast<int>(QuayTop) + 3; y < static_cast<int>(QuayWater); ++y) {
            p.dot(x, y, {0.20f, 0.18f, 0.18f});
            p.dot(x + 3, y, {0.20f, 0.18f, 0.18f});
            if (y % 2)
                p.box(x, y, x + 3, y, {0.24f, 0.22f, 0.22f});
        }
    }
    for (int x : QuayLamps) {
        p.box(x, 78, x, static_cast<int>(QuayTop) + 1, {0.13f, 0.14f, 0.18f});
        p.box(x - 1, 75, x + 1, 77, {0.30f, 0.30f, 0.32f});
        p.box(x - 1, 74, x + 1, 74, {0.13f, 0.14f, 0.18f});
    }
    // Crates of fish, barrels and nets waiting on the quay.
    for (const auto& [x, y, c] : {std::tuple{34, 86, Rgb{0.72f, 0.50f, 0.28f}},
                                  {38, 87, Rgb{0.30f, 0.52f, 0.72f}},
                                  {35, 83, Rgb{0.86f, 0.62f, 0.32f}},
                                  {58, 86, Rgb{0.70f, 0.46f, 0.26f}}}) {
        p.box(x, y, x + 3, y + 2, c);
        p.box(x, y, x + 3, y, p.snowy(scale(c, 1.35f), 0.9f));
        p.box(x, y + 2, x + 3, y + 2, scale(c, 0.6f));
    }
    for (int x : {21, 44, 62}) {
        p.box(x, 87, x + 1, 89, {0.16f, 0.17f, 0.20f});
        p.dot(x, 87, {0.46f, 0.48f, 0.52f});
    }
    const float litter = std::clamp(std::max(L.spring, L.autumn) - L.snow_cover, 0.0f, 1.0f);
    if (litter > 0.05f)
        for (uint32_t i = 0; i < 26; ++i)
            p.dot(static_cast<int>(64 * hash01(i * 3)), static_cast<int>(QuayTop) + static_cast<int>(3 * hash01(i * 3 + 1)),
                  L.autumn > L.spring ? (i % 2 ? Rgb{0.92f, 0.46f, 0.12f} : Rgb{0.76f, 0.24f, 0.10f})
                                      : (i % 2 ? Rgb{1.0f, 0.68f, 0.80f} : Rgb{1.0f, 0.88f, 0.92f}),
                  0.9f * litter);

    // The pier: heaped rocks in front, the keeper's cottage and the lighthouse.
    p.depth = 0.12f;
    for (int y = static_cast<int>(PierTop); y < static_cast<int>(PierWater); ++y)
        for (int x = static_cast<int>(PierStart); x < 128; ++x) {
            const int d = y - static_cast<int>(PierTop);
            if (d > 0 && x < PierStart + 2)
                continue;
            p.dot(x, y,
                  p.snowy(scale({0.60f, 0.56f, 0.50f}, d == 0 ? 1.25f : Painter::texture(Texture::Stone, x, d - 1, 51)),
                          d < 2 ? 0.95f : 0.1f));
        }
    for (int i = 0; i < 15; ++i) {
        const float x = PierStart + 2 + i * 3.2f, y = PierWater + 0.6f * hash01(static_cast<uint32_t>(i) + 52),
                    r = 1.8f + 1.2f * hash01(static_cast<uint32_t>(i) + 53);
        bg.ellipse(x, y, r * 1.2f, r, 0, p.lit({0.25f, 0.25f, 0.27f}));
        bg.ellipse(x + 0.5f * p.side, y - 0.7f, r * 0.8f, r * 0.55f, 0, p.lit(p.snowy({0.48f, 0.46f, 0.45f}, 0.8f)));
    }
    p.wall(115, 75, 126, static_cast<int>(PierTop) - 1, {0.94f, 0.91f, 0.84f}, Texture::Plaster, 55);
    p.window(117, 78, 3, 3, {0.40f, 0.46f, 0.52f});
    p.box(122, 78, 124, static_cast<int>(PierTop) - 1, {0.70f, 0.20f, 0.16f});
    p.roof(69, 118, 124, 75, 113, 128, {0.60f, 0.25f, 0.18f}, false, 56);
    p.snow_ledge(113, 127, 75, true);
    p.tree(91, PierTop, 17, 23, {{0.32f, 0.52f, 0.20f}, {0.32f, 0.23f, 0.17f}, 0.42f, 1.0f, true});
    const int gallery = static_cast<int>(LampY) + 5, foot = static_cast<int>(PierTop);
    for (int y = gallery; y < foot; ++y) {
        const float t = static_cast<float>(y - gallery) / (foot - gallery), half = 3.4f + 2.2f * t;
        const bool red = (y - gallery) / 8 % 2 == 0;
        for (int x = static_cast<int>(std::lround(LighthouseX - half)); x < static_cast<int>(std::lround(LighthouseX + half)); ++x) {
            const float u = (x + 0.5f - LighthouseX) / half;
            const float round = 0.86f + 0.34f * p.side * u - 0.22f * u * u;
            p.dot(x, y, scale(red ? Rgb{0.88f, 0.18f, 0.14f} : Rgb{0.97f, 0.95f, 0.90f}, round * (0.95f + 0.08f * grain(x, y, 57))));
        }
    }
    for (int y : {gallery + 11, gallery + 24})
        p.window(static_cast<int>(LighthouseX) - 1, y, 2, 3, {0.30f, 0.26f, 0.26f}, {1.0f, 0.80f, 0.46f}, 1.0f, false);
    const int lx = static_cast<int>(LighthouseX), ly = static_cast<int>(LampY);
    p.box(lx - 5, ly + 4, lx + 4, ly + 4, p.snowy({0.24f, 0.26f, 0.32f}, 0.8f));
    for (int x = lx - 5; x <= lx + 4; x += 3) p.box(x, ly + 2, x, ly + 4, {0.22f, 0.24f, 0.30f});
    p.box(lx - 2, ly - 1, lx + 1, ly + 3, {0.52f, 0.64f, 0.70f});
    for (int x : {lx - 3, lx + 2}) p.box(x, ly - 1, x, ly + 3, {0.20f, 0.22f, 0.28f});
    p.roof(ly - 5, lx - 1, lx, ly - 2, lx - 4, lx + 3, {0.72f, 0.18f, 0.14f}, false, 58);
    p.box(lx, ly - 7, lx, ly - 6, {0.30f, 0.32f, 0.38f});

    // A jetty close to us with pots and rope.
    p.depth = 0.0f;
    for (int y = 117; y < 128; ++y)
        for (int x = 86 - (y - 117) / 2; x < 128; ++x) {
            const int d = y - 117;
            const bool gap = d % 4 == 3 || (x + d / 4 * 13) % 23 == 0;
            Rgb c = scale({0.56f, 0.42f, 0.30f}, gap ? 0.42f
                                                     : (d == 0 ? 1.35f : 0.90f + 0.10f * (d % 4 == 0)) *
                                                           (0.80f + 0.35f * grain(x / 5, d / 4, 61)) * (0.93f + 0.14f * grain(x, y, 62)));
            p.dot(x, y, p.snowy(c, gap ? 0.4f : 0.92f));
        }
    for (int x : {87, 108}) {
        p.box(x, 110, x + 2, 126, {0.38f, 0.27f, 0.19f});
        p.box(x + (p.side > 0 ? 2 : 0), 110, x + (p.side > 0 ? 2 : 0), 126, {0.60f, 0.44f, 0.30f});
        p.box(x, 109, x + 2, 109, p.snowy({0.70f, 0.55f, 0.40f}, 1.0f));
        p.box(x - 1, 114, x + 3, 115, {0.84f, 0.74f, 0.54f});
    }
    for (const auto& [x, y] : {std::pair{114, 114}, std::pair{117, 108}}) {  // lobster pots
        for (int j = 0; j < 6; ++j)
            for (int i = 0; i < 10; ++i) {
                if (j == 0 && (i == 0 || i == 9))
                    continue;
                const bool bar = i % 3 == 0 || j == 0 || j == 5 || j == 3;
                p.dot(x + i, y + j, bar ? p.snowy({0.78f, 0.58f, 0.34f}, j == 0 ? 0.9f : 0.1f) : Rgb{0.16f, 0.16f, 0.15f});
            }
    }
    bg.ellipse(100, 121, 5.0f, 2.2f, 0, p.lit({0.36f, 0.28f, 0.18f}));
    bg.ellipse(100, 120.4f, 4.4f, 1.7f, 0, p.lit({0.86f, 0.74f, 0.50f}));
    bg.ellipse(100, 120.6f, 2.6f, 0.8f, 0, p.lit({0.44f, 0.34f, 0.22f}));
    bg.ellipse(124, 125, 2.6f, 2.8f, 0, p.lit({0.94f, 0.40f, 0.14f}));
    bg.ellipse(123.4f, 124, 1.4f, 0.8f, 0, p.lit({1.0f, 0.88f, 0.76f}));

    // Masks: open sky, open water and everything a far boat passes behind.
    const size_t n = 128 * 128;
    sky_.assign(n, 0);
    water_.assign(n, 0);
    pier_.assign(n, 0);
    for (int y = 0; y < 128; ++y)
        for (int x = 0; x < 128; ++x) {
            const auto i = static_cast<size_t>(y * 128 + x);
            if (y < static_cast<int>(Horizon))
                sky_[i] = unchanged(bg, sky_stage, i);
            else
                water_[i] = unchanged(bg, sea_stage, i);
            pier_[i] = !sky_[i] && !water_[i];
        }
    backdrop_ = std::move(bg.px);
}

void HarbourScene::draw_water(float raw_dt)
{
    const auto& L = env();
    const float sx = cv_.w / 128.0f, sy = cv_.h / 128.0f, W = static_cast<float>(cv_.w);
    // Everything on the shore stands on its head in the water, swaying.
    const float stir = 1.0f + 1.4f * L.storm + 0.5f * std::fabs(L.wind) + 0.4f * L.rain;
    for (int y = static_cast<int>(Horizon); y < 128; ++y) {
        const float sway =
            (std::sin(y * 1.1f - t_ * 1.5f) * (0.5f + 0.03f * (y - Horizon)) + 0.6f * std::sin(y * 0.37f + t_ * 0.8f)) * stir;
        const int shift = static_cast<int>(std::lround(sway));
        for (int x = 0; x < 128; ++x) {
            if (!water_[static_cast<size_t>(y * 128 + x)])
                continue;
            const int sx2 = std::clamp(x + shift, 0, 127);
            const float line = water_line(static_cast<float>(sx2));
            if (line <= Horizon || y < line)
                continue;
            const int from = static_cast<int>(line - 1 - (y - line) * 1.25f);
            const auto j = static_cast<size_t>(std::max(0, from) * 128 + sx2);
            if (from < 0 || !pier_[j])
                continue;
            const float a = 0.62f * (1 - std::clamp((y - line) / 42.0f, 0.0f, 1.0f)) * (1 - 0.7f * L.fog);
            cv_.blend(x, y, scale({cv_.px[j * 3], cv_.px[j * 3 + 1], cv_.px[j * 3 + 2]}, 0.85f), a);
        }
    }
    const MaskedLight water(cv_, water_);
    const auto streak = [&](float x, float y, float length, Rgb color, float alpha) { water.streak(x, y, length, color, alpha); };
    const auto soft = [&](float x, float y, Rgb color, float alpha) { water.soft(x, y, color, alpha); };
    const float rough = 1.0f + 1.5f * L.storm + 0.6f * std::fabs(L.wind);
    // Swell lines catch the sky, longer and slower far out.
    const Rgb sheen = mix(from_env(L.sky(0.6f)), {0.85f, 0.9f, 1.0f}, 0.25f);
    for (uint32_t i = 0; i < 60; ++i) {
        const float d = hash01(i * 4u);  // 0 far .. 1 near
        const float y = Horizon + 1 + (128 - Horizon - 1) * d * d;
        const float x = 128 * hash01(i * 4u + 1u) + (2.0f + 3.0f * d) * std::sin(t_ * (0.3f + 0.3f * d) * rough + i * 1.7f);
        const float pulse = 0.5f + 0.5f * std::sin(t_ * (0.6f + 0.5f * hash01(i * 4u + 2u)) * rough + i * 2.3f);
        streak(x, y, 2 + 8 * d, sheen, (0.13f + 0.03f * L.night) * pulse * rough * (1.0f - 0.5f * L.fog));
    }
    // The sun or moon draws a glittering path across the bay.
    const bool moon = L.night > 0.5f;
    const float lightX = (moon ? Environment::moon_point(L, W, Horizon * sy).x : Environment::sun_point(L, W, Horizon * sy).x) / sx;
    const float pathVis = (moon ? 0.7f * L.moon_light + 0.2f * L.night : std::clamp((L.sun_elevation + 3.0f) / 5.0f, 0.0f, 1.0f)) *
                          (1.0f - 0.9f * L.overcast) * (1.0f - 0.8f * L.fog);
    const Rgb pathColor = moon ? Rgb{0.78f, 0.85f, 1.0f} : mix(from_env(L.sun_color), {1.0f, 0.9f, 0.7f}, 0.4f);
    water.light_path(t_, lightX, Horizon, static_cast<int>(Horizon) + 1, 2.0f, 12.0f, pathColor, pathVis);
    // Lit windows and quay lamps leave wavering streaks below the quay.
    const float lamp = quay_lamp();
    if (lamp > 0.03f)
        for (float x : {18.5f, 40.5f, 64.0f, 5.0f, 28.0f, 34.0f, 48.0f}) {
            const uint32_t id = static_cast<uint32_t>(x * 10);
            for (int y = static_cast<int>(QuayWater) + 1; y < 124; y += 2) {
                const uint32_t h = id * 131u + static_cast<uint32_t>(y) * 17u;
                const float tw = 0.5f + 0.5f * std::sin(t_ * (1.5f + 2.0f * hash01(h)) + kTau * hash01(h + 3u));
                const float fade = 1 - (y - QuayWater) / 30.0f;
                const float cx = x + 1.5f * std::sin(y * 0.8f + t_ * 1.6f + x);
                for (float o : {0.0f, 1.0f})
                    soft(cx + o, static_cast<float>(y), {1.0f, 0.70f, 0.36f},
                         0.42f * lamp * std::max(0.0f, fade) * tw * (o > 0.0f ? tw : 1.0f));
            }
        }
    // Leaves in autumn and petals in spring float on the harbour water.
    const float drift = std::clamp(std::max(L.spring, L.autumn) - L.snow_cover, 0.0f, 1.0f);
    if (drift > 0.05f)
        for (uint32_t i = 0; i < 16; ++i) {
            const float y = QuayWater + 3.0f + 28.0f * hash01(i * 5u + 1u);
            const float x = std::fmod(128.0f * hash01(i * 5u) + t_ * (0.4f + 0.5f * hash01(i * 5u + 2u)) * (0.6f + L.wind), 132.0f) - 2.0f;
            const Rgb c = L.autumn > L.spring ? (i % 3 ? Rgb{0.90f, 0.46f, 0.12f} : Rgb{0.74f, 0.24f, 0.10f})
                                              : (i % 2 ? Rgb{1.0f, 0.66f, 0.80f} : Rgb{1.0f, 0.86f, 0.90f});
            soft(x, y + 0.4f * std::sin(t_ * 0.8f + i), boat_color(c), 0.75f * drift);
        }
    // Rain rings the water.
    for (auto& r : ripples_) r.life -= raw_dt * 1.2f;
    std::erase_if(ripples_, [](const Ripple& r) { return r.life <= 0.0f; });
    if (rnd() < raw_dt * 30.0f * L.rain && ripples_.size() < 40)
        ripples_.push_back({128.0f * rnd(), QuayWater + 2 + 30 * rnd(), 1.0f});
    // More around the moored boats, where the eye rests.
    if (rnd() < raw_dt * 14.0f * L.rain && ripples_.size() < 48)
        ripples_.push_back({6.0f + 46.0f * rnd(), 100.0f + 14.0f * rnd(), 1.0f});
    const Rgb ring = mix(sheen, {0.85f, 0.92f, 1.0f}, 0.4f);
    for (const auto& r : ripples_) {
        const float rr = 0.5f + (1.0f - r.life) * 3.0f;
        if (r.life > 0.85f)
            soft(r.x, r.y, ring, 0.5f);  // the drop's impact glint
        streak(r.x - rr - 1, r.y, 1.5f, ring, 0.42f * r.life);
        streak(r.x + rr, r.y, 1.5f, ring, 0.42f * r.life);
    }
}

float HarbourScene::quay_lamp() const
{
    // The quay lamps come on at dusk already (not at dawn), so evening reads
    // apart from morning.
    const auto& L = env();
    return std::max(L.lamp(), L.morning ? 0.0f : 0.8f * L.twilight);
}

Rgb HarbourScene::boat_color(Rgb albedo) const
{
    // Lightning lifts the whole harbour evenly (see render()), so the boats
    // drop the stronger flash Look::lit() gives a foreground subject.
    const Rgb c = subject(albedo);
    const float f = env().flash * 0.6f;
    return {std::max(0.0f, c.r - 0.55f * f), std::max(0.0f, c.g - 0.58f * f), std::max(0.0f, c.b - 0.70f * f)};
}

void HarbourScene::draw_boat(float x, float waterline, float s, float face, float roll, Rgb hull, Rgb trim, bool lights,
                             const std::vector<uint8_t>* mask)
{
    // The boat is drawn bow to the right and mirrored (and foreshortened while
    // it swings round) by `face`: 1 heading right, -1 heading left. Rows are
    // spread over the two pixels they fall between, so bobbing glides.
    const auto& L = env();
    const float glow = lights ? L.lamp() : 0.0f;
    const auto put = [&](float px, float py, Rgb c, float a = 1.0f) {
        const int ix = static_cast<int>(std::floor(x + (px - x) * face));
        const float fy = py - 0.5f;
        const int iy0 = static_cast<int>(std::floor(fy));
        const float f = fy - static_cast<float>(iy0);
        for (int r = 0; r < 2; ++r) {
            const int iy = iy0 + r;
            const float w = r == 0 ? 1.0f - f : f;
            if (w <= 0.0f || ix < 0 || iy < 0 || ix >= 128 || iy >= 128 || (mask && (*mask)[static_cast<size_t>(iy * 128 + ix)]))
                continue;
            cv_.blend(ix, iy, c, a * w);
        }
    };
    const auto box = [&](float x0, float y0, float w, float h, Rgb c, float a = 1.0f) {
        for (float yy = y0; yy < y0 + h; yy += 1.0f)
            for (float xx = x0; xx < x0 + w; xx += 1.0f) put(xx, yy, c, a);
    };
    const auto rope = [&](Point a, Point b, Rgb c, float alpha) {
        const float n = std::max(1.0f, std::max(std::fabs(b.x - a.x), std::fabs(b.y - a.y)));
        for (float i = 0; i <= n; i += 1.0f) put(a.x + (b.x - a.x) * i / n, a.y + (b.y - a.y) * i / n, c, alpha);
    };
    const float half = 12.0f * s, depth = std::max(1.5f, 5.0f * s);
    // Its dark image below the waterline.
    for (float yy = 0; yy < depth * 2.2f; yy += 1.0f) {
        const float wob = 1.0f * std::sin(t_ * 2.0f + yy * 1.7f + x);
        box(x - half + 1.5f + wob, waterline + yy, 2 * half - 3, 1, scale(hull, 0.45f), 0.62f * (1.0f - yy / (depth * 2.2f)));
    }
    // Hull: the deck line rises to the bow, planks catch the light above.
    for (float px = -half; px < half; px += 1.0f) {
        const float u = px / half, sheer = waterline - depth - (u > 0 ? 2.6f * s * u * u : 0.9f * s * u * u) + roll * 0.10f * u;
        const float keel = waterline - (u < -0.88f ? 1.2f * s : 0) - (u > 0.72f ? (u - 0.72f) * 13.0f * s : 0);
        for (float yy = sheer; yy < keel; yy += 1.0f) {
            const float v = (yy - sheer) / std::max(1.0f, depth);
            Rgb c = v < 0.18f ? trim : scale(hull, 1.18f - 0.45f * v);
            if (s > 0.6f && waterline - yy < 1.3f)
                c = mix(hull, boat_color({0.66f, 0.16f, 0.12f}), 0.75f);  // red below the waterline
            put(x + px, yy, c);
        }
    }
    const float deck = waterline - depth - 0.5f;
    const Rgb wood = boat_color({0.46f, 0.31f, 0.20f}), white = boat_color({0.95f, 0.93f, 0.88f}), dark = boat_color({0.16f, 0.19f, 0.24f});
    // Mast, boom with a rolled sail, stays and a pennant.
    const float mast = x - 3.5f * s, top = deck - 19.0f * s, lean = roll * 0.9f;
    if (s > 0.45f) {
        rope({mast + lean, top + 1}, {x + 11 * s, deck - 1.5f * s}, wood, 0.55f);
        rope({mast + lean, top + 1}, {x - 11.5f * s, deck}, wood, 0.55f);
    }
    rope({mast + lean, top}, {mast, deck}, wood, 1.0f);
    if (s > 0.6f) {
        rope({mast + 1 + lean, top + 1}, {mast + 1, deck}, scale(wood, 1.5f), 0.8f);
        for (float o : {0.0f, 1.0f})
            rope({mast, deck - 5.5f * s + o}, {x - 11 * s, deck - 4.0f * s + o}, o > 0 ? scale(white, 0.72f) : white, 1.0f);
        const float flap = 0.8f * std::sin(t_ * 5.0f + x);
        rope({mast + lean + 1, top}, {mast + lean + 5, top + flap}, boat_color({0.94f, 0.26f, 0.18f}), 1.0f);
        rope({mast + lean + 1, top + 1}, {mast + lean + 3, top + 1 + flap}, boat_color({0.94f, 0.26f, 0.18f}), 1.0f);
    }
    // Wheelhouse with lit windows and a coloured roof.
    const float cabin = x - 0.5f * s + lean * 0.2f, high = std::max(2.0f, 6.0f * s), wide = std::max(2.0f, 7.5f * s);
    box(cabin, deck - high, wide, high + 0.6f, white);
    box(cabin, deck - high * 0.4f, wide, high * 0.4f + 0.6f, scale(white, 0.80f));
    box(cabin - 1 * s, deck - high - 1, wide + 2 * s, 1, trim.r > 0.7f && trim.g > 0.7f ? scale(hull, 1.3f) : trim);
    for (float o = 1; o < wide - 1; o += 3)
        box(cabin + o, deck - high + 1.2f * s, s > 0.6f ? 2.0f : 1.0f, std::max(1.0f, 2.0f * s), mix(dark, {1.0f, 0.78f, 0.42f}, glow));
    if (s > 0.7f) {
        // Fenders along the side and a net heaped at the stern.
        for (float o : {-7.0f, 0.0f, 6.0f}) box(x + o * s, waterline - depth + 1.2f, 1, 2, boat_color({0.98f, 0.60f, 0.16f}));
        for (int i = 0; i < 6; ++i)
            for (int j = 0; j < 2 + (i > 1 && i < 4); ++j)
                put(x - 10.5f * s + i, deck - j, boat_color((i + j) % 2 ? Rgb{0.24f, 0.60f, 0.50f} : Rgb{0.16f, 0.42f, 0.38f}));
    }
    if (glow > 0.05f) {
        const float gx = x + (mast + lean - x) * face, gy = top;
        const auto at = static_cast<size_t>(std::clamp(static_cast<int>(gy), 0, 127) * 128 + std::clamp(static_cast<int>(gx), 0, 127));
        if (!mask || !(*mask)[at]) {
            cv_.glow(gx, gy, 5.0f * std::max(0.6f, s), {1.0f, 0.92f, 0.75f}, 0.8f * glow);
            cv_.glow(x + (cabin + wide * 0.5f - x) * face, deck - high * 0.5f, 8.0f * s, {1.0f, 0.70f, 0.36f}, 0.35f * glow);
        }
    }
}

void HarbourScene::draw_moored()
{
    const auto& L = env();
    const float swell = 0.6f + 1.6f * L.storm + 0.5f * std::fabs(L.wind);
    // Two boats stay moored at the quay, rocking out of step.
    for (int i = 0; i < 2; ++i) {
        const float x = i == 0 ? 20.0f : 49.0f, wl = i == 0 ? 119.0f : 109.0f;
        const float bob = 0.6f * swell * std::sin(t_ * (0.9f + 0.2f * i) + i * 2.0f);
        const float roll = 0.8f * swell * std::sin(t_ * (0.7f + 0.15f * i) + i);
        draw_boat(x, wl + bob, i == 0 ? 1.30f : 1.0f, 1.0f, roll, boat_color(i == 0 ? Rgb{0.16f, 0.36f, 0.68f} : Rgb{0.18f, 0.54f, 0.42f}),
                  boat_color(i == 0 ? Rgb{0.97f, 0.94f, 0.86f} : Rgb{0.98f, 0.80f, 0.34f}), true, nullptr);
    }
}

void HarbourScene::draw_boats(float dt)
{
    const auto& L = env();
    const float swell = 0.6f + 1.6f * L.storm + 0.5f * std::fabs(L.wind);
    // The third boat comes in, moors, then heads out to sea and back again.
    voyage_ = std::fmod(voyage_ + dt, Cycle);
    float u;            // 0 at its mooring .. 1 on the horizon
    float face = 1.0f;  // bow direction: comes in heading left, swings round at the quay, leaves heading right
    if (voyage_ < 28.0f) {
        u = 1.0f - ease(voyage_ / 28.0f);
        face = -1.0f;
    }
    else if (voyage_ < 70.0f) {
        u = 0.0f;
        const float c = -std::cos(kPi * ease((voyage_ - 60.0f) / 10.0f));
        face = (c < 0.0f ? -1.0f : 1.0f) * std::max(0.45f, std::fabs(c));
    }
    else if (voyage_ < 98.0f) {
        u = ease((voyage_ - 70.0f) / 28.0f);
    }
    else {
        return;
    }
    // Out through the harbour mouth first, then along the horizon behind the
    // pier, so the hull never crosses the pier wall.
    const float wl = 105.0f - 31.0f * (1.0f - std::pow(1.0f - u, 3.0f));
    const float x = 77.0f + 42.0f * std::pow(u, 2.5f);
    const float s = 0.92f * (1.0f - 0.78f * (105.0f - wl) / 31.0f);
    const float bob = (u < 0.05f ? 0.6f : 0.3f) * swell * std::sin(t_ * 1.1f + 4.0f) * s;
    const bool moving = (voyage_ < 28.0f) || (voyage_ >= 70.0f && voyage_ < 98.0f);
    // A V-shaped wake spreads behind a boat under way.
    if (moving && u > 0.02f && u < 0.95f) {
        const float sx = cv_.w / 128.0f, sy = cv_.h / 128.0f;
        // Foam strongest at the stern, breaking up into uneven flecks behind.
        for (int i = 1; i < 10; ++i) {
            const float spread = i * 0.55f * s;
            for (float side : {-1.0f, 1.0f}) {
                const uint32_t h = static_cast<uint32_t>(i * 7 + (side > 0 ? 3 : 0));
                const float flicker = 0.5f + 0.5f * std::sin(t_ * (2.0f + hash01(h)) + kTau * hash01(h + 1u));
                if (i > 2 && hash01(h + 2u) < 0.3f)
                    continue;
                const float back = (i + 0.8f * (hash01(h + 3u) - 0.5f)) * 2.2f * s;
                const int px = static_cast<int>((x - face * (11.0f * s + back)) * sx),
                          py = static_cast<int>((wl + side * spread * 0.4f + 0.5f) * sy);
                const float fade = (1.0f - i / 10.0f) * (1.0f - i / 10.0f);
                if (px >= 0 && py >= 0 && px < cv_.w && py < cv_.h && water_[static_cast<size_t>(py * cv_.w + px)])
                    cv_.add(px, py, {0.85f, 0.9f, 0.95f}, 0.55f * (s / 0.95f) * fade * (i <= 2 ? 1.0f : flicker) * (1.0f - L.fog * 0.5f));
            }
        }
    }
    const float fade = 1.0f - smoothstep(0.82f, 1.0f, u);
    if (fade > 0.02f)
        draw_boat(x, wl + bob, s, face, 0.4f * swell * std::sin(t_ * 0.8f), mix(from_env(L.haze), boat_color({0.80f, 0.20f, 0.16f}), fade),
                  mix(from_env(L.haze), boat_color({0.92f, 0.90f, 0.86f}), fade), true, wl < QuayWater - 1.0f ? &pier_ : nullptr);
}

void HarbourScene::draw_gulls(float dt)
{
    const auto& L = env();
    const float sx = cv_.w / 128.0f, sy = cv_.h / 128.0f, k = std::min(sx, sy);
    if (L.storm > 0.5f)
        return;  // gulls shelter in a storm
    const Rgb body = subject({0.92f, 0.92f, 0.90f}), wing = subject({0.70f, 0.72f, 0.75f});
    for (auto& g : gulls_) {
        g.x += (g.vx + L.wind * 3.0f) * dt;
        g.y += 0.8f * std::sin(t_ * 0.3f + g.phase) * dt;
        // Flap for a while, then glide.
        g.glide = std::fmod(g.glide + dt, 7.0f);
        const bool flapping = g.glide < 3.0f;
        g.phase += dt * (flapping ? 7.0f : 0.0f);
        if (g.x > 136.0f)
            g.x = -8.0f;
        if (g.x < -8.0f)
            g.x = 136.0f;
        const float flap = flapping ? 1.6f * std::sin(g.phase) : -0.4f;
        const float dir = g.vx > 0 ? 1.0f : -1.0f;
        cv_.capsule((g.x - 3.2f) * sx, (g.y - flap) * sy, 0.35f * k, g.x * sx, g.y * sy, 0.5f * k, wing);
        cv_.capsule((g.x + 3.2f) * sx, (g.y - flap) * sy, 0.35f * k, g.x * sx, g.y * sy, 0.5f * k, wing);
        cv_.capsule((g.x - 1.2f * dir) * sx, g.y * sy, 0.6f * k, (g.x + 1.4f * dir) * sx, g.y * sy, 0.6f * k, body);
    }
}

// A gull keeps watch on the near post, looks about and ruffles its wings.
void HarbourScene::draw_perched_gull()
{
    const Rgb white = subject({0.97f, 0.97f, 0.95f}), grey = subject({0.58f, 0.62f, 0.70f}), dark = subject({0.12f, 0.12f, 0.15f});
    const float mood = std::fmod(t_, 13.0f), turn = std::fmod(t_ * 0.31f, 2.0f) < 1.1f ? -1.0f : 1.0f;
    const float ruffle = mood > 9.0f && mood < 10.4f ? std::sin((mood - 9.0f) * 16.0f) : 0.0f, x = 109.5f, y = 105.0f;
    cv_.capsule(x, y + 1, 0.4f, x, y + 4, 0.4f, subject({0.95f, 0.62f, 0.24f}));
    cv_.ellipse(x, y, 3.3f, 1.9f, 0.15f, white);
    cv_.capsule(x - 0.5f, y - 0.6f, 1.1f, x + 4.0f, y - 0.2f - 3.0f * std::max(0.0f, ruffle), 0.6f, grey);
    cv_.capsule(x + 3.6f, y + 0.1f, 0.5f, x + 5.2f, y + 0.3f, 0.35f, dark);
    cv_.capsule(x - 2, y - 1, 1.2f, x - 2.6f, y - 3.4f, 1.1f, white);
    cv_.ellipse(x - 2.6f, y - 4, 1.45f, 1.35f, 0, white);
    cv_.capsule(x - 2.6f + 1.2f * turn, y - 3.8f, 0.4f, x - 2.6f + 3.0f * turn, y - 3.4f, 0.35f, subject({1.0f, 0.70f, 0.16f}));
    cv_.set(static_cast<int>(x - 2.6f + 0.7f * turn), static_cast<int>(y - 4.6f), dark);
}

void HarbourScene::draw_lighthouse()
{
    const auto& L = env();
    const float sx = cv_.w / 128.0f, sy = cv_.h / 128.0f, k = std::min(sx, sy);
    const float lamp = std::max(L.lamp(), 0.6f * L.fog);
    if (lamp < 0.03f)
        return;
    // The lamp turns: a beam sweeps out to one side, shortening as it turns
    // towards or away from the viewer, and flashes when it faces us.
    const float side = std::cos(beam_), facing = std::sin(beam_);
    const float length = 80.0f * std::fabs(side);
    if (length > 4.0f) {
        const float dir = side > 0 ? 1.0f : -1.0f;
        for (float d = 2.0f; d < length; d += 0.5f) {
            const float half = 0.8f + 0.12f * d, a = 0.30f * lamp * (1.0f - d / length) * std::fabs(side) * (1.0f + 1.0f * L.fog);
            const float cx = LighthouseX + dir * d;
            for (float o = -half; o <= half; o += 0.5f) {
                const int x = static_cast<int>(cx * sx), y = static_cast<int>((LampY + 1.0f + o) * sy);
                if (x >= 0 && y >= 0 && x < cv_.w && y < cv_.h && sky_[static_cast<size_t>(y * cv_.w + x)])
                    cv_.add(x, y, {1.0f, 0.92f, 0.70f}, a * (1.0f - std::fabs(o) / (half + 0.5f)) * 0.5f);
            }
        }
    }
    const float flash = facing > 0.0f ? std::pow(facing, 12.0f) : 0.0f;
    cv_.glow(LighthouseX * sx, (LampY + 1.5f) * sy, (3.0f + 9.0f * flash) * k, {1.0f, 0.90f, 0.62f}, lamp * (0.45f + 0.5f * flash));
}

void HarbourScene::paint_halo(Halo::Layer& layer) const
{
    const auto& L = env();
    const float lamp = std::max(L.lamp(), 0.6f * L.fog);
    if (lamp >= 0.03f)
        Halo::paint_beam(layer, {LighthouseX / 128.0f, (LampY + 1.0f) / 128.0f}, std::cos(beam_), std::sin(beam_), 0.09f + 0.05f * L.fog,
                         {255, 230, 170}, 0.5f * lamp);
    layer.glow({200, 210, 255}, 0.35f * L.flash);
}

bool HarbourScene::render(rgb_matrix::FrameCanvas* canvas)
{
    float dt = 0.0f;
    begin_frame(dt);
    const float raw = std::clamp(static_cast<float>(frame_context().delta_seconds), 0.0f, 0.1f);
    const auto& L = env();
    const float sy = cv_.h / 128.0f;
    if (environment_changed(backdropKey_) || backdrop_.empty())
        build_backdrop();
    cv_.px = backdrop_;

    // Music: spectrum bars rise off the sea horizon behind the houses, the
    // headland and the lighthouse; clouds drift in front of them. Softer under
    // a bright sky, where additive light washes out.
    paint_music_layer(&sky_, music_bars(Horizon, 46.0f));

    paint_clouds_behind(cv_, backdrop_, sky_, L, t_, Horizon * sy, 4 * sy, 50 * sy, 5);
    beam_ += dt * 0.7f;
    draw_lighthouse();
    draw_water(raw);
    draw_boats(dt);
    draw_gulls(dt);
    // Quay lamps.
    if (quay_lamp() > 0.03f)
        for (int x : QuayLamps) {
            Painter p(cv_, L);
            p.shine(x + 0.5f, 86, 17, 12, {1.0f, 0.70f, 0.36f}, 0.9f * quay_lamp());
            cv_.glow(x + 0.5f, 76.5f, 9.0f, {1.0f, 0.72f, 0.38f}, 0.55f * quay_lamp());
            for (int y = 75; y < 78; ++y)
                for (int i = -1; i < 2; ++i) cv_.blend(x + i, y, {1.0f, 0.88f, 0.58f}, quay_lamp());
        }
    // Morning mist lies on the water and lifts as the sun climbs. The moored
    // boats sit in front of it, so fog keeps them clear against the far pier.
    const float mist = 0.20f * L.twilight * (L.morning ? 1.0f : 0.35f);
    Environment::paint_fog(surface(), L, t_, 58.0f * sy, static_cast<float>(cv_.h), mist);
    draw_moored();
    draw_perched_gull();
    // Winter mornings are cold: a cool cast over everything.
    if (L.winter > 0.02f)
        for (size_t i = 0; i < cv_.px.size(); i += 3) {
            cv_.px[i] *= 1.0f - 0.10f * L.winter;
            cv_.px[i + 1] *= 1.0f - 0.02f * L.winter;
            cv_.px[i + 2] *= 1.0f + 0.10f * L.winter;
        }
    // A lightning strike lifts the whole harbour a little, not just the boats.
    if (L.flash > 0.0f)
        for (size_t i = 0; i < cv_.px.size(); i += 3) {
            cv_.px[i] += 0.55f * 0.25f * L.flash;
            cv_.px[i + 1] += 0.58f * 0.25f * L.flash;
            cv_.px[i + 2] += 0.70f * 0.25f * L.flash;
        }
    // Rain falls into the water (the rings show it), so no splashes line the
    // quay and pier.
    paint_weather(raw, Horizon * sy, [&](float) { return cv_.h + 6.0f; });  // below the frame
    present(canvas);
    wait_until_next_frame();
    return true;
}

Scenes::SceneDescriptor HarbourScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "coast";
    d.tags = {"scenery",   "coast",    "sea",      "harbour",     "boats",     "calm",
              "fits:dawn", "fits:day", "fits:fog", "fits:cloudy", "fits:rain", "fits:storm"};
    d.intensity = 0.15f;
    d.motion = 0.18f;
    d.music_affinity = 0.05f;
    d.performance_cost = 0.3f;
    environment_->add_variants(d);
    music_layer_->describe(d);
    return d;
}

}  // namespace Hobbies
