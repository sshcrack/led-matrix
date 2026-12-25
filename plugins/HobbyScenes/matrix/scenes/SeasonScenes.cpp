#include "SeasonScenes.h"

#include "Backdrop.h"
#include "Draw.h"
#include "FigureDraw.h"
#include "SceneryDraw.h"

using namespace Hobbies;

// Both scenes are painted in the 128x128 art space of Painter.h: a still
// backdrop, redrawn only when the light, weather or season moves, and a little
// life on top of it.
namespace {
float ground_hash(float x) { return hash01(static_cast<uint32_t>(std::max(0.0f, x) * 7.0f + 11.0f)); }

void rain_ring(Canvas& cv, float x, float y, float radius, float phase, Rgb color, float strength)
{
    const float r = radius * (0.25f + 0.75f * phase);
    for (int i = 0; i < 12; ++i)
        cv.add(static_cast<int>(x + std::cos(kTau * i / 12.0f) * r), static_cast<int>(y + std::sin(kTau * i / 12.0f) * r * 0.28f), color,
               strength * (1.0f - phase));
}
}  // namespace

// ================================================================ forest path
namespace {
constexpr float kForestHorizon = 64.0f;
struct Pool {
    float y, across;
};
constexpr std::array<Pool, 3> kForestPools{{{86, -0.25f}, {101, 0.30f}, {117, -0.20f}}};

float path_center(float y)
{
    const float v = std::clamp((y - kForestHorizon) / (128 - kForestHorizon), 0.0f, 1.0f);
    return 67.0f + 9.0f * std::sin(v * 4.2f + 0.3f) * (0.25f + v) - 6.0f * v;
}
float path_half(float y)
{
    const float v = std::clamp((y - kForestHorizon) / (128 - kForestHorizon), 0.0f, 1.0f);
    return 1.2f + 23.0f * std::pow(v, 1.55f);
}
constexpr Point kLantern{94, 83};
}  // namespace

ForestPathScene::ForestPathScene()
{
    // Designed as a bright mid-morning in late spring light.
    use_environment({Environment::TimeOfDay::Day, Environment::Weather::Clear, Environment::Season::Summer, 30.0f, 0.62f});
    use_music_layer();
}

void ForestPathScene::initialize(int width, int height)
{
    HobbySceneBase::initialize(width, height);
    use_art_canvas();
    backdrop_.clear();
    drift_.reset();
    // Start with the deer grazing so short previews meet it.
    deerState_ = 2;
    deerX_ = 31.0f;
    deerDir_ = 1.0f;
    deerGraze_ = 1.0f;
    deerTimer_ = 9.0f;
}

void ForestPathScene::build_backdrop()
{
    const auto& L = env();
    Canvas bg;
    bg.resize(128, 128);
    const Environment::Surface s{bg.px.data(), 128, 128, 1.0f};
    Environment::paint_sky(s, L, kForestHorizon);
    Environment::paint_sun(s, L, Environment::sun_point(L, 128, kForestHorizon), 5.0f);
    Environment::paint_moon(s, L, Environment::moon_point(L, 128, kForestHorizon), 4.5f);
    const std::vector<float> skyStage = bg.px;

    Painter p(bg, L);
    // A clearing far down the path: pale hills and a wood that melts into them.
    p.depth = 1.0f;
    for (int x = 0; x < 128; ++x)
        for (int y = static_cast<int>(56 - 9 * hill(static_cast<float>(x), 1.7f)); y < 82; ++y)
            p.dot(x, y, p.snowy(p.leaves({0.36f, 0.48f, 0.46f}, 0.6f), 0.7f));
    struct Row {
        float base, height, depth, step;
        uint32_t seed;
    };
    // Rows of trees, each nearer, larger, darker and further from the path.
    for (const Row& row : {Row{67, 20, 0.88f, 6.0f, 11}, Row{71, 34, 0.60f, 10.0f, 23}, Row{76, 52, 0.30f, 16.0f, 37}}) {
        p.depth = row.depth;
        const float clear = path_half(row.base + 4) + row.height * 0.20f;
        for (int side = -1; side <= 1; side += 2)
            for (int i = 0; i < 12; ++i) {
                const uint32_t seed = row.seed + static_cast<uint32_t>(i * 5 + (side + 1) * 50);
                const float x = path_center(row.base) + side * (clear + row.step * (i + 0.5f * hash01(seed)));
                if (x < -14 || x > 142)
                    break;
                const float base = row.base + 3.0f * hash01(seed + 1) + 0.04f * std::fabs(x - 64);
                const float height = row.height * (0.80f + 0.42f * hash01(seed + 2));
                if (hash01(seed + 3) < 0.34f) {
                    p.conifer(x, base, height * 1.08f, seed);
                }
                else {
                    Painter::TreeStyle style;
                    style.crown = mix({0.20f, 0.42f, 0.17f}, {0.34f, 0.50f, 0.18f}, hash01(seed + 4));
                    style.blossom = hash01(seed + 5) < 0.3f;
                    style.width = 0.33f;
                    p.tree(x, base, height, seed, style);
                }
            }
        // Undergrowth ties the trunks together.
        for (int side = -1; side <= 1; side += 2)
            for (float d = clear * 0.62f; d < 80; d += 5.0f)
                p.foliage(path_center(row.base) + side * d, row.base, 4.0f, row.height * 0.06f, p.leaves({0.17f, 0.34f, 0.15f}, 0.8f),
                          row.seed * 3U + static_cast<uint32_t>(d), 1.0f - 0.6f * L.winter);
        p.mist(row.base - row.height * 0.75f, row.base + 3, 0.20f + 0.30f * L.fog + 0.16f * L.twilight, row.seed);
    }
    // Light gathers where the path leaves the wood.
    const float open = std::max(L.daylight, 0.35f * L.moon_light);
    const Rgb glow = L.daylight > 0.2f ? mix({1.0f, 0.93f, 0.70f}, from_env(L.horizon), 0.35f) : Rgb{0.45f, 0.55f, 0.80f};
    bg.glow(path_center(66), 61, 30, glow, 0.34f * open * (1.0f - 0.5f * L.overcast));

    // The forest floor and what lies on it.
    p.depth = 0.0f;
    p.meadow([](float x) { return 74.0f + 0.03f * std::fabs(x - 64) + 1.2f * std::sin(x * 0.13f); }, {0.32f, 0.44f, 0.22f},
             {0.13f, 0.24f, 0.11f}, 5, 0.40f);
    const float bare = 1.0f - L.snow_cover;
    for (int i = 0; i < static_cast<int>(330 * L.autumn * bare); ++i) {
        const float y = 74 + 54 * std::sqrt(hash01(i * 3u + 7u));
        static constexpr Rgb fallen[] = {{0.80f, 0.36f, 0.10f}, {0.66f, 0.20f, 0.08f}, {0.90f, 0.64f, 0.18f}, {0.52f, 0.30f, 0.12f}};
        p.dot(static_cast<int>(hash01(i * 5u + 1u) * 128), static_cast<int>(y), scale(fallen[i % 4], 0.8f + 0.3f * hash01(i)), 0.85f);
    }
    // Flowers stand in drifts of one colour.
    for (int drift = 0; drift < 11; ++drift) {
        const float cx = hash01(drift * 17u + 5u) * 128, cy = 80 + 46 * hash01(drift * 11u + 3u);
        static constexpr Rgb blooms[] = {{0.98f, 0.95f, 0.88f}, {0.98f, 0.80f, 0.25f}, {0.62f, 0.46f, 0.96f}, {0.98f, 0.52f, 0.62f}};
        const float size = (cy - 66) / 60.0f;
        for (int i = 0; i < 20; ++i) {
            const float x = cx + (hash01(drift * 131u + i) + hash01(drift * 137u + i) - 1.0f) * 17 * size;
            const float y = cy + (hash01(drift * 139u + i) - 0.5f) * 8 * size;
            if (std::fabs(x - path_center(y)) < path_half(y) + 2)
                continue;
            const float amount = (L.spring + 0.75f * L.summer) * bare;
            p.dot(static_cast<int>(x), static_cast<int>(y) + 1, {0.16f, 0.36f, 0.12f}, amount * 0.7f);
            p.dot(static_cast<int>(x), static_cast<int>(y), blooms[drift % 4], amount);
        }
    }

    // The path: packed earth with ruts, stones along its edge and sun flecks.
    for (int y = static_cast<int>(kForestHorizon) + 4; y < 128; ++y) {
        const float fy = y + 0.5f, cx = path_center(fy), half = path_half(fy), v = (fy - kForestHorizon) / (128 - kForestHorizon);
        p.depth = 0.5f * (1 - v) * (1 - v);
        for (int x = static_cast<int>(cx - half - 2); x <= static_cast<int>(cx + half + 2); ++x) {
            const float u = (x + 0.5f - cx) / half;
            const float ragged = std::fabs(u) + (soft_noise(x * 0.35f, y * 0.35f, 9) - 0.5f) * 0.28f;
            const float cover = std::clamp((1.0f - ragged) * half * 0.8f + 0.5f, 0.0f, 1.0f);
            float tone = 0.78f + 0.36f * soft_noise(x * 0.16f, y * 0.30f, 4) + 0.14f * (grain(x, y, 8) - 0.5f);
            tone *= 1.0f - 0.20f * std::exp(-std::pow((std::fabs(u) - 0.50f) / 0.13f, 2.0f)) * v;  // ruts
            tone *= 1.0f - 0.22f * smoothstep(0.6f, 1.0f, std::fabs(u));
            Rgb c = scale({0.58f, 0.45f, 0.31f}, tone);
            const float fleck = soft_noise(x * 0.11f + 3, y * 0.24f, 21);
            c = mix(c, {0.98f, 0.82f, 0.50f}, smoothstep(0.56f, 0.74f, fleck) * 0.45f * p.sun());
            c = scale(p.snowy(c, 0.82f + 0.12f * std::fabs(u)), 1.0f - 0.30f * L.wetness * bare);
            p.dot(x, y, c, cover);
        }
    }
    p.depth = 0.0f;
    for (int i = 0; i < 26; ++i) {  // stones and tufts along the edge
        const float y = 78 + 50 * std::sqrt(hash01(i * 7u + 2u)), v = (y - 64) / 64, edge = path_half(y) + 0.5f;
        const float x = path_center(y) + (i % 2 ? edge : -edge);
        if (hash01(i * 3u) < 0.45f) {
            bg.ellipse(x, y, 1.0f + 1.2f * v, 0.7f + 0.9f * v, 0, p.lit(p.snowy({0.42f, 0.42f, 0.40f}, 0.6f)));
            p.dot(static_cast<int>(x + p.side * 0.6f), static_cast<int>(y - 0.8f * v), p.snowy({0.68f, 0.67f, 0.62f}, 0.9f));
        }
        else {
            for (int b = -2; b <= 2; ++b)
                bg.capsule(x, y + 1, 0.4f, x + b * (0.8f + v), y - (2.0f + 3.0f * v) * (1.0f - 0.12f * std::abs(b)), 0.25f,
                           p.lit(scale(p.grass({0.30f, 0.52f, 0.18f}), 0.8f + 0.12f * (b + 2))), 1.0f - 0.7f * L.snow_cover);
        }
    }
    const float wet = L.wetness * bare;
    if (wet > 0.05f) {
        const std::vector<float> above = bg.px;
        p.mirror(72, 128, above, [&](int x, int y) {
            const float u = (x + 0.5f - path_center(y + 0.5f)) / path_half(y + 0.5f);
            if (std::fabs(u) > 0.9f)
                return 0.0f;
            return wet * (0.16f + 0.62f * smoothstep(0.50f, 0.64f, soft_noise(x * 0.09f, y * 0.22f, 31)));
        });
    }
    // Shadows of the near trees stretch across the floor on a clear day.
    if (p.sun() > 0.1f)
        for (int i = 0; i < 3; ++i)
            bg.capsule(26 + i * 34.0f, 84 + 9.0f * i, 1.2f + i * 0.6f, 26 + i * 34.0f - p.side * 34, 90 + 11.0f * i, 2.4f + i,
                       p.lit({0.06f, 0.14f, 0.08f}), 0.20f * p.sun());

    // Lantern on a post beside the path.
    const Rgb post{0.30f, 0.20f, 0.13f};
    p.box(94, 70, 95, 86, post);
    for (int y = 70; y < 87; ++y) p.dot(p.side < 0 ? 94 : 95, y, scale(post, 1.6f));
    p.box(89, 70, 94, 70, scale(post, 1.2f));
    p.box(88, 72, 90, 72, {0.16f, 0.14f, 0.13f});
    p.box(88, 73, 90, 76, {0.40f, 0.36f, 0.28f});
    p.box(88, 77, 90, 77, {0.16f, 0.14f, 0.13f});
    p.snow_ledge(88, 95, 69);
    for (int y = 73; y <= 76; ++y)
        for (int x = 88; x <= 90; ++x) p.lamp(x, y, y == 74 || x == 89 ? Rgb{1.0f, 0.90f, 0.62f} : Rgb{1.0f, 0.68f, 0.30f}, p.lamps());

    // Two old trees frame the picture; their crowns close over the path.
    auto giant = [&](float x, float radius, float lean, uint32_t seed) {
        const Rgb bark{0.27f, 0.19f, 0.14f};
        for (int y = 0; y < 128; ++y) {
            const float t = y / 128.0f, flare = 1.0f + 1.0f * std::pow(std::max(0.0f, t - 0.72f) / 0.28f, 2.0f);
            const float cx = x + lean * (1 - t), r = radius * (0.78f + 0.22f * t) * flare;
            for (int px = static_cast<int>(cx - r); px <= static_cast<int>(cx + r); ++px) {
                const float u = (px + 0.5f - cx) / r;
                const float ridge = soft_noise(px * 0.75f + 0.8f * std::sin(y * 0.11f), y * 0.11f, seed);
                float f = 0.55f + 0.75f * ridge + 0.42f * p.side * u;
                if (std::fabs(u) > 0.86f && u * p.side > 0)
                    f += 0.35f * p.sun() + 0.12f;
                Rgb c = scale(bark, std::max(0.32f, f));
                c = mix(c, {0.24f, 0.36f, 0.14f},
                        0.55f * smoothstep(0.55f, 0.8f, soft_noise(px * 0.3f, y * 0.12f, seed + 3)) *
                            smoothstep(-0.2f, 0.6f, t - 0.3f - 0.3f * u * p.side));
                p.dot(px, y,
                      mix(c, {0.92f, 0.95f, 1.0f},
                          L.snow_cover * smoothstep(0.62f, 0.76f, soft_noise(px * 0.5f, y * 0.16f, seed + 7)) * 0.75f *
                              smoothstep(0.1f, 0.7f, -u * p.side)));
            }
        }
    };
    giant(6, 6.5f, -3, 41);
    giant(122, 5.2f, 3, 43);
    const Rgb limb{0.25f, 0.18f, 0.13f};
    p.bough(9, 26, 0.55f, 17, 2.0f, limb, 91, 3);
    p.bough(8, 46, 0.35f, 10, 1.2f, limb, 92, 2);
    p.bough(119, 22, kPi - 0.50f, 15, 1.8f, limb, 93, 3);
    p.bough(120, 44, kPi - 0.30f, 9, 1.1f, limb, 94, 2);
    const float cover = 1.0f - std::clamp(L.winter * 1.05f + 0.18f * L.autumn, 0.0f, 1.0f);
    struct Mass {
        float x, y, rx, ry, tone;
    };
    const Mass canopy[] = {{4, 6, 22, 14, 0.62f},   {26, 3, 17, 9, 0.72f},  {46, -1, 13, 6, 0.85f}, {12, 24, 13, 8, 0.72f},
                           {30, 14, 9, 5, 0.95f},   {42, 14, 8, 5, 1.0f},   {20, 38, 8, 5, 0.9f},   {33, 27, 7, 4, 1.05f},
                           {124, 5, 21, 13, 0.62f}, {104, 2, 16, 8, 0.72f}, {85, -1, 12, 5, 0.85f}, {117, 22, 12, 8, 0.72f},
                           {98, 12, 8, 4, 0.95f},   {88, 12, 7, 4, 1.0f},   {110, 36, 7, 4, 0.9f},  {99, 24, 6, 4, 1.05f}};
    const Rgb leaf = p.leaves({0.25f, 0.46f, 0.17f});
    for (uint32_t i = 0; i < std::size(canopy); ++i) {
        const auto& m = canopy[i];
        p.foliage(m.x, m.y, m.rx, m.ry, scale(leaf, m.tone), 301 + i * 7, cover);
        if (L.spring > 0.3f)
            for (int j = 0; j < 14; ++j)
                p.dot(static_cast<int>(m.x + (hash01(i * 31u + j) - 0.5f) * 1.7f * m.rx),
                      static_cast<int>(m.y + (hash01(i * 37u + j) - 0.3f) * m.ry),
                      j % 3 ? Rgb{1.0f, 0.80f, 0.88f} : Rgb{1.0f, 0.95f, 0.97f}, L.spring);
    }
    // Ferns and toadstools at their feet.
    auto fern = [&](float x, float y, float size) {
        const Rgb frond = scale(p.leaves({0.22f, 0.46f, 0.16f}, 0.8f), 1.0f);
        for (int i = -3; i <= 3; ++i) {
            const float tx = x + i * size * 0.42f, ty = y - size * (1.0f - 0.10f * i * i);
            bg.capsule(x, y, 0.5f, tx, ty, 0.35f, p.lit(p.snowy(scale(frond, 0.62f + 0.09f * (i * p.side + 3)), 0.5f)));
            bg.capsule(tx, ty, 0.5f, tx + i * size * 0.16f, ty + size * 0.18f * std::abs(i), 0.25f,
                       p.lit(p.snowy(scale(frond, 0.85f + 0.09f * (i * p.side + 3)), 0.7f)));
        }
    };
    for (const auto& [x, y, size] :
         {std::array<float, 3>{17, 124, 12}, {29, 129, 10}, {4, 129, 13}, {112, 125, 12}, {101, 130, 10}, {125, 129, 12}})
        fern(x, y, size);
    const float mushrooms = (L.autumn + 0.5f * L.summer) * bare;
    for (const auto& [x, y] : {std::pair{21, 114}, {25, 117}, {107, 115}}) {
        p.dot(x, y, {0.92f, 0.86f, 0.74f}, mushrooms);
        p.dot(x, y - 1, {0.92f, 0.86f, 0.74f}, mushrooms);
        for (int i = -1; i <= 1; ++i) p.dot(x + i, y - 2, {0.86f, 0.18f, 0.12f}, mushrooms);
        p.dot(x, y - 3, {0.95f, 0.34f, 0.24f}, mushrooms);
        p.dot(x + 1, y - 2, {1.0f, 0.92f, 0.85f}, mushrooms);
    }
    sky_ = open_sky(bg, skyStage);
    backdrop_ = std::move(bg.px);
}

bool ForestPathScene::render(rgb_matrix::FrameCanvas* canvas)
{
    float dt;
    begin_frame(dt);
    const float rdt = dt / std::max(0.05f, speed_->get());
    const auto& L = env();
    if (environment_changed(backdropKey_) || backdrop_.empty())
        build_backdrop();
    cv_.px = backdrop_;
    paint_music_layer(&sky_, music_bars(kForestHorizon - 4, 46.0f));
    const auto s = surface();
    Environment::paint_stars(s, L, 34, t_, 7, 40);
    paint_clouds_behind(cv_, backdrop_, sky_, L, t_, kForestHorizon, 4, 44, 11);

    // Shafts of sunlight lean through the crowns and breathe slowly.
    const float sun = L.daylight * (1.0f - L.overcast) * (1.0f - 0.6f * L.fog);
    if (sun > 0.05f) {
        const float dir = L.sun_x < 0.5f ? 1.0f : -1.0f;
        for (int i = 0; i < 4; ++i) {
            const float strength = sun * (0.075f + 0.045f * std::sin(t_ * (0.21f + 0.05f * i) + i * 1.9f)) * (1.0f + 0.7f * L.twilight);
            const float x0 = 64 - dir * (30.0f - 17.0f * i), width = 3.5f + 1.6f * (i % 3);
            for (int y = 14; y < 104; ++y) {
                const float cx = x0 + dir * (y - 14) * 0.50f, half = width * (0.7f + 0.010f * y);
                const float fade = std::min(1.0f, (y - 14) / 20.0f) * std::min(1.0f, (104 - y) / 34.0f);
                for (int x = static_cast<int>(cx - half); x <= static_cast<int>(cx + half); ++x) {
                    const float a = 1.0f - std::fabs(x + 0.5f - cx) / half;
                    if (a > 0)
                        cv_.add(x, y, from_env(L.sun_color), strength * fade * a);
                }
            }
        }
    }

    const float ripple = L.rain * L.wetness * (1.0f - L.snow_cover);
    if (ripple > 0.02f)
        for (size_t i = 0; i < 9; ++i) {
            const auto& pool = kForestPools[i % kForestPools.size()];
            const float half = path_half(pool.y), shift = (hash01(static_cast<uint32_t>(i * 7)) - 0.5f) * half;
            rain_ring(cv_, path_center(pool.y) + pool.across * half + shift, pool.y + 6 * hash01(static_cast<uint32_t>(i * 3)),
                      1.2f + half * 0.11f, fract(t_ * 0.9f + i * 0.37f), from_env(L.sky(0.6f)), ripple * 0.35f);
        }

    // The lantern flickers a little and lights the path beside it.
    const float flame = std::min(1.0f, L.lamp() * 1.6f) * (0.93f + 0.07f * std::sin(t_ * 7.1f) * std::sin(t_ * 3.3f));
    if (flame > 0.02f) {
        Painter p(cv_, L);
        p.shine(kLantern.x - 5, kLantern.y - 8, 26, 24, {1.0f, 0.66f, 0.30f}, 0.80f * flame);
        p.shine(kLantern.x - 9, kLantern.y + 9, 34, 11, {1.0f, 0.62f, 0.28f}, 1.1f * flame);
    }

    // Deer: wanders in from the left, grazes, looks up, crosses the path.
    constexpr float deerY = 91.0f, deerS = 0.95f;
    switch (deerState_) {
        case 0:
            deerTimer_ -= dt;
            if (deerTimer_ <= 0.0f && L.storm < 0.3f) {
                deerState_ = 1;
                deerX_ = -16;
            }
            break;
        case 1:
        case 3:
            deerX_ += deerDir_ * 7.0f * dt;
            deerPhase_ += dt * 1.1f;
            deerGraze_ = std::max(0.0f, deerGraze_ - dt * 1.5f);
            if (deerState_ == 1 && deerX_ >= 31) {
                deerState_ = 2;
                deerTimer_ = 9.0f + rnd() * 6.0f;
            }
            if (deerX_ > 146) {
                deerState_ = 0;
                deerTimer_ = 14.0f + rnd() * 18.0f;
            }
            break;
        default: {
            deerTimer_ -= dt;
            // Head down most of the time, up to look around every few seconds.
            const bool alert = std::fmod(deerTimer_, 4.5f) < 1.4f;
            deerGraze_ += ((alert ? 0.0f : 1.0f) - deerGraze_) * (1.0f - std::exp(-dt * 3.0f));
            if (deerTimer_ <= 0.0f)
                deerState_ = 3;  // walks on right, across the path
            break;
        }
    }
    if (deerState_ != 0) {
        const float walking = deerState_ == 1 || deerState_ == 3 ? 1.0f : 0.0f;
        cv_.ellipse(deerX_, deerY, 7.5f * deerS, 1.1f * deerS, 0, {0.02f, 0.04f, 0.03f}, 0.35f);
        deer(cv_, deerX_, deerY, deerS, deerDir_, deerPhase_, walking, deerGraze_, subject({0.62f, 0.38f, 0.20f}),
             subject({0.86f, 0.74f, 0.58f}), subject({0.10f, 0.07f, 0.06f}));
        // The framing trees stand in front of it.
        for (int y = 66; y < 100; ++y)
            for (int x : {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 117, 118, 119, 120, 121, 122, 123, 124, 125, 126, 127})
                std::copy_n(&backdrop_[static_cast<size_t>((y * 128 + x) * 3)], 3, cv_.at(x, y));
    }

    // Weather and season in the air.
    const auto groundAt = [](float x) { return 72.0f + 56.0f * ground_hash(x); };
    drift_.update(rdt, L, 128, 128, groundAt, 1.2f);
    drift_.draw(s, L);
    Environment::paint_fog(s, L, t_, 50, 128, 0.0f);
    paint_weather(rdt, kForestHorizon, groundAt);
    present(canvas);
    wait_until_next_frame();
    return true;
}

Scenes::SceneDescriptor ForestPathScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "seasons";
    d.tags = {"scenery", "landscape", "forest", "nature", "seasons", "fits:dawn", "fits:day", "fits:dusk", "calm", "animals"};
    d.intensity = 0.15f;
    d.motion = 0.2f;
    d.music_affinity = 0.05f;
    d.performance_cost = 0.3f;
    environment_->add_variants(d);
    music_layer_->describe(d);
    return d;
}

// ================================================================ cottage
CottageScene::CottageScene()
{
    use_environment({Environment::TimeOfDay::Dusk, Environment::Weather::Clear, Environment::Season::Autumn, 1.0f, 0.22f});
    use_music_layer();
}

void CottageScene::register_properties()
{
    HobbySceneBase::register_properties();
    decorations_->label("Decorations")
        .description("Auto decorates for the occasions that are on (real calendar or the global override); pick one to pin it.")
        .group("Environment");
    add_property(decorations_);
}

bool CottageScene::decorated(std::string_view occasion) const
{
    switch (decorations_->get().get()) {
        case CottageDecorations::AUTO: return env().occasion(occasion);
        case CottageDecorations::NONE: return false;
        case CottageDecorations::CHRISTMAS: return occasion == "christmas";
        case CottageDecorations::HALLOWEEN: return occasion == "halloween";
        case CottageDecorations::EASTER: return occasion == "easter";
        case CottageDecorations::NEW_YEAR: return occasion == "new_years_eve";
    }
    return false;
}

void CottageScene::initialize(int width, int height)
{
    HobbySceneBase::initialize(width, height);
    use_art_canvas();
    backdrop_.clear();
    smoke_.clear();
    sparks_.clear();
    flashes_.clear();
    drift_.reset();
    nextFirework_ = 1.5f;
    for (int i = 0; i < 16; ++i)  // the fire has been burning for a while
        smoke_.push_back({i * 0.4f, hash01(static_cast<uint32_t>(i) * 5u)});
}

namespace {
// Cottage layout in art pixels.
constexpr float kHorizon = 70;
constexpr int kWallL = 34, kWallR = 92, kWallTop = 76, kBase = 100, kRidge = 45, kRidgeL = 46, kRidgeR = 80;
constexpr int kEaveL = 28, kEaveR = 98, kDoorL = 60, kDoorR = 66, kChimX = 74, kChimTop = 34;
constexpr float kGateY = 115;
constexpr float garden_top(float x)
{
    return 91.0f + 0.0009f * (x - 62) * (x - 62);
}
float walk_center(float y)
{
    return 63.5f - 9.0f * smoothstep(100, 128, y) + 3.0f * std::sin((y - 100) * 0.16f);
}
float walk_half(float y)
{
    return 3.2f + 5.5f * std::max(0.0f, y - 100) / 28.0f;
}
}  // namespace

void CottageScene::build_backdrop()
{
    const auto& L = env();
    Canvas bg;
    bg.resize(128, 128);
    const Environment::Surface s{bg.px.data(), 128, 128, 1.0f};
    Environment::paint_sky(s, L, kHorizon);
    Environment::paint_sun(s, L, Environment::sun_point(L, 128, kHorizon), 6.0f);
    Environment::paint_moon(s, L, Environment::moon_point(L, 128, kHorizon), 4.5f);
    const std::vector<float> skyStage = bg.px;
    Painter p(bg, L);
    const float bare = 1.0f - L.snow_cover, lamp = p.lamps();

    // Blue hills, a village with its church in the valley, a dark wood.
    p.depth = 1.0f;
    for (int x = 0; x < 128; ++x)
        for (int y = static_cast<int>(63 - 14 * hill(static_cast<float>(x), 4.2f)), top = y; y < 80; ++y)
            p.dot(x, y, scale(p.snowy({0.36f, 0.45f, 0.54f}, 0.8f), y == top ? 1.12f : 0.96f + 0.08f * soft_noise(x * 0.2f, y * 0.3f, 2)));
    p.mist(56, 74, 0.35f + 0.35f * L.fog, 3);
    p.depth = 0.72f;
    for (int x = 0; x < 128; ++x)
        for (int y = static_cast<int>(72 - 11 * hill(static_cast<float>(x), 1.1f)), top = y; y < 100; ++y)
            p.dot(x, y,
                  scale(p.snowy(p.grass({0.34f, 0.47f, 0.30f}), 0.9f),
                        y == top ? 1.18f : 0.90f + 0.20f * soft_noise(x * 0.10f, y * 0.4f, 4)));
    auto village_house = [&](int x, int y, int w, Rgb wall, bool lit) {
        p.box(x, y, x + w, y + 4, wall);
        for (int j = 0; j < 4; ++j)
            p.box(x - 1 + j, y - 1 - j, x + w + 1 - j, y - 1 - j, p.snowy(scale({0.52f, 0.28f, 0.22f}, 1.1f - 0.08f * j), 0.8f));
        for (int i = 1; i < w; i += 2) p.lamp(x + i, y + 2, {1.0f, 0.74f, 0.36f}, lit || i > 2 ? lamp : 0.0f);
    };
    village_house(4, 72, 5, {0.70f, 0.64f, 0.56f}, true);
    p.box(13, 62, 16, 76, {0.62f, 0.60f, 0.60f});
    p.box(16, 62, 16, 76, {0.44f, 0.42f, 0.46f});
    for (int j = 0; j < 7; ++j) p.box(13 + j / 3, 61 - j, 16 - j / 3, 61 - j, p.snowy({0.30f, 0.34f, 0.42f}, 0.6f));
    p.lamp(14, 65, {1.0f, 0.80f, 0.45f}, lamp);
    village_house(18, 73, 6, {0.66f, 0.56f, 0.50f}, false);
    village_house(108, 71, 5, {0.68f, 0.62f, 0.54f}, true);
    village_house(116, 73, 6, {0.60f, 0.56f, 0.56f}, true);
    p.depth = 0.55f;
    for (int i = 0; i < 19; ++i) {
        const float x = i * 7.0f + 4 * hash01(i * 3u + 1u);
        if (hash01(i * 5u) < 0.5f)
            p.conifer(x, 82 + 2 * hash01(i + 40u), 9 + 6 * hash01(i * 7u), 100U + i);
        else
            p.foliage(x, 79, 5, 4, p.leaves({0.22f, 0.36f, 0.18f}), 100U + i, 1.0f - 0.7f * L.winter);
    }
    p.mist(68, 90, 0.22f + 0.30f * L.fog + 0.12f * L.twilight, 8);

    // An old tree behind the house, the garden and its hedge.
    p.depth = 0.12f;
    Painter::TreeStyle oak;
    oak.crown = {0.28f, 0.45f, 0.17f};
    oak.width = 0.38f;
    p.tree(112, 98, 66, 71, oak);
    p.depth = 0.0f;
    p.meadow(garden_top, {0.34f, 0.52f, 0.22f}, {0.16f, 0.32f, 0.10f}, 6, 0.18f);
    p.depth = 0.05f;
    for (int side = 0; side < 2; ++side)
        for (int i = 0; i < 6; ++i)
            p.foliage(side ? 101.0f + i * 5.5f : 2.0f + i * 5.5f, 95 + (i % 2), 4.5f, 3.6f, p.leaves({0.17f, 0.35f, 0.14f}, 0.7f),
                      160U + side * 20 + i, 1.0f - 0.3f * L.winter);
    p.depth = 0.0f;

    // The house: chimney, thatched roof with a dormer, plastered walls between
    // oak beams on a stone foot.
    const Rgb thatch{0.56f, 0.40f, 0.23f}, plaster{0.90f, 0.83f, 0.68f}, beam{0.29f, 0.18f, 0.11f}, brick{0.56f, 0.28f, 0.21f};
    p.wall(kChimX - 4, kChimTop, kChimX + 3, kChimTop + 20, brick, Texture::Brick, 3);
    p.box(kChimX - 5, kChimTop - 2, kChimX + 4, kChimTop - 1, scale(brick, 1.25f));
    p.box(kChimX - 3, kChimTop - 4, kChimX - 1, kChimTop - 3, {0.62f, 0.34f, 0.22f});
    p.box(kChimX + 1, kChimTop - 4, kChimX + 2, kChimTop - 3, {0.62f, 0.34f, 0.22f});
    p.snow_ledge(kChimX - 5, kChimX + 4, kChimTop - 2);
    p.wall(kWallL, kWallTop, kWallR, kBase, plaster, Texture::Plaster, 5);
    p.wall(kWallL, kBase - 4, kWallR, kBase, {0.56f, 0.53f, 0.50f}, Texture::Stone, 6);
    for (int x : {kWallL, kWallL + 12, 56, 69, kWallR - 11, kWallR - 1})
        for (int y = kWallTop; y < kBase - 4; ++y) {
            p.dot(x, y, scale(beam, 1.15f + 0.2f * grain(x, y / 3)));
            p.dot(x + 1, y, scale(beam, 0.80f));
        }
    p.box(kWallL, 85, 56, 85, beam);
    p.box(70, 85, kWallR, 85, beam);
    for (int i = 0; i < 8; ++i) {  // braces
        p.dot(kWallL + 2 + i, 93 - i, beam);
        p.dot(kWallR - 2 - i, 93 - i, beam);
    }
    p.roof(kRidge, kRidgeL, kRidgeR, kWallTop, kEaveL, kEaveR, thatch, true, 7);
    for (int x = kEaveL; x <= kEaveR; ++x) {  // the thick, cut edge and its shadow
        const float cut = x == kEaveL || x == kEaveR ? 0.55f : 0.70f + 0.20f * grain(x, 3);
        p.dot(x, kWallTop + 1, p.snowy(scale(thatch, cut), 0.1f));
        if (x > kWallL && x < kWallR)
            for (int j = 2; j < 5; ++j) p.dot(x, kWallTop + j, {0.10f, 0.07f, 0.06f}, 0.62f - 0.13f * j);
    }
    p.snow_ledge(kEaveL, kEaveR, kWallTop, true);
    // Dormer: a window under its own little hood of thatch.
    p.box(56, 60, 70, 70, scale(plaster, 0.86f));
    p.window(59, 61, 8, 7, {0.62f, 0.46f, 0.32f}, {1.0f, 0.70f, 0.34f});
    for (int x = 51; x <= 75; ++x) {
        const float u = (x - 63) / 12.0f;
        const int top = static_cast<int>(std::lround(52 + 9 * u * u));
        for (int y = top; y < top + 7; ++y) {
            if (y > 58 + 11 * u * u && std::fabs(u) < 0.6f)
                break;
            const float f = (y == top ? 1.45f : 0.80f + 0.35f * grain(x, y / 3, 17)) * (y > top + 4 ? 0.66f : 1.0f);
            p.dot(x, y, mix(scale(thatch, f), {0.93f, 0.95f, 1.0f}, L.snow_cover * (y < top + 4 ? 0.92f : 0.1f)));
        }
    }

    // Windows with shutters and flower boxes.
    const Rgb frame{0.92f, 0.88f, 0.78f}, shutter{0.24f, 0.46f, 0.44f};
    for (int x : {40, 78}) {
        for (int side : {x - 4, x + 9}) {
            p.box(side, 86, side + 1, 93, shutter);
            for (int y = 87; y < 93; y += 2) p.box(side, y, side + 1, y, scale(shutter, 0.70f));
        }
        p.window(x, 87, 8, 6, frame, x == 40 ? Rgb{1.0f, 0.74f, 0.36f} : Rgb{1.0f, 0.80f, 0.46f});
        p.box(x - 1, 94, x + 8, 95, scale(beam, 1.4f));
        const float bloom = (L.spring + L.summer + 0.6f * L.autumn) * bare;
        for (int i = 0; i < 10; ++i) {
            p.dot(x - 1 + i, 93, p.leaves({0.24f, 0.46f, 0.16f}, 0.5f), bloom);
            if (i % 2 == 0)
                p.dot(x - 1 + i, 93 - (i % 4 == 0), i % 4 ? Rgb{0.95f, 0.26f, 0.28f} : Rgb{1.0f, 0.66f, 0.70f}, bloom);
        }
        p.snow_ledge(x - 1, x + 8, 94);
    }
    // Door with an arched top, a porch roof and a lantern beside it.
    for (int y = 83; y <= kBase; ++y)
        for (int x = kDoorL - 1; x <= kDoorR + 1; ++x) {
            const float arch = 83 + 0.35f * (x - 63) * (x - 63);
            if (y < arch)
                continue;
            const bool edge = x == kDoorL - 1 || x == kDoorR + 1 || y < arch + 1;
            p.dot(x, y, edge ? Rgb{0.62f, 0.56f, 0.50f} : scale({0.46f, 0.17f, 0.13f}, Painter::texture(Texture::Planks, x, y, 2)));
        }
    for (int y = 87; y <= 89; ++y)
        for (int x = 62; x <= 64; ++x) p.lamp(x, y, {1.0f, 0.74f, 0.38f}, std::max(0.12f, lamp));
    p.dot(65, 93, {0.95f, 0.78f, 0.34f});
    for (int j = 0; j < 4; ++j) p.box(57 + j, 82 - j, 69 - j, 82 - j, p.snowy(scale(thatch, j == 3 ? 1.35f : 0.95f - 0.08f * j), 0.9f));
    p.box(58, 83, 58, 99, beam);
    p.box(68, 83, 68, 99, beam);
    p.box(57, kBase + 1, 69, kBase + 1, p.snowy({0.66f, 0.63f, 0.58f}, 0.7f));
    // A rose climbs round the door and up the wall.
    const float rose = (0.8f * L.spring + L.summer + 0.6f * L.autumn);
    for (int i = 0; i < 64; ++i) {
        const float t = i / 64.0f;
        const float x = t < 0.55f ? 71 + 1.6f * std::sin(i * 1.3f) : 71 - (t - 0.55f) * 40,
                    y = t < 0.55f ? 100 - t * 38 : 79 - 2.0f * std::sin((t - 0.55f) * 7);
        const int px = static_cast<int>(x + 2 * hash01(i * 3u)), py = static_cast<int>(y + 2 * hash01(i * 5u));
        p.dot(px, py, p.snowy(p.leaves(scale({0.20f, 0.42f, 0.15f}, 0.8f + 0.5f * hash01(i)), 0.6f), 0.4f), 0.35f + 0.65f * rose);
        if (i % 4 == 1)
            p.dot(px, py - 1, i % 8 == 1 ? Rgb{0.96f, 0.36f, 0.44f} : Rgb{1.0f, 0.66f, 0.70f}, rose * bare);
    }

    // Lean-to with stacked firewood.
    p.wall(93, 86, 106, 101, {0.46f, 0.33f, 0.22f}, Texture::Planks, 4);
    for (int j = 0; j < 6; ++j)
        p.box(92, 81 + j, 97 + j * 2, 81 + j, p.snowy(scale({0.40f, 0.27f, 0.18f}, j == 0 ? 1.4f : j % 2 ? 1.0f : 0.82f), 0.95f));
    for (int j = 0; j < 4; ++j)
        for (int i = 0; i < 4; ++i) {
            const float x = 96.5f + i * 3 + (j % 2) * 1.2f, y = 99.0f - j * 2.4f;
            bg.ellipse(x, y, 1.6f, 1.4f, 0, p.lit({0.32f, 0.21f, 0.13f}));
            bg.ellipse(x, y, 1.0f, 0.9f, 0, p.lit(scale({0.80f, 0.60f, 0.38f}, 0.75f + 0.4f * hash01(i * 7u + j))));
        }

    // The garden walk of worn flagstones, edged with flowers.
    for (int y = kBase + 2; y < 128; ++y) {
        const float cx = walk_center(static_cast<float>(y)), half = walk_half(static_cast<float>(y)), v = (y - 100) / 28.0f;
        const int course = static_cast<int>(6.5f * std::log(1.0f + v * 3.0f));
        const bool seam = course != static_cast<int>(6.5f * std::log(1.0f + (v + 1 / 28.0f) * 3.0f));
        for (int x = static_cast<int>(cx - half); x <= static_cast<int>(cx + half); ++x) {
            const float across = (x + 0.5f - cx) / half * 1.7f + 5 + 0.5f * (course % 2) + 0.4f * grain(course, 1, 5);
            const bool joint = seam || fract(across) < 0.8f / half;
            const float f = joint ? 0.55f : (0.82f + 0.32f * grain(static_cast<int>(across), course, 3)) * (0.94f + 0.12f * grain(x, y, 4));
            p.dot(x, y, scale(p.snowy(scale({0.62f, 0.58f, 0.54f}, f), 0.62f), 1.0f - 0.32f * L.wetness * bare));
        }
    }
    const float wet = L.wetness * bare;
    if (wet > 0.05f) {
        const std::vector<float> above = bg.px;
        p.mirror(kBase + 2, 128, above, [&](int x, int y) {
            const float u = std::fabs(x + 0.5f - walk_center(static_cast<float>(y))) / walk_half(static_cast<float>(y));
            return u < 1.0f ? wet * (0.30f + 0.45f * smoothstep(0.42f, 0.62f, soft_noise(x * 0.12f, y * 0.25f, 7))) : 0.0f;
        });
    }
    // Beds: tulips in spring, tall hollyhocks and roses in summer, asters in
    // autumn, only evergreen cushions under the snow in winter.
    auto bed = [&](float x0, float x1, float y, float size, uint32_t seed) {
        static constexpr Rgb spring[] = {{0.96f, 0.24f, 0.26f}, {1.0f, 0.82f, 0.24f}, {0.98f, 0.58f, 0.74f}, {0.96f, 0.94f, 0.88f}};
        static constexpr Rgb summer[] = {{0.94f, 0.34f, 0.52f}, {0.72f, 0.50f, 0.96f}, {0.98f, 0.95f, 0.90f}, {0.99f, 0.62f, 0.26f}};
        static constexpr Rgb autumn[] = {{0.66f, 0.34f, 0.72f}, {0.92f, 0.54f, 0.16f}, {0.80f, 0.22f, 0.20f}, {0.90f, 0.72f, 0.30f}};
        const int count = static_cast<int>((x1 - x0) * 1.5f);
        for (int i = 0; i < count; ++i) {
            const float x = x0 + (x1 - x0) * (i + 0.7f * hash01(seed + i)) / count, foot = y + 2.5f * hash01(seed * 3u + i);
            const float tall = size * (0.6f + 0.6f * hash01(seed * 5u + i)) * (0.75f + 0.45f * L.summer);
            const Rgb green = p.leaves({0.20f, 0.42f, 0.15f}, 0.5f);
            bg.ellipse(x, foot, 1.5f, 1.1f, 0, p.lit(p.snowy(scale(green, 0.72f), 0.8f)));
            const float up = 1.0f - 0.95f * L.winter;
            bg.capsule(x, foot, 0.35f, x, foot - tall, 0.3f, p.lit(green), up);
            const Rgb bloom = L.spring > 0.5f ? spring[i / 2 % 4] : L.autumn > 0.5f ? autumn[i / 2 % 4] : summer[i / 2 % 4];
            p.dot(static_cast<int>(x), static_cast<int>(foot - tall), bloom, up);
            p.dot(static_cast<int>(x), static_cast<int>(foot - tall) + 1, scale(bloom, 0.75f), up);
            if (size > 4)
                p.dot(static_cast<int>(x) + (i % 2 ? 1 : -1), static_cast<int>(foot - tall) + 1, scale(bloom, 0.85f), up);
        }
    };
    bed(35, 57, 101, 5, 11);
    bed(73, 92, 101, 5, 13);
    p.shine(63, 92, 17, 15, {1.0f, 0.62f, 0.30f}, 0.55f * lamp);

    // Drystone wall with a wooden gate standing open.
    for (int x = 0; x < 128; ++x) {
        const float cx = walk_center(kGateY);
        if (std::fabs(x + 0.5f - cx) < 11)
            continue;
        const int top = static_cast<int>(kGateY - 1.5f + 1.4f * soft_noise(x * 0.22f, 1, 3));
        for (int y = top; y < top + 9; ++y)
            p.dot(x, y,
                  scale(p.snowy({0.55f, 0.52f, 0.49f}, y == top ? 1.0f : 0.05f),
                        y == top ? 1.18f : Painter::texture(Texture::Stone, x, y, 9) * (1.02f - 0.03f * (y - top))));
        p.dot(x, top + 9, {0.05f, 0.09f, 0.04f}, 0.55f);
        if (L.snow_cover > 0.05f && soft_noise(x * 0.3f, 4, 5) > 0.3f)
            p.dot(x, top - 1, {0.95f, 0.97f, 1.0f}, L.snow_cover);
        if (bare > 0.4f && soft_noise(x * 0.17f, 9, 5) > 0.55f)  // moss and ivy hang over it
            for (int y = top; y < top + 2 + static_cast<int>(4 * grain(x, 2)); ++y)
                p.dot(x, y, scale(p.leaves({0.20f, 0.36f, 0.12f}, 0.5f), 0.8f + 0.5f * grain(x, y)), bare);
    }
    const int gx = static_cast<int>(walk_center(kGateY));
    for (int post : {gx - 11, gx + 10}) {
        p.box(post, 108, post + 1, 123, {0.44f, 0.31f, 0.21f});
        p.box(p.side < 0 ? post : post + 1, 108, p.side < 0 ? post : post + 1, 123, {0.66f, 0.48f, 0.33f});
        p.snow_ledge(post, post + 1, 107);
    }
    for (int i = 0; i < 4; ++i) p.box(gx - 14 - i * 2, 110 + i, gx - 14 - i * 2, 121 + i, {0.60f, 0.44f, 0.30f});
    for (int i = 0; i < 9; ++i) {
        p.dot(gx - 12 - i, 112 + i / 2, {0.52f, 0.38f, 0.26f});
        p.dot(gx - 12 - i, 118 + i / 2, {0.52f, 0.38f, 0.26f});
    }
    // Lamp post at the gate.
    p.box(gx + 13, 99, gx + 13, 116, {0.13f, 0.14f, 0.18f});
    p.box(gx + 11, 92, gx + 15, 92, {0.13f, 0.14f, 0.18f});
    p.box(gx + 12, 91, gx + 14, 91, {0.16f, 0.17f, 0.21f});
    p.box(gx + 12, 98, gx + 14, 98, {0.13f, 0.14f, 0.18f});
    for (int y = 93; y <= 97; ++y)
        for (int x = gx + 11; x <= gx + 15; ++x) {
            const bool iron = x == gx + 11 || x == gx + 15;
            p.dot(x, y, iron ? Rgb{0.13f, 0.14f, 0.18f} : Rgb{0.52f, 0.52f, 0.48f});
            if (!iron)
                p.lamp(x, y, x == gx + 13 ? Rgb{1.0f, 0.94f, 0.74f} : Rgb{1.0f, 0.74f, 0.38f}, lamp);
        }
    p.snow_ledge(gx + 11, gx + 15, 91);
    // The lit windows and lamps warm the garden after dark.
    for (float x : {44.0f, 82.0f}) p.shine(x, 98, 17, 12, {1.0f, 0.66f, 0.30f}, 0.75f * lamp);
    p.shine(63, 64, 14, 9, {1.0f, 0.66f, 0.30f}, 0.45f * lamp);
    p.shine(gx + 13.0f, 95, 22, 22, {1.0f, 0.70f, 0.36f}, 0.70f * lamp);
    p.shine(gx + 8.0f, 119, 32, 13, {1.0f, 0.66f, 0.32f}, 0.95f * lamp);
    // Flowers and grass close to the viewer.
    bed(-2, 22, 127, 6.5f, 17);
    bed(88, 130, 128, 6.5f, 19);

    sky_ = open_sky(bg, skyStage);
    backdrop_ = std::move(bg.px);
}

bool CottageScene::render(rgb_matrix::FrameCanvas* canvas)
{
    float dt;
    begin_frame(dt);
    const float rdt = dt / std::max(0.05f, speed_->get());
    const auto& L = env();
    if (environment_changed(backdropKey_) || backdrop_.empty())
        build_backdrop();
    cv_.px = backdrop_;
    paint_music_layer(&sky_, music_bars(kHorizon - 2, 34.0f));
    const auto s = surface();
    Environment::paint_stars(s, L, 48, t_, 9, 70);
    paint_clouds_behind(cv_, backdrop_, sky_, L, t_, kHorizon, 2, 40, 11);
    Painter p(cv_, L);

    // New Year's Eve: fireworks over the hills after dark.
    if (decorated("new_years_eve") && L.night > 0.4f) {
        nextFirework_ -= rdt;
        if (nextFirework_ <= 0.0f) {
            nextFirework_ = 0.7f + rnd() * 1.2f;
            const float fx = (rnd() < 0.5f ? 8 + 34 * rnd() : 84 + 38 * rnd()), fy = 12 + 24 * rnd();
            const int hue = static_cast<int>(rnd() * 3.99f);
            flashes_.push_back({fx, fy, 1.0f, hue});
            for (int i = 0; i < 40; ++i) {
                const float a = kTau * i / 40.0f, v = 15.0f + 7.0f * rnd();
                sparks_.push_back({fx, fy, std::cos(a) * v, std::sin(a) * v, 1.6f, hue});
            }
        }
    }
    static const Rgb fwCols[] = {{1.0f, 0.35f, 0.30f}, {0.40f, 0.90f, 0.50f}, {1.0f, 0.85f, 0.35f}, {0.55f, 0.65f, 1.0f}};
    auto in_sky = [&](float x, float y) {
        return x >= 0 && y >= 0 && x < 128 && y < 128 && sky_[static_cast<size_t>(static_cast<int>(y) * 128 + static_cast<int>(x))];
    };
    for (auto& q : sparks_) {
        q.life -= rdt;
        q.vy += 6.0f * rdt;
        q.vx *= std::exp(-rdt * 0.8f);
        q.x += q.vx * rdt;
        q.y += q.vy * rdt;
        const float a = std::clamp(q.life, 0.0f, 1.0f);
        if (in_sky(q.x, q.y))
            cv_.add(static_cast<int>(q.x), static_cast<int>(q.y), mix(fwCols[q.hue], {1, 1, 1}, 0.3f * a), a);
        if (in_sky(q.x - q.vx * 0.06f, q.y - q.vy * 0.06f))
            cv_.add(static_cast<int>(q.x - q.vx * 0.06f), static_cast<int>(q.y - q.vy * 0.06f), fwCols[q.hue], a * 0.5f);
    }
    for (auto& f : flashes_) {  // bloom where a shell bursts, and on the snow below
        f.life -= rdt * 2.0f;
        cv_.glow(f.x, f.y, 16, fwCols[f.hue], 0.35f * std::max(0.0f, f.life));
        p.shine(f.x, 100, 60, 40, fwCols[f.hue], 0.35f * std::max(0.0f, f.life));
    }
    std::erase_if(flashes_, [](const Burst& f) { return f.life <= 0.0f; });
    std::erase_if(sparks_, [](const Spark& q) { return q.life <= 0.0f || q.y > kHorizon; });

    // Chimney smoke: more when it is cold, leaning with the wind.
    const float cold = std::min(1.0f, std::clamp((14.0f - L.temperature) / 14.0f, 0.0f, 1.0f) * 0.5f + 0.3f * L.winter + 0.40f);
    smokeCarry_ += rdt * 2.6f;
    while (smokeCarry_ >= 1.0f) {
        smokeCarry_ -= 1.0f;
        smoke_.push_back({0.0f, rnd()});
    }
    const Rgb smokeC = mix(lit({0.86f, 0.85f, 0.86f}, 0.25f), from_env(L.haze), 0.35f);
    for (auto& q : smoke_) {
        q.life += rdt;
        const float age = q.life, rise = 5.6f * age - 0.22f * age * age;
        const float x = kChimX - 1 + (L.wind * 5.0f + 1.2f) * age * (0.4f + 0.06f * age) +
                        (1.2f + 0.25f * age) * std::sin(age * 1.1f + q.seed * 2.0f - t_ * 0.25f);
        cv_.puff(x, kChimTop - 5 - rise, 2.2f + 0.95f * age, smokeC,
                 0.62f * cold * std::min(1.0f, age * 2.0f) * std::max(0.0f, 1.0f - age / 6.5f));
    }
    std::erase_if(smoke_, [](const Puff& q) { return q.life > 6.5f; });

    // Firelight flickers behind the left window and spills on the bed below it.
    const float fire = p.lamps() * (0.5f + 0.3f * std::sin(t_ * 6.3f) * std::sin(t_ * 2.1f) + 0.2f * std::sin(t_ * 10.7f + 1.0f));
    p.shine(44, 91, 9, 8, {1.0f, 0.52f, 0.18f}, 0.45f * fire);
    // Moths and motes round the gate lamp on warm nights.
    const float moths = L.lamp() * (1.0f - L.winter) * (1.0f - L.rain);
    const float lampX = std::floor(walk_center(kGateY)) + 13.5f;
    for (int i = 0; i < 3 && moths > 0.3f; ++i)
        cv_.add(static_cast<int>(lampX + 5.0f * std::sin(t_ * (1.7f + 0.4f * i) + i * 2.0f)),
                static_cast<int>(94 + 4.0f * std::sin(t_ * (2.3f + 0.3f * i) + i)), {1.0f, 0.86f, 0.56f}, 0.55f * moths);
    // A cat on the garden wall; its tail swings, now and then it blinks.
    if (L.rain < 0.1f && L.storm < 0.1f) {
        const Rgb fur = subject({0.74f, 0.42f, 0.18f}), pale = subject({0.95f, 0.86f, 0.74f}), dark = subject({0.42f, 0.22f, 0.10f});
        const float cx = 101, cy = 111;
        cv_.ellipse(cx, cy, 2.4f, 3.0f, 0, fur);
        cv_.ellipse(cx - 0.8f, cy + 0.6f, 1.0f, 2.0f, 0, pale, 0.8f);
        cv_.ellipse(cx - 0.8f, cy - 4.0f, 2.0f, 1.7f, 0, fur);
        cv_.set(static_cast<int>(cx) - 3, static_cast<int>(cy) - 6, fur);
        cv_.set(static_cast<int>(cx), static_cast<int>(cy) - 6, fur);
        cv_.set(static_cast<int>(cx) + 1, static_cast<int>(cy) - 2, dark);
        cv_.set(static_cast<int>(cx) + 2, static_cast<int>(cy), dark);
        if (std::fmod(t_, 5.3f) > 0.18f) {
            cv_.set(static_cast<int>(cx) - 2, static_cast<int>(cy) - 4, {0.55f, 0.75f, 0.30f});
            cv_.set(static_cast<int>(cx), static_cast<int>(cy) - 4, {0.55f, 0.75f, 0.30f});
        }
        const float swing = std::sin(t_ * 1.4f) * 1.8f;
        cv_.capsule(cx + 2, cy + 2, 0.7f, cx + 3.5f, cy + 6, 0.6f, fur);
        cv_.capsule(cx + 3.5f, cy + 6, 0.6f, cx + 3.5f + swing, cy + 9, 0.5f, dark);
    }

    const float wet = L.wetness * (1.0f - L.snow_cover);
    if (wet * L.rain > 0.02f)
        for (int i = 0; i < 6; ++i) {
            const float y = 104 + 22 * hash01(i * 5u + 1u);
            rain_ring(cv_, walk_center(y) + (hash01(i * 7u) - 0.5f) * walk_half(y), y, 1.6f + 0.06f * (y - 100),
                      fract(t_ * 0.9f + i * 0.39f), from_env(L.sky(0.6f)), wet * L.rain * 0.35f);
        }

    // Snowman once there is enough snow.
    if (L.snow_cover > 0.35f) {
        const float a = std::clamp((L.snow_cover - 0.35f) / 0.3f, 0.0f, 1.0f);
        const Rgb snowC = subject({0.96f, 0.97f, 1.0f}), shade = subject({0.62f, 0.70f, 0.86f}), stick = subject({0.30f, 0.20f, 0.12f}),
                  scarf = subject({0.84f, 0.16f, 0.16f});
        const float sx = 17, sb = 113;
        for (const auto& [dy, r] : {std::pair{4.2f, 4.8f}, {10.6f, 3.5f}, {15.6f, 2.6f}}) {
            cv_.ellipse(sx, sb - dy, r, r * 0.92f, 0, shade, a);
            cv_.ellipse(sx + p.side * 0.7f, sb - dy - 0.6f, r * 0.80f, r * 0.72f, 0, snowC, a);
        }
        cv_.capsule(sx + 1, sb - 15.4f, 0.5f, sx + 4, sb - 15.0f, 0.3f, subject({1.0f, 0.52f, 0.12f}), a);
        cv_.capsule(sx - 2.4f, sb - 13, 0.8f, sx + 2.4f, sb - 13, 0.8f, scarf, a);
        cv_.capsule(sx + 2, sb - 13, 0.7f, sx + 2.6f, sb - 9.4f, 0.6f, scarf, a);
        cv_.capsule(sx - 3, sb - 10.5f, 0.35f, sx - 7, sb - 14, 0.3f, stick, a);
        cv_.capsule(sx + 3, sb - 10.5f, 0.35f, sx + 7, sb - 13, 0.3f, stick, a);
        cv_.capsule(sx - 3, sb - 17.6f, 0.45f, sx + 3, sb - 17.6f, 0.45f, stick, a);
        cv_.capsule(sx - 0.2f, sb - 19.6f, 1.6f, sx + 0.2f, sb - 18.4f, 1.6f, stick, a);
        for (float y : {-9.0f, -11.5f}) cv_.set(static_cast<int>(sx), static_cast<int>(sb + y), stick);
        cv_.set(static_cast<int>(sx), static_cast<int>(sb - 16.6f), stick);
        cv_.set(static_cast<int>(sx) + 2, static_cast<int>(sb - 16.6f), stick);
    }

    // Occasions.
    if (decorated("christmas")) {
        Environment::paint_string_lights(s, L, {static_cast<float>(kEaveL), kWallTop + 1.0f}, {static_cast<float>(kEaveR), kWallTop + 1.0f},
                                         2.0f, t_, 17);
        Environment::paint_string_lights(s, L, {46, 46}, {static_cast<float>(kEaveL), 76}, -1.0f, t_, 8, 1);
        Environment::paint_string_lights(s, L, {80, 46}, {static_cast<float>(kEaveR), 76}, -1.0f, t_, 8, 2);
        Environment::paint_string_lights(s, L, {0, 113}, {41, 113}, 1.5f, t_, 9, 4);
        Environment::paint_string_lights(s, L, {66, 113}, {128, 113}, 1.5f, t_, 14, 5);
        for (int i = 0; i < 14; ++i)  // wreath on the door
            cv_.set(static_cast<int>(63.5f + std::cos(kTau * i / 14.0f) * 2.4f),
                    static_cast<int>(88.5f + std::sin(kTau * i / 14.0f) * 2.4f),
                    subject(i % 4 == 0 ? Rgb{0.90f, 0.16f, 0.14f} : Rgb{0.14f, 0.46f, 0.20f}));
        // A little fir in the garden, lit all over.
        p.conifer(110, 112, 24, 5);
        static const Rgb bulbs[] = {{1.0f, 0.78f, 0.36f}, {1.0f, 0.26f, 0.20f}, {0.36f, 0.62f, 1.0f}, {0.40f, 1.0f, 0.46f}};
        for (int i = 0; i < 22; ++i) {
            const float v = 0.16f + 0.74f * (i + 0.5f) / 22, half = 24 * 0.22f * v;
            const float x = 110 + half * std::sin(i * 2.4f), y = 88 + 24 * v, on = 0.65f + 0.35f * std::sin(t_ * 1.6f + i * 1.7f);
            cv_.add(static_cast<int>(x), static_cast<int>(y), bulbs[i % 4], on);
            cv_.glow(x, y, 3, bulbs[i % 4], 0.20f * on);
        }
        cv_.glow(110.5f, 87, 6, {1.0f, 0.84f, 0.42f}, 0.7f);
        cv_.set(110, 87, {1.0f, 0.95f, 0.70f});
    }
    if (decorated("halloween")) {
        // Carved jack-o'-lanterns on the wall and by the gate, big enough to read.
        const Rgb fireC{1.0f, 0.80f, 0.26f};
        const float flick = 0.85f + 0.15f * std::sin(t_ * 9.0f) * std::sin(t_ * 5.3f);
        auto pumpkin = [&](float px, float py, float r) {
            const Rgb skin = subject({0.98f, 0.44f, 0.06f}), rib = subject({0.58f, 0.22f, 0.04f});
            cv_.ellipse(px, py + r * 0.8f, r * 1.25f, 0.9f, 0, {0.02f, 0.02f, 0.03f}, 0.45f);
            cv_.ellipse(px, py, r * 1.18f, r * 0.88f, 0, rib);
            for (float off : {-0.72f, 0.0f, 0.72f})
                cv_.ellipse(px + off * r, py, r * 0.40f, r * 0.82f, 0, scale(skin, off == 0.0f ? 1.0f : 0.85f));
            cv_.capsule(px, py - 0.8f * r, 0.6f, px + 0.6f, py - 0.8f * r - 1.8f, 0.4f, subject({0.30f, 0.42f, 0.14f}));
            const float g = (0.55f + 0.45f * L.lamp()) * flick;
            for (float side : {-1.0f, 1.0f}) {  // triangle eyes
                const int ex = static_cast<int>(px + side * 0.45f * r), ey = static_cast<int>(py - 0.25f * r);
                for (const auto& [dx, dy] : {std::pair{0, 0}, {0, 1}, {-1, 1}, {1, 1}}) cv_.blend(ex + dx, ey + dy, fireC, g);
            }
            for (int i = -3; i <= 3; ++i)  // jagged grin
                cv_.blend(static_cast<int>(px + i * 0.22f * r), static_cast<int>(py + 0.36f * r) + (i % 2 ? 1 : 0), fireC, g);
            cv_.glow(px, py, r * 2.6f, {1.0f, 0.50f, 0.12f}, 0.24f * g);
            p.shine(px, py + r, r * 3.5f, r * 1.6f, {1.0f, 0.50f, 0.14f}, 0.6f * g);
        };
        pumpkin(17, 109, 5.0f);
        pumpkin(28, 121, 6.5f);
        pumpkin(88, 122, 6.0f);
        pumpkin(74, 99, 3.6f);
        // Bats wheeling over the roof.
        for (int i = 0; i < 4; ++i) {
            const float a = t_ * (0.35f + 0.08f * i) + i * 2.1f;
            const float bx = 62 + 40 * std::cos(a) + 5 * i, by = 24 + 9 * std::sin(a * 1.7f) + 4 * i,
                        flap = std::sin(t_ * 14.0f + i) * 1.6f;
            const Rgb bat{0.03f, 0.03f, 0.05f};
            cv_.capsule(bx - 3.5f, by - flap, 0.4f, bx, by, 0.7f, bat);
            cv_.capsule(bx, by, 0.7f, bx + 3.5f, by - flap, 0.4f, bat);
        }
    }
    if (decorated("easter")) {
        static const Rgb eggs[] = {
            {0.96f, 0.44f, 0.54f}, {0.42f, 0.70f, 0.98f}, {0.99f, 0.84f, 0.28f}, {0.52f, 0.90f, 0.50f}, {0.80f, 0.54f, 0.96f}};
        static constexpr float places[][2] = {{27, 121}, {33, 125}, {78, 123}, {96, 124}, {13, 107}, {104, 107}, {72, 126}};
        for (int i = 0; i < 7; ++i) {
            const float x = places[i][0], y = places[i][1];
            const Rgb c = lit(eggs[i % 5]);
            cv_.ellipse(x, y + 1.6f, 2.8f, 1.0f, 0, {0.02f, 0.05f, 0.02f}, 0.35f);
            cv_.ellipse(x, y, 2.2f, 2.9f, 0, scale(c, 0.78f));
            cv_.ellipse(x + p.side * 0.4f, y - 0.4f, 1.6f, 2.2f, 0, c);
            for (int d = -2; d <= 1; ++d)
                cv_.set(static_cast<int>(x) + d, static_cast<int>(y) + (d & 1), lit({1.0f, 0.98f, 0.92f}));  // zigzag band
        }
        // A rabbit sits on the lawn, ears up, now and then twitching.
        const Rgb fur = subject({0.60f, 0.52f, 0.46f}), hi = subject({0.80f, 0.72f, 0.66f}), tail = subject({0.98f, 0.95f, 0.90f});
        const float bx = 86, by = 109, twitch = std::sin(t_ * 1.3f) > 0.92f ? 1.0f : 0.0f;
        cv_.ellipse(bx, by, 4.4f, 3.4f, 0, fur);
        cv_.ellipse(bx + p.side, by - 0.9f, 3.0f, 2.0f, 0, hi, 0.7f);
        cv_.ellipse(bx - 3.8f, by - 3.4f, 2.4f, 2.1f, 0, fur);
        cv_.capsule(bx - 3.2f, by - 5, 0.8f, bx - 2.6f + twitch, by - 10.5f, 0.6f, fur);
        cv_.capsule(bx - 4.8f, by - 5, 0.8f, bx - 5.6f, by - 10.5f + twitch, 0.6f, hi);
        cv_.ellipse(bx + 4.2f, by - 0.4f, 1.5f, 1.4f, 0, tail);
        cv_.set(static_cast<int>(bx - 4.8f), static_cast<int>(by - 3.8f), {0.05f, 0.04f, 0.04f});
    }

    const auto groundAt = [](float x) { return 96.0f + 30.0f * ground_hash(x); };
    drift_.update(rdt, L, 128, 128, groundAt, 0.8f);
    drift_.draw(s, L);
    Environment::paint_fog(s, L, t_, kHorizon - 14, 128, 0.0f);
    paint_weather(rdt, kHorizon, groundAt);
    present(canvas);
    wait_until_next_frame();
    return true;
}

Scenes::SceneDescriptor CottageScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "seasons";
    d.tags = {"scenery", "landscape", "cozy", "home", "seasons", "holidays", "fits:dusk", "fits:night", "fits:rain", "fits:snow", "fits:fog", "calm"};
    d.intensity = 0.15f;
    d.motion = 0.15f;
    d.music_affinity = 0.05f;
    d.performance_cost = 0.25f;
    auto occasion = [](std::string id, std::string label, std::string description, const char* deco, const char* season,
                       const char* time) {
        Scenes::SceneVariant v;
        v.id = std::move(id);
        v.label = std::move(label);
        v.description = std::move(description);
        v.properties = {{"decorations", deco}, {"season", season}, {"time_of_day", time}};
        v.tags = {"holiday"};
        return v;
    };
    environment_->add_variants(
        d, {occasion("christmas", "Christmas", "Lights, a wreath and a snowy winter night.", "CHRISTMAS", "WINTER", "NIGHT"),
            occasion("halloween", "Halloween", "Glowing pumpkins on an autumn night.", "HALLOWEEN", "AUTUMN", "NIGHT"),
            occasion("easter", "Easter", "Painted eggs in a spring garden.", "EASTER", "SPRING", "DAY"),
            occasion("new_year", "New Year's Eve", "Fireworks over a winter night.", "NEW_YEAR", "WINTER", "NIGHT")});
    music_layer_->describe(d);
    return d;
}
