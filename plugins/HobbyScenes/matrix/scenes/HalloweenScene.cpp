#include "HalloweenScene.h"

#include "Backdrop.h"

namespace Hobbies {
namespace {

// Layout in the 128x128 art space.
constexpr float Horizon = 76.0f;  // far edge of the fields
constexpr float LaneTop = 73.0f;  // the doorstep of the house
constexpr Point Moon{91.0f, 27.0f};
constexpr float MoonR = 19.0f;

struct Pumpkin {
    float x, y, r;  // centre and radius
    float phase;    // flicker offset
    int face;       // 0 triangle eyes and grin, 1 round eyes and a howl, 2 slanted sly eyes
};
// Big ones on the verges, smaller ones leading up the lane to the porch.
constexpr std::array<Pumpkin, 11> Pumpkins{{{19.0f, 112.0f, 11.0f, 0.0f, 0},
                                            {108.0f, 113.0f, 10.0f, 1.3f, 2},
                                            {123.0f, 122.0f, 6.0f, 2.9f, 1},
                                            {37.0f, 121.0f, 6.0f, 4.1f, 1},
                                            {3.0f, 122.0f, 6.5f, 6.0f, 2},
                                            {34.0f, 87.5f, 4.6f, 5.3f, 0},
                                            {98.0f, 103.0f, 4.0f, 0.7f, 0},
                                            {47.0f, 92.5f, 3.3f, 2.2f, 2},
                                            {75.0f, 84.5f, 2.5f, 3.6f, 0},
                                            {47.0f, 76.0f, 2.2f, 4.8f, 0},
                                            {63.5f, 76.0f, 2.2f, 1.9f, 0}}};
// Windows of the house: x, y, width, height and how lively the candle is.
constexpr std::array<std::array<int, 4>, 7> Windows{
    {{40, 55, 5, 7}, {66, 55, 5, 7}, {42, 44, 4, 5}, {64, 44, 4, 5}, {53, 35, 4, 5}, {77, 49, 4, 6}, {77, 36, 4, 5}}};

constexpr Rgb Fire{1.0f, 0.90f, 0.36f};
constexpr Rgb Ember{1.0f, 0.45f, 0.08f};

float lane_center(float y)
{
    const float v = std::clamp((y - LaneTop) / (128.0f - LaneTop), 0.0f, 1.0f);
    return 55.5f + 12.0f * std::sin(v * 3.6f) * (0.35f + 0.5f * v) + 6.0f * v;
}
float lane_half(float y)
{
    const float v = std::clamp((y - LaneTop) / (128.0f - LaneTop), 0.0f, 1.0f);
    return 2.4f + 20.0f * std::pow(v, 1.35f);
}
// Far field edge: low rolling hills, with the house's knoll in the middle.
float hill_top(float x)
{
    const float knoll = 7.0f * std::exp(-((x - 56.0f) * (x - 56.0f)) / 900.0f);
    return Horizon + 3.0f - 5.0f * hill(x, 1.7f) - knoll;
}

bool inside_tri(float px, float py, Point a, Point b, Point c)
{
    const auto side = [](Point p, Point q, float x, float y) { return (q.x - p.x) * (y - p.y) - (q.y - p.y) * (x - p.x); };
    const float d1 = side(a, b, px, py), d2 = side(b, c, px, py), d3 = side(c, a, px, py);
    const bool neg = d1 < 0 || d2 < 0 || d3 < 0, pos = d1 > 0 || d2 > 0 || d3 > 0;
    return !(neg && pos);
}

// Is (u, v), in radii from the centre, cut out of the pumpkin?
bool carved(int face, float u, float v)
{
    const float a = std::fabs(u);
    if (face == 1) {
        const float ex = (a - 0.42f) / 0.21f, ey = (v + 0.22f) / 0.26f, mx = u / 0.27f, my = (v - 0.38f) / 0.28f;
        return ex * ex + ey * ey < 1.0f || mx * mx + my * my < 1.0f;
    }
    if (face == 2) {
        if (inside_tri(a, v, {0.72f, -0.46f}, {0.12f, -0.08f}, {0.60f, 0.02f}))
            return true;
    }
    else if (inside_tri(a, v, {0.66f, -0.02f}, {0.15f, -0.02f}, {0.40f, -0.50f}) ||
             inside_tri(u, v, {-0.13f, 0.18f}, {0.13f, 0.18f}, {0, -0.02f}))
        return true;
    const float w = u / 0.80f;
    if (std::fabs(w) > 1.0f)
        return false;
    const float bow = 1.0f - w * w, skew = face == 2 ? 0.10f * w : 0.0f;
    const float top = 0.38f - 0.14f * (1.0f - bow) + skew, bottom = 0.40f + 0.28f * bow - 0.10f * (1.0f - bow) + skew;
    const bool upper = std::fabs(a - 0.24f) < 0.10f && v < top + 0.13f, lower = a < 0.09f && v > bottom - 0.14f;
    return v >= top && v <= bottom && !upper && !lower;
}

// Small silhouettes, one character per pixel.
constexpr std::array<const char*, 9> Witch{"......##.......", ".....###.......", "....#####......", ".....###.......", "...#####.......",
                                           "..########.....", ".#..#####...###", "###############", "##...##........"};
constexpr std::array<const char*, 9> Cat{".#.#...", ".###...", ".###...", ".###...", ".####..", ".#####.", ".#####.", ".#####.", ".######"};

float flicker(float t, float phase)
{
    const float base =
        0.80f + 0.10f * std::sin(t * 7.3f + phase) * std::sin(t * 4.1f + phase * 1.7f) + 0.06f * std::sin(t * 17.0f + 3.0f * phase);
    // Now and then a draught makes the candle gutter for a moment.
    const float slot = std::floor(t * 0.4f + phase);
    const float dip =
        hash01(static_cast<uint32_t>(slot * 7919.0f + phase * 131.0f)) < 0.18f ? std::sin(fract(t * 0.4f + phase) * kPi) : 0.0f;
    return std::clamp(base - 0.35f * dip, 0.3f, 1.0f);
}

}  // namespace

HalloweenLaneScene::HalloweenLaneScene()
{
    // Always an autumn night; snow and storms do not suit a pumpkin lane.
    Environment::Adapt adapt;
    adapt.time = false;
    adapt.season = false;
    adapt.weather_allowed = {Environment::Weather::Clear, Environment::Weather::PartlyCloudy, Environment::Weather::Overcast,
                             Environment::Weather::Fog,   Environment::Weather::Drizzle,      Environment::Weather::Rain};
    adapt.weather_variants = {Environment::Weather::Fog, Environment::Weather::Rain};
    use_environment({Environment::TimeOfDay::Night, Environment::Weather::Clear, Environment::Season::Autumn, std::nullopt, std::nullopt},
                    adapt);
    use_music_layer();
}

void HalloweenLaneScene::initialize(int width, int height)
{
    HobbySceneBase::initialize(width, height);
    use_art_canvas();
    backdrop_.clear();
    // Bats already on their way across the sky, a ghost already drifting.
    for (size_t i = 0; i < bats_.size(); ++i) {
        auto& b = bats_[i];
        b.phase = 0.18f + 0.11f * static_cast<float>(i) + 0.05f * rnd();
        b.speed = 0.075f + 0.02f * rnd();
        b.lane = 0.5f + 0.3f * (rnd() - 0.5f);
        b.flap = kTau * rnd();
        b.dir = i % 2 == 0 ? 1 : -1;
    }
    batPause_ = 0.0f;
    ghost_ = {};
    ghost_.life = 11.0f;
    ghost_.age = 2.2f;
    ghost_.x0 = 84.0f;
    ghost_.x1 = 116.0f;
    ghost_.y = 70.0f;
    ghost_.size = 1.0f;
    ghostWait_ = 14.0f;
    witch_ = -1.0f;
    witchWait_ = 9.0f;
}

void HalloweenLaneScene::build_backdrop()
{
    const auto& L = env();
    Canvas bg;
    bg.resize(128, 128);
    const Environment::Surface s{bg.px.data(), 128, 128, 1.0f};
    const float clear = (1.0f - 0.75f * L.overcast) * (1.0f - 0.55f * L.fog);

    // A violet night with a smouldering horizon and torn, moonlit cloud.
    Environment::paint_sky(s, L, Horizon);
    for (int y = 0; y < 84; ++y)
        for (int x = 0; x < 128; ++x) {
            const float v = std::min(1.0f, y / Horizon);
            Rgb c = v < 0.55f ? mix({0.060f, 0.045f, 0.155f}, {0.185f, 0.090f, 0.270f}, v / 0.55f)
                              : mix({0.185f, 0.090f, 0.270f}, {0.52f, 0.20f, 0.22f}, (v - 0.55f) / 0.45f);
            const float cloud = smoothstep(
                0.50f, 0.78f, 0.65f * soft_noise(x * 0.030f + y * 0.02f, y * 0.11f, 3) + 0.35f * soft_noise(x * 0.09f, y * 0.24f, 8));
            const float dx = x - Moon.x, dy = y - Moon.y, halo = std::exp(-(dx * dx + dy * dy) / 1500.0f) * clear;
            c = mix(c, mix({0.23f, 0.15f, 0.34f}, {0.80f, 0.56f, 0.52f}, halo), cloud * (0.45f + 0.35f * halo));
            c = mix(c, {0.24f, 0.22f, 0.33f}, 0.60f * L.overcast);
            bg.set(x, y, c);
        }
    Environment::paint_stars(s, L, Horizon * 0.7f, 0.0f, 31, 70);
    bg.glow(Moon.x, Moon.y, 52.0f, {0.98f, 0.62f, 0.40f}, 0.30f * clear);
    bg.glow(Moon.x, Moon.y, 28.0f, {1.0f, 0.82f, 0.56f}, 0.26f * clear);
    const std::vector<float> skyStage = bg.px;

    // The harvest moon, with seas and craters.
    const Rgb moonLight = mix(Rgb{0.46f, 0.40f, 0.44f}, Rgb{1.0f, 0.90f, 0.64f}, clear);
    for (int y = static_cast<int>(Moon.y - MoonR); y <= static_cast<int>(Moon.y + MoonR); ++y)
        for (int x = static_cast<int>(Moon.x - MoonR); x <= static_cast<int>(Moon.x + MoonR); ++x) {
            const float dx = x + 0.5f - Moon.x, dy = y + 0.5f - Moon.y, d = std::sqrt(dx * dx + dy * dy) / MoonR;
            const float sea = smoothstep(
                0.46f, 0.66f, 0.7f * soft_noise(dx * 0.13f + 9, dy * 0.13f + 9, 5) + 0.3f * soft_noise(dx * 0.34f + 9, dy * 0.34f + 9, 6));
            float f = 1.0f - 0.26f * sea - 0.05f * grain(x, y, 4);
            f *= 1.0f - 0.34f * smoothstep(0.55f, 1.0f, d) * std::clamp(0.6f - (dx - dy) / (2 * MoonR), 0.0f, 1.0f);
            bg.blend(x, y, scale(moonLight, f), std::clamp((1.0f - d) * MoonR + 0.5f, 0.0f, 1.0f));
        }

    // The land in moonlight: a violet fill keeps every surface readable.
    Painter p(bg, L);
    p.side = 1.0f;  // the moon stands on the right
    p.fill = scale({0.33f, 0.27f, 0.46f}, 0.55f + 0.45f * clear);
    // Far woods beyond the fields.
    p.depth = 0.5f;
    for (int x = -2; x < 130; x += 5) {
        const auto seed = static_cast<uint32_t>(x + 60);
        p.conifer(x + 3.0f * hash01(seed), hill_top(static_cast<float>(x)) + 4, 9.0f + 8.0f * hash01(seed * 3u), seed,
                  {0.20f, 0.20f, 0.34f});
    }
    p.depth = 0.0f;
    p.meadow([](float x) { return hill_top(x); }, {0.33f, 0.36f, 0.34f}, {0.23f, 0.24f, 0.15f}, 19, 0.35f);
    for (int i = 0; i < 260; ++i) {  // fallen leaves
        const float y = 80 + 48 * std::sqrt(hash01(i * 3u + 7u));
        static constexpr Rgb fallen[] = {{0.80f, 0.34f, 0.12f}, {0.62f, 0.20f, 0.12f}, {0.86f, 0.56f, 0.18f}, {0.46f, 0.26f, 0.16f}};
        p.dot(static_cast<int>(hash01(i * 5u + 1u) * 128), static_cast<int>(y), fallen[i % 4], 0.75f);
    }

    // The cobbled lane winds down from the doorstep.
    for (int y = static_cast<int>(LaneTop); y < 128; ++y) {
        const float fy = y + 0.5f, half = lane_half(fy), cx = lane_center(fy), v = (fy - LaneTop) / (128.0f - LaneTop);
        const float line = 26.0f * std::pow(v, 0.62f);  // rows of stones grow taller towards us
        const int row = static_cast<int>(line);
        const bool joint = row != static_cast<int>(26.0f * std::pow(std::max(0.0f, fy - 1 - LaneTop) / (128.0f - LaneTop), 0.62f));
        const float wide = 2.2f + 6.5f * v;
        for (int x = static_cast<int>(cx - half - 2); x <= static_cast<int>(cx + half + 2); ++x) {
            const float u = (x + 0.5f - cx), along = u / wide + 0.5f * (row & 1) + 0.3f * grain(row, 2, 5) + 64.0f;
            const int stone = static_cast<int>(along);
            const bool gap = v > 0.12f && (along - stone) * wide < 1.0f;
            const float ragged = std::fabs(u) - half + 2.0f * (soft_noise(x * 0.4f, y * 0.4f, 9) - 0.5f);
            float f = 0.72f + 0.55f * grain(stone, row, 21) + 0.10f * (grain(x, y, 8) - 0.5f);
            f *= joint || gap ? 0.52f : 1.0f;
            const Rgb c = mix({0.46f, 0.40f, 0.42f}, {0.40f, 0.42f, 0.54f}, grain(stone, row, 23));
            p.dot(x, y, scale(c, f * (1.0f - 0.22f * L.wetness)), std::clamp(0.5f - ragged, 0.0f, 1.0f));
            if (L.wetness > 0.05f && !joint && !gap && grain(x, y, 33) > 0.80f)
                bg.add(x, y, {0.66f, 0.60f, 0.80f}, 0.22f * L.wetness);
        }
    }

    // The crooked house: a gabled front with a tower that leans into the moon.
    {
        const Rgb boards{0.44f, 0.36f, 0.50f}, tiles{0.30f, 0.25f, 0.42f}, trim{0.62f, 0.52f, 0.60f};
        const int foot = 74;
        p.box(35, 26, 39, 42, {0.34f, 0.24f, 0.28f});  // chimney
        p.box(34, 25, 40, 26, {0.44f, 0.32f, 0.34f});
        p.wall(73, 31, 84, foot, boards, Texture::Planks, 7);
        p.wall(36, 42, 73, foot, scale(boards, 1.06f), Texture::Planks, 5);
        p.roof(29, 45, 64, 43, 32, 77, tiles, false, 11);
        // The front gable, its boards running up to the point.
        for (int y = 23; y < 44; ++y) {
            const float half = (y - 22) * 0.52f;
            for (int x = static_cast<int>(55 - half); x <= static_cast<int>(55 + half); ++x)
                p.dot(x, y, scale(boards, 1.05f * Painter::texture(Texture::Planks, x, y, 9)));
            for (int k = 0; k < 2; ++k) {
                p.dot(static_cast<int>(55 - half) - k, y, scale(tiles, 1.3f));
                p.dot(static_cast<int>(55 + half) + k, y, scale(trim, 1.15f));
            }
        }
        // The tower's witch hat, bent at the tip.
        for (int y = 5; y <= 31; ++y) {
            const float t = (y - 5) / 26.0f, half = 0.4f + 8.4f * std::pow(t, 1.35f), cx = 78.5f + 3.2f * (1 - t) * (1 - t);
            for (int x = static_cast<int>(std::lround(cx - half)); x <= static_cast<int>(std::lround(cx + half)); ++x) {
                const float u = (x - cx) / std::max(0.5f, half);
                p.dot(x, y, scale(tiles, (y % 3 == 2 ? 0.70f : 1.0f) * (0.95f + 0.42f * u + 0.25f * (grain(x / 2, y / 3, 13) - 0.5f))));
            }
        }
        bg.capsule(81.8f, 5, 0.4f, 82.6f, 0, 0.3f, p.lit({0.2f, 0.18f, 0.24f}));
        // Sills, corner posts and a sagging gutter.
        for (int x = 34; x <= 75; ++x) p.dot(x, 44 + (x > 48 && x < 62 ? 1 : 0), scale(trim, 0.8f));
        for (int y = 46; y < foot; ++y) {
            p.dot(36, y, scale(trim, 0.75f));
            p.dot(73, y, scale(trim, 0.95f));
        }
        for (size_t i = 0; i < Windows.size(); ++i) {
            const auto& w = Windows[i];
            p.window(w[0], w[1], w[2], w[3], scale(trim, 0.8f), i % 3 == 1 ? Rgb{1.0f, 0.62f, 0.26f} : Rgb{1.0f, 0.76f, 0.36f});
        }
        for (const auto& [x, y] : {std::pair{47, 57}, {72, 51}, {63, 58}})  // boards nailed over the cracks
            p.box(x, y, x + 2, y, scale(boards, 0.55f));
        // Porch: a door with a lamp-lit fanlight under a little roof.
        p.box(50, 59, 61, foot, scale(boards, 0.50f));
        p.box(53, 63, 58, foot, {0.40f, 0.16f, 0.14f});
        p.box(55, 64, 55, foot - 1, {0.28f, 0.11f, 0.10f});
        for (int x = 53; x <= 58; ++x) p.lamp(x, 61, {1.0f, 0.70f, 0.30f}, 0.95f);
        for (int x = 54; x <= 57; ++x) p.lamp(x, 60, {1.0f, 0.62f, 0.24f}, 0.90f);
        p.dot(57, 68, {0.95f, 0.76f, 0.34f});
        p.roof(55, 52, 59, 58, 48, 63, tiles, false, 15);
        for (const int x : {49, 62})
            for (int y = 59; y < foot; ++y) p.dot(x, y, scale(trim, x == 62 ? 1.1f : 0.8f));
        p.box(48, foot, 63, foot, {0.50f, 0.46f, 0.52f});
        p.box(47, foot + 1, 64, foot + 1, {0.34f, 0.31f, 0.38f});
        // Overgrown foundations.
        for (int x = 34; x < 88; x += 3)
            if (x < 46 || x > 65)
                p.foliage(static_cast<float>(x), 75, 3.0f, 2.2f, {0.24f, 0.28f, 0.17f}, static_cast<uint32_t>(x), 1.0f);
        // Light spills from the windows and the porch over the boards.
        for (const auto& w : Windows) p.shine(w[0] + w[2] * 0.5f, w[1] + w[3] * 0.5f, 8, 8, {1.0f, 0.60f, 0.28f}, 0.55f);
        p.shine(55.5f, 66, 13, 13, {1.0f, 0.60f, 0.26f}, 0.9f);
    }

    // The graveyard on the right behind a leaning iron fence.
    const auto stone = [&](float x, float y, float w, float h, float tilt, bool cross) {
        const Rgb slate{0.46f, 0.46f, 0.56f};
        for (int py = static_cast<int>(y - h); py <= static_cast<int>(y); ++py)
            for (int px = static_cast<int>(x - w - 4); px <= static_cast<int>(x + w + 4); ++px) {
                const float up = (y - py) / h, u = px + 0.5f - x - tilt * (y - py);
                const float half = cross ? (std::fabs(up - 0.68f) < 0.12f ? w : w * 0.36f)
                                         : w * std::sqrt(std::max(0.0f, 1.0f - std::pow(std::max(0.0f, up - 0.55f) / 0.47f, 2.0f)));
                if (std::fabs(u) > half)
                    continue;
                float f = 0.70f + 0.30f * u / w + 0.40f * (soft_noise(px * 0.5f, py * 0.5f, 3) - 0.3f);
                if (u > half - 1.0f)
                    f *= 1.45f;
                Rgb c = scale(slate, f);
                if (!cross && up > 0.35f && up < 0.75f && py % 2 == 0 && std::fabs(u) < half - 1.2f)
                    c = scale(c, 0.68f);  // worn lettering, not readable
                p.dot(px, py, mix(c, {0.26f, 0.34f, 0.18f}, 0.6f * smoothstep(0.35f, 0.0f, up)));
            }
        bg.ellipse(x - 1.5f, y + 0.6f, w + 2.0f, 1.1f, 0, p.lit({0.08f, 0.08f, 0.08f}), 0.5f);
    };
    stone(97, 85, 3.0f, 8, 0.08f, false);
    stone(107, 83, 3.0f, 9, -0.05f, true);
    stone(116, 87, 3.6f, 9, -0.12f, false);
    stone(104, 93, 4.0f, 10, 0.05f, false);
    stone(121, 97, 4.0f, 12, 0.10f, true);
    stone(9, 86, 3.2f, 8, -0.10f, false);
    stone(19, 90, 3.6f, 9, 0.09f, false);

    // Two old gate pillars where the lane leaves the yard.
    for (const int x0 : {31, 85}) {
        const int top = x0 == 31 ? 93 : 91, base = x0 == 31 ? 105 : 106;
        bg.ellipse(x0 + 2.0f, base + 0.5f, 6, 1.5f, 0, {0.03f, 0.02f, 0.05f}, 0.6f);
        p.wall(x0, top, x0 + 6, base, {0.52f, 0.48f, 0.56f}, Texture::Stone, static_cast<uint32_t>(x0));
        p.box(x0 - 1, top - 1, x0 + 7, top, {0.62f, 0.57f, 0.66f});
    }

    // Bare old trees frame the picture; the moon catches their near sides.
    const Rgb bark{0.24f, 0.18f, 0.24f};
    const auto old_tree = [&](float x, float base, float radius, float lean, float length, uint32_t seed, float reach) {
        for (int y = static_cast<int>(base - length); y < static_cast<int>(base) + 1; ++y) {
            const float t = (base - y) / length, flare = 1.0f + 1.3f * std::pow(std::max(0.0f, 0.22f - t) / 0.22f, 2.0f);
            const float cx = x + lean * t + 1.6f * std::sin(t * 6.0f + seed), r = radius * (1.0f - 0.38f * t) * flare;
            for (int px = static_cast<int>(cx - r); px <= static_cast<int>(cx + r); ++px) {
                const float u = (px + 0.5f - cx) / r;
                p.dot(px, y,
                      scale(bark, 0.60f + 0.70f * soft_noise(px * 0.8f + 0.7f * std::sin(y * 0.12f), y * 0.13f, seed) + 0.40f * u +
                                      (u > 0.72f ? 0.75f * clear : 0.0f)));
            }
        }
        const float tx = x + lean + 1.6f * std::sin(6.0f + seed), ty = base - length;
        for (int i = 0; i < 4; ++i)
            p.bough(tx, ty + 7.0f * i, kPi * 0.5f + reach * (0.15f + 0.36f * i) * (i % 2 ? -0.7f : 1.0f), 19.0f - 2.0f * i, radius * 0.60f,
                    bark, seed * 7u + i, 3);
    };
    old_tree(6, 108, 4.6f, 4, 66, 37, -1.0f);
    old_tree(125, 104, 3.4f, -3, 40, 53, 1.0f);

    // Pumpkins: ribbed, round, waxy. The carved light is painted per frame.
    carving_.clear();
    glow_.assign(128 * 128 * 3, 0.0f);
    for (size_t n = 0; n < Pumpkins.size(); ++n) {
        const auto& q = Pumpkins[n];
        const float rx = q.r * 1.20f, ry = q.r * 0.92f;
        bg.ellipse(q.x - 0.1f * q.r, q.y + ry * 0.95f, rx * 1.12f, std::max(0.8f, ry * 0.24f), 0, {0.03f, 0.015f, 0.03f}, 0.75f);
        for (int y = static_cast<int>(q.y - ry - 1); y <= static_cast<int>(q.y + ry + 1); ++y)
            for (int x = static_cast<int>(q.x - rx - 1); x <= static_cast<int>(q.x + rx + 1); ++x) {
                const float u = (x + 0.5f - q.x) / rx, v = (y + 0.5f - q.y) / ry;
                // The top dips where the ribs meet at the stalk.
                const float r = std::sqrt(u * u + v * v) + 0.12f * std::exp(-u * u * 18.0f) * std::max(0.0f, -v);
                const float cover = std::clamp((1.0f - r) * q.r + 0.5f, 0.0f, 1.0f);
                if (cover <= 0.0f || x < 0 || y < 0 || x > 127 || y > 127)
                    continue;
                const float bulge = std::asin(std::clamp(u / std::sqrt(std::max(0.05f, 1.0f - std::min(0.9f, v * v))), -1.0f, 1.0f));
                const float rib = std::fabs(std::sin(bulge * 4.0f + kPi * 0.5f));
                float f = 0.30f + 0.30f * rib * std::min(1.0f, q.r / 4.0f) - 0.20f * v + 0.18f * u + 0.10f * (grain(x, y, 3) - 0.5f);
                f *= 1.0f - 0.35f * smoothstep(0.75f, 1.0f, r);
                Rgb c = scale(mix({0.80f, 0.20f, 0.03f}, {1.0f, 0.44f, 0.07f}, rib), f);
                if (u > 0.15f && v < -0.35f && rib > 0.8f && q.r > 4.0f)
                    c = mix(c, {1.0f, 0.80f, 0.62f}, 0.40f * clear);  // moon on the waxy skin
                bg.blend(x, y, c, cover);
                const auto index = static_cast<uint16_t>(y * 128 + x);
                const float U = (x + 0.5f - q.x) / q.r, V = (y + 0.5f - q.y) / q.r;
                if (q.r < 2.4f ? (y == static_cast<int>(q.y) - 1 && std::abs(x - static_cast<int>(q.x)) == 1) ||
                                     (y == static_cast<int>(q.y) + 1 && std::abs(x - static_cast<int>(q.x)) <= 1)
                               : carved(q.face, U, V))
                    carving_.push_back({index, static_cast<uint8_t>(n),
                                        std::clamp(1.25f - 0.30f * std::fabs(U) - 0.40f * std::fabs(V - 0.25f), 0.80f, 1.0f)});
                else if (carved(q.face, U * 0.90f, V * 0.90f + 0.01f) && q.r > 4.0f)
                    bg.blend(x, y, {0.36f, 0.07f, 0.02f}, 0.75f);  // the thick cut edge
            }
        bg.capsule(q.x, q.y - 0.78f * ry, std::max(0.5f, 0.17f * q.r), q.x + 0.26f * q.r, q.y - 1.28f * ry, std::max(0.4f, 0.12f * q.r),
                   p.lit({0.42f, 0.48f, 0.20f}));
        // Its light on the ground and through the mist, summed per flicker group.
        const float reach = q.r * 4.2f + 3.0f;
        for (int y = std::max(0, static_cast<int>(q.y - reach * 0.6f)); y < std::min(128, static_cast<int>(q.y + reach * 0.75f)); ++y)
            for (int x = std::max(0, static_cast<int>(q.x - reach)); x < std::min(128, static_cast<int>(q.x + reach)); ++x) {
                const float dx = (x + 0.5f - q.x) / reach, dy = (y + 0.5f - q.y - 0.5f * q.r) / (reach * 0.62f), d2 = dx * dx + dy * dy;
                if (d2 < 1.0f)
                    glow_[static_cast<size_t>((y * 128 + x) * 3) + n % 3] += (1 - d2) * (1 - d2) * std::min(1.0f, 0.35f + q.r * 0.07f);
            }
    }

    // The pumpkins' own skins stay darker than the light they throw.
    for (const auto& q : Pumpkins)
        for (int y = std::max(0, static_cast<int>(q.y - q.r)); y < std::min(128, static_cast<int>(q.y + q.r)); ++y)
            for (int x = std::max(0, static_cast<int>(q.x - 1.2f * q.r)); x < std::min(128, static_cast<int>(q.x + 1.2f * q.r)); ++x) {
                const float u = (x + 0.5f - q.x) / (1.2f * q.r), v = (y + 0.5f - q.y) / (0.92f * q.r);
                if (u * u + v * v < 1.0f)
                    for (size_t g = 0; g < 3; ++g) glow_[static_cast<size_t>((y * 128 + x) * 3) + g] *= 0.22f;
            }

    sky_ = open_sky(bg, skyStage);
    for (size_t i = static_cast<size_t>(Horizon) * 128; i < sky_.size(); ++i) sky_[i] = 0;
    backdrop_ = std::move(bg.px);
}

void HalloweenLaneScene::update_bats(float dt)
{
    // The colony crosses in loose flights: each bat flies its pass, then waits
    // off-screen until the whole flight is done and a new one sets out.
    bool flying = false;
    for (auto& b : bats_) {
        if (b.phase < 1.0f) {
            b.phase += b.speed * dt;
            flying = true;
        }
    }
    if (flying)
        return;
    batPause_ -= dt;
    if (batPause_ > 0.0f)
        return;
    batPause_ = 4.0f + 6.0f * rnd();
    const int dir = rnd() < 0.5f ? 1 : -1;
    const float lane = 0.45f + 0.2f * rnd();
    for (size_t i = 0; i < bats_.size(); ++i) {
        auto& b = bats_[i];
        b.phase = -0.04f * static_cast<float>(i) - 0.05f * rnd();
        b.speed = 0.075f + 0.025f * rnd();
        b.lane = std::clamp(lane + (i == 0 ? 0.0f : 0.4f * (rnd() - 0.5f)), 0.0f, 1.0f);
        b.flap = kTau * rnd();
        b.dir = dir;
    }
}

void HalloweenLaneScene::update_ghost(float dt)
{
    if (ghost_.life > 0.0f) {
        ghost_.age += dt;
        if (ghost_.age >= ghost_.life)
            ghost_.life = 0.0f;
        return;
    }
    ghostWait_ -= dt;
    if (ghostWait_ > 0.0f)
        return;
    // Appears out of the mist somewhere over the fields and drifts a stretch.
    ghostWait_ = 16.0f + 14.0f * rnd();
    const bool right = rnd() < 0.5f;
    ghost_.age = 0.0f;
    ghost_.life = 10.0f + 4.0f * rnd();
    ghost_.size = 0.85f + 0.3f * rnd();
    ghost_.x0 = right ? 88.0f + 26.0f * rnd() : 10.0f + 22.0f * rnd();
    ghost_.x1 = ghost_.x0 + (right ? -1.0f : 1.0f) * (24.0f + 14.0f * rnd());
    ghost_.y = 68.0f + 6.0f * rnd();
}

void HalloweenLaneScene::draw_ghost()
{
    if (ghost_.life <= 0.0f)
        return;
    const float u = ghost_.age / ghost_.life;
    const float fade = smoothstep(0.0f, 0.22f, u) * (1.0f - smoothstep(0.75f, 1.0f, u));
    if (fade <= 0.01f)
        return;
    const float s = ghost_.size;
    const float x = ghost_.x0 + (ghost_.x1 - ghost_.x0) * u;
    const float y = ghost_.y + 1.6f * std::sin(t_ * 1.4f) - 3.0f * u;
    const float lean = (ghost_.x1 > ghost_.x0 ? -1.0f : 1.0f) * 0.12f;
    const Rgb sheet{0.82f, 0.88f, 1.0f};
    const float a = 0.78f * fade;

    cv_.glow(x, (y + 1.0f * s), 11.0f * s, {0.55f, 0.65f, 0.95f}, 0.30f * fade);
    // Head, then the sheet widening down to a hem that ripples.
    cv_.ellipse(x, y, 3.6f * s, 3.9f * s, 0.0f, sheet, a);
    const float bodyLen = 11.0f * s;
    for (int row = static_cast<int>(y); row < static_cast<int>((y + bodyLen + 2.0f * s)); ++row) {
        const float d = (row - y) / bodyLen;  // 0 at the head .. 1 at the hem
        const float half = (3.6f + 2.6f * d) * s;
        const float cx = x + lean * (row - y);
        for (int col = static_cast<int>((cx - half - 1)); col <= static_cast<int>((cx + half + 1)); ++col) {
            const float px = col + 0.5f;
            const float hem = y + bodyLen + 1.3f * s * std::sin((px - x) * 1.1f / s + t_ * 3.2f);
            const float edge = std::min(half - std::fabs(px - cx), hem - row);
            if (edge <= -0.5f)
                continue;
            // The lower sheet thins out into the mist instead of ending in a bright hem.
            cv_.blend(col, row, sheet, a * std::clamp(edge + 0.5f, 0.0f, 1.0f) * (1.0f - 0.9f * smoothstep(0.25f, 1.05f, d)));
        }
    }
    // Little arms raised as it floats.
    const float wave = 1.2f * std::sin(t_ * 2.1f);
    cv_.capsule((x - 4.5f * s), (y + 4.0f * s), 1.0f * s, (x - 7.5f * s), (y + 1.5f * s + wave), 0.8f * s, sheet, a * 0.8f);
    cv_.capsule((x + 4.5f * s), (y + 4.0f * s), 1.0f * s, (x + 7.5f * s), (y + 1.5f * s - wave), 0.8f * s, sheet, a * 0.8f);
    // Hollow eyes and a round mouth.
    const Rgb hollow{0.05f, 0.04f, 0.10f};
    cv_.ellipse((x - 1.4f * s), (y - 0.4f * s), 0.8f * s, 1.1f * s, 0.0f, hollow, 0.85f * fade);
    cv_.ellipse((x + 1.4f * s), (y - 0.4f * s), 0.8f * s, 1.1f * s, 0.0f, hollow, 0.85f * fade);
    cv_.ellipse(x, (y + 2.2f * s), 0.8f * s, 1.0f * s, 0.0f, hollow, 0.7f * fade);
}

void HalloweenLaneScene::draw_mist()
{
    // Moonlit ground mist in slow drifting banks over the fields: always a
    // little, thick in fog. It hangs densest just above the far fields and
    // thins towards the viewer so the pumpkins stay clear.
    const auto& L = env();
    const float moonVis = (1.0f - 0.75f * L.overcast) * (1.0f - 0.4f * L.fog);
    const Rgb mist = mix(Rgb{0.30f, 0.27f, 0.42f}, Rgb{0.58f, 0.50f, 0.74f}, moonVis);
    const float amount = 0.24f + 0.60f * L.fog;
    const float y0 = Horizon - 9.0f;
    // sin(a·x + b) = sin(a·x)·cos(b) + cos(a·x)·sin(b): the per-column parts
    // are fixed, so each pixel costs a few multiplies instead of four sin().
    constexpr std::array<float, 4> Waves{0.07f, 0.161f, 0.045f, 0.083f};
    if (mistCols_.size() != static_cast<size_t>(cv_.w) * 8) {
        mistCols_.resize(static_cast<size_t>(cv_.w) * 8);
        for (int col = 0; col < cv_.w; ++col)
            for (size_t i = 0; i < Waves.size(); ++i) {
                const float x = (col + 0.5f);
                mistCols_[col * 8 + i * 2] = std::sin(x * Waves[i]);
                mistCols_[col * 8 + i * 2 + 1] = std::cos(x * Waves[i]);
            }
    }
    for (int y = static_cast<int>(y0); y < cv_.h; ++y) {
        const float dy = (y + 0.5f);
        const float v = (dy - y0) / (128.0f - y0);
        const float profile = smoothstep(0.0f, 0.12f, v) * (1.0f - 0.75f * smoothstep(0.15f, 0.9f, v));
        if (profile <= 0.01f)
            continue;
        const float drift = t_ * (1.2f + 0.6f * v);
        const float b1 = drift * 0.11f + dy * 0.31f, b2 = -drift * 0.07f + dy * 0.13f;
        // Two sets of slanted patches drifting at different speeds: where they
        // overlap the mist is thick, between them it thins, so it never forms
        // one even ribbon at a fixed height.
        const float g1 = t_ * 0.05f + dy * 0.09f, g2 = 2.0f - t_ * 0.035f - dy * 0.11f;
        const float w[8] = {0.25f * std::cos(b1), 0.25f * std::sin(b1), 0.25f * std::cos(b2), 0.25f * std::sin(b2),
                            std::cos(g1),         std::sin(g1),         std::cos(g2),         std::sin(g2)};
        const float a = amount * profile;
        const float* m = mistCols_.data();
        for (int col = 0; col < cv_.w; ++col, m += 8) {
            const float n = 0.5f + m[0] * w[0] + m[1] * w[1] + m[2] * w[2] + m[3] * w[3];
            const float p1 = m[4] * w[4] + m[5] * w[5], p2 = m[6] * w[6] + m[7] * w[7];
            const float patch = 0.25f + 0.75f * smoothstep(-0.4f, 0.8f, std::max(p1, p2));
            cv_.blend(col, y, mist, a * n * n * patch);
        }
    }
    // One bank drifts slowly back and forth across the foot of the graves.
    const float bank = 0.5f + 0.5f * std::sin(t_ * 0.045f);
    const float bx = (84.0f + 30.0f * bank), by = 91.0f, rx = 24.0f, ry = 3.2f;
    for (int y = static_cast<int>(by - ry); y <= static_cast<int>(by + ry); ++y)
        for (int x = static_cast<int>(bx - rx); x <= static_cast<int>(bx + rx); ++x) {
            const float ex = (x + 0.5f - bx) / rx, ey = (y + 0.5f - by) / ry;
            const float d2 = ex * ex + ey * ey;
            if (d2 < 1.0f)
                cv_.blend(x, y, mist, 0.32f * (0.5f + amount) * (1.0f - d2) * (1.0f - d2));
        }
}

void HalloweenLaneScene::draw_pumpkin_light()
{
    // Three groups of candles flicker on their own; the warm light brightens
    // whatever lies around them in its own colour.
    std::array<float, 3> group{};
    for (size_t g = 0; g < group.size(); ++g) group[g] = flicker(t_ * 0.8f, 1.7f * static_cast<float>(g)) * (1.0f + 0.35f * env().wetness);
    for (size_t i = 66 * 128; i < 128 * 128; ++i) {
        const float a = 1.25f * (glow_[i * 3] * group[0] + glow_[i * 3 + 1] * group[1] + glow_[i * 3 + 2] * group[2]);
        if (a < 0.004f)
            continue;
        float* c = &cv_.px[i * 3];
        c[0] = std::min(1.0f, c[0] + a * (1.45f * c[0] + 0.085f) * (1.0f - 0.55f * c[0]));
        c[1] = std::min(1.0f, c[1] + a * (0.66f * c[1] + 0.030f) * (1.0f - 0.55f * c[1]));
        c[2] = std::min(1.0f, c[2] + a * 0.10f * c[2]);
    }
    std::array<Rgb, Pumpkins.size()> flame;
    for (size_t n = 0; n < flame.size(); ++n) {
        const float f = flicker(t_, Pumpkins[n].phase);
        flame[n] = scale(mix(Ember, Fire, f), 0.55f + 0.45f * f);
    }
    for (const auto& c : carving_) cv_.set(c.index & 127, c.index >> 7, scale(flame[c.pumpkin], c.level));
}

void HalloweenLaneScene::draw_bats()
{
    const Rgb wing{0.035f, 0.02f, 0.06f};
    for (const auto& b : bats_) {
        if (b.phase <= 0.0f || b.phase >= 1.0f)
            continue;
        const float u = b.dir > 0 ? b.phase : 1.0f - b.phase;
        const float x = -10.0f + 148.0f * u;
        // Flights cross at moon height, so most bats pass in front of the disc.
        const float y = Moon.y - 1.0f + 26.0f * (b.lane - 0.5f) + 3.0f * std::sin(b.phase * 11.0f + b.flap) - 3.0f * std::sin(u * kPi);
        const float lift = std::sin(t_ * 13.0f + b.flap);
        cv_.ellipse(x, y, 1.0f, 1.3f, 0.0f, wing);
        for (const float side : {-1.0f, 1.0f}) {
            cv_.blend(static_cast<int>(x + side * 0.9f), static_cast<int>(y - 1.6f), wing, 0.9f);  // ears
            // A scalloped wing: a bent leading edge with skin hanging off it.
            for (int i = 1; i <= 6; ++i) {
                const float reach = i / 6.0f, edge = y - 2.6f * lift * std::sin(reach * 2.0f) - 0.8f * (reach < 0.5f ? reach : 1 - reach);
                const float hang = (i % 2 ? 1.6f : 2.6f) * (1.15f - reach);
                for (float d = 0; d <= hang; d += 1.0f) cv_.blend(static_cast<int>(x + side * i), static_cast<int>(edge + d), wing, 0.95f);
            }
        }
    }
}

// Now and then somebody crosses the moon on a broom.
void HalloweenLaneScene::draw_witch(float dt)
{
    if (witch_ < 0.0f) {
        witchWait_ -= dt;
        if (witchWait_ > 0.0f || env().rain > 0.4f)
            return;
        witch_ = 0.0f;
    }
    witch_ += dt / 13.0f;
    if (witch_ >= 1.0f) {
        witch_ = -1.0f;
        witchWait_ = 35.0f + 30.0f * rnd();
        return;
    }
    const float x = 134.0f - 156.0f * witch_, y = 17.0f + 9.0f * std::sin(witch_ * 4.0f) + 1.2f * std::sin(t_ * 1.7f);
    for (size_t j = 0; j < Witch.size(); ++j)
        for (int i = 0; Witch[j][i]; ++i)
            if (Witch[j][i] == '#')
                cv_.set(static_cast<int>(x) + i, static_cast<int>(y) + static_cast<int>(j), {0.045f, 0.025f, 0.075f});
}

// The black cat on the right-hand pillar: its tail sways, its eyes blink.
void HalloweenLaneScene::draw_cat()
{
    constexpr int X = 85, Y = 81;
    const Rgb fur{0.055f, 0.04f, 0.085f}, rim = scale({0.52f, 0.42f, 0.62f}, 0.5f + 0.5f * (1.0f - env().overcast));
    for (size_t j = 0; j < Cat.size(); ++j)
        for (int i = 0; Cat[j][i]; ++i)
            if (Cat[j][i] == '#')
                cv_.set(X + i, Y + static_cast<int>(j), Cat[j][i + 1] == '#' ? fur : rim);
    const float sway = std::sin(t_ * 1.1f);
    cv_.capsule(X + 6.0f, Y + 8.5f, 0.6f, X + 8.4f, Y + 11.5f, 0.5f, fur);
    cv_.capsule(X + 8.4f, Y + 11.5f, 0.5f, X + 8.6f + 1.8f * sway, Y + 14.5f, 0.45f, fur);
    if (std::fmod(t_, 5.3f) > 0.22f)
        for (const int i : {1, 3}) cv_.set(X + i, Y + 2, {0.72f, 1.0f, 0.36f});
}

void HalloweenLaneScene::draw_house_light()
{
    // Somebody walks through the house with a candle: each window brightens
    // and dims in turn.
    for (size_t n = 0; n < Windows.size(); ++n) {
        const auto& w = Windows[n];
        const float walk = 0.5f + 0.5f * std::sin(t_ * 0.33f + n * 2.4f), f = 0.58f + 0.42f * walk * flicker(t_ * 0.7f, 3.0f + n);
        for (int y = w[1]; y < w[1] + w[3]; ++y)
            for (int x = w[0]; x < w[0] + w[2]; ++x) {
                float* c = cv_.at(x, y);
                c[0] *= f + 0.08f;
                c[1] *= f;
                c[2] *= f * 0.9f;
            }
    }
}

// The kitchen fire sends smoke past the stars.
void HalloweenLaneScene::draw_smoke()
{
    const float wind = 1.0f + 5.0f * std::fabs(env().wind);
    for (int i = 0; i < 9; ++i) {
        const float age = fract(t_ * 0.055f + i / 9.0f);
        cv_.puff(37.0f - age * (6.0f + 2.5f * wind) + 1.5f * std::sin(age * 9.0f + i), 24.0f - 22.0f * age, 1.4f + 5.5f * age,
                 {0.44f, 0.36f, 0.52f}, 0.34f * (1.0f - age) * std::min(1.0f, age * 8.0f));
    }
}

void HalloweenLaneScene::draw_rain(float dt)
{
    // Few, long, slanted streaks instead of the shared fine rain: on this dark
    // scene fine drops read as specks among the stars and branches.
    const auto& L = env();
    const size_t want =
        L.rain > 0.02f ? static_cast<size_t>((12.0f + 30.0f * std::min(1.0f, L.rain)) * (0.6f + 0.4f * render_quality_scale())) : 0;
    if (want == 0) {
        rain_.clear();
        return;
    }
    const auto ground = [](const Streak& r) { return 84.0f + 44.0f * r.closeness; };  // nearer drops land lower
    const auto spawn = [&](Streak& r, bool anywhere) {
        r.closeness = rnd();
        r.closeness *= r.closeness;
        r.speed = 75.0f + 55.0f * r.closeness;
        r.len = 7.0f + 6.0f * r.closeness;
        r.x = -20.0f + 156.0f * rnd();
        r.y = anywhere ? ground(r) * rnd() : -r.len * rnd();
    };
    while (rain_.size() < want) {
        rain_.push_back({});
        spawn(rain_.back(), true);
    }
    rain_.resize(want);
    const float slant = (L.wind < 0.0f ? -1.0f : 1.0f) * (0.16f + 0.18f * std::min(1.0f, std::fabs(L.wind)));
    const float norm = 1.0f / std::sqrt(1.0f + slant * slant);
    const Rgb drop{0.62f, 0.66f, 0.86f};
    for (auto& r : rain_) {
        r.y += r.speed * dt;
        r.x += r.speed * slant * dt;
        if (r.y - r.len > ground(r)) {
            spawn(r, false);
            continue;
        }
        const int steps = static_cast<int>(r.len) + 1;
        for (int i = 0; i < steps; ++i) {
            const float f = static_cast<float>(i) / static_cast<float>(steps);
            const float d = f * r.len;
            const float y = r.y - d * norm;
            if (y > ground(r))
                continue;
            cv_.blend(static_cast<int>((r.x - d * slant * norm)), static_cast<int>(y), drop, (0.18f + 0.40f * r.closeness) * (1.0f - f));
        }
    }
}

void HalloweenLaneScene::draw_wet_reflections()
{
    // On wet cobbles the porch and the nearest lanterns leave broken amber
    // streaks that shiver.
    const float wet = env().wetness;
    if (wet < 0.05f)
        return;
    const auto streaks = [&](float x, float y, float half, int rows, float phase, float strength) {
        for (int j = 0; j < rows; ++j) {
            const float row = y + 1.5f * j, cx = x + 0.9f * std::sin(t_ * 1.6f + j * 2.1f + phase);
            const float a = strength * wet * (0.55f + 0.45f * std::sin(t_ * 2.3f + j * 1.7f + phase)) * (1.0f - j / (rows + 0.5f));
            for (int px = static_cast<int>(cx - half); px <= static_cast<int>(cx + half); ++px)
                cv_.add(px, static_cast<int>(row), {1.0f, 0.55f, 0.18f}, a * (1.0f - std::fabs(px + 0.5f - cx) / (half + 1.0f)));
        }
    };
    streaks(lane_center(84), 78, 3.5f, 16, 0.0f, 0.50f);
    for (const auto& q : Pumpkins)
        if (q.r > 5.0f)
            streaks(q.x, q.y + 0.95f * q.r, q.r * 0.6f, 6, q.phase, 0.55f * flicker(t_, q.phase));
}

bool HalloweenLaneScene::render(rgb_matrix::FrameCanvas* canvas)
{
    float dt = 0.0f;
    begin_frame(dt);
    const float raw = std::clamp(static_cast<float>(frame_context().delta_seconds), 0.0f, 0.1f);
    if (environment_changed(backdropKey_) || backdrop_.empty())
        build_backdrop();
    cv_.px = backdrop_;

    paint_music_layer(&sky_, music_bars(Horizon - 6.0f, 34.0f));
    paint_clouds_behind(cv_, backdrop_, sky_, env(), t_, Horizon, 6.0f, 46.0f, 17u);
    update_bats(dt);
    update_ghost(dt);
    draw_smoke();
    draw_house_light();
    draw_witch(dt);
    draw_bats();
    draw_ghost();
    draw_mist();
    draw_cat();
    draw_wet_reflections();
    draw_pumpkin_light();
    draw_rain(raw);
    present(canvas);
    wait_until_next_frame();
    return true;
}

Scenes::SceneDescriptor HalloweenLaneScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "halloween";
    d.tags = {"halloween", "holidays", "occasion:halloween", "fits:night", "fits:autumn", "scenery", "night", "countryside"};
    d.intensity = 0.3f;
    d.motion = 0.3f;
    d.music_affinity = 0.2f;
    d.performance_cost = 0.3f;
    environment_->add_variants(d);
    music_layer_->describe(d);
    return d;
}

}  // namespace Hobbies
