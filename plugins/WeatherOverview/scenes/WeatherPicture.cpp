#include "WeatherPicture.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "shared/matrix/environment/paint.h"
#include "shared/matrix/painter/Painter.h"

using namespace Painting;

namespace WeatherPicture {
namespace {
Rgb rgb(Environment::Rgb c)
{
    return {c.r, c.g, c.b};
}

struct CloudTones {
    Rgb light, middle, under;
};
CloudTones cloud_tones(const Environment::Look& L)
{
    const Rgb night = mix({0.20f, 0.23f, 0.36f}, {0.34f, 0.38f, 0.54f}, L.moon_light);
    Rgb light = mix(night, {1.0f, 0.99f, 0.97f}, L.daylight);
    light = mix(light, mix(rgb(L.sun_color), {1.0f, 0.74f, 0.66f}, 0.45f), 0.60f * L.twilight * (1.0f - L.overcast));
    light = scale(light, 1.0f - 0.20f * L.overcast - 0.26f * L.storm);
    // Heavy cloud is slate blue, never neutral grey.
    light = tinted(light, mix({1.0f, 1.0f, 1.0f}, {0.93f, 0.98f, 1.12f}, L.overcast));
    const Rgb shadow = tinted(scale(light, 0.60f - 0.10f * L.storm), mix({0.88f, 0.96f, 1.16f}, {0.76f, 0.94f, 1.34f}, L.overcast));
    const Rgb under = mix(shadow, rgb(L.horizon), 0.18f);
    return {light, mix(light, under, 0.45f), under};
}

// One heap of cloud: a flat base, billows above it, built from small dabs that
// are dark below and lit on top. put(x, y, color, alpha) writes a pixel.
template <typename F>
void cumulus(float cx, float base, float half, float tall, const CloudTones& tones, float side, uint32_t seed, F&& put)
{
    struct Dab {
        float x, y, r, light;
    };
    std::vector<Dab> dabs;
    const int billows = std::max(3, static_cast<int>(half / 4.0f));
    for (int b = 0; b < billows; ++b) {
        const float u = billows > 1 ? 2.0f * b / (billows - 1) - 1.0f : 0.0f;
        const float dome = std::sqrt(std::max(0.0f, 1.0f - u * u * 0.86f));
        const float r = std::max(1.8f, (0.36f + 0.30f * hash01(seed * 7U + b)) * tall * (0.55f + 0.45f * dome));
        const float bx = cx + u * (half - r * 0.6f),
                    by = base - r * 0.55f - (tall - 1.5f * r) * dome * (0.45f + 0.55f * hash01(seed * 11U + b));
        // A heap below each billow keeps the cloud whole down to its base.
        for (int layer = 0; layer < 2; ++layer) {
            const float ly = layer == 0 ? by : (by + base) * 0.5f, lr = layer == 0 ? r : r * 1.05f;
            const int count = std::max(10, static_cast<int>(lr * lr * 1.5f));
            for (int i = 0; i < count; ++i) {
                const uint32_t id = seed * 131U + static_cast<uint32_t>(b * 977 + layer * 409 + i * 13);
                const float a = kTau * hash01(id), d = std::sqrt(hash01(id + 1)) * lr;
                const float dx = std::cos(a) * d, dy = std::sin(a) * d * 0.85f;
                const float y = ly + dy;
                if (y > base)
                    continue;
                const float height = std::clamp((base - y) / tall, 0.0f, 1.0f);
                const float light = 0.10f + 0.62f * height - 0.30f * dy / lr + 0.18f * side * dx / lr + 0.16f * (hash01(id + 2) - 0.5f) -
                                    (layer == 1 ? 0.12f : 0.0f);
                dabs.push_back({bx + dx, y, std::clamp(lr * (0.20f + 0.16f * hash01(id + 3)), 1.0f, 3.2f), light});
            }
        }
    }
    std::stable_sort(dabs.begin(), dabs.end(), [](const Dab& a, const Dab& b) { return a.light < b.light; });
    for (const auto& d : dabs) {
        const float t = std::clamp(d.light, 0.0f, 1.0f);
        const Rgb c = t < 0.5f ? mix(tones.under, tones.middle, t * 2.0f) : mix(tones.middle, tones.light, (t - 0.5f) * 2.6f);
        for (int y = static_cast<int>(std::floor(d.y - d.r - 1)); y <= static_cast<int>(std::ceil(d.y + d.r)); ++y)
            for (int x = static_cast<int>(std::floor(d.x - d.r - 1)); x <= static_cast<int>(std::ceil(d.x + d.r)); ++x) {
                const float ex = x + 0.5f - d.x, ey = (y + 0.5f - d.y) * 1.15f;
                const float a = std::clamp(d.r + 0.5f - std::sqrt(ex * ex + ey * ey), 0.0f, 1.0f);
                if (a > 0.0f)
                    put(x, y, c, a);
            }
    }
}

// The view the picture shows: the sun stays between the temperature and the clock.
Environment::Look framed(const Environment::Look& look)
{
    auto l = look;
    l.sun_x = (70.0f + 16.0f * std::clamp(look.sun_x, 0.0f, 1.0f)) / kSize;
    l.sun_elevation = std::min(look.sun_elevation, 24.0f);
    // Grey weather keeps some colour, and a clear night a deep blue sky with
    // moonlit land: near black reads as a switched-off panel.
    const Environment::Rgb slate{0.80f, 0.95f, 1.22f};
    const float dull = std::clamp(look.overcast + look.fog, 0.0f, 1.0f);
    l.horizon = Environment::mix(l.horizon, l.horizon * slate, dull);
    l.zenith = Environment::mix(l.zenith, l.zenith * slate, dull);
    l.haze = Environment::mix(l.haze, l.haze * slate, 0.8f * dull);
    l.zenith = l.zenith + Environment::Rgb{0.010f, 0.028f, 0.095f} * look.night;
    l.horizon = l.horizon + Environment::Rgb{0.050f, 0.085f, 0.190f} * look.night;
    l.haze = l.haze + Environment::Rgb{0.050f, 0.085f, 0.170f} * look.night;
    l.ambient = l.ambient + Environment::Rgb{0.11f, 0.15f, 0.21f} * look.night;
    // Snow light: the ground glows under any sky.
    l.ambient = l.ambient + Environment::Rgb{0.24f, 0.28f, 0.36f} * (look.snow_cover * look.daylight * look.overcast);
    return l;
}

float far_hill(float x)
{
    return 49.0f - 7.0f * hill(x * 1.3f, 1.7f) - 4.0f * smoothstep(40.0f, 0.0f, x);
}
float wood_hill(float x)
{
    return 56.0f - 6.0f * hill(x * 0.9f, 4.4f);
}
float meadow_top(float x)
{
    return 61.0f - 4.5f * smoothstep(50.0f, 112.0f, x) + 1.2f * std::sin(x * 0.06f);
}

void cottage(Painter& p)
{
    constexpr int x0 = 88, x1 = 114, eaves = 53, foot = 67;
    const Rgb wall{0.90f, 0.82f, 0.68f}, tiles{0.62f, 0.26f, 0.18f}, timber{0.34f, 0.22f, 0.15f};
    // Chimney first, the roof covers its foot.
    p.wall(static_cast<int>(kChimneyX) - 2, static_cast<int>(kChimneyY), static_cast<int>(kChimneyX) + 1, 48, {0.56f, 0.34f, 0.28f},
           Texture::Brick, 21);
    p.box(static_cast<int>(kChimneyX) - 3, static_cast<int>(kChimneyY), static_cast<int>(kChimneyX) + 2, static_cast<int>(kChimneyY),
          {0.66f, 0.46f, 0.38f});
    p.snow_ledge(static_cast<int>(kChimneyX) - 3, static_cast<int>(kChimneyX) + 2, static_cast<int>(kChimneyY) - 1);
    p.wall(x0, eaves, x1, foot, wall, Texture::Plaster, 5);
    for (int y = foot - 1; y <= foot; ++y)
        for (int x = x0; x <= x1; ++x) p.dot(x, y, scale({0.52f, 0.48f, 0.46f}, Painter::texture(Texture::Stone, x, y, 9)));
    p.box(x0, eaves + 1, x0, foot, timber);
    p.box(x1, eaves + 1, x1, foot, timber);
    p.roof(43, x0 + 5, x1 - 5, eaves, x0 - 3, x1 + 3, tiles, false, 7);
    p.snow_ledge(x0 - 3, x1 + 3, eaves, true);
    p.window(x0 + 4, 57, 5, 5, {0.42f, 0.27f, 0.18f});
    p.window(x1 - 8, 57, 5, 5, {0.42f, 0.27f, 0.18f});
    // Door with a small lamp over it.
    p.box(99, 57, 104, foot, timber);
    p.box(100, 58, 103, foot, {0.22f, 0.42f, 0.38f});
    p.dot(103, 63, {0.95f, 0.80f, 0.45f});
    p.lamp(101, 55, {1.0f, 0.84f, 0.52f}, p.lamps());
    p.lamp(102, 55, {1.0f, 0.84f, 0.52f}, p.lamps());
}
}  // namespace

Rgb Grade::operator()(Rgb c) const
{
    if (amount <= 0.0f)
        return c;
    const float l = 0.30f * c.r + 0.59f * c.g + 0.11f * c.b;
    return mix(c, {std::min(1.0f, l * tint.r), std::min(1.0f, l * tint.g), std::min(1.0f, l * tint.b)}, amount);
}

Point sun_position(const Environment::Look& look)
{
    const auto p = Environment::sun_point(framed(look), kSize, kHorizon);
    return {p.x, p.y};
}

void paint_landscape(Canvas& cv, std::vector<uint8_t>& open_sky, const Environment::Look& look, bool land)
{
    const auto L = framed(look);
    const Environment::Surface s{cv.px.data(), cv.w, kGround, 1.0f};
    Environment::paint_sky(s, L, kHorizon);
    // Brush strokes instead of a clean gradient.
    for (int y = 0; y < static_cast<int>(kHorizon); ++y)
        for (int x = 0; x < cv.w; ++x) {
            const float f = 0.94f + 0.12f * soft_noise(x * 0.045f + 0.02f * y, y * 0.22f, 31) + 0.025f * (grain(x, y, 3) - 0.5f);
            float* p = cv.at(x, y);
            for (int i = 0; i < 3; ++i) p[i] *= f;
        }
    Environment::paint_sun(s, L, Environment::sun_point(L, kSize, kHorizon), 7.0f);
    Environment::paint_moon(s, L, {78.0f, 21.0f}, 7.0f);
    for (int y = static_cast<int>(kHorizon); y < cv.h; ++y)
        for (int x = 0; x < cv.w; ++x) cv.set(x, y, rgb(L.horizon));

    open_sky.assign(static_cast<size_t>(cv.w * kGround), 1);
    const auto closed_below = [&](auto&& top) {
        for (int x = 0; x < cv.w; ++x)
            for (int y = std::max(0, static_cast<int>(top(x + 0.5f))); y < kGround; ++y) open_sky[static_cast<size_t>(y * cv.w + x)] = 0;
    };

    Painter p(cv, L);
    p.side = -1.0f;
    if (!land) {
        p.meadow(meadow_top, {0.36f, 0.52f, 0.24f}, {0.24f, 0.42f, 0.16f}, 3);
        closed_below(meadow_top);
        return;
    }
    const auto before = cv.px;

    // Two ranges of hills, the nearer one wooded.
    p.depth = 0.85f;
    for (int x = 0; x < cv.w; ++x) {
        const float top = far_hill(x + 0.5f);
        for (int y = static_cast<int>(top); y < kGround; ++y) {
            const float v = (y - top) / 20.0f;
            const Rgb rock =
                scale({0.36f, 0.44f, 0.56f}, 1.12f - 0.25f * v + 0.24f * (soft_noise(x * 0.18f + y * 0.3f, y * 0.20f, 4) - 0.5f));
            p.dot(x, y, p.snowy(rock, 0.95f - 0.35f * soft_noise(x * 0.3f, y * 0.4f, 6)));
        }
    }
    p.depth = 0.45f;
    for (int x = 0; x < cv.w; ++x) {
        const float top = wood_hill(x + 0.5f);
        for (int y = static_cast<int>(top); y < kGround; ++y) {
            const Rgb field = scale(p.grass({0.34f, 0.46f, 0.24f}), 0.86f + 0.30f * soft_noise(x * 0.10f, y * 0.35f, 8));
            p.dot(x, y, p.snowy(field, 0.9f));
        }
    }
    for (int i = 0; i < 30; ++i) {
        const float x = -2.0f + 4.5f * i + 3.0f * hash01(i * 5U);
        if (x > 40 && x < 60)
            continue;  // a clearing
        const float h = 7.0f + 6.0f * hash01(i * 9U + 2U);
        if (hash01(i * 13U) > 0.42f)
            p.conifer(x, wood_hill(x) + 3.0f + 2.0f * hash01(i * 3U), h, 40U + i, {0.13f, 0.30f, 0.22f});
        else
            p.foliage(x, wood_hill(x) + 1.0f, 4.5f, 3.6f, p.leaves({0.26f, 0.44f, 0.20f}), 60U + i, 1.0f - 0.55f * L.winter);
    }
    p.mist(46.0f, 64.0f, 0.10f + 0.10f * L.overcast + 0.35f * L.fog, 5);

    // Meadow with a path that leads to the door.
    p.depth = 0.12f;
    p.meadow(meadow_top, {0.42f, 0.56f, 0.26f}, {0.22f, 0.42f, 0.15f}, 3, 0.25f);
    p.depth = 0.0f;
    for (int y = 68; y < kGround; ++y) {
        const float v = (y - 68) / 8.0f, mid = 101.0f - 22.0f * v * v - 3.0f * v, half = 2.0f + 3.4f * v;
        for (int x = static_cast<int>(mid - half); x <= static_cast<int>(mid + half); ++x)
            p.dot(x, y, p.snowy(scale({0.66f, 0.54f, 0.38f}, 0.78f + 0.36f * grain(x / 2, y, 14)), 0.55f), 0.9f);
        // Rain collects in the ruts and shows the sky.
        const float wet = L.wetness * smoothstep(0.50f, 0.68f, soft_noise(y * 0.9f, 2.0f, 5) + 0.25f);
        for (int x = static_cast<int>(mid - half * 0.5f); x <= static_cast<int>(mid + half * 0.4f); ++x)
            cv.blend(x, y, rgb(L.sky(0.7f)), 0.7f * wet);
    }
    p.tree(75.0f, 68.0f, 27.0f, 11U, {{0.30f, 0.48f, 0.18f}, {0.32f, 0.22f, 0.15f}, 0.36f, 1.0f, true});
    cottage(p);
    p.conifer(121.0f, 69.0f, 25.0f, 5U);
    p.foliage(91.0f, 67.5f, 3.6f, 2.2f, p.leaves({0.24f, 0.42f, 0.18f}, 0.6f), 71U, 1.0f, 0.6f);
    p.foliage(110.0f, 67.5f, 4.2f, 2.4f, p.leaves({0.24f, 0.42f, 0.18f}, 0.6f), 73U, 1.0f, 0.6f);
    // Garden fence and flowers.
    for (int x = 2; x < 62; x += 6) {
        const int y = 67 + static_cast<int>(1.5f * std::sin(x * 0.08f));
        p.box(x, y - 3, x, y + 2, {0.52f, 0.40f, 0.28f});
        p.dot(x, y - 4, p.snowy({0.66f, 0.52f, 0.36f}, 1.0f));
        for (int i = 1; i < 6; ++i) {
            p.dot(x + i, y - 2, {0.58f, 0.44f, 0.30f});
            p.dot(x + i, y, {0.46f, 0.34f, 0.23f});
        }
        p.snow_ledge(x, x + 5, y - 3);
    }
    const float bloom = std::clamp(L.spring + L.summer, 0.0f, 1.0f) * (1.0f - L.snow_cover);
    static constexpr std::array<Rgb, 4> petals{
        {{0.96f, 0.82f, 0.28f}, {0.92f, 0.36f, 0.34f}, {0.96f, 0.94f, 0.90f}, {0.66f, 0.46f, 0.86f}}};
    for (int i = 0; i < 38; ++i)
        p.dot(static_cast<int>(72 * hash01(i * 3U + 9U)), 70 + static_cast<int>(6 * hash01(i * 5U + 1U)), petals[i % 4U], bloom);

    // Light from the windows and the door falls on the snow or grass.
    const float glow = p.lamps();
    p.shine(94.0f, 63.0f, 12.0f, 10.0f, {1.0f, 0.66f, 0.30f}, 0.75f * glow);
    p.shine(109.0f, 63.0f, 12.0f, 10.0f, {1.0f, 0.66f, 0.30f}, 0.75f * glow);
    p.shine(101.0f, 66.0f, 15.0f, 10.0f, {1.0f, 0.70f, 0.34f}, 0.8f * glow);

    for (size_t i = 0; i < open_sky.size(); ++i)
        if (cv.px[i * 3] != before[i * 3] || cv.px[i * 3 + 1] != before[i * 3 + 1] || cv.px[i * 3 + 2] != before[i * 3 + 2])
            open_sky[i] = 0;
    closed_below(far_hill);
}

void CloudLayer::paint(const Environment::Look& L, uint32_t seed)
{
    rgba.assign(static_cast<size_t>(kWidth * kHeight * 4), 0.0f);
    const auto tones = cloud_tones(L);
    const auto put = [&](int x, int y, Rgb c, float a) {
        if (y < 0 || y >= kHeight)
            return;
        x = ((x % kWidth) + kWidth) % kWidth;
        float* p = &rgba[static_cast<size_t>((y * kWidth + x) * 4)];
        const float out = a + p[3] * (1.0f - a);
        p[0] = (c.r * a + p[0] * p[3] * (1.0f - a)) / out;
        p[1] = (c.g * a + p[1] * p[3] * (1.0f - a)) / out;
        p[2] = (c.b * a + p[2] * p[3] * (1.0f - a)) / out;
        p[3] = out;
    };
    // Overcast: a heavy ceiling of overlapping banks that leaves a lighter gap
    // above the hills. Otherwise single heaps with blue between them.
    if (L.overcast > 0.3f) {
        for (int y = 0; y < kHeight; ++y)
            for (int x = 0; x < kWidth; ++x) {
                const float a = kTau * x / kWidth;
                const float n = soft_noise(20.0f + 5.0f * std::cos(a), 20.0f + 5.0f * std::sin(a) + y * 0.13f, seed);
                put(x, y, mix(tones.under, tones.middle, 0.25f + 0.75f * n), L.overcast * smoothstep(54.0f, 30.0f, static_cast<float>(y)));
            }
        for (int row = 0; row < 4; ++row)
            for (int i = 0; i < 6; ++i) {
                const uint32_t id = seed * 17U + static_cast<uint32_t>(row * 31 + i);
                CloudTones t = tones;
                const float dark = 1.0f - 0.05f * row - 0.10f * hash01(id + 7U);
                t.light = scale(mix(t.light, t.middle, 0.30f), dark);
                t.middle = scale(t.middle, dark);
                t.under = scale(t.under, dark);
                cumulus(kWidth * (i + 0.5f * (row % 2) + 0.4f * hash01(id)) / 6.0f, 13.0f + 10.5f * row + 4.0f * hash01(id + 1U),
                        24.0f + 9.0f * hash01(id + 2U), 13.0f + 4.0f * hash01(id + 3U) - 1.5f * row, t, -1.0f, id, put);
            }
    }
    else if (L.clouds > 0.08f) {
        const int count = 3 + static_cast<int>(L.clouds * 13.0f);
        for (int i = 0; i < count; ++i) {
            const uint32_t id = seed * 23U + static_cast<uint32_t>(i * 7);
            const float distant = hash01(id + 1U);  // high clouds are near and large
            cumulus(kWidth * (i + 0.6f * hash01(id)) / count, 50.0f - 27.0f * (1.0f - distant), 9.0f + 13.0f * (1.0f - distant) * (0.6f + L.clouds),
                    7.0f + 9.0f * (1.0f - distant), tones, -1.0f, id, put);
        }
    }
    // Fog swallows the clouds.
    for (size_t i = 3; i < rgba.size(); i += 4) rgba[i] *= 1.0f - 0.85f * L.fog;
}

void CloudLayer::draw(Canvas& cv, const std::vector<uint8_t>& open_sky, float scroll) const
{
    if (rgba.empty())
        return;
    const float whole = std::floor(scroll), f = scroll - whole;
    const int from = ((static_cast<int>(whole) % kWidth) + kWidth) % kWidth;
    for (int y = 0; y < kHeight; ++y)
        for (int x = 0; x < cv.w; ++x) {
            if (open_sky[static_cast<size_t>(y * cv.w + x)] == 0)
                continue;
            const float* a = &rgba[static_cast<size_t>((y * kWidth + (from + x) % kWidth) * 4)];
            const float* b = &rgba[static_cast<size_t>((y * kWidth + (from + x + 1) % kWidth) * 4)];
            const float wa = a[3] * (1.0f - f), wb = b[3] * f, alpha = wa + wb;
            if (alpha <= 0.004f)
                continue;
            float* p = cv.at(x, y);
            for (int i = 0; i < 3; ++i) p[i] = p[i] * (1.0f - alpha) + a[i] * wa + b[i] * wb;
        }
}

void paint_day(Canvas& cv, int x0, int y0, int x1, int y1, const Environment::Look& look, uint32_t seed)
{
    Canvas pane;
    pane.resize(x1 - x0 + 1, y1 - y0 + 1);
    const float w = static_cast<float>(pane.w), h = static_cast<float>(pane.h), ground = h - 6.0f;
    const Environment::Surface s{pane.px.data(), pane.w, pane.h, 1.0f};
    using Environment::Weather;
    const Weather kind = look.weather;
    const bool wet = kind == Weather::Rain || kind == Weather::Drizzle, storm = kind == Weather::Storm;

    auto L = look;
    L.sun_x = 0.5f;
    L.sun_elevation = 24.0f;
    Environment::paint_sky(s, L, h);
    const float mid = w * 0.5f, middle = h * 0.56f;
    if (kind == Weather::Clear || kind == Weather::PartlyCloudy) {
        const float sx = kind == Weather::Clear ? mid : mid + 6.0f, sy = kind == Weather::Clear ? middle : middle - 0.5f;
        pane.glow(sx, sy, 17.0f, {1.0f, 0.80f, 0.36f}, 0.55f);
        for (int i = 0; i < 12; ++i) {
            const float a = kTau * i / 12.0f + 0.1f, reach = i % 2 ? 9.5f : 11.5f;
            pane.capsule(sx + 8.2f * std::cos(a), sy + 8.2f * std::sin(a), 0.55f, sx + reach * std::cos(a), sy + reach * std::sin(a), 0.3f,
                         {1.0f, 0.86f, 0.46f}, 0.9f);
        }
        pane.ellipse(sx, sy, 6.4f, 6.4f, 0, {1.0f, 0.76f, 0.22f});
        pane.ellipse(sx - 1.0f, sy - 1.2f, 4.6f, 4.6f, 0, {1.0f, 0.90f, 0.50f});
    }
    if (kind != Weather::Clear && kind != Weather::Fog) {
        CloudTones tones{{1.0f, 1.0f, 1.0f}, {0.80f, 0.85f, 0.93f}, {0.56f, 0.63f, 0.76f}};
        if (wet || kind == Weather::Overcast)
            tones = {{0.88f, 0.91f, 0.96f}, {0.62f, 0.68f, 0.78f}, {0.40f, 0.46f, 0.58f}};
        if (storm)
            tones = {{0.62f, 0.64f, 0.76f}, {0.38f, 0.40f, 0.54f}, {0.22f, 0.23f, 0.36f}};
        const auto put = [&](int x, int y, Rgb c, float a) { pane.blend(x, y, c, a); };
        if (kind == Weather::PartlyCloudy)
            cumulus(mid - 4.0f, middle + 6.0f, 11.0f, 9.0f, tones, 1.0f, seed, put);
        else {
            if (kind == Weather::Overcast)
                cumulus(mid + 7.0f, middle + 1.0f, 11.0f, 9.0f, {tones.middle, tones.middle, tones.under}, -1.0f, seed + 3U, put);
            cumulus(kind == Weather::Overcast ? mid - 3.0f : mid, middle + (kind == Weather::Overcast ? 6.0f : 2.0f), 14.0f, 12.0f, tones,
                    -1.0f, seed, put);
        }
    }
    if (storm) {  // a bolt out of the cloud
        static constexpr std::array<Point, 4> bolt{{{1.5f, 0.0f}, {-1.5f, 4.0f}, {1.8f, 4.6f}, {-1.4f, 9.5f}}};
        for (size_t i = 0; i + 1 < bolt.size(); ++i)
            pane.capsule(mid + bolt[i].x, middle + 1.0f + bolt[i].y, 1.0f, mid + bolt[i + 1].x, middle + 1.0f + bolt[i + 1].y, 0.7f,
                         {1.0f, 0.88f, 0.34f});
    }

    // A strip of hill with a few firs grounds each window.
    Painter p(pane, L);
    p.side = -1.0f;
    p.depth = 0.15f;
    p.meadow([&](float x) { return ground + 1.6f * std::sin(x * 0.13f + seed); }, {0.40f, 0.56f, 0.26f}, {0.24f, 0.44f, 0.17f}, seed, 0.2f);
    for (int i = 0; i < 4; ++i) {
        const float x = i < 2 ? 3.0f + 5.0f * i : w - 8.0f + 5.0f * (i - 2);
        p.conifer(x, ground + 2.5f, 6.0f + 3.0f * hash01(seed * 3U + i), seed + i);
    }
    if (kind == Weather::Fog)
        for (int y = 0; y < pane.h; ++y)
            for (int x = 0; x < pane.w; ++x) {
                const float bank = soft_noise(x * 0.09f, y * 0.34f, seed);
                pane.blend(x, y, mix({0.66f, 0.72f, 0.82f}, {0.94f, 0.95f, 0.97f}, bank),
                           (0.30f + 0.62f * smoothstep(0.30f, 0.70f, bank)) * smoothstep(3.0f, 13.0f, static_cast<float>(y)));
            }
    for (int y = 0; y < pane.h; ++y)
        for (int x = 0; x < pane.w; ++x) {
            const float* q = pane.at(x, y);
            cv.set(x0 + x, y0 + y, {q[0], q[1], q[2]});
        }
}

}  // namespace WeatherPicture
