#include "AuroraLakeScene.h"

#include <shared/matrix/audio_kit.h>
#include <shared/matrix/painter/Painter.h>
#include <shared/matrix/utils/rgb_blit.h>

#include <algorithm>
#include <cmath>

namespace AmbientScenes {
using namespace Painting;

namespace {
constexpr float ProfileFrom = -0.16f, ProfileTo = 1.0f;  // heights in curtain lengths
constexpr float CabinX = 96.0f, CabinBase = 89.0f;

Environment::Adapt season_only()
{
    Environment::Adapt a;
    a.time = false;
    a.weather = false;
    return a;
}

// Roughly every 2.6 minutes the curtains brighten and grow a pink hem for ~20 s.
float substorm(double t)
{
    const float age = static_cast<float>(std::fmod(t + 70.0, 157.0));
    return smoothstep(0.0f, 7.0f, age) * (1.0f - smoothstep(14.0f, 30.0f, age));
}

float ridge_noise(float x, uint32_t seed)
{
    return 0.62f * soft_noise(x * 0.055f, 0.0f, seed) + 0.26f * soft_noise(x * 0.14f, 3.0f, seed) +
           0.12f * soft_noise(x * 0.37f, 7.0f, seed);
}
float far_ridge(float x)
{
    const float summit = std::max(0.0f, 1.0f - std::fabs(x - 70.0f) / 34.0f), second = std::max(0.0f, 1.0f - std::fabs(x - 22.0f) / 26.0f);
    return 80.0f - 26.0f * std::pow(summit, 1.15f) - 15.0f * second - 13.0f * ridge_noise(x, 5);
}
float near_ridge(float x)
{
    const float right = smoothstep(58.0f, 128.0f, x);
    return 84.0f - 17.0f * right - 5.0f * smoothstep(40.0f, 0.0f, x) - 9.0f * ridge_noise(x * 1.3f, 9);
}

/// A snowy rock face: every buttress has a lit and a shaded flank.
void mountain(Painter& p, float (*top)(float), Rgb rock, float snow_line, uint32_t seed)
{
    for (int x = 0; x < p.cv.w; ++x) {
        const float crest = top(x + 0.5f);
        for (int y = static_cast<int>(crest); y < 90; ++y) {
            const float below = y - crest;
            // Gullies run down and outwards from the crest.
            const float run = x + 0.55f * below * (soft_noise(x * 0.05f, y * 0.04f, seed + 7) - 0.5f) * 2.0f;
            const float flank = soft_noise(run * 0.17f, below * 0.035f, seed) - soft_noise((run - 2.4f) * 0.17f, below * 0.035f, seed);
            const float lit = std::clamp(0.5f + p.side * flank * 2.9f, 0.0f, 1.0f);
            const float broken = soft_noise(x * 0.24f, y * 0.30f, seed + 2);
            const float height = (90.0f - y) / 40.0f;
            float snow = smoothstep(-0.10f, 0.14f, height - snow_line + 0.42f * (broken - 0.5f) + 0.20f * (lit - 0.5f));
            snow = std::max(snow, p.look.snow_cover * smoothstep(0.30f, 0.62f, broken + 0.35f * lit));
            const Rgb stone = scale(rock, 0.45f + 0.75f * lit + 0.18f * (p.cv.w ? grain(x, y, seed) - 0.5f : 0.0f));
            const Rgb white = scale({0.86f, 0.92f, 1.0f}, 0.40f + 0.62f * lit);
            Rgb c = mix(stone, white, snow);
            if (below < 1.0f)
                c = scale(c, 1.25f);
            p.dot(x, y, c, y == static_cast<int>(crest) ? 1.0f - fract(crest) : 1.0f);
        }
    }
}

/// A spruce made of drooping boughs: dark inside, snow and starlight on top.
void spruce(Painter& p, float x, float base, float height, uint32_t seed)
{
    p.cv.capsule(x, base, height * 0.022f + 0.4f, x, base - height * 0.9f, 0.4f, p.lit({0.20f, 0.14f, 0.12f}));
    const int rows = static_cast<int>(height / 2.3f);
    for (int i = rows; i >= 0; --i) {  // from the ground up, so upper boughs lie on lower ones
        const float t = (i + 0.4f) / rows, y = base - height * 0.05f - height * 0.95f * (1.0f - t);
        for (int side : {-1, 1}) {
            const uint32_t id = seed * 131u + static_cast<uint32_t>(i * 2 + (side > 0));
            const float reach = height * 0.25f * t * (0.72f + 0.45f * hash01(id)) + 0.6f,
                        droop = 1.2f + reach * (0.30f + 0.18f * hash01(id + 9u));
            const float r = std::min(1.7f, 0.55f + height * 0.018f * (0.4f + t)), y0 = y + 1.6f * (hash01(id + 5u) - 0.5f);
            const float tone = (side < 0 ? 1.15f : 0.80f) * (0.80f + 0.4f * hash01(id + 3u));
            p.cv.capsule(x, y0 + 1.2f, r + 0.7f, x + side * reach, y0 + droop + 1.4f, 0.6f, p.lit({0.035f, 0.085f, 0.085f}));
            p.cv.capsule(x, y0, r, x + side * reach, y0 + droop, 0.55f, p.lit(scale({0.12f, 0.29f, 0.23f}, tone)));
            // The tips stick out from under the next row of boughs and keep their snow.
            if (p.look.snow_cover > 0.05f && reach > 1.5f)
                p.cv.capsule(x + side * reach * 0.62f, y0 + droop * 0.55f - 0.2f, r * 0.55f, x + side * reach, y0 + droop - 0.3f, 0.5f,
                             p.lit(scale({0.84f, 0.92f, 1.0f}, 0.78f + 0.25f * tone)),
                             p.look.snow_cover * (0.65f + 0.45f * hash01(id + 7u)));
        }
    }
}

void cabin(Painter& p)
{
    const int x = static_cast<int>(CabinX), base = static_cast<int>(CabinBase);
    p.box(x + 11, base - 17, x + 13, base - 8, {0.34f, 0.26f, 0.24f});  // chimney
    p.snow_ledge(x + 11, x + 13, base - 18);
    for (int y = base - 8; y < base; ++y)  // stacked logs
        for (int i = 0; i < 17; ++i)
            p.dot(x + i, y, scale({0.52f, 0.31f, 0.18f}, (y % 2 ? 0.72f : 1.05f) * (0.9f + 0.2f * grain(i / 5, y, 3))));
    p.roof(base - 15, x + 3, x + 13, base - 8, x - 2, x + 18, {0.36f, 0.20f, 0.20f}, false, 4);
    p.window(x + 2, base - 6, 4, 4, {0.30f, 0.18f, 0.10f}, {1.0f, 0.76f, 0.36f}, 1.0f, false);
    p.window(x + 11, base - 6, 4, 4, {0.30f, 0.18f, 0.10f}, {1.0f, 0.70f, 0.32f}, 1.0f, false);
    p.box(x + 7, base - 6, x + 9, base - 1, {0.30f, 0.14f, 0.10f});
    p.lamp(x + 9, base - 7, {1.0f, 0.84f, 0.50f}, 1.0f);
}

void jetty(Painter& p)
{
    for (int i = 0; i < 4; ++i) p.box(76 + i * 7, 92, 76 + i * 7, 95, {0.22f, 0.15f, 0.11f});
    for (int x = 73; x <= 101; ++x) {
        p.dot(x, 91, scale({0.62f, 0.45f, 0.31f}, 0.85f + 0.3f * grain(x / 3, 0, 8)));
        p.dot(x, 92, {0.26f, 0.18f, 0.13f});
    }
    p.snow_ledge(73, 101, 91);
    // A rowing boat tied up beside it.
    for (int x = 0; x < 14; ++x) {
        const float u = (x - 6.5f) / 7.0f;
        const int rise = std::fabs(u) > 0.78f ? 1 : 0, deep = static_cast<int>(3.4f * (1.0f - u * u * u * u));
        for (int y = 0; y <= deep; ++y)
            p.dot(57 + x, 94 + y - rise, scale(y == 0 ? Rgb{0.95f, 0.80f, 0.56f} : Rgb{0.74f, 0.20f, 0.14f}, 1.0f - 0.14f * y));
    }
    p.box(62, 94, 63, 95, {0.50f, 0.34f, 0.22f});
}

float bank(float x)
{
    return 131.0f - 17.0f * smoothstep(52.0f, 0.0f, x) - 11.0f * smoothstep(92.0f, 128.0f, x) - 3.0f * soft_noise(x * 0.12f, 1.0f, 4);
}
}  // namespace

AuroraLakeScene::AuroraLakeScene()
    : environment_({Environment::TimeOfDay::Night, Environment::Weather::Clear, Environment::Season::Winter}, season_only())
{
}

void AuroraLakeScene::register_properties()
{
    for (const auto& p : environment_.properties()) add_property(p);
}

void AuroraLakeScene::initialize(int width, int height)
{
    Scene::initialize(width, height);
    cv_.resize(Size, Size);
    environment_.snap();
    environment_.update(0.0f);
    build_sky();
    painted_look_.fill(1e9f);
    look_changed(environment_.look(), painted_look_);
    paint_land();
}

void AuroraLakeScene::build_sky()
{
    base_sky_.resize(static_cast<size_t>(Size * Shore));
    for (int y = 0; y < Shore; ++y)
        for (int x = 0; x < Size; ++x) {
            const float v = static_cast<float>(y) / Shore;
            Rgb c = mix({0.010f, 0.018f, 0.075f}, {0.030f, 0.115f, 0.200f}, v * v);
            // The Milky Way, a faint cloudy band from the top left.
            const float across = (y - 8.0f - x * 0.32f) / 13.0f;
            const float dust = std::exp(-across * across) * smoothstep(0.35f, 0.85f, soft_noise(x * 0.10f, y * 0.13f, 21));
            c = {c.r + 0.050f * dust, c.g + 0.050f * dust, c.b + 0.085f * dust};
            base_sky_[static_cast<size_t>(y * Size + x)] = c;
        }
    stars_.clear();
    for (uint32_t i = 0; i < 105; ++i) {
        const int x = static_cast<int>(hash01(i * 3u + 1u) * Size), y = static_cast<int>(hash01(i * 5u + 2u) * 74.0f);
        const float size = hash01(i * 7u + 3u), bright = 0.18f + 0.75f * size * size * size;
        const Rgb tint = mix({0.68f, 0.82f, 1.0f}, {1.0f, 0.88f, 0.72f}, hash01(i * 11u + 4u));
        const float speed = 0.7f + 1.6f * hash01(i * 13u), phase = kTau * hash01(i * 17u);
        stars_.push_back({y * Size + x, scale(tint, bright), speed, phase});
        if (size > 0.93f && x > 0 && x < Size - 1 && y > 0)
            for (int o : {-1, 1, -Size, Size}) stars_.push_back({y * Size + x + o, scale(tint, bright * 0.25f), speed, phase});
    }

    // One curtain from its hem (0) to where the rays fade out (1).
    for (int i = 0; i < ProfileSize; ++i) {
        const float d = ProfileFrom + (ProfileTo - ProfileFrom) * (i + 0.5f) / ProfileSize;
        const float hem = smoothstep(-0.075f, 0.025f, d), up = std::max(0.0f, d);
        const float rays = hem * std::exp(-2.1f * up) * (1.0f - up) + 0.42f * hem * std::exp(-up * up * 90.0f);
        const Rgb low{0.10f, 0.98f, 0.46f}, middle{0.08f, 0.62f, 0.66f}, high{0.62f, 0.20f, 0.88f};
        const Rgb tone = d < 0.42f ? mix(low, middle, smoothstep(0.08f, 0.42f, d)) : mix(middle, high, smoothstep(0.42f, 0.72f, d));
        const float air = 0.10f * std::exp(-std::fabs(d) * 5.0f) * smoothstep(-0.16f, -0.02f, d);
        profile_[static_cast<size_t>(i)] = {tone.r * rays * 1.15f + low.r * air, tone.g * rays + low.g * air,
                                            tone.b * rays * 1.25f + low.b * air};
        const float pink = std::exp(-(d + 0.02f) * (d + 0.02f) * 900.0f);
        fringe_[static_cast<size_t>(i)] = {1.0f * pink, 0.20f * pink, 0.55f * pink};
    }
}

void AuroraLakeScene::paint_land()
{
    const auto bake = [&](auto&& paint) {
        Canvas black, white;
        black.resize(Size, Size);
        white.resize(Size, Size);
        std::fill(white.px.begin(), white.px.end(), 1.0f);
        paint(black);
        paint(white);
        std::vector<LandPixel> out;
        for (int i = 0; i < Size * Size; ++i) {
            const float *b = &black.px[static_cast<size_t>(i * 3)], *w = &white.px[static_cast<size_t>(i * 3)];
            const float keep = std::clamp((w[0] - b[0] + w[1] - b[1] + w[2] - b[2]) / 3.0f, 0.0f, 1.0f);
            if (keep > 0.995f)
                continue;
            const float light = 0.3f * b[0] + 0.5f * b[1] + 0.2f * b[2];
            // Lamps and lit windows keep their own colour.
            const float warm = std::clamp((b[0] - b[2]) * 2.2f, 0.0f, 1.0f);
            const float dim = 0.66f + 0.34f * warm;
            out.push_back({i, keep, {b[0] * dim, b[1] * dim, b[2] * dim}, 1.5f * light * light * (1.0f - warm)});
        }
        return out;
    };

    const auto look = environment_.look();
    far_ = bake([&](Canvas& cv) {
        Painter p(cv, look);
        p.side = -1.0f;
        p.depth = 0.24f;
        mountain(p, far_ridge, {0.34f, 0.38f, 0.52f}, 0.34f, 31);
        p.depth = 0.12f;
        mountain(p, near_ridge, {0.20f, 0.26f, 0.32f}, 0.92f, 47);
        // The wood along the far shore, small firs with a few birches.
        for (int row = 0; row < 2; ++row)
            for (int i = 0; i < 46; ++i) {
                const uint32_t id = static_cast<uint32_t>(i + row * 100);
                const float x = i * 2.9f - 2.0f + 2.0f * hash01(id * 3u);
                if (row == 1 && x > CabinX - 5.0f && x < CabinX + 21.0f)
                    continue;
                const float base = 86.5f + 1.8f * row, tall = (row ? 7.0f : 9.5f) + 6.0f * hash01(id * 5u + 1u);
                if (row == 1 && hash01(id * 7u + 2u) > 0.82f)
                    p.tree(x, base + 1.0f, tall * 1.1f, id + 3u, {{0.36f, 0.50f, 0.20f}, {0.40f, 0.37f, 0.34f}, 0.34f, 1.0f, false});
                else
                    spruce(p, x, base + 1.0f, tall, id + 9u);
            }
        p.depth = 0.0f;
        for (int x = 0; x < Size; ++x)  // the shore line
            for (int y = 86 + static_cast<int>(2.0f * soft_noise(x * 0.16f, 2.0f, 5)); y < 88; ++y)
                p.dot(x, y, scale(p.snowy({0.26f, 0.28f, 0.20f}, 0.9f), 0.42f + 0.5f * soft_noise(x * 0.3f, y * 1.0f, 6)));
        cabin(p);
    });
    near_ = bake([&](Canvas& cv) {
        Painter p(cv, look);
        p.side = -1.0f;
        jetty(p);
        p.meadow(bank, {0.24f, 0.34f, 0.18f}, {0.18f, 0.28f, 0.14f}, 13, 0.05f);
        for (int i = 0; i < 9; ++i) {  // stones at the water's edge
            const float x = i < 6 ? 18.0f + 6.0f * i + 3.0f * hash01(70u + i) : 88.0f + 7.0f * (i - 6), y = bank(x) + 0.5f,
                        r = 1.4f + 1.6f * hash01(80u + i);
            cv.ellipse(x + 0.5f, y + 0.6f, r + 0.6f, r * 0.7f, 0, p.lit({0.12f, 0.13f, 0.16f}));
            cv.ellipse(x, y, r, r * 0.65f, 0, p.lit(p.snowy({0.40f, 0.42f, 0.46f}, 0.8f)));
        }
        spruce(p, 31.0f, 123.0f, 30.0f, 61);
        spruce(p, 7.0f, 121.0f, 74.0f, 62);
        spruce(p, 21.0f, 126.0f, 50.0f, 63);
        spruce(p, 122.0f, 127.0f, 46.0f, 64);
        spruce(p, 109.0f, 128.0f, 24.0f, 65);
    });
}

void AuroraLakeScene::update_columns(float t, float storm)
{
    struct Shape {
        float left, right, wave, fold, height, drift, light;
    };
    static constexpr std::array<Shape, Curtains> shapes{{
        {60.0f, 34.0f, 9.0f, 3.5f, 58.0f, 0.052f, 1.00f},  // the great curtain
        {30.0f, 62.0f, 10.0f, 4.5f, 46.0f, -0.040f, 0.72f},
        {76.0f, 70.0f, 5.0f, 2.0f, 30.0f, 0.066f, 0.55f},  // far away, low over the mountains
    }};
    for (int x = 0; x < Size; ++x) {
        const float u = static_cast<float>(x) / Size;
        auto& c = columns_[static_cast<size_t>(x)];
        Rgb sum{};
        for (size_t i = 0; i < Curtains; ++i) {
            const auto& s = shapes[i];
            const float fi = static_cast<float>(i), phase = t * s.drift * 2.6f + fi * 2.4f;
            const float bend = sin_(u * (4.3f + fi * 1.2f) + phase), fold = sin_(u * (13.0f + 3.0f * fi) - phase * 1.7f + 1.5f * bend);
            c.base[i] = s.left + (s.right - s.left) * u + s.wave * bend + s.fold * fold;
            // Rays: fine streaks drifting along the curtain, gathered into bright folds.
            const float along = static_cast<float>(x) + 6.0f * bend;
            const float ray = 0.55f * ShaderPort::noise1(along * 0.42f + t * (0.55f + 0.1f * fi) + 90.0f * fi) +
                              0.45f * ShaderPort::noise1(along * 0.17f - t * 0.33f + 40.0f * fi);
            const float gather = 0.50f + 0.50f * sin_(u * (6.5f - fi) + phase * 1.35f + 2.0f * fold * 0.4f + fi);
            const float light = s.light * (0.22f + 0.78f * gather) * (0.30f + 1.15f * ray * ray + 0.35f * ray) * (1.0f + 0.55f * storm);
            c.light[i] = light;
            c.fringe[i] = light * (0.10f + 0.75f * storm);
            c.inv_height[i] = 1.0f / (s.height * (0.62f + 0.62f * ray) * (1.0f + 0.18f * storm));
            sum.r += light * 0.20f;
            sum.g += light;
            sum.b += light * 0.72f;
        }
        glow_[static_cast<size_t>(x)] = sum;
    }
    // Light on the land comes from the whole sky, so it only varies gently.
    Rgb run = glow_[0];
    for (auto& g : glow_) g = run = mix(run, g, 0.08f);
    for (size_t x = Size; x-- > 0;) glow_[x] = run = mix(run, glow_[x], 0.08f);
}

Rgb AuroraLakeScene::aurora_at(int x, int y) const
{
    constexpr float Scale = ProfileSize / (ProfileTo - ProfileFrom);
    const auto& c = columns_[static_cast<size_t>(x)];
    Rgb sum{};
    for (size_t i = 0; i < Curtains; ++i) {
        const float k = ((c.base[i] - static_cast<float>(y)) * c.inv_height[i] - ProfileFrom) * Scale;
        if (k < 0.0f || k >= ProfileSize)
            continue;
        const auto& p = profile_[static_cast<size_t>(k)];
        const auto& f = fringe_[static_cast<size_t>(k)];
        sum.r += p.r * c.light[i] + f.r * c.fringe[i];
        sum.g += p.g * c.light[i] + f.g * c.fringe[i];
        sum.b += p.b * c.light[i] + f.b * c.fringe[i];
    }
    return sum;
}

void AuroraLakeScene::draw_sky(float t, int step)
{
    // Rays are narrow but tall: at lower quality rows are interpolated, columns not.
    for (int y = 0; y < Shore; y += step)
        for (int x = 0; x < Size; ++x) {
            const Rgb a = aurora_at(x, y);
            float* p = cv_.at(x, y);
            p[0] = a.r;
            p[1] = a.g;
            p[2] = a.b;
        }
    if (step > 1)
        for (int y = 0; y < Shore; ++y) {
            const int y0 = y - y % step, y1 = std::min(y0 + step, (Shore - 1) / step * step);
            if (y == y0)
                continue;
            const float f = static_cast<float>(y - y0) / static_cast<float>(step);
            const float *a = cv_.at(0, y0), *b = cv_.at(0, y1);
            float* p = cv_.at(0, y);
            for (int i = 0; i < Size * 3; ++i) p[i] = a[i] + (b[i] - a[i]) * f;
        }
    for (const auto& s : stars_) {
        const float tw = 0.62f + 0.38f * sin_(t * s.speed + s.phase);
        float* p = &cv_.px[static_cast<size_t>(s.index * 3)];
        const float dim = tw * std::max(0.0f, 1.0f - 1.1f * p[1]);
        p[0] += s.color.r * dim;
        p[1] += s.color.g * dim;
        p[2] += s.color.b * dim;
    }
    for (size_t i = 0; i < base_sky_.size(); ++i) {
        cv_.px[i * 3] += base_sky_[i].r;
        cv_.px[i * 3 + 1] += base_sky_[i].g;
        cv_.px[i * 3 + 2] += base_sky_[i].b;
    }
}

void AuroraLakeScene::draw_meteor(float t)
{
    // A shooting star about every 40 s, never twice on the same path.
    const float cycle = std::floor((t + 31.0f) / 41.0f), age = t + 31.0f - cycle * 41.0f;
    if (age > 0.9f)
        return;
    const uint32_t id = static_cast<uint32_t>(cycle);
    const float x0 = 20.0f + 80.0f * hash01(id * 3u + 5u), y0 = 6.0f + 18.0f * hash01(id * 5u + 7u),
                dir = hash01(id * 7u) > 0.5f ? 1.0f : -1.0f;
    for (int i = 0; i < 16; ++i) {
        const float s = age * 48.0f - static_cast<float>(i);
        if (s > 0.0f)
            cv_.add(static_cast<int>(x0 + dir * s), static_cast<int>(y0 + s * 0.42f), {0.9f, 0.97f, 1.0f},
                    (1.0f - i / 16.0f) * std::min(1.0f, (0.9f - age) * 3.0f));
    }
}

void AuroraLakeScene::draw_layer(const std::vector<LandPixel>& layer)
{
    for (const auto& l : layer) {
        const Rgb& g = glow_[static_cast<size_t>(l.index % Size)];
        float* p = &cv_.px[static_cast<size_t>(l.index * 3)];
        p[0] = p[0] * l.keep + l.color.r + g.r * l.shine;
        p[1] = p[1] * l.keep + l.color.g + g.g * l.shine;
        p[2] = p[2] * l.keep + l.color.b + g.b * l.shine;
    }
}

void AuroraLakeScene::draw_smoke(float t)
{
    for (int i = 0; i < 9; ++i) {
        const float age = std::fmod(t * 0.9f + i * 1.3f, 11.7f), u = age / 11.7f;
        const float x = CabinX + 12.0f + 7.0f * u * u + 1.6f * sin_(t * 0.5f + age * 0.8f), y = CabinBase - 19.0f - 21.0f * u;
        cv_.puff(x, y, 1.4f + 3.6f * u, {0.46f, 0.58f, 0.66f}, 0.42f * (1.0f - u) * std::min(1.0f, age));
    }
}

void AuroraLakeScene::draw_lake(float t)
{
    // The water repeats what stands above the shore, darker, bluer and torn
    // sideways by ripples that grow towards the viewer.
    for (int y = Shore; y < Size; ++y) {
        const float d = static_cast<float>(y - Shore), nearness = d / (Size - Shore);
        const float swell = sin_(d * 1.15f - t * 0.9f) + 0.6f * sin_(d * 2.3f + t * 0.6f);
        const float from = static_cast<float>(Shore - 1) - d * 1.75f - swell * (0.4f + 1.5f * nearness);
        const int row = std::clamp(static_cast<int>(from), 0, Shore - 1);
        const float shift = (sin_(d * 0.9f + t * 0.8f) + 0.7f * sin_(d * 1.9f - t * 0.5f)) * (0.3f + 1.7f * nearness);
        const float keep = 0.80f - 0.22f * nearness + 0.09f * swell * nearness;
        const float* line = cv_.at(0, row);
        float* p = cv_.at(0, y);
        for (int x = 0; x < Size; ++x, p += 3) {
            const float sx = std::clamp(static_cast<float>(x) + shift, 0.0f, Size - 1.001f);
            const int x0 = static_cast<int>(sx);
            const float f = sx - static_cast<float>(x0);
            const float *a = line + x0 * 3, *b = a + 3;
            p[0] = (a[0] + (b[0] - a[0]) * f) * keep * 0.92f + 0.006f;
            p[1] = (a[1] + (b[1] - a[1]) * f) * keep + 0.018f;
            p[2] = (a[2] + (b[2] - a[2]) * f) * keep * 1.04f + 0.045f;
        }
    }
    // Short glints where a ripple tilts towards the sky.
    for (uint32_t i = 0; i < 34; ++i) {
        const float beat = sin_(t * (0.5f + 0.6f * hash01(i * 3u)) + kTau * hash01(i * 5u));
        if (beat < 0.35f)
            continue;
        const int y = Shore + 4 + static_cast<int>(34.0f * hash01(i * 7u)),
                  x = static_cast<int>(Size * hash01(i * 11u) + 2.0f * sin_(t * 0.3f + i));
        const Rgb& g = glow_[static_cast<size_t>(std::clamp(x, 0, Size - 1))];
        const int half = 1 + (y - Shore) / 14;
        for (int k = -half; k <= half; ++k) cv_.add(x + k, y, g, 0.20f * (beat - 0.35f) * (k == 0 ? 1.5f : 1.0f));
    }
}

bool AuroraLakeScene::render(rgb_matrix::FrameCanvas* canvas)
{
    if (cv_.w == 0)
        return false;
    const float dt = static_cast<float>(std::clamp(frame_context().delta_seconds, 0.0, 0.1));
    time_ += dt;
    const float t = static_cast<float>(time_);

    // A change of season cross-fades; repainting twice a second is enough.
    environment_.update(dt);
    repaint_in_ -= dt;
    if (repaint_in_ <= 0.0f && look_changed(environment_.look(), painted_look_)) {
        paint_land();
        repaint_in_ = 0.5f;
    }

    update_columns(t, substorm(time_));
    draw_sky(t, AudioKit::field_step(render_quality_scale()));
    draw_meteor(t);
    draw_layer(far_);
    draw_smoke(t);
    const float fire = 0.24f + 0.03f * sin_(t * 2.3f) + 0.02f * sin_(t * 5.1f);
    cv_.glow(CabinX + 4.0f, CabinBase - 3.0f, 13.0f, {1.0f, 0.55f, 0.20f}, fire);
    cv_.glow(CabinX + 13.0f, CabinBase - 3.0f, 13.0f, {1.0f, 0.50f, 0.18f}, fire);
    draw_lake(t);
    draw_layer(near_);

    RgbBlit::present(canvas, matrix_width, matrix_height, rgb_, [this](int x, int y, uint8_t* out) {
        const float* p = cv_.at(x * Size / matrix_width, y * Size / matrix_height);
        out[0] = RgbBlit::from_unit(p[0]);
        out[1] = RgbBlit::from_unit(p[1]);
        out[2] = RgbBlit::from_unit(p[2]);
    });
    return true;
}

Scenes::SceneDescriptor AuroraLakeScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "aurora";
    d.tags = {"ambient", "aurora",     "scenic",     "scenery",     "flow",      "calm",
              "night",   "fits:night", "fits:clear", "fits:winter", "mountains", "lake"};
    d.intensity = 0.32f;
    d.motion = 0.25f;
    d.music_affinity = 0.10f;
    d.performance_cost = 0.30f;
    environment_.add_variants(d);
    return d;
}

std::unique_ptr<Scenes::Scene> AuroraLakeSceneWrapper::create()
{
    return std::make_unique<AuroraLakeScene>();
}

}  // namespace AmbientScenes
