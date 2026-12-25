#include "AllotmentScene.h"

#include "Backdrop.h"

namespace Hobbies {
namespace {

// Layout in the 128x128 art space.
constexpr float Horizon = 48.0f;
constexpr float HedgeY = 62.0f;    // hedge between the far field and the allotment
constexpr float TractorY = 57.0f;  // wheel line on the far field
constexpr float TractorCycle = 150.0f;
constexpr float ScarecrowX = 60.0f, ScarecrowBase = 88.0f;
constexpr float ChimneyX = 9.0f, ChimneyTop = 38.0f;

struct Bed {
    float top, height, x0, x1;
};
constexpr std::array<Bed, 3> Beds{{{80.0f, 8.0f, 44.0f, 130.0f}, {93.0f, 10.0f, 42.0f, 132.0f}, {109.0f, 14.0f, 40.0f, 134.0f}}};

// Where a crow may come down: scarecrow arms, fence top, shed ridge, the beds.
constexpr std::array<Point, 9> Perches{{{49.5f, 64.0f},
                                        {71.5f, 64.0f},
                                        {42.0f, 66.0f},
                                        {82.0f, 66.0f},
                                        {20.0f, 41.0f},
                                        {58.0f, 104.5f},
                                        {90.0f, 104.5f},
                                        {52.0f, 125.0f},
                                        {104.0f, 125.0f}}};

float path_mid(float y)
{
    return 25.0f - 9.0f * std::clamp((y - 84.0f) / 44.0f, 0.0f, 1.0f);
}
float path_half(float y)
{
    return 4.0f + 8.0f * std::clamp((y - 84.0f) / 44.0f, 0.0f, 1.0f);
}
float ridge(float x)
{
    return Horizon - 9.0f * hill(x, 2.1f);
}
float field_top(float x)
{
    return Horizon + 2.0f - 4.0f * hill(x, 5.2f);
}

// A head of cabbage or lettuce: frilled leaves around a tight pale heart.
void cabbage(Painter& p, float x, float y, float r, Rgb leaf, uint32_t seed)
{
    p.cv.ellipse(x + 0.4f, y + r * 0.62f, r * 1.05f, r * 0.42f, 0, {0.04f, 0.03f, 0.02f}, 0.45f);
    for (int py = static_cast<int>(y - r); py <= static_cast<int>(y + r); ++py)
        for (int px = static_cast<int>(x - r - 1); px <= static_cast<int>(x + r + 1); ++px) {
            const float u = (px + 0.5f - x) / r, v = (py + 0.5f - y) / (r * 0.80f);
            const float a = std::atan2(v, u), frill = 1.0f + 0.10f * std::sin(a * 7.0f + seed);
            const float d = std::sqrt(u * u + v * v) / frill;
            if (d > 1.0f)
                continue;
            // Leaf edges wind outwards from the heart.
            const float whorl = fract(d * 1.9f + a / kTau + hash01(seed));
            float f = 0.66f + 0.60f * whorl - 0.26f * v + 0.18f * p.side * u;
            if (whorl < 0.18f)
                f *= 0.62f;
            Rgb c = mix(mix(leaf, {0.86f, 0.94f, 0.62f}, 0.45f * smoothstep(0.55f, 0.0f, d)), leaf, d);
            c = mix(scale(c, f), {0.93f, 0.95f, 1.0f}, p.look.snow_cover * smoothstep(0.35f, -0.25f, v));
            p.dot(px, py, c);
        }
}

void pumpkin(Painter& p, float x, float y, float r, Rgb skin)
{
    const float rx = r * 1.22f, ry = r * 0.92f;
    p.cv.ellipse(x, y + ry * 0.9f, rx * 1.05f, ry * 0.3f, 0, {0.04f, 0.03f, 0.02f}, 0.5f);
    for (int py = static_cast<int>(y - ry); py <= static_cast<int>(y + ry); ++py)
        for (int px = static_cast<int>(x - rx); px <= static_cast<int>(x + rx); ++px) {
            const float u = (px + 0.5f - x) / rx, v = (py + 0.5f - y) / ry, d = u * u + v * v;
            if (d > 1.0f)
                continue;
            const float rib = std::fabs(std::sin(std::asin(std::clamp(u, -1.0f, 1.0f)) * 3.5f + kPi * 0.5f));
            const float f = 0.62f + 0.42f * rib - 0.26f * v + 0.20f * p.side * u;
            p.dot(px, py, mix(scale(skin, f), {0.93f, 0.95f, 1.0f}, p.look.snow_cover * smoothstep(0.0f, -0.5f, v)));
        }
    p.cv.capsule(x, y - ry, 0.7f, x + 0.8f, y - ry - 1.6f, 0.5f, p.lit({0.36f, 0.36f, 0.16f}));
}

}  // namespace

AllotmentScene::AllotmentScene()
{
    use_environment({Environment::TimeOfDay::Day, Environment::Weather::Clear, Environment::Season::Summer, 38.0f, 0.65f});
    use_music_layer();
}

void AllotmentScene::initialize(int width, int height)
{
    HobbySceneBase::initialize(width, height);
    use_art_canvas();
    backdrop_.clear();
    smoke_.clear();
    drift_.reset();
    for (auto& c : crows_) c = {};
    // One crow already keeps the scarecrow company.
    crows_[0] = {Perches[1].x, Perches[1].y, 0.0f, 0.0f, 8.0f, 0.0f, 2, true};
    crowWait_ = 2.0f;
    tractor_ = 9.0f;  // the tractor is already at work
}

void AllotmentScene::build_backdrop()
{
    const auto& L = env();
    Canvas bg;
    bg.resize(128, 128);
    const Environment::Surface s{bg.px.data(), 128, 128, 1.0f};
    const float sp = L.spring, su = L.summer, au = L.autumn, wi = L.winter, bare = 1.0f - L.snow_cover;
    const float wet = std::clamp(std::max(L.wetness, L.rain) * bare, 0.0f, 1.0f);

    Environment::paint_sky(s, L, Horizon);
    Environment::paint_stars(s, L, 44, 2.0f, 29, 70);
    Environment::paint_sun(s, L, Environment::sun_point(L, 128, Horizon), 6.0f);
    Environment::paint_moon(s, L, Environment::moon_point(L, 128, Horizon), 5.0f);
    const std::vector<float> skyStage = bg.px;

    Painter p(bg, L);
    p.fill = scale({0.07f, 0.09f, 0.16f}, L.night);
    // Pale downs with hedged fields, a wood and the village church.
    for (int x = 0; x < 128; ++x)
        for (int y = static_cast<int>(ridge(static_cast<float>(x)) - 3); y < 66; ++y) {
            const float down = y - ridge(static_cast<float>(x)) + 3;
            p.depth = 0.85f - 0.03f * down;
            const int strip = static_cast<int>((x + down * 1.8f) / 19.0f + 0.6f * std::sin(x * 0.05f));
            const float kind = hash01(static_cast<uint32_t>(strip) * 31u + 5u);
            Rgb c = kind < 0.35f ? Rgb{0.52f, 0.60f, 0.30f} : kind < 0.65f ? Rgb{0.40f, 0.54f, 0.28f} : Rgb{0.68f, 0.62f, 0.32f};
            c = scale(p.grass(c), 0.88f + 0.22f * soft_noise(x * 0.13f, y * 0.3f, 7));
            if (std::fabs(fract((x + down * 1.8f) / 19.0f + 0.6f * std::sin(x * 0.05f)) - 0.02f) < 0.05f)
                c = {0.20f, 0.32f, 0.20f};
            p.dot(x, y, p.snowy(c, 0.85f));
        }
    p.depth = 0.72f;
    p.wall(92, 34, 96, 44, {0.62f, 0.58f, 0.52f}, Texture::Plaster);
    for (int j = 0; j < 8; ++j)
        for (int x = 94 - j / 3; x <= 94 + j / 3; ++x) p.dot(x, 26 + j, {0.36f, 0.38f, 0.46f});
    p.roof(39, 97, 104, 43, 97, 106, {0.50f, 0.34f, 0.28f}, false);
    p.box(97, 43, 105, 45, {0.66f, 0.60f, 0.52f});
    p.lamp(94, 37, {1.0f, 0.80f, 0.45f}, p.lamps());
    p.lamp(100, 44, {1.0f, 0.74f, 0.38f}, p.lamps());
    for (int i = 0; i < 15; ++i) {
        const float x = 40 + 92 * hash01(i * 5u + 2u);
        if (x > 88 && x < 98)
            continue;
        p.foliage(x, ridge(x) + 0.5f, 4.0f + 3.0f * hash01(i * 7u), 3.0f, p.leaves({0.24f, 0.38f, 0.22f}, 0.7f),
                  static_cast<uint32_t>(i + 60), 1.0f - 0.55f * wi);
    }

    // The far field: ploughed in spring, golden in summer, stubble in autumn,
    // frosted furrows in winter.
    Rgb crop = scale({0.44f, 0.31f, 0.21f}, 1.0f);
    crop = mix(crop, {0.90f, 0.70f, 0.28f}, su);
    crop = mix(crop, {0.76f, 0.58f, 0.32f}, au);
    crop = mix(crop, {0.44f, 0.37f, 0.30f}, wi);
    p.depth = 0.32f;
    for (int x = 0; x < 128; ++x)
        for (int y = static_cast<int>(field_top(static_cast<float>(x))); y < 68; ++y) {
            const float d = (y - field_top(static_cast<float>(x))) / 16.0f;
            const float furrow = std::sin((x - 70.0f) / (0.35f + d) * 0.55f);
            float f = 0.92f + 0.12f * furrow + 0.22f * (soft_noise(x * 0.09f, y * 0.3f, 17) - 0.5f) + 0.10f * (grain(x, y, 3) - 0.5f);
            if (y == static_cast<int>(field_top(static_cast<float>(x))))
                f *= 1.16f;
            p.dot(x, y, p.snowy(scale(crop, f * (1.0f - 0.25f * wet)), 0.80f + 0.12f * furrow));
        }
    const std::vector<float> fieldStage = bg.px;

    // The hedge, and an apple tree that shades the end of the plot.
    p.depth = 0.12f;
    for (int i = 0; i < 24; ++i)
        p.foliage(i * 5.8f + 2, HedgeY + 3 - 1.4f * hash01(i * 3u), 5.0f, 3.4f + 1.4f * hash01(i * 5u),
                  p.leaves({0.17f, 0.33f, 0.14f}, 0.6f), static_cast<uint32_t>(i * 3 + 7), 1.0f - 0.35f * wi);
    p.depth = 0.0f;
    // The grass of the plot, lighter where it is trodden.
    p.meadow([](float x) { return 68.0f + 0.8f * std::sin(x * 0.2f); }, {0.34f, 0.50f, 0.20f}, {0.20f, 0.38f, 0.13f}, 23, 0.10f);
    {
        Painter::TreeStyle apple;
        apple.crown = {0.27f, 0.50f, 0.18f};
        apple.blossom = true;
        apple.width = 0.34f;
        p.tree(40, 76, 42, 37, apple);
        // The crown fills out over the longest boughs.
        const Rgb crown = mix(mix(p.leaves({0.26f, 0.48f, 0.17f}), {0.88f, 0.52f, 0.14f}, 0.6f * au), {0.94f, 0.72f, 0.80f}, 0.8f * sp);
        const float cover = 1.0f - std::clamp(wi * 1.05f, 0.0f, 1.0f);
        p.foliage(48, 42, 9, 6, crown, 211, cover);
        p.foliage(36, 38, 9, 5, scale(crown, 1.08f), 212, cover);
        p.foliage(46, 51, 7, 4, scale(crown, 0.85f), 213, cover);
        for (int i = 0; i < 9; ++i)
            p.dot(static_cast<int>(28 + 24 * hash01(i * 3u + 1u)), static_cast<int>(40 + 18 * hash01(i * 5u + 2u)), {0.92f, 0.20f, 0.12f},
                  std::min(1.0f, 0.7f * su + au));
    }

    // A picket fence along the back of the beds.
    const Rgb wood{0.56f, 0.44f, 0.32f};
    for (const int y : {70, 75})
        for (int x = 50; x < 128; ++x) p.dot(x, y, scale(wood, 0.66f + 0.14f * grain(x / 9, y, 3)));
    for (int x = 50; x < 128; x += 4) {
        const int top = 66 + static_cast<int>(1.9f * grain(x, 1, 5));
        for (int y = top; y < 80; ++y) {
            const float f = 0.80f + 0.30f * grain(x, y / 3, 6);
            p.dot(x, y, scale(wood, f * (p.side < 0 ? 1.18f : 0.86f)));
            p.dot(x + 1, y, scale(wood, f * (p.side < 0 ? 0.86f : 1.18f)));
        }
        p.snow_ledge(x, x + 1, top);
    }
    // Hollyhocks and delphiniums lean over the fence in the warm months.
    for (int i = 0; i < 7; ++i) {
        const float x = 72 + 8.2f * i, grown = std::clamp(0.45f * sp + su + 0.45f * au, 0.0f, 1.0f) * bare;
        static constexpr Rgb blooms[] = {{0.93f, 0.36f, 0.52f}, {0.52f, 0.42f, 0.95f}, {0.98f, 0.86f, 0.90f}};
        if (grown < 0.1f || x > 98)
            continue;
        p.foliage(x, 77, 3.4f, 3.0f, p.leaves({0.24f, 0.45f, 0.17f}, 0.6f), static_cast<uint32_t>(i + 80), grown);
        for (int j = 0; j < 14; ++j) {
            const float y = 76 - j * grown;
            p.dot(static_cast<int>(x), static_cast<int>(y), {0.28f, 0.48f, 0.20f}, 0.8f);
            if (j > 4)
                p.dot(static_cast<int>(x + (j % 3) - 1), static_cast<int>(y), scale(blooms[i % 3], 0.8f + 0.3f * hash01(j + i * 9u)),
                      su + 0.35f * au);
        }
    }

    // The beds: dark crumbly soil behind weathered boards.
    for (size_t b = 0; b < Beds.size(); ++b) {
        const auto& bed = Beds[b];
        const int y1 = static_cast<int>(bed.top + bed.height);
        for (int y = static_cast<int>(bed.top); y < y1; ++y) {
            const float v = (y - bed.top) / bed.height;
            for (int x = static_cast<int>(bed.x0 + 1.5f * (1 - v)); x < 128; ++x) {
                const float ridgeLine = std::sin(v * bed.height * 1.5f + 0.6f * soft_noise(x * 0.2f, b * 7.0f, 3));
                float f =
                    0.80f + 0.24f * ridgeLine + 0.42f * (soft_noise(x * 0.35f, y * 0.5f, 31) - 0.5f) + 0.22f * (grain(x, y, 9) - 0.5f);
                if (y == static_cast<int>(bed.top))
                    f *= 0.6f;
                p.dot(x, y, p.snowy(scale({0.38f, 0.26f, 0.18f}, f * (1.0f - 0.38f * wet)), 0.70f + 0.22f * ridgeLine));
            }
        }
        for (int y = y1; y < y1 + 3; ++y)
            for (int x = static_cast<int>(bed.x0) - 1; x < 128; ++x) {
                const int plank = (x + static_cast<int>(b) * 9) / 26;
                const float f = (y == y1       ? 1.22f
                                 : y == y1 + 2 ? 0.62f
                                               : 0.92f) *
                                (0.80f + 0.30f * grain(plank, static_cast<int>(b), 4)) * (0.90f + 0.20f * grain(x / 3, y, 6)) *
                                ((x + static_cast<int>(b) * 9) % 26 == 0 ? 0.5f : 1.0f);
                p.dot(x, y, p.snowy(scale({0.54f, 0.41f, 0.29f}, f), y == y1 ? 1.0f : 0.0f));
            }
        for (int x = static_cast<int>(bed.x0); x < 128; x += 5)  // grass creeps over the boards
            if (hash01(static_cast<uint32_t>(x) * 7u + b) < 0.5f)
                for (int j = 0; j < 3; ++j) p.dot(x + j / 2, y1 + 3 - j, scale(p.grass({0.34f, 0.54f, 0.18f}), 0.9f + 0.15f * j), bare);
    }

    // Back bed: runner beans up their canes, tomatoes ripening beside them.
    const Rgb vine = mix(p.leaves({0.26f, 0.48f, 0.16f}, 0.6f), {0.52f, 0.36f, 0.16f}, 0.35f * au);
    const float grown = std::clamp(0.30f * sp + su + 0.8f * au, 0.0f, 1.0f);
    for (int i = 0; i < 2; ++i) {
        const float x = 78.0f + 15.0f * i, foot = Beds[0].top + 6;
        for (const float o : {-5.0f, -1.8f, 1.8f, 5.0f})
            bg.capsule(x + o, foot, 0.5f, x - o * 0.18f, foot - 24, 0.4f, p.lit({0.66f, 0.54f, 0.34f}));
        for (int j = 0; j < 7; ++j) {
            const float t = j / 7.0f, y = foot - 1 - 21 * t * grown;
            p.foliage(x, y, 5.2f * (1 - 0.72f * t), 2.4f, scale(vine, 0.85f + 0.25f * t), static_cast<uint32_t>(i * 20 + j + 90),
                      std::min(1.0f, grown * 1.1f));
        }
        for (int j = 0; j < 16; ++j) {
            const float t = hash01(j * 3u + i), y = foot - 2 - 19 * t * grown, w = 4.6f * (1 - 0.7f * t);
            p.dot(static_cast<int>(x + (hash01(j * 7u + i) * 2 - 1) * w), static_cast<int>(y), {0.98f, 0.22f, 0.14f}, su);
        }
    }
    for (float x = 47; x < 72; x += 5.5f) {
        const auto seed = static_cast<uint32_t>(x * 3);
        if (std::fabs(x - ScarecrowX) < 3)
            continue;
        bg.capsule(x, 87, 0.45f, x, 74, 0.4f, p.lit({0.64f, 0.52f, 0.34f}));
        p.foliage(x, 82 + 2.5f * (1 - grown), 3.0f, 5.0f * grown + 0.5f, scale(vine, 1.05f), seed, grown);
        for (int i = 0; i < 5; ++i)
            p.dot(static_cast<int>(x - 2 + 5 * hash01(seed + i)), static_cast<int>(79 + 7 * hash01(seed * 3u + i)),
                  mix({0.95f, 0.22f, 0.10f}, {0.95f, 0.62f, 0.14f}, hash01(seed * 5u + i) * 0.7f), std::min(1.0f, su + 0.6f * au));
    }

    // Middle bed: cabbages and lettuces, red ones among them.
    for (int row = 0; row < 2; ++row)
        for (int i = 0; i < 11; ++i) {
            const auto seed = static_cast<uint32_t>(row * 40 + i * 3);
            const float x = Beds[1].x0 + 5 + 8.6f * i + 4.2f * row + 1.2f * (hash01(seed) - 0.5f), y = Beds[1].top + 2.0f + 5.0f * row;
            const float r = (3.6f + 1.0f * hash01(seed + 1) + 0.4f * row) * (0.50f * sp + su + 0.95f * au + 0.80f * wi);
            const float kind = hash01(static_cast<uint32_t>(i / 3) * 13u + 2u);
            Rgb leaf = kind < 0.35f ? Rgb{0.52f, 0.24f, 0.46f} : kind < 0.70f ? Rgb{0.36f, 0.60f, 0.36f} : Rgb{0.50f, 0.74f, 0.24f};
            leaf = mix(leaf, {0.30f, 0.44f, 0.38f}, 0.45f * wi);
            cabbage(p, x, y, r, leaf, seed);
        }

    // Front bed: seedlings in spring, carrots and courgettes in summer,
    // pumpkins in autumn, leeks in winter.
    const float top = Beds[2].top;
    if (sp > 0.05f)
        for (int row = 0; row < 3; ++row)
            for (float x = 44; x < 127; x += 4.6f) {
                const float y = top + 4.0f + 4.4f * row, jx = x + 2.0f * (row & 1);
                const Rgb shoot = p.lit({0.52f, 0.78f, 0.28f});
                bg.capsule(jx, y, 0.4f, jx, y - 2.0f, 0.35f, shoot, sp);
                bg.ellipse(jx - 1.1f, y - 2.4f, 1.2f, 0.65f, 0.5f, scale(shoot, 1.12f), sp);
                bg.ellipse(jx + 1.1f, y - 2.4f, 1.2f, 0.65f, -0.5f, scale(shoot, 0.88f), sp);
            }
    const float carrots = std::max(su, 0.8f * wi * bare);
    if (carrots > 0.05f)
        for (int row = 0; row < 3; ++row)
            for (float x = 44; x < 84; x += 5.2f) {
                const auto seed = static_cast<uint32_t>(x * 5 + row * 71);
                const float y = top + 4.5f + 4.2f * row, cx = x + 2.4f * (row & 1);
                for (int f = -3; f <= 3; ++f) {
                    const float h = (6.4f - 0.5f * std::abs(f)) * (0.75f + 0.4f * hash01(seed + f + 9));
                    const Rgb frond = p.lit(scale(p.leaves({0.32f, 0.60f, 0.20f}, 0.3f), 0.72f + 0.10f * (f * p.side + 3)));
                    bg.capsule(cx, y, 0.45f, cx + f * 0.95f, y - h, 0.4f, frond, carrots);
                }
                bg.ellipse(cx, y + 0.4f, 1.3f, 0.8f, 0, p.lit({0.98f, 0.48f, 0.12f}), su);
            }
    const float leaves = std::max(su, au);
    if (leaves > 0.05f) {
        const float from = au > su ? 46.0f : 88.0f;
        for (float x = from; x < 132; x += 6.0f)
            for (int row = 0; row < 2; ++row)
                p.foliage(x + 3 * row, top + 3 + 7 * row, 4.4f, 2.8f,
                          mix(p.leaves({0.28f, 0.52f, 0.18f}, 0.5f), {0.46f, 0.42f, 0.18f}, 0.5f * au), static_cast<uint32_t>(x * 3 + row),
                          leaves * (0.62f + 0.38f * su));
        for (const auto& [x, y, r] :
             {std::array<float, 3>{54, 116, 5.4f}, {69, 113, 3.8f}, {82, 118, 5.8f}, {97, 113, 4.2f}, {112, 117, 6.4f}, {125, 112, 3.8f}})
            if (au > 0.2f)
                pumpkin(p, x, y, r * au, mix({0.55f, 0.62f, 0.20f}, {0.98f, 0.46f, 0.08f}, au));
        for (int i = 0; i < 5; ++i) {
            const float x = 93 + 8.0f * i, y = top + 3 + 7 * hash01(i * 3u);
            bg.ellipse(x, y, 1.9f, 1.4f, 0, p.lit({1.0f, 0.74f, 0.10f}), su);
            p.dot(static_cast<int>(x), static_cast<int>(y), {0.90f, 0.46f, 0.06f}, su);
            bg.capsule(x + 2, y + 3.5f, 1.2f, x + 6, y + 2.5f, 1.0f, p.lit({0.20f, 0.42f, 0.14f}), su);
        }
    }
    if (wi > 0.05f)
        for (float x = 48; x < 128; x += 7.0f) {
            const float y = top + 9 + 3 * hash01(static_cast<uint32_t>(x));
            bg.capsule(x, y, 1.0f, x, y - 4, 0.9f, p.lit({0.88f, 0.92f, 0.80f}), wi);
            for (int f = -2; f <= 2; ++f)
                bg.capsule(x, y - 4, 0.7f, x + f * 1.9f, y - 10 + 0.9f * std::abs(f), 0.4f,
                           p.lit(p.snowy(scale({0.32f, 0.52f, 0.42f}, 0.8f + 0.1f * (f * p.side + 2)), 0.4f)), wi);
        }

    // The brick path from the shed door.
    for (int y = 84; y < 128; ++y) {
        const float mid = path_mid(static_cast<float>(y)), half = path_half(static_cast<float>(y)), v = (y - 84) / 44.0f;
        const int row = static_cast<int>(14 * std::pow(v, 0.7f));
        const bool joint = row != static_cast<int>(14 * std::pow(std::max(0.0f, v - 1 / 44.0f), 0.7f));
        const float wide = 2.6f + 2.6f * v;
        for (int x = std::max(0, static_cast<int>(mid - half - 1)); x <= static_cast<int>(mid + half + 1); ++x) {
            const float along = (x - mid) / wide + 0.5f * (row & 1) + 32.0f;
            const int brick = static_cast<int>(along);
            float f = 0.76f + 0.44f * grain(brick, row, 41) + 0.12f * (grain(x, y, 2) - 0.5f);
            if (joint || (along - brick) * wide < 0.9f)
                f = 0.56f;
            const float edge = std::fabs(x + 0.5f - mid) - half + 1.8f * (soft_noise(x * 0.5f, y * 0.5f, 3) - 0.5f);
            p.dot(x, y,
                  p.snowy(scale(mix({0.62f, 0.38f, 0.28f}, {0.58f, 0.50f, 0.42f}, grain(brick, row, 43)), f * (1 - 0.3f * wet)), 0.70f),
                  std::clamp(0.5f - edge, 0.0f, 1.0f));
        }
    }

    // The shed: weathered green boards, a tiled roof, a rose round the door.
    {
        const Rgb boards{0.36f, 0.52f, 0.47f}, trim{0.86f, 0.82f, 0.70f};
        p.box(static_cast<int>(ChimneyX) - 1, 39, static_cast<int>(ChimneyX) + 1, 50, {0.26f, 0.27f, 0.30f});
        p.box(static_cast<int>(ChimneyX) - 2, 38, static_cast<int>(ChimneyX) + 2, 38, {0.36f, 0.37f, 0.40f});
        p.wall(-2, 58, 35, 85, boards, Texture::Planks, 5);
        p.roof(43, 0, 31, 59, -5, 39, {0.60f, 0.30f, 0.22f}, false, 9);
        p.box(-2, 60, 38, 60, scale(boards, 0.42f));
        for (int y = 61; y < 86; ++y) p.dot(35, y, scale(trim, 0.85f));
        p.window(4, 66, 10, 8, trim);
        p.box(19, 64, 30, 85, scale(trim, 0.85f));
        for (int y = 65; y <= 85; ++y)
            for (int x = 20; x <= 29; ++x)
                p.dot(x, y, scale({0.76f, 0.32f, 0.20f}, Painter::texture(Texture::Planks, x + 1, y, 3) * (y == 74 ? 0.6f : 1.0f)));
        for (int y = 67; y < 72; ++y)
            for (int x = 22; x < 28; ++x) {
                p.dot(x, y, {0.12f, 0.15f, 0.20f});
                p.lamp(x, y, {1.0f, 0.74f, 0.38f}, p.lamps() * (x == 24 || x == 25 ? 0.5f : 0.9f));
            }
        p.dot(28, 76, {0.95f, 0.82f, 0.42f});
        // Window box and climbing rose.
        p.box(3, 76, 15, 78, {0.48f, 0.32f, 0.22f});
        const Rgb rose = p.leaves({0.23f, 0.43f, 0.17f}, 0.6f);
        p.foliage(9, 75, 6.5f, 1.8f, rose, 71, 1.0f - 0.7f * wi);
        for (int i = 0; i < 9; ++i) {
            const float t = i / 8.0f;
            p.foliage(34 - 14 * std::max(0.0f, t - 0.45f) * 1.8f, 85 - 25 * std::min(1.0f, t * 1.7f), 2.6f, 2.8f,
                      scale(rose, 0.9f + 0.2f * t), static_cast<uint32_t>(i + 120), 1.0f - 0.8f * wi);
        }
        const float bloom = std::min(1.0f, 0.5f * sp + su + 0.25f * au) * bare;
        for (int i = 0; i < 22; ++i) {
            const float t = hash01(i * 3u + 5u);
            const float x = 34 - 14 * std::max(0.0f, t - 0.45f) * 1.8f + 4 * (hash01(i * 5u) - 0.5f),
                        y = 85 - 25 * std::min(1.0f, t * 1.7f) + 4 * (hash01(i * 7u) - 0.5f);
            p.dot(static_cast<int>(x), static_cast<int>(y), {0.98f, 0.52f, 0.58f}, bloom);
            p.dot(static_cast<int>(x) + 1, static_cast<int>(y), {1.0f, 0.78f, 0.78f}, bloom);
            p.dot(static_cast<int>(3 + 12 * hash01(i * 11u)), static_cast<int>(73 + 3 * hash01(i * 13u)),
                  i % 2 ? Rgb{0.98f, 0.36f, 0.22f} : Rgb{1.0f, 0.84f, 0.34f}, bloom);
        }
        p.snow_ledge(-2, 38, 60, true);
    }

    // The day's harvest in a crate, and the watering can.
    {
        const int x0 = 30, y0 = 113;
        bg.ellipse(x0 + 6, y0 + 9, 9, 2.0f, 0, {0.03f, 0.03f, 0.02f}, 0.5f);
        for (int i = 0; i < 9; ++i) {
            const float x = x0 + 1.5f + 1.3f * i, y = y0 - 1.0f - 2.0f * hash01(i * 3u);
            const Rgb crop1 = i % 3 == 0 ? Rgb{0.98f, 0.46f, 0.10f} : i % 3 == 1 ? Rgb{0.92f, 0.18f, 0.12f} : Rgb{0.52f, 0.70f, 0.24f};
            bg.ellipse(x, y, 1.9f, 1.7f, 0,
                       p.lit(p.snowy(scale(mix(crop1, {0.62f, 0.48f, 0.30f}, 0.75f * wi), 0.9f + 0.3f * hash01(i)), 0.5f)));
        }
        for (int y = y0; y < y0 + 9; ++y)
            for (int x = x0; x <= x0 + 12; ++x) {
                const bool post = x < x0 + 2 || x > x0 + 10;
                p.dot(x, y,
                      scale({0.72f, 0.54f, 0.34f}, (post                ? 1.1f
                                                    : (y - y0) % 3 == 2 ? 0.38f
                                                                        : 0.88f) *
                                                       (0.88f + 0.24f * grain(x / 3, y, 4))));
            }
        const Rgb zinc{0.58f, 0.66f, 0.72f};
        const float cx = 5, cy = 116;
        bg.ellipse(cx + 1, cy + 5.5f, 8, 1.8f, 0, {0.03f, 0.03f, 0.02f}, 0.5f);
        bg.capsule(cx + 4, cy + 3, 0.9f, cx + 10, cy - 4, 0.7f, p.lit(scale(zinc, 0.85f)));
        bg.ellipse(cx + 10.5f, cy - 4.5f, 1.6f, 1.0f, -0.7f, p.lit(scale(zinc, 1.2f)));
        for (int y = static_cast<int>(cy) - 4; y < static_cast<int>(cy) + 6; ++y)
            for (int x = static_cast<int>(cx) - 4; x <= static_cast<int>(cx) + 4; ++x) {
                const float u = (x - cx) / 4.5f;
                p.dot(x, y,
                      scale(zinc, (0.78f + 0.40f * p.side * u) * (y == static_cast<int>(cy) - 4         ? 1.35f
                                                                  : (y - static_cast<int>(cy)) % 5 == 3 ? 0.72f
                                                                                                        : 1.0f)));
            }
        for (int i = 0; i < 10; ++i) {
            const float a = kPi * (1.0f + i / 9.0f);
            bg.ellipse(cx + 3.6f * std::cos(a), cy - 4 + 4.5f * std::sin(a), 0.7f, 0.7f, 0, p.lit(scale(zinc, 1.05f)));
        }
        p.snow_ledge(static_cast<int>(cx) - 3, static_cast<int>(cx) + 3, static_cast<int>(cy) - 5);
    }

    // Long shadows of the shed and the tree under a clear low sun.
    if (const float low = p.sun() * std::min(1.0f, 0.35f + L.twilight * 1.5f); low > 0.05f && p.side < 0)
        for (int y = 80; y < 92; ++y)
            for (int x = 36; x < 36 + (92 - y) * 1.2f; ++x) bg.blend(x, y, p.lit({0.06f, 0.10f, 0.08f}), 0.30f * low);

    // Puddles on the path mirror the shed and the sky.
    if (wet > 0.05f) {
        const std::vector<float> above = bg.px;
        p.mirror(84, 128, above, [&](int x, int y) {
            if (std::fabs(x + 0.5f - path_mid(static_cast<float>(y))) > path_half(static_cast<float>(y)) - 1)
                return 0.0f;
            return wet * (0.10f + 0.65f * smoothstep(0.50f, 0.62f, soft_noise(x * 0.13f, y * 0.24f, 31)));
        });
    }
    // Haze between the plot and the fields.
    p.mist(44, 72, 0.25f * L.twilight + 0.6f * L.fog, 5);

    sky_ = open_sky(bg, skyStage);
    for (size_t i = static_cast<size_t>(Horizon) * 128; i < sky_.size(); ++i) sky_[i] = 0;
    // The tractor drives where nothing nearer hides the field.
    field_.assign(128 * 128, 0);
    for (size_t i = 0; i < static_cast<size_t>(HedgeY) * 128; ++i) {
        const float* a = &bg.px[i * 3];
        const float* b = &fieldStage[i * 3];
        const float change = std::fabs(a[0] - b[0]) + std::fabs(a[1] - b[1]) + std::fabs(a[2] - b[2]);
        field_[i] = L.fog + L.twilight < 0.05f ? change == 0.0f : change < 0.25f;
    }
    backdrop_ = std::move(bg.px);
}

// An old plaid coat on a cross of poles, a sack for a head and a straw hat.
void AllotmentScene::draw_scarecrow()
{
    const auto& L = env();
    Painter p(cv_, L);
    p.fill = scale({0.09f, 0.11f, 0.18f}, L.night);
    const float wind = 0.35f + std::fabs(L.wind) + 0.8f * L.storm, flap = std::sin(t_ * (1.6f + wind)) * wind;
    const Rgb straw{0.94f, 0.78f, 0.36f}, sack{0.80f, 0.68f, 0.48f}, pole{0.48f, 0.36f, 0.24f};
    const int x = static_cast<int>(ScarecrowX), arm = 65;
    p.box(x, 60, x + 1, static_cast<int>(ScarecrowBase), pole);
    // Straw at the cuffs and below the hem.
    for (int side = -1; side <= 1; side += 2)
        for (int i = -1; i <= 1; ++i)
            cv_.capsule(x + side * 10.0f, arm + 1.0f, 0.5f, x + side * 14.0f, arm + 1.0f + 1.8f * i + 0.5f * flap, 0.35f,
                        p.lit(scale(straw, 0.95f + 0.1f * i)));
    for (int i = -2; i <= 2; ++i)
        cv_.capsule(x + i * 1.6f + 0.5f, 80, 0.5f, x + i * 2.1f + 0.5f + 0.7f * flap, 84.5f - 0.4f * std::abs(i), 0.35f,
                    p.lit(scale(straw, 0.85f)));
    const auto plaid = [&](int px, int py) {
        const bool a = (px + 60) % 4 == 0, b = py % 4 == 0;
        const Rgb c = a && b ? Rgb{0.96f, 0.72f, 0.36f} : a || b ? Rgb{0.46f, 0.16f, 0.20f} : Rgb{0.76f, 0.24f, 0.18f};
        return scale(c, 0.86f + 0.22f * grain(px, py, 5));
    };
    for (int px = x - 10; px <= x + 11; ++px) {  // sleeves, sagging at the cuffs
        const int sag = std::abs(px - x) > 7 ? 1 : 0;
        for (int py = arm - 1 + sag; py <= arm + 3 + sag; ++py) p.dot(px, py, scale(plaid(px, py), py >= arm + 2 + sag ? 0.68f : 1.0f));
    }
    for (int py = arm; py <= 81; ++py) {
        const float t = (py - arm) / 16.0f, half = 4.0f + 2.0f * t, shift = flap * t * t * 1.2f;
        for (int px = static_cast<int>(x + 0.5f - half + shift); px <= static_cast<int>(x + 0.5f + half + shift); ++px) {
            if (py > 79 && (px + py) % 3 == 0)
                continue;  // ragged hem
            const float u = (px - x - shift) / half;
            Rgb c = scale(plaid(px - static_cast<int>(shift), py), 0.92f + 0.26f * p.side * u);
            if (std::fabs(u) < 0.14f)
                c = scale(c, 0.5f);
            if (py > 71 && py < 76 && u > 0.2f && u < 0.75f)
                c = {0.34f, 0.46f, 0.66f};  // a blue patch
            p.dot(px, py, c);
        }
    }
    // Head: stitched smile, button eyes.
    for (int py = 55; py <= 63; ++py)
        for (int px = x - 3; px <= x + 4; ++px) {
            const float u = (px - x - 0.5f) / 4.2f, v = (py - 59.0f) / 4.8f;
            if (u * u + v * v < 1.0f)
                p.dot(px, py,
                      scale(sack, (0.92f + 0.24f * p.side * u - 0.12f * v) * (0.90f + 0.2f * grain(px, py, 7)) * (py < 57 ? 0.72f : 1.0f)));
        }
    for (const int ex : {x - 1, x + 2}) p.dot(ex, 59, {0.12f, 0.09f, 0.08f});
    for (int i = -1; i <= 2; ++i) p.dot(x + i, i == -1 || i == 2 ? 61 : 62, {0.42f, 0.20f, 0.14f});
    p.box(x - 2, 64, x + 3, 64, {0.22f, 0.44f, 0.62f});  // scarf
    // The hat: a wide brim and a dented crown with a band.
    for (int px = x - 7; px <= x + 8; ++px)
        p.dot(px, 56 + (std::abs(2 * px - 2 * x - 1) > 11 ? 1 : 0), scale(straw, 0.70f + 0.25f * grain(px, 1, 3)));
    for (int px = x - 6; px <= x + 7; ++px) p.dot(px, 55, scale(straw, 1.05f));
    for (int py = 50; py < 55; ++py)
        for (int px = x - 3 + (py == 50); px <= x + 4 - (py == 50); ++px)
            p.dot(
                px, py,
                py == 54 ? Rgb{0.66f, 0.22f, 0.16f} : scale(straw, 0.88f + 0.05f * p.side * (px - x) + 0.16f * (grain(px, py, 3) - 0.5f)));
    p.snow_ledge(x - 5, x + 6, 54);
    p.snow_ledge(x - 9, x + 10, arm - 2);
}

// Tall sunflowers at the end of the beds. Gusts lean them all, one after another.
void AllotmentScene::draw_sunflowers()
{
    const auto& L = env();
    const float grown = std::clamp(0.45f * L.spring + L.summer + L.autumn, 0.0f, 1.0f), bloom = L.summer + L.autumn;
    if (grown <= 0.05f || L.winter > 0.6f)
        return;
    const float old = L.autumn / std::max(0.01f, bloom);
    Painter p(cv_, L);
    p.fill = scale({0.09f, 0.11f, 0.18f}, L.night);
    const Rgb stem = mix(p.grass({0.34f, 0.56f, 0.20f}), {0.52f, 0.42f, 0.20f}, 0.7f * old);
    constexpr std::array<std::array<float, 4>, 5> Plants{
        {{104, 88, 33, 4.6f}, {123, 90, 38, 5.2f}, {113, 91, 43, 5.6f}, {98, 91, 24, 3.8f}, {118, 95, 26, 4.4f}}};
    for (size_t i = 0; i < Plants.size(); ++i) {
        const auto [x, foot, tall, size] = Plants[i];
        const float gust = std::pow(std::max(0.0f, std::sin(t_ * 0.35f - i * 0.5f)), 5.0f);
        const float lean =
            (0.9f * std::sin(t_ * 0.8f + i * 1.7f) + 2.6f * gust * (1.0f + L.storm)) * (L.wind < 0 ? -1.0f : 1.0f) + 2.0f * L.wind;
        const float h = tall * grown, mx = x + 0.3f * lean, my = foot - h * 0.55f, hx = x + lean, hy = foot - h;
        cv_.capsule(x, foot, 1.0f, mx, my, 0.85f, p.lit(scale(stem, 0.85f)));
        cv_.capsule(mx, my, 0.85f, hx, hy, 0.7f, p.lit(stem));
        for (int leaf = 0; leaf < 5; ++leaf) {
            const float t = 0.15f + 0.15f * leaf, side = leaf % 2 ? 1.0f : -1.0f, lx = x + lean * t * t, ly = foot - h * t;
            const Rgb c = scale(p.leaves({0.30f, 0.56f, 0.18f}, 0.5f), side * p.side > 0 ? 1.15f : 0.72f);
            cv_.ellipse(lx + side * 3.0f, ly + 0.6f + old, 3.2f, 1.5f, side * (0.35f + 0.5f * old), p.lit(c));
            cv_.capsule(lx, ly, 0.3f, lx + side * 5.0f, ly + side * side * 1.4f, 0.2f, p.lit(scale(c, 1.3f)), 0.6f);
        }
        if (bloom < 0.05f) {
            cv_.ellipse(hx, hy, 2.0f, 2.2f, 0, p.lit({0.40f, 0.62f, 0.22f}));
            continue;
        }
        const float cx = hx - 0.8f, cy = hy + 1.8f * old, r = size * bloom;
        const Rgb petal = mix({1.0f, 0.76f, 0.10f}, {0.74f, 0.44f, 0.12f}, 0.75f * old);
        for (int y = static_cast<int>(cy - r - 2); y <= static_cast<int>(cy + r + 2); ++y)
            for (int px = static_cast<int>(cx - r - 2); px <= static_cast<int>(cx + r + 2); ++px) {
                const float dx = px + 0.5f - cx, dy = y + 0.5f - cy, d = std::sqrt(dx * dx + dy * dy) / r;
                if (d > 1.2f)
                    continue;
                const float a = std::atan2(dy, dx);
                const float ray = 0.5f + 0.5f * std::cos(a * 11.0f + i);
                if (d > 0.90f + 0.30f * ray)
                    continue;
                Rgb c;
                if (d < 0.52f)
                    c = scale({0.38f, 0.20f, 0.08f},
                              0.75f + 0.5f * grain(static_cast<int>(dx + 20), static_cast<int>(dy + 20), 3) - 0.25f * dy / r);
                else
                    c = scale(mix(scale(petal, 0.72f), petal, ray), 0.96f - 0.16f * dy / r + 0.12f * p.side * dx / r);
                p.dot(px, y, c);
            }
    }
}

void AllotmentScene::draw_tractor(float dt)
{
    const auto& L = env();
    tractor_ = std::fmod(tractor_ + dt, TractorCycle);
    const float crossing = 42.0f;
    if (tractor_ > crossing || L.daylight < 0.25f || L.snow_cover > 0.5f || L.storm > 0.3f)
        return;
    // It comes in from the open right-hand side, heading left.
    const float x = 140.0f - 160.0f * (tractor_ / crossing), y = TractorY;
    const auto cap = [&](float x0, float y0, float r0, float x1, float y1, float r1, Rgb c) { cv_.capsule(x0, y0, r0, x1, y1, r1, c); };
    // A fresh, darker track behind the wheels.
    for (float back = 3.0f; back < 26.0f; back += 1.0f)
        cv_.blend(static_cast<int>((x + back)), static_cast<int>((y - 0.3f)), lit({0.24f, 0.20f, 0.14f}, 0.4f),
                  0.35f * (1.0f - back / 26.0f));
    // Dust in dry weather, drifting behind.
    if (L.rain < 0.1f && L.snow_cover < 0.1f && L.wetness < 0.3f)
        for (int i = 1; i < 6; ++i) {
            const float age = i * 0.6f;
            cv_.glow((x + 3.0f - i * 2.2f), (y - 0.8f - 0.4f * i), (1.2f + 0.5f * i), from_env(L.lit({0.72f, 0.62f, 0.46f}, 0.4f)),
                     0.10f * (1.0f - age / 4.0f));
        }
    const float depth = 0.35f + 0.5f * L.fog;
    const Rgb body = lit({0.20f, 0.46f, 0.22f}, depth), tyre = lit({0.10f, 0.10f, 0.10f}, depth), cab = lit({0.70f, 0.74f, 0.76f}, depth);
    const float bump = 0.15f * std::sin(t_ * 9.0f);
    cap(x + 1.5f, y - 2.6f + bump, 1.2f, x - 2.5f, y - 2.2f + bump, 1.0f, body);    // bonnet and body
    cv_.ellipse((x + 1.8f), (y - 1.6f), 1.8f, 1.8f, 0.0f, tyre);                    // big rear wheel
    cv_.ellipse((x - 2.8f), (y - 0.9f), 1.0f, 1.0f, 0.0f, tyre);
    cv_.set(static_cast<int>((x + 1.8f)), static_cast<int>((y - 1.6f)), lit({0.85f, 0.70f, 0.20f}, 0.35f));  // wheel hub
    for (float yy = y - 6.0f; yy < y - 3.0f; yy += 1.0f) cv_.blend(static_cast<int>((x + 2.4f)), static_cast<int>(yy), cab, 0.9f);
    cap(x + 3.0f, y - 6.2f + bump, 0.3f, x + 0.3f, y - 6.2f + bump, 0.3f, body);  // cab roof
    cap(x - 1.6f, y - 3.4f, 0.2f, x - 1.6f, y - 5.0f, 0.2f, tyre);                // exhaust
    if (L.lamp() > 0.1f)
        cv_.glow((x - 3.6f), (y - 2.4f), 2.5f, {1.0f, 0.92f, 0.7f}, 0.6f * L.lamp());
    // The hedge, the shed, the tree and the sunflowers stand in front of it.
    const int y0 = std::max(0, static_cast<int>((y - 10.0f))), y1 = std::min(cv_.h, static_cast<int>(std::ceil(HedgeY)));
    for (int row = y0; row < y1; ++row)
        for (int col = 0; col < cv_.w; ++col) {
            const size_t i = static_cast<size_t>(row * cv_.w + col);
            if (!field_[i])
                std::copy_n(&backdrop_[i * 3], 3, &cv_.px[i * 3]);
        }
}

void AllotmentScene::update_crows(float dt)
{
    const auto& L = env();
    const bool weather = L.storm < 0.3f && L.rain < 0.6f && L.daylight > 0.3f;
    bool any = false;
    for (const auto& c : crows_) any |= c.state != 0;
    if (!any) {
        crowWait_ -= dt;
        if (crowWait_ <= 0.0f && weather) {
            // One to three crows come in from the same side.
            const int count = 1 + static_cast<int>(rnd() * 2.99f);
            const bool fromLeft = rnd() < 0.5f;
            std::array<size_t, Perches.size()> order{};
            for (size_t i = 0; i < order.size(); ++i) order[i] = i;
            for (size_t i = order.size() - 1; i > 0; --i) std::swap(order[i], order[static_cast<size_t>(rnd() * (i + 0.999f))]);
            // At most one crow on the scarecrow, so the birds don't frame it.
            size_t next = 0;
            bool onScarecrow = false;
            for (int i = 0; i < count; ++i) {
                while (next < order.size() - 1 && onScarecrow && order[next] < 2) ++next;
                onScarecrow |= order[next] < 2;
                auto& c = crows_[static_cast<size_t>(i)];
                const Point p = Perches[order[next++]];
                c = {fromLeft ? -8.0f - 10.0f * i : 136.0f + 10.0f * i, 20.0f + 12.0f * rnd(), p.x, p.y, 0.0f, rnd() * kTau, 1, !fromLeft};
            }
        }
        return;
    }
    for (auto& c : crows_) {
        c.phase += dt;
        if (c.state == 1 || c.state == 3) {
            const float dx = c.tx - c.x, dy = c.ty - c.y, d = std::sqrt(dx * dx + dy * dy);
            const float step = std::min(d, (c.state == 1 ? 26.0f : 32.0f) * dt);
            if (d > 0.01f) {
                c.x += dx / d * step;
                c.y += dy / d * step;
                c.left = dx < 0.0f;
            }
            if (c.state == 1 && d < 0.3f) {
                c.state = 2;
                c.timer = 9.0f + 10.0f * rnd();
            }
            else if (c.state == 3 && d < 0.5f) {
                c.state = 0;
            }
        }
        else if (c.state == 2) {
            c.timer -= dt;
            // Now and then a short hop on the ground, or a turn on a perch.
            if (rnd() < dt * 0.25f) {
                if (c.y > 90.0f)
                    c.x = std::clamp(c.x + (c.left ? -1.5f : 1.5f), 46.0f, 122.0f);
                else
                    c.left = !c.left;
            }
            if (c.timer <= 0.0f) {
                c.state = 3;
                const bool goLeft = rnd() < 0.5f;
                c.tx = goLeft ? -12.0f : 140.0f;
                c.ty = 10.0f + 15.0f * rnd();
            }
        }
    }
    bool still = false;
    for (const auto& c : crows_) still |= c.state != 0;
    if (!still)
        crowWait_ = 30.0f + 40.0f * rnd();
}

void AllotmentScene::draw_crow(const Crow& c)
{
    if (c.state == 0)
        return;
    const Rgb black = subject({0.08f, 0.08f, 0.10f}), sheen = subject({0.22f, 0.24f, 0.32f}), beak = subject({0.30f, 0.28f, 0.26f});
    const float f = c.left ? -1.0f : 1.0f;
    const auto cap = [&](float x0, float y0, float r0, float x1, float y1, float r1, Rgb col) {
        constexpr float Size = 1.5f;  // drawn small, shown larger, standing on its feet
        cv_.capsule(c.x + (x0 - c.x) * Size, c.y + (y0 - c.y) * Size, r0 * Size, c.x + (x1 - c.x) * Size, c.y + (y1 - c.y) * Size,
                    r1 * Size, col);
    };
    if (c.state == 2) {
        // Standing: body tilted forward, pecking now and then on the ground.
        const bool ground = c.y > 90.0f;
        const float peck = ground && std::fmod(c.phase + c.x, 3.0f) < 0.5f ? 1.0f : 0.0f;
        cap(c.x - f * 1.6f, c.y - 1.2f, 0.4f, c.x + f * 0.8f, c.y - 2.2f, 1.1f, black);                              // tail and body
        cap(c.x + f * 1.4f, c.y - 2.8f + 1.4f * peck, 0.8f, c.x + f * 1.4f, c.y - 2.8f + 1.4f * peck, 0.8f, black);  // head
        cap(c.x + f * 2.1f, c.y - 2.8f + 1.4f * peck, 0.3f, c.x + f * 3.0f, c.y - 2.6f + 1.6f * peck, 0.15f, beak);
        cap(c.x + f * 0.3f, c.y - 2.6f, 0.4f, c.x - f * 0.6f, c.y - 1.8f, 0.3f, sheen);  // folded wing
        cap(c.x, c.y - 1.0f, 0.15f, c.x, c.y, 0.15f, black);                             // legs
        return;
    }
    // Flying: wings beat, slower when gliding in to land.
    const float beat = std::sin(c.phase * (c.state == 1 ? 9.0f : 12.0f));
    cap(c.x - f * 1.8f, c.y + 0.2f, 0.5f, c.x + f * 1.2f, c.y, 0.9f, black);
    cap(c.x + f * 1.8f, c.y - 0.2f, 0.7f, c.x + f * 1.8f, c.y - 0.2f, 0.7f, black);
    for (float side : {-0.6f, 0.6f})
        cap(c.x + side * 0.4f, c.y - 0.2f, 0.4f, c.x + side * 4.0f - f * 0.5f, c.y - 2.6f * beat, 0.25f, black);
}

void AllotmentScene::draw_smoke(float dt)
{
    const auto& L = env();
    // The stove is lit on cold days and in the evening.
    const float lit_stove = std::clamp((10.0f - L.temperature) / 8.0f, 0.0f, 1.0f) * (L.storm > 0.5f ? 0.0f : 1.0f);
    smokeClock_ += dt * 2.5f * lit_stove;
    while (smokeClock_ >= 1.0f) {
        smokeClock_ -= 1.0f;
        smoke_.push_back({ChimneyX + 0.25f, ChimneyTop - 0.6f, 0.0f});
    }
    for (auto& p : smoke_) {
        p.age += dt;
        p.x += (-1.6f + 2.0f * L.wind) * std::min(1.0f, p.age * 0.7f) * dt;  // rises first, then drifts away from the tree
        p.y -= 1.4f * dt;
    }
    std::erase_if(smoke_, [](const Puff& p) { return p.age > 6.0f; });
    const Rgb c = from_env(L.lit({0.50f, 0.49f, 0.48f}, 0.1f));
    for (const auto& p : smoke_) {
        const float a = 0.50f * (1.0f - p.age / 6.0f);
        cv_.puff(p.x, p.y, (1.3f + p.age * 1.0f), c, a);
    }
}

bool AllotmentScene::render(rgb_matrix::FrameCanvas* canvas)
{
    float dt = 0.0f;
    begin_frame(dt);
    const float raw = std::clamp(static_cast<float>(frame_context().delta_seconds), 0.0f, 0.1f);
    const auto& L = env();
    if (environment_changed(backdropKey_) || backdrop_.empty())
        build_backdrop();
    cv_.px = backdrop_;

    paint_music_layer(&sky_, music_bars(Horizon, 40.0f));
    paint_clouds_behind(cv_, backdrop_, sky_, L, t_, Horizon, 3, 36, 21);
    // Lightning lights the whole garden for a moment, not just the figures.
    if (L.flash > 0.01f)
        for (int y = static_cast<int>(Horizon); y < 128; ++y)
            for (int x = 0; x < 128; ++x) cv_.add(x, y, {0.55f, 0.58f, 0.70f}, 0.22f * L.flash);

    draw_tractor(dt);
    draw_smoke(dt);
    update_crows(dt);
    // Crows on the fence and the shed sit behind the scarecrow.
    const auto behind = [](const Crow& c) { return c.state == 2 && c.y > 65.0f && c.y < 70.0f; };
    for (const auto& c : crows_)
        if (behind(c))
            draw_crow(c);
    draw_scarecrow();
    draw_sunflowers();
    for (const auto& c : crows_)
        if (!behind(c))
            draw_crow(c);

    // Butterflies over the beds on summer days.
    if (L.summer > 0.5f && L.daylight > 0.6f && L.rain < 0.1f)
        for (uint32_t i = 0; i < 3; ++i) {
            const float x = 84.0f + 34.0f * std::sin(t_ * 0.13f * (1.0f + 0.4f * i) + i * 2.0f),
                        y = 94.0f + 12.0f * std::sin(t_ * 0.21f + i * 4.0f);
            const float wing = 0.5f + 1.3f * std::fabs(std::sin(t_ * 9.0f + i));
            const Rgb c = subject(i == 0 ? Rgb{1.0f, 0.96f, 0.86f} : i == 1 ? Rgb{1.0f, 0.58f, 0.14f} : Rgb{0.60f, 0.72f, 1.0f});
            cv_.ellipse(x - wing, y - 0.4f, wing, 1.4f, 0.3f, c, 0.95f);
            cv_.ellipse(x + wing, y - 0.4f, wing, 1.4f, -0.3f, c, 0.95f);
            cv_.blend(static_cast<int>(x), static_cast<int>(y), {0.12f, 0.08f, 0.06f}, 0.9f);
        }
    // Drips run off the shed's eave and ring the puddles in the rain.
    if (L.rain > 0.1f)
        for (int i = 0; i < 5; ++i) {
            const float clock = t_ * 0.9f + i * 0.37f, fall = fract(clock);
            const auto id = static_cast<uint32_t>(clock) * 5u + i;
            const Rgb drop = mix(from_env(L.sky(0.3f)), {1, 1, 1}, 0.4f);
            cv_.blend(static_cast<int>(36 + 3 * hash01(id)), static_cast<int>(61 + fall * fall * 26), drop, 0.7f * L.rain);
            const float y = 92 + 32 * hash01(id + 3), x = path_mid(y) + (hash01(id + 7) - 0.5f) * 1.4f * path_half(y),
                        r = 0.6f + 3.2f * fall;
            for (int seg = 0; seg < 12; ++seg)
                cv_.blend(static_cast<int>(x + std::cos(kTau * seg / 12) * r), static_cast<int>(y + std::sin(kTau * seg / 12) * r * 0.4f),
                          drop, 0.5f * (1 - fall) * L.rain);
        }
    // Leaves in autumn, petals in spring, fireflies on summer nights.
    drift_.update(raw, L, 128, 128, [](float) { return 134.0f; }, 0.6f);
    drift_.draw(surface(), L);
    // Lamplight from the shed warms the boards, the roses and the path.
    if (const float lamp = std::min(1.0f, L.lamp() * 1.4f); lamp > 0.02f) {
        Painter p(cv_, L);
        const float flame = lamp * (0.95f + 0.05f * std::sin(t_ * 2.1f) * std::sin(t_ * 5.3f));
        p.shine(9, 70, 17, 17, {1.0f, 0.66f, 0.30f}, 0.85f * flame);
        p.shine(25, 71, 15, 17, {1.0f, 0.64f, 0.28f}, 0.8f * flame);
        p.shine(23, 94, 32, 18, {1.0f, 0.62f, 0.28f}, 1.2f * flame);
    }

    // Fog lies over the fields and thins out towards the nearest bed.
    if (L.fog > 0.02f)
        Environment::paint_fog(surface(), L, t_, 40.0f, 104.0f);
    precip_.set_max(static_cast<int>(190 * render_quality_scale()));
    paint_weather(raw, Horizon, [](float x) { return 72.0f + 58.0f * hash01(static_cast<uint32_t>(std::max(0.0f, x) * 7.0f)); });
    present(canvas);
    wait_until_next_frame();
    return true;
}

Scenes::SceneDescriptor AllotmentScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "garden";
    d.tags = {"scenery",  "garden",    "countryside", "farm",        "seasons",     "calm",       "nature",
              "fits:day", "fits:dawn", "fits:spring", "fits:summer", "fits:autumn", "fits:clear", "fits:cloudy"};
    d.intensity = 0.15f;
    d.motion = 0.15f;
    d.music_affinity = 0.05f;
    d.performance_cost = 0.3f;
    environment_->add_variants(d);
    music_layer_->describe(d);
    return d;
}

}  // namespace Hobbies
