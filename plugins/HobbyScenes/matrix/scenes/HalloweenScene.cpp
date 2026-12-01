#include "HalloweenScene.h"

#include "Backdrop.h"

namespace Hobbies {
namespace {

// Layout in a 128×128 design space, scaled to the canvas.
constexpr float Horizon = 76.0f;  // far edge of the fields
constexpr float LaneTop = 79.0f;  // where the lane meets the hill
constexpr Point Moon{90.0f, 27.0f};
constexpr float MoonR = 12.0f;

struct Pumpkin {
    float x, y, r;  // centre and radius (design units)
    float phase;    // flicker offset
    int face;       // 0 triangle eyes and grin, 1 round eyes and a howl, 2 slanted sly eyes
};
// Near ones on the verges, smaller ones leading up the lane to the house.
constexpr std::array<Pumpkin, 10> Pumpkins{{{22.0f, 115.0f, 8.0f, 0.0f, 0},
                                            {104.0f, 111.0f, 6.5f, 1.3f, 2},
                                            {117.0f, 121.0f, 4.2f, 2.9f, 1},
                                            {39.0f, 99.0f, 4.6f, 4.1f, 1},
                                            {86.0f, 97.0f, 4.2f, 5.3f, 0},
                                            {50.5f, 89.0f, 2.8f, 0.7f, 0},
                                            {77.0f, 88.0f, 2.6f, 2.2f, 2},
                                            {57.5f, 83.6f, 1.7f, 3.6f, 0},
                                            {70.0f, 83.2f, 1.6f, 4.8f, 0},
                                            {9.0f, 126.0f, 3.6f, 6.0f, 2}}};

constexpr Rgb Fire{1.0f, 0.72f, 0.18f};
constexpr Rgb Ember{1.0f, 0.42f, 0.06f};
constexpr Rgb Silhouette{0.020f, 0.014f, 0.032f};

float lane_half(float y)
{
    return 1.5f + std::max(0.0f, y - LaneTop) / (128.0f - LaneTop) * 40.0f;
}

// Far field edge: low rolling hills, with the house's hill rising on the left.
float hill_top(float x)
{
    const float roll = Horizon - 4.0f * hill(x, 1.7f);
    const float knoll = 22.0f * std::exp(-((x - 41.0f) * (x - 41.0f)) / 380.0f);
    return roll - knoll;
}

bool inside_tri(float px, float py, Point a, Point b, Point c)
{
    const auto side = [](Point p, Point q, float x, float y) { return (q.x - p.x) * (y - p.y) - (q.y - p.y) * (x - p.x); };
    const float d1 = side(a, b, px, py), d2 = side(b, c, px, py), d3 = side(c, a, px, py);
    const bool neg = d1 < 0 || d2 < 0 || d3 < 0, pos = d1 > 0 || d2 > 0 || d3 > 0;
    return !(neg && pos);
}

// Triangle in design units, blended over the canvas.
void fill_tri(Canvas& cv, float sx, float sy, Point a, Point b, Point c, Rgb col, float alpha)
{
    const int x0 = std::max(0, static_cast<int>(std::floor(std::min({a.x, b.x, c.x}) * sx)));
    const int x1 = std::min(cv.w - 1, static_cast<int>(std::ceil(std::max({a.x, b.x, c.x}) * sx)));
    const int y0 = std::max(0, static_cast<int>(std::floor(std::min({a.y, b.y, c.y}) * sy)));
    const int y1 = std::min(cv.h - 1, static_cast<int>(std::ceil(std::max({a.y, b.y, c.y}) * sy)));
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x)
            if (inside_tri((x + 0.5f) / sx, (y + 0.5f) / sy, a, b, c))
                cv.blend(x, y, col, alpha);
}

// Additive flattened glow (light pooling on the ground), screen pixels.
void pool(Canvas& cv, float cx, float cy, float rx, float ry, Rgb col, float strength)
{
    if (strength <= 0.0f)
        return;
    for (int y = std::max(0, static_cast<int>(cy - ry)); y <= std::min(cv.h - 1, static_cast<int>(cy + ry)); ++y)
        for (int x = std::max(0, static_cast<int>(cx - rx)); x <= std::min(cv.w - 1, static_cast<int>(cx + rx)); ++x) {
            const float dx = (x + 0.5f - cx) / rx, dy = (y + 0.5f - cy) / ry;
            const float d2 = dx * dx + dy * dy;
            if (d2 < 1.0f)
                cv.add(x, y, col, strength * (1.0f - d2) * (1.0f - d2));
        }
}

// A gnarled bare branch and its children, drawn as tapering capsules.
void branch(Canvas& cv, float sx, float sy, float x, float y, float angle, float length, float width, int depth, uint32_t seed, Rgb col)
{
    const float bend = 0.35f * (hash01(seed) - 0.5f);
    const float mx = x + std::cos(angle) * length * 0.5f, my = y + std::sin(angle) * length * 0.5f;
    const float ex = mx + std::cos(angle + bend) * length * 0.5f, ey = my + std::sin(angle + bend) * length * 0.5f;
    const float k = std::min(sx, sy);
    cv.capsule(x * sx, y * sy, width * k, mx * sx, my * sy, width * 0.85f * k, col);
    cv.capsule(mx * sx, my * sy, width * 0.85f * k, ex * sx, ey * sy, width * 0.7f * k, col);
    if (depth <= 0 || width < 0.28f)
        return;
    const int children = 2 + (hash01(seed + 5u) > 0.55f ? 1 : 0);
    for (int i = 0; i < children; ++i) {
        const uint32_t s = seed * 31u + static_cast<uint32_t>(i) * 977u + 13u;
        const float spread = (i - (children - 1) * 0.5f) * (0.55f + 0.3f * hash01(s));
        const float a = angle + bend + spread + 0.25f * (hash01(s + 1u) - 0.5f);
        branch(cv, sx, sy, ex, ey, a, length * (0.62f + 0.18f * hash01(s + 2u)), width * 0.66f, depth - 1, s, col);
    }
}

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
    ghost_.x0 = 70.0f;
    ghost_.x1 = 108.0f;
    ghost_.y = 62.0f;
    ghost_.size = 0.9f;
    ghostWait_ = 14.0f;
}

void HalloweenLaneScene::build_backdrop()
{
    const auto& L = env();
    Canvas bg;
    bg.resize(cv_.w, cv_.h);
    const float sx = bg.w / 128.0f, sy = bg.h / 128.0f, k = std::min(sx, sy);
    const Environment::Surface s{bg.px.data(), bg.w, bg.h, 1.0f};
    const float moonVis = (1.0f - 0.75f * L.overcast) * (1.0f - 0.6f * L.fog);

    // Violet night sky, warmer towards the horizon.
    Environment::paint_sky(s, L, Horizon * sy);
    for (int y = 0; y < static_cast<int>(Horizon * sy) + 1 && y < bg.h; ++y) {
        const float v = y / (Horizon * sy);
        const Rgb tint = mix(Rgb{0.035f, 0.020f, 0.085f}, Rgb{0.20f, 0.075f, 0.17f}, v * v);
        for (int x = 0; x < bg.w; ++x) bg.blend(x, y, tint, 0.72f);
    }
    Environment::paint_stars(s, L, Horizon * 0.8f * sy, 0.0f, 31, 60);
    // Moon halo, part of the open sky the bars and clouds may cover.
    bg.glow(Moon.x * sx, Moon.y * sy, 36.0f * k, {0.95f, 0.70f, 0.42f}, 0.20f * moonVis);
    bg.glow(Moon.x * sx, Moon.y * sy, 19.0f * k, {1.0f, 0.86f, 0.60f}, 0.22f * moonVis);
    const std::vector<float> skyStage = bg.px;

    // The full moon: warm, with a few darker seas.
    const Rgb moonLight = mix(Rgb{0.35f, 0.30f, 0.32f}, Rgb{1.0f, 0.92f, 0.70f}, moonVis);
    bg.ellipse(Moon.x * sx, Moon.y * sy, MoonR * k, MoonR * k, 0.0f, moonLight);
    const std::array<std::array<float, 3>, 6> seas{
        {{-4.0f, -3.5f, 3.6f}, {3.5f, -5.0f, 2.4f}, {1.0f, 2.5f, 4.0f}, {-5.5f, 4.0f, 2.0f}, {6.0f, 3.0f, 1.6f}, {-1.5f, -8.0f, 1.4f}}};
    for (const auto& c : seas)
        bg.ellipse((Moon.x + c[0]) * sx, (Moon.y + c[1]) * sy, c[2] * k, c[2] * 0.85f * k, 0.3f, scale(moonLight, 0.78f), 0.55f);
    // Darker rim on the lower left so the disc reads round.
    for (int y = static_cast<int>((Moon.y - MoonR) * sy); y <= static_cast<int>((Moon.y + MoonR) * sy); ++y)
        for (int x = static_cast<int>((Moon.x - MoonR) * sx); x <= static_cast<int>((Moon.x + MoonR) * sx); ++x) {
            const float dx = (x + 0.5f) / sx - Moon.x, dy = (y + 0.5f) / sy - Moon.y;
            const float d = std::sqrt(dx * dx + dy * dy) / MoonR;
            if (d < 1.0f && d > 0.72f)
                bg.blend(x, y, scale(moonLight, 0.7f), (d - 0.72f) / 0.28f * 0.5f * std::clamp(0.5f - (dx - dy) / (2 * MoonR), 0.0f, 1.0f));
        }

    // Fields up to the far hills; the house's hill on the left.
    const Rgb hillCol = lit({0.10f, 0.08f, 0.13f}, 0.6f);
    bg.fill_below([&](float x) { return hill_top(x / sx) * sy; }, mix(hillCol, Rgb{0.045f, 0.035f, 0.07f}, 0.5f));
    for (int y = static_cast<int>(Horizon * sy); y < bg.h; ++y) {
        const float v = (y / sy - Horizon) / (128.0f - Horizon);
        const Rgb field = mix(Rgb{0.050f, 0.045f, 0.065f}, Rgb{0.085f, 0.065f, 0.045f}, v);
        for (int x = 0; x < bg.w; ++x)
            if (static_cast<float>(y) >= hill_top((x + 0.5f) / sx) * sy)
                bg.set(x, y, field);
    }
    // Furrows in the fields catch a little moonlight.
    for (int row = 0; row < 9; ++row) {
        const float y = Horizon + 3.0f + row * row * 0.62f;
        for (int x = 0; x < bg.w; ++x) {
            const float dx = (x + 0.5f) / sx;
            if (std::fabs(dx - 64.0f) < lane_half(y) + 3.0f)
                continue;
            bg.add(x, static_cast<int>(y * sy), {0.55f, 0.50f, 0.62f}, 0.035f * moonVis);
        }
    }

    // The lane: earth, a little moonlight down the middle, wet when it rains.
    for (int y = static_cast<int>(LaneTop * sy); y < bg.h; ++y) {
        const float dy = (y + 0.5f) / sy;
        const float half = lane_half(dy), v = (dy - LaneTop) / (128.0f - LaneTop);
        const Rgb dirt = mix(Rgb{0.075f, 0.058f, 0.062f}, Rgb{0.15f, 0.105f, 0.075f}, v);
        for (int x = 0; x < bg.w; ++x) {
            const float dx = (x + 0.5f) / sx - 64.0f;
            const float edge = std::fabs(dx) - half;
            if (edge > 1.5f)
                continue;
            const float across = std::fabs(dx) / (half + 1.0f);
            const float grit = 0.92f + 0.16f * hash01(static_cast<uint32_t>(y * 977 + x * 13));
            const Rgb c = scale(mix(dirt, Rgb{0.22f, 0.20f, 0.24f}, 0.18f * moonVis * (1.0f - across * across)), grit);
            // Ragged grassy edges instead of a ruler line.
            const float ragged = 1.2f * (hash01(static_cast<uint32_t>(y * 31 + (dx < 0 ? 7 : 3))) - 0.5f);
            bg.blend(x, y, c, std::clamp(0.5f - (edge + ragged), 0.0f, 1.0f));
            if (L.wetness > 0.05f && hash01(static_cast<uint32_t>(y * 313 + x)) < 0.05f)
                bg.add(x, y, {0.65f, 0.60f, 0.75f}, 0.15f * L.wetness * moonVis);
        }
    }

    // The house on the hill: crooked roof, a tower and two windows (lit per frame).
    {
        const auto rect = [&](float x, float y, float w, float h) {
            for (int yy = static_cast<int>(y * sy); yy < static_cast<int>((y + h) * sy); ++yy)
                for (int xx = static_cast<int>(x * sx); xx < static_cast<int>((x + w) * sx); ++xx) bg.set(xx, yy, Silhouette);
        };
        rect(32.0f, 47.0f, 15.0f, 9.0f);
        fill_tri(bg, sx, sy, {30.5f, 47.5f}, {48.5f, 47.5f}, {38.0f, 38.5f}, Silhouette, 1.0f);
        rect(45.0f, 39.0f, 5.0f, 17.0f);
        fill_tri(bg, sx, sy, {44.0f, 39.5f}, {51.0f, 39.5f}, {47.8f, 30.0f}, Silhouette, 1.0f);
        rect(35.0f, 41.0f, 1.5f, 4.0f);  // chimney
        rect(47.6f, 27.0f, 0.6f, 3.5f);  // weathervane
        // Moonlight catches the edges that face the moon, so the house reads
        // as a building and not just two lit windows.
        const Rgb rim = scale(Rgb{0.42f, 0.38f, 0.58f}, 0.35f + 0.65f * moonVis);
        bg.capsule(38.2f * sx, 38.8f * sy, 0.35f * k, 48.3f * sx, 47.3f * sy, 0.35f * k, rim, 0.85f);
        bg.capsule(48.0f * sx, 30.4f * sy, 0.35f * k, 50.8f * sx, 39.2f * sy, 0.35f * k, rim, 0.85f);
        bg.capsule(49.6f * sx, 40.0f * sy, 0.3f * k, 49.6f * sx, 55.5f * sy, 0.3f * k, rim, 0.6f);
        bg.capsule(46.6f * sx, 47.6f * sy, 0.3f * k, 46.6f * sx, 55.5f * sy, 0.3f * k, rim, 0.35f);
        // A fainter cool edge runs along the far roof slope, down the outer
        // wall and along the eaves, so the whole outline stays separate from the hill.
        const Rgb edge = scale(Rgb{0.40f, 0.40f, 0.64f}, 0.55f + 0.45f * moonVis);
        bg.capsule(30.8f * sx, 47.4f * sy, 0.32f * k, 37.9f * sx, 38.9f * sy, 0.4f * k, edge, 1.0f);
        bg.capsule(32.3f * sx, 47.8f * sy, 0.3f * k, 32.3f * sx, 55.8f * sy, 0.38f * k, edge, 0.9f);
        bg.capsule(30.8f * sx, 47.6f * sy, 0.25f * k, 45.0f * sx, 47.6f * sy, 0.25f * k, edge, 0.35f);
        bg.capsule(32.3f * sx, 55.8f * sy, 0.3f * k, 49.6f * sx, 55.8f * sy, 0.3f * k, edge, 0.3f);
        // A dead tree beside the house.
        branch(bg, sx, sy, 27.0f, 58.0f, -kPi * 0.5f - 0.15f, 7.0f, 0.75f, 3, 77u, Silhouette);
    }

    // Gravestones in the field on the right, leaning a little.
    for (const auto& g : std::array<std::array<float, 4>, 4>{
             {{95.0f, 84.0f, 2.2f, 0.10f}, {101.5f, 86.0f, 2.6f, -0.12f}, {108.0f, 84.5f, 2.0f, 0.05f}, {113.0f, 87.5f, 2.4f, 0.18f}}}) {
        const Rgb stone = mix(Rgb{0.13f, 0.12f, 0.16f}, Rgb{0.30f, 0.29f, 0.34f}, 0.6f * moonVis);
        const float gx = g[0], gy = g[1], gw = g[2], tilt = g[3];
        bg.capsule((gx + tilt * 3.0f) * sx, (gy - gw * 1.4f) * sy, gw * k, gx * sx, gy * sy, gw * k, stone);
        bg.capsule((gx - gw - 0.5f) * sx, (gy + 0.6f) * sy, 0.6f * k, (gx + gw + 0.5f) * sx, (gy + 0.6f) * sy, 0.6f * k,
                   Rgb{0.04f, 0.035f, 0.05f}, 0.8f);
    }
    // A wonky wooden fence along the left verge.
    {
        const Rgb wood{0.065f, 0.050f, 0.050f};
        float px = 0.0f, py = 0.0f;
        for (int i = 0; i < 6; ++i) {
            const float y = 82.0f + i * i * 1.7f;
            const float x = 64.0f - lane_half(y) - 3.0f - 0.35f * (y - LaneTop);
            const float h = 2.0f + (y - LaneTop) * 0.16f;
            const float lean = 0.12f * (hash01(static_cast<uint32_t>(i) * 41u) - 0.5f) * h;
            bg.capsule(x * sx, y * sy, 0.35f * k * (1.0f + (y - LaneTop) * 0.02f), (x + lean) * sx, (y - h) * sy,
                       0.30f * k * (1.0f + (y - LaneTop) * 0.02f), wood);
            if (i > 0)
                bg.capsule(px * sx, (py - 0.6f * (py - LaneTop) * 0.16f - 1.0f) * sy, 0.25f * k, (x + lean * 0.5f) * sx,
                           (y - 0.6f * h) * sy, 0.30f * k, wood);
            px = x + lean * 0.5f;
            py = y;
        }
    }

    // Bare trees framing the view: a big one on the left, a smaller one right.
    branch(bg, sx, sy, 6.0f, 130.0f, -kPi * 0.5f + 0.06f, 46.0f, 3.4f, 5, 1234u, Silhouette);
    branch(bg, sx, sy, 124.0f, 118.0f, -kPi * 0.5f - 0.12f, 30.0f, 2.2f, 4, 987u, Silhouette);

    // Pumpkin bodies; the carved faces and their light are painted per frame.
    for (const auto& p : Pumpkins) {
        const float cx = p.x * sx, cy = p.y * sy, r = p.r * k;
        bg.ellipse(cx, cy + r * 0.85f, r * 1.4f, r * 0.35f, 0.0f, {0.02f, 0.015f, 0.02f}, 0.7f);
        const Rgb skin{0.62f, 0.25f, 0.035f}, rib{0.36f, 0.12f, 0.02f};
        bg.ellipse(cx, cy, r * 1.22f, r * 0.9f, 0.0f, skin);
        if (p.r >= 2.5f) {
            for (const float off : {-0.62f, -0.22f, 0.22f, 0.62f})
                bg.capsule(cx + off * r, cy - 0.78f * r, 0.18f * r, cx + off * r * 1.15f, cy + 0.78f * r, 0.18f * r, rib, 0.55f);
            // Moonlight on the upper right of the skin.
            bg.ellipse(cx + 0.45f * r, cy - 0.4f * r, 0.45f * r, 0.3f * r, -0.5f, {0.85f, 0.55f, 0.30f}, 0.30f * moonVis);
        }
        bg.capsule(cx, cy - 0.8f * r, std::max(0.35f, 0.16f * r), cx + 0.25f * r, cy - 1.25f * r, std::max(0.3f, 0.12f * r),
                   {0.16f, 0.20f, 0.07f});
    }

    // Open sky: what still shows the sky stage (moon disc and land excluded).
    sky_.assign(static_cast<size_t>(bg.w * bg.h), 0);
    for (size_t i = 0; i < sky_.size(); ++i) sky_[i] = unchanged(bg, skyStage, i) ? 1 : 0;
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
    ghost_.size = 0.75f + 0.3f * rnd();
    ghost_.x0 = right ? 76.0f + 30.0f * rnd() : 12.0f + 30.0f * rnd();
    ghost_.x1 = ghost_.x0 + (right ? -1.0f : 1.0f) * (28.0f + 14.0f * rnd());
    ghost_.y = 59.0f + 6.0f * rnd();
}

void HalloweenLaneScene::draw_ghost()
{
    if (ghost_.life <= 0.0f)
        return;
    const float sx = cv_.w / 128.0f, sy = cv_.h / 128.0f, k = std::min(sx, sy);
    const float u = ghost_.age / ghost_.life;
    const float fade = smoothstep(0.0f, 0.22f, u) * (1.0f - smoothstep(0.75f, 1.0f, u));
    if (fade <= 0.01f)
        return;
    const float s = ghost_.size;
    const float x = ghost_.x0 + (ghost_.x1 - ghost_.x0) * u;
    const float y = ghost_.y + 1.6f * std::sin(t_ * 1.4f) - 3.0f * u;
    const float lean = (ghost_.x1 > ghost_.x0 ? -1.0f : 1.0f) * 0.12f;
    const Rgb sheet{0.82f, 0.88f, 1.0f};
    const float a = 0.62f * fade;

    cv_.glow(x * sx, (y + 1.0f * s) * sy, 11.0f * s * k, {0.55f, 0.65f, 0.95f}, 0.14f * fade);
    // Head, then the sheet widening down to a hem that ripples.
    cv_.ellipse(x * sx, y * sy, 3.6f * s * k, 3.9f * s * k, 0.0f, sheet, a);
    const float bodyLen = 11.0f * s;
    for (int row = static_cast<int>(y * sy); row < static_cast<int>((y + bodyLen + 2.0f * s) * sy); ++row) {
        const float d = (row / sy - y) / bodyLen;  // 0 at the head .. 1 at the hem
        const float half = (3.6f + 2.6f * d) * s;
        const float cx = x + lean * (row / sy - y);
        for (int col = static_cast<int>((cx - half - 1) * sx); col <= static_cast<int>((cx + half + 1) * sx); ++col) {
            const float px = col / sx + 0.5f / sx;
            const float hem = y + bodyLen + 1.3f * s * std::sin((px - x) * 1.1f / s + t_ * 3.2f);
            const float edge = std::min(half - std::fabs(px - cx), hem - row / sy);
            if (edge <= -0.5f)
                continue;
            // The lower sheet thins out into the mist instead of ending in a bright hem.
            cv_.blend(col, row, sheet, a * std::clamp(edge + 0.5f, 0.0f, 1.0f) * (1.0f - 0.9f * smoothstep(0.25f, 1.05f, d)));
        }
    }
    // Little arms raised as it floats.
    const float wave = 1.2f * std::sin(t_ * 2.1f);
    cv_.capsule((x - 4.5f * s) * sx, (y + 4.0f * s) * sy, 1.0f * s * k, (x - 7.5f * s) * sx, (y + 1.5f * s + wave) * sy, 0.8f * s * k,
                sheet, a * 0.8f);
    cv_.capsule((x + 4.5f * s) * sx, (y + 4.0f * s) * sy, 1.0f * s * k, (x + 7.5f * s) * sx, (y + 1.5f * s - wave) * sy, 0.8f * s * k,
                sheet, a * 0.8f);
    // Hollow eyes and a round mouth.
    const Rgb hollow{0.05f, 0.04f, 0.10f};
    cv_.ellipse((x - 1.4f * s) * sx, (y - 0.4f * s) * sy, 0.8f * s * k, 1.1f * s * k, 0.0f, hollow, 0.85f * fade);
    cv_.ellipse((x + 1.4f * s) * sx, (y - 0.4f * s) * sy, 0.8f * s * k, 1.1f * s * k, 0.0f, hollow, 0.85f * fade);
    cv_.ellipse(x * sx, (y + 2.2f * s) * sy, 0.8f * s * k, 1.0f * s * k, 0.0f, hollow, 0.7f * fade);
}

void HalloweenLaneScene::draw_mist()
{
    // Moonlit ground mist in slow drifting banks over the fields: always a
    // little, thick in fog. It hangs densest just above the far fields and
    // thins towards the viewer so the pumpkins stay clear.
    const auto& L = env();
    const float sx = cv_.w / 128.0f, sy = cv_.h / 128.0f;
    const float moonVis = (1.0f - 0.75f * L.overcast) * (1.0f - 0.4f * L.fog);
    const Rgb mist = mix(Rgb{0.22f, 0.20f, 0.30f}, Rgb{0.55f, 0.52f, 0.68f}, moonVis);
    const float amount = 0.20f + 0.55f * L.fog;
    const float y0 = Horizon - 9.0f;
    // sin(a·x + b) = sin(a·x)·cos(b) + cos(a·x)·sin(b): the per-column parts
    // are fixed, so each pixel costs a few multiplies instead of four sin().
    constexpr std::array<float, 4> Waves{0.07f, 0.161f, 0.045f, 0.083f};
    if (mistCols_.size() != static_cast<size_t>(cv_.w) * 8) {
        mistCols_.resize(static_cast<size_t>(cv_.w) * 8);
        for (int col = 0; col < cv_.w; ++col)
            for (size_t i = 0; i < Waves.size(); ++i) {
                const float x = (col + 0.5f) / sx;
                mistCols_[col * 8 + i * 2] = std::sin(x * Waves[i]);
                mistCols_[col * 8 + i * 2 + 1] = std::cos(x * Waves[i]);
            }
    }
    for (int y = static_cast<int>(y0 * sy); y < cv_.h; ++y) {
        const float dy = (y + 0.5f) / sy;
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
    const float bx = (84.0f + 30.0f * bank) * sx, by = 89.0f * sy, rx = 15.0f * sx, ry = 1.8f * sy;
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
    const float sx = cv_.w / 128.0f, sy = cv_.h / 128.0f, k = std::min(sx, sy);
    const float wetGlint = 1.0f + 0.6f * env().wetness;
    for (const auto& p : Pumpkins) {
        const float f = flicker(t_, p.phase);
        const float cx = p.x * sx, cy = p.y * sy, r = p.r * k;
        // Light pooling on the ground and a warm halo through the mist.
        pool(cv_, cx, cy + 0.8f * r, r * 3.4f, r * 1.1f, Ember, 0.30f * f * wetGlint);
        cv_.glow(cx, cy, r * 3.2f, {1.0f, 0.50f, 0.12f}, 0.16f * f);
        const Rgb flame = mix(Ember, Fire, f);
        const float a = 0.55f + 0.45f * f;
        if (p.r < 2.5f) {
            // Too small to carve: two eye dots and a grin line.
            const int ex = static_cast<int>(cx), ey = static_cast<int>(cy - 0.2f * r);
            cv_.blend(ex - 1, ey, flame, a);
            cv_.blend(ex + 1, ey, flame, a);
            cv_.blend(ex, ey + 1 + (r > 2.0f ? 1 : 0), flame, a * 0.85f);
            if (r > 2.0f) {
                cv_.blend(ex - 1, ey + 2, flame, a * 0.7f);
                cv_.blend(ex + 1, ey + 2, flame, a * 0.7f);
            }
            continue;
        }
        const float R = p.r;
        const auto tri = [&](Point a0, Point b0, Point c0) {
            fill_tri(cv_, sx, sy, {p.x + a0.x * R, p.y + a0.y * R}, {p.x + b0.x * R, p.y + b0.y * R}, {p.x + c0.x * R, p.y + c0.y * R},
                     flame, a);
        };
        switch (p.face) {
            case 1:  // round eyes, an open howl
                cv_.ellipse((p.x - 0.42f * R) * sx, (p.y - 0.2f * R) * sy, 0.2f * r, 0.24f * r, 0.0f, flame, a);
                cv_.ellipse((p.x + 0.42f * R) * sx, (p.y - 0.2f * R) * sy, 0.2f * r, 0.24f * r, 0.0f, flame, a);
                cv_.ellipse(p.x * sx, (p.y + 0.36f * R) * sy, 0.24f * r, 0.26f * r, 0.0f, flame, a);
                break;
            case 2:  // slanted sly eyes
                tri({-0.70f, -0.38f}, {-0.12f, -0.05f}, {-0.58f, 0.02f});
                tri({0.70f, -0.38f}, {0.12f, -0.05f}, {0.58f, 0.02f});
                break;
            default:  // triangle eyes and nose
                tri({-0.62f, 0.0f}, {-0.14f, 0.0f}, {-0.38f, -0.44f});
                tri({0.62f, 0.0f}, {0.14f, 0.0f}, {0.38f, -0.44f});
                tri({-0.12f, 0.20f}, {0.12f, 0.20f}, {0.0f, 0.02f});
                break;
        }
        if (p.face != 1) {
            // A jagged grin: a crescent with two teeth.
            for (int y = static_cast<int>((p.y + 0.18f * R) * sy); y <= static_cast<int>((p.y + 0.70f * R) * sy); ++y)
                for (int x = static_cast<int>((p.x - 0.75f * R) * sx); x <= static_cast<int>((p.x + 0.75f * R) * sx); ++x) {
                    const float u = ((x + 0.5f) / sx - p.x) / (0.72f * R);
                    if (std::fabs(u) > 1.0f)
                        continue;
                    const float dy = ((y + 0.5f) / sy - p.y) / R;
                    const float top = 0.40f - 0.16f * (1.0f - u * u) + (p.face == 2 ? 0.12f * u : 0.0f);
                    const float bottom = 0.40f + 0.26f * (1.0f - u * u) + (p.face == 2 ? 0.12f * u : 0.0f);
                    const bool tooth = std::fabs(std::fabs(u) - 0.38f) < 0.11f && dy < top + 0.12f;
                    if (dy >= top && dy <= bottom && !tooth)
                        cv_.blend(x, y, flame, a);
                }
        }
    }
}

void HalloweenLaneScene::draw_bats()
{
    const float sx = cv_.w / 128.0f, sy = cv_.h / 128.0f, k = std::min(sx, sy);
    const Rgb wing{0.012f, 0.008f, 0.02f};
    for (const auto& b : bats_) {
        if (b.phase <= 0.0f || b.phase >= 1.0f)
            continue;
        const float u = b.dir > 0 ? b.phase : 1.0f - b.phase;
        const float x = -10.0f + 148.0f * u;
        // Flights cross at moon height, so most bats pass in front of the disc.
        const float y = Moon.y - 1.0f + 22.0f * (b.lane - 0.5f) + 3.0f * std::sin(b.phase * 11.0f + b.flap) - 3.0f * std::sin(u * kPi);
        const float beat = std::sin(t_ * 15.0f + b.flap);
        const float span = 3.6f, lift = 2.3f * beat;
        const Point body{x * sx, y * sy};
        cv_.ellipse(body.x, body.y, 0.9f * k, 0.75f * k, 0.0f, wing);
        for (const float side : {-1.0f, 1.0f}) {
            const Point elbow{(x + side * span * 0.5f) * sx, (y - 0.6f - lift * 0.6f) * sy};
            const Point tip{(x + side * span) * sx, (y - lift) * sy};
            cv_.capsule(body.x, body.y, 0.6f * k, elbow.x, elbow.y, 0.5f * k, wing);
            cv_.capsule(elbow.x, elbow.y, 0.5f * k, tip.x, tip.y, 0.3f * k, wing);
            cv_.blend(static_cast<int>(elbow.x), static_cast<int>(elbow.y + 1.0f * k), wing, 0.8f);
        }
    }
}

void HalloweenLaneScene::draw_house_light()
{
    const float sx = cv_.w / 128.0f, sy = cv_.h / 128.0f;
    // A candle moving behind the windows of the house on the hill.
    const float f = flicker(t_ * 0.8f, 9.0f);
    const float walk = 0.5f + 0.5f * std::sin(t_ * 0.21f);
    const Rgb lamp{1.0f, 0.70f, 0.30f};
    for (int yy = static_cast<int>(49.0f * sy); yy < static_cast<int>(52.0f * sy); ++yy)
        for (int xx = static_cast<int>(36.0f * sx); xx < static_cast<int>(39.0f * sx); ++xx)
            cv_.set(xx, yy, scale(lamp, 0.45f + 0.45f * f * walk));
    for (int yy = static_cast<int>(42.0f * sy); yy < static_cast<int>(44.5f * sy); ++yy)
        for (int xx = static_cast<int>(46.6f * sx); xx < static_cast<int>(48.2f * sx); ++xx)
            cv_.set(xx, yy, scale(lamp, 0.35f + 0.5f * f * (1.0f - walk)));
    cv_.glow(37.5f * sx, 50.5f * sy, 5.0f * sx, lamp, 0.10f * f * walk);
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
    const float sx = cv_.w / 128.0f, sy = cv_.h / 128.0f;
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
        const int steps = static_cast<int>(r.len * sy) + 1;
        for (int i = 0; i < steps; ++i) {
            const float f = static_cast<float>(i) / static_cast<float>(steps);
            const float d = f * r.len;
            const float y = r.y - d * norm;
            if (y > ground(r))
                continue;
            cv_.blend(static_cast<int>((r.x - d * slant * norm) * sx), static_cast<int>(y * sy), drop,
                      (0.18f + 0.40f * r.closeness) * (1.0f - f));
        }
    }
}

void HalloweenLaneScene::draw_wet_reflections()
{
    // On wet ground the nearest lanterns leave a broken amber streak below them.
    const float wet = env().wetness;
    if (wet < 0.05f)
        return;
    const float sx = cv_.w / 128.0f, sy = cv_.h / 128.0f;
    for (const auto& p : Pumpkins) {
        if (p.r < 6.0f)
            continue;
        const float f = flicker(t_, p.phase);
        const float step = 1.25f;
        for (int j = 0; j < 9; ++j) {
            const float y = p.y + 0.95f * p.r + static_cast<float>(j) * step;
            if (y * sy >= cv_.h)
                break;
            // Ripples break the streak into dashes that come and go.
            if (hash01(static_cast<uint32_t>(j * 131 + static_cast<int>(t_ * 3.0f + p.phase * 5.0f) * 17)) < 0.25f)
                continue;
            const float half = p.r * (0.30f - 0.02f * static_cast<float>(j));
            const float cx = p.x + 0.7f * std::sin(t_ * 1.6f + static_cast<float>(j) * 2.1f + p.phase);
            const float a = 0.6f * std::min(1.0f, wet * 1.3f) * f * (1.0f - static_cast<float>(j) / 9.5f);
            for (int x = static_cast<int>((cx - half) * sx); x <= static_cast<int>((cx + half) * sx); ++x) {
                const float u = std::fabs((x + 0.5f) / sx - cx) / half;
                cv_.add(x, static_cast<int>(y * sy), Ember, a * (1.0f - u * u));
            }
        }
    }
}

bool HalloweenLaneScene::render(rgb_matrix::FrameCanvas* canvas)
{
    float dt = 0.0f;
    begin_frame(dt);
    const float raw = std::clamp(static_cast<float>(frame_context().delta_seconds), 0.0f, 0.1f);
    if (environment_changed(backdropKey_) || backdrop_.empty())
        build_backdrop();
    cv_.px = backdrop_;
    const float sy = cv_.h / 128.0f;

    paint_music_layer(&sky_, music_bars(Horizon * sy - 6.0f * sy, 34.0f * sy));
    paint_clouds_behind(cv_, backdrop_, sky_, env(), t_, Horizon * sy, 6.0f * sy, 46.0f * sy, 17u);
    update_bats(dt);
    update_ghost(dt);
    draw_house_light();
    draw_ghost();
    draw_mist();
    draw_pumpkin_light();
    draw_wet_reflections();
    draw_bats();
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
