#include "BalloonFestivalScene.h"

#include "Backdrop.h"
#include "Draw.h"

namespace Hobbies {
namespace {

// Painted in the 128x128 art space of Painter.h.
constexpr int Horizon = 80;

float peak(float x)
{
    return 72 - 17 * hill(x * 1.2f, 3.1f) - 4 * soft_noise(x * 0.15f, 1, 5) - 2 * soft_noise(x * 0.4f, 2, 5);
}
float valley_top(float x)
{
    return 86 - 6 * hill(x, 5.3f);
}
float launch_top(float x)
{
    return 113 - 5 * std::sin(x * 0.026f + 0.5f) + 1.2f * std::sin(x * 0.11f);
}
// The river winds towards us: its middle and half width at row y.
float river_x(float y)
{
    const float v = (y - 84) / 32.0f;
    return 70 + 27 * std::sin(v * 5.2f + 0.6f) * (0.35f + v);
}
float river_half(float y)
{
    return 1.0f + 8.5f * std::pow(std::max(0.0f, (y - 84) / 32.0f), 1.4f);
}

struct Balloon {
    float x, y, r, speed, depth;
    int design;
};
// Far ones first, so near ones pass in front.
constexpr Balloon Balloons[] = {
    {18, 53, 3.6f, 0.30f, 0.62f, 3}, {101, 46, 4.4f, 0.36f, 0.55f, 4},  {58, 60, 3.0f, 0.26f, 0.66f, 1}, {128, 58, 3.8f, 0.32f, 0.60f, 0},
    {24, 28, 8.5f, 0.62f, 0.25f, 2}, {112, 24, 10.0f, 0.70f, 0.20f, 0}, {66, 40, 17.5f, 1.05f, 0.0f, 5},
};

}  // namespace

BalloonFestivalScene::BalloonFestivalScene()
{
    use_environment({Environment::TimeOfDay::Day, Environment::Weather::Clear, Environment::Season::Summer});
}

void BalloonFestivalScene::initialize(int width, int height)
{
    HobbySceneBase::initialize(width, height);
    use_art_canvas();
    backdrop_.clear();
    drift_.reset();
}

void BalloonFestivalScene::build_backdrop()
{
    const auto& L = env();
    Canvas bg;
    bg.resize(128, 128);
    const Environment::Surface s{bg.px.data(), 128, 128, 1.0f};
    Environment::paint_sky(s, L, Horizon);
    Environment::paint_stars(s, L, 60, 1.3f, 17, 80);
    Environment::paint_sun(s, L, Environment::sun_point(L, 128, Horizon), 6.0f);
    Environment::paint_moon(s, L, Environment::moon_point(L, 128, Horizon), 5.0f);
    const std::vector<float> skyStage = bg.px;
    Painter p(bg, L);
    p.fill = scale({0.14f, 0.16f, 0.24f}, L.night);
    const float lamp = p.lamps();

    p.depth = 0.92f;
    for (int x = 0; x < 128; ++x) {
        const float top = peak(static_cast<float>(x)), slope = peak(x + 1.5f) - peak(x - 1.5f);
        for (int y = static_cast<int>(top); y < 100; ++y) {
            const float high = 1.0f - std::clamp((y - top) / 13.0f, 0.0f, 1.0f), gully = soft_noise(x * 0.24f + y * 0.13f, y * 0.09f, 7);
            const Rgb c = mix(p.leaves({0.30f, 0.44f, 0.34f}, 0.5f), {0.58f, 0.54f, 0.60f}, high * 0.85f);
            p.dot(x, y,
                  scale(p.snowy(c, 0.5f + 0.5f * high), 1.0f + std::clamp(slope * p.side * 0.11f, -0.24f, 0.24f) + 0.28f * (gully - 0.5f)));
        }
    }
    p.mist(62, 90, 0.36f + 0.30f * L.fog, 3);

    // The valley: a patchwork of fields with hedges, the river between them.
    static constexpr Rgb crops[] = {{0.42f, 0.56f, 0.24f}, {0.80f, 0.68f, 0.32f}, {0.30f, 0.47f, 0.22f},
                                    {0.62f, 0.62f, 0.28f}, {0.56f, 0.42f, 0.28f}, {0.86f, 0.78f, 0.26f}};
    std::vector<uint8_t> river(128 * 128, 0);
    for (int x = 0; x < 128; ++x)
        for (int y = static_cast<int>(valley_top(static_cast<float>(x))), y0 = y; y < 120; ++y) {
            const float v = std::clamp((y - 80) / 34.0f, 0.02f, 1.0f);
            p.depth = 0.62f * (1 - v) * (1 - v) + 0.05f;
            // Ground plane in perspective: rows get wider towards the viewer.
            const float gz = 7.5f * std::log(v * 30.0f), gx = (x - 64) / (0.35f + v) * 0.10f + 0.5f * std::sin(gz * 0.7f) + 40;
            const int fx = static_cast<int>(std::floor(gx / 2.6f + 0.35f * std::floor(gz / 3.0f))),
                      fz = static_cast<int>(std::floor(gz / 3.0f));
            const float ex = fract(gx / 2.6f + 0.35f * std::floor(gz / 3.0f)), ez = fract(gz / 3.0f);
            const uint32_t id = static_cast<uint32_t>(fx * 73 + fz * 911 + 5);
            Rgb c = p.grass(crops[static_cast<size_t>(hash01(id) * 5.99f)]);
            const float furrow =
                hash01(id + 1) > 0.45f ? 0.12f * std::sin((gx * 9.0f + (hash01(id + 2) - 0.5f) * gz * 5.0f)) * v * 1.4f : 0.0f;
            float f = 0.88f + furrow + 0.24f * soft_noise(x * 0.13f, y * 0.3f, 4) + 0.10f * (grain(x, y, 3) - 0.5f);
            if (ex < 0.05f / v * 0.55f || (ez < 0.09f && hash01(id + 9) > 0.35f)) {
                c = p.leaves({0.24f, 0.39f, 0.18f}, 0.6f);
                f = 0.80f + 0.45f * grain(x, y, 8);
            }
            const float bank = std::fabs(x - river_x(static_cast<float>(y))) - river_half(static_cast<float>(y));
            if (y > 85 && bank < 0) {
                river[static_cast<size_t>(y * 128 + x)] = 1;
                const auto up = L.sky(std::clamp(1.0f - (y - 84) / 44.0f, 0.1f, 1.0f));
                const Rgb ice = p.snowy({0.62f, 0.74f, 0.84f}, 0.6f);
                bg.set(x, y, mix(scale(mix({up.r, up.g, up.b}, {0.10f, 0.22f, 0.30f}, 0.25f), 0.92f), p.lit(ice), 0.6f * L.snow_cover));
                continue;
            }
            if (y > 85 && bank < 1.2f)
                c = {0.70f, 0.62f, 0.46f};
            p.dot(x, y, scale(p.snowy(c, 0.92f), y == y0 ? f * 1.2f : f));
        }

    // Copses, and a village at the bridge.
    p.depth = 0.40f;
    for (uint32_t i = 0; i < 46; ++i) {
        const float x = 128 * hash01(i + 40), y = 86 + 18 * hash01(i + 140) * hash01(i + 240);
        if (std::fabs(x - river_x(y)) < river_half(y) + 3 || (x > 14 && x < 46 && y > 86))
            continue;
        const float size = 1.6f + (y - 84) * 0.13f;
        if (i % 4 == 0)
            p.conifer(x, y, size * 3.2f, i, {0.13f, 0.29f, 0.20f});
        else
            p.foliage(x, y - size, size * 1.3f, size, p.leaves({0.25f, 0.42f, 0.18f}), i, 1.0f - 0.7f * L.winter);
    }
    auto house = [&](int x, int base, int w, Rgb wall, Rgb tiles) {
        p.wall(x, base - 4, x + w, base, wall, Texture::Plaster, static_cast<uint32_t>(x));
        for (int j = 0; j < 3; ++j)
            for (int i = x - 1 + j; i <= x + w + 1 - j; ++i)
                p.dot(i, base - 5 - j, p.snowy(scale(tiles, j == 2 ? 1.35f : 0.85f + 0.25f * grain(i, j)), 0.95f));
        for (int i = x + 1; i < x + w; i += 3) {
            p.dot(i, base - 2, {0.16f, 0.18f, 0.24f});
            p.lamp(i, base - 2, {1.0f, 0.72f, 0.36f}, lamp);
        }
    };
    house(16, 94, 6, {0.84f, 0.76f, 0.62f}, {0.62f, 0.28f, 0.20f});
    house(36, 95, 7, {0.78f, 0.62f, 0.48f}, {0.52f, 0.26f, 0.20f});
    p.wall(25, 84, 28, 96, {0.80f, 0.76f, 0.70f}, Texture::Stone, 8);
    for (int j = 0; j < 6; ++j) p.box(25 + j / 3, 83 - j, 28 - j / 3, 83 - j, p.snowy({0.34f, 0.40f, 0.48f}, 0.5f));
    p.lamp(26, 87, {1.0f, 0.80f, 0.46f}, lamp);
    house(29, 97, 6, {0.82f, 0.78f, 0.72f}, {0.58f, 0.30f, 0.22f});
    house(19, 99, 8, {0.74f, 0.66f, 0.58f}, {0.50f, 0.26f, 0.20f});
    p.mist(82, 104, 0.12f + 0.28f * L.fog + 0.14f * L.twilight, 6);

    // The launch meadow in front, with trees at the edge and visitors.
    p.depth = 0.0f;
    p.meadow([](float x) { return launch_top(x); }, {0.40f, 0.56f, 0.22f}, {0.22f, 0.42f, 0.14f}, 12, 0.10f);
    p.tree(6, 119, 40, 5);
    p.foliage(0, 119, 8, 4, p.leaves({0.24f, 0.42f, 0.17f}), 31, 1.0f - 0.7f * L.winter);
    p.tree(121, 122, 31, 8);
    if (L.snow_cover < 0.3f)
        for (uint32_t i = 0; i < 70; ++i) {
            static constexpr Rgb blooms[] = {{0.96f, 0.34f, 0.26f}, {0.98f, 0.84f, 0.34f}, {0.94f, 0.92f, 0.96f}, {0.62f, 0.46f, 0.90f}};
            const float x = 128 * hash01(i + 900), y = launch_top(x) + 3 + 12 * hash01(i + 800);
            p.dot(static_cast<int>(x), static_cast<int>(y), blooms[i % 4], (0.35f + 0.6f * std::max(L.spring, 0.5f)) * (1.0f - L.winter));
        }
    // Striped festival tents with a lantern inside, bunting between them.
    auto tent = [&](int cx, Rgb stripe) {
        const int foot = static_cast<int>(launch_top(static_cast<float>(cx))) + 5, eave = foot - 6;
        for (int y = eave - 6; y <= foot; ++y) {
            const int half = y < eave ? static_cast<int>(1.0f + 7.0f * std::pow((y - eave + 6) / 6.0f, 1.4f)) : 7;
            for (int x = cx - half; x <= cx + half; ++x) {
                const float u = static_cast<float>(x - cx) / 8.0f;
                Rgb c = static_cast<int>(std::floor((x - cx) / (half * 0.30f + 0.2f) + 20.5f)) % 2 ? stripe : Rgb{0.96f, 0.92f, 0.84f};
                const bool door = y >= eave && std::abs(x - cx) < 2;
                p.dot(x, y,
                      door ? Rgb{0.24f, 0.17f, 0.14f}
                           : scale(p.snowy(c, y < eave ? 0.7f : 0.0f), (y == eave ? 0.72f : 1.0f) + 0.22f * u * p.side));
                p.lamp(x, y, door ? Rgb{1.0f, 0.78f, 0.42f} : tinted(c, {0.95f, 0.62f, 0.34f}), lamp * (door ? 1.0f : 0.55f));
            }
        }
        p.box(cx, eave - 9, cx, eave - 7, {0.40f, 0.30f, 0.24f});
        p.box(cx + 1, eave - 9, cx + 2, eave - 8, stripe);
        p.shine(static_cast<float>(cx), foot + 2.0f, 15, 5, {1.0f, 0.66f, 0.34f}, 0.8f * lamp);
        return eave - 6;
    };
    const int left = tent(24, {0.86f, 0.28f, 0.24f}), right = tent(47, {0.22f, 0.48f, 0.72f});
    for (int x = 25; x < 47; ++x) {
        const float u = (x - 24) / 23.0f, y = left + (right - left) * u + 7.0f * u * (1 - u) * 1.6f;
        static constexpr Rgb flags[] = {{0.94f, 0.36f, 0.28f}, {0.98f, 0.80f, 0.30f}, {0.32f, 0.62f, 0.84f}};
        p.dot(x, static_cast<int>(y), {0.44f, 0.38f, 0.34f});
        if (x % 3 == 0) {
            p.dot(x, static_cast<int>(y) + 1, flags[(x / 3) % 3]);
            p.lamp(x, static_cast<int>(y) + 1, {1.0f, 0.80f, 0.45f}, lamp * 0.8f);
        }
    }
    for (int i = 0; i < 11; ++i) {
        static constexpr Rgb coats[] = {{0.82f, 0.30f, 0.26f}, {0.26f, 0.46f, 0.70f}, {0.92f, 0.74f, 0.34f}, {0.40f, 0.62f, 0.44f}};
        const int x = 34 + i * 7 + static_cast<int>(5 * hash01(i + 77u)),
                  y = static_cast<int>(launch_top(static_cast<float>(x)) + 4 + 7 * hash01(i + 60u));
        if (x > 101)
            break;
        const int tall = hash01(i + 20u) > 0.75f ? 2 : 3;
        p.box(x, y - 1, x, y, {0.24f, 0.24f, 0.32f});
        p.box(x, y - 1 - tall, x + (tall > 2 ? 1 : 0), y - 2, coats[i % 4]);
        p.dot(x, y - 2 - tall, {0.86f, 0.64f, 0.50f});
        p.dot(x + (p.side < 0 ? 2 : -1), y + 1, {0.05f, 0.08f, 0.06f}, 0.35f);
    }

    sky_.assign(128 * 128, 0);
    water_.assign(128 * 128, 0);
    const std::vector<uint8_t>& w = river;
    for (int y = 0; y < 128; ++y)
        for (int x = 0; x < 128; ++x) {
            const size_t i = static_cast<size_t>(y * 128 + x);
            sky_[i] = y < 100 && unchanged(bg, skyStage, i);
            water_[i] = w[i] && y < launch_top(x + 0.5f) - 1;
        }
    backdrop_ = std::move(bg.px);
}

// One balloon with the widest part of its envelope at (x, y).
void BalloonFestivalScene::draw_balloon(float x, float y, float r, int design, float depth, float turn, float burner)
{
    struct Design {
        Rgb a, b, c;
        int kind;  // 0 gores, 1 bands, 2 zigzag, 3 swirl
    };
    static constexpr Design designs[] = {
        {{0.92f, 0.24f, 0.20f}, {0.98f, 0.80f, 0.26f}, {0.98f, 0.94f, 0.86f}, 0},
        {{0.20f, 0.46f, 0.82f}, {0.96f, 0.94f, 0.90f}, {0.96f, 0.54f, 0.20f}, 1},
        {{0.16f, 0.56f, 0.58f}, {0.98f, 0.76f, 0.30f}, {0.94f, 0.36f, 0.30f}, 2},
        {{0.62f, 0.30f, 0.72f}, {0.98f, 0.66f, 0.74f}, {0.98f, 0.92f, 0.80f}, 0},
        {{0.96f, 0.52f, 0.18f}, {0.98f, 0.88f, 0.50f}, {0.44f, 0.24f, 0.52f}, 3},
        {{0.90f, 0.26f, 0.24f}, {0.99f, 0.70f, 0.22f}, {0.18f, 0.36f, 0.66f}, 2},
    };
    const Design& d = designs[design % 6];
    const auto& L = env();
    Painter p(cv_, L);
    p.depth = depth;
    p.fill = scale({0.16f, 0.17f, 0.24f}, L.night);
    const float dark = p.lamps(), glow = dark * burner, mouth = 1.36f;
    const int gores = r > 12 ? 12 : r > 6 ? 8 : 6;
    for (int py = static_cast<int>(y - r); py <= static_cast<int>(y + mouth * r); ++py) {
        const float v = (py + 0.5f - y) / r;
        if (v < -1.0f || v > mouth)
            continue;
        // A round crown that narrows to the mouth.
        const float half =
            r * (v < 0.30f ? std::sqrt(std::max(0.0f, 1.0f - v * v)) : 0.954f - (v - 0.30f) * 0.315f - 0.36f * (v - 0.30f) * (v - 0.30f));
        for (int px = static_cast<int>(x - half - 1); px <= static_cast<int>(x + half + 1); ++px) {
            const float edge = half + 0.5f - std::fabs(px + 0.5f - x);
            if (edge <= 0.0f)
                continue;
            const float u = std::clamp((px + 0.5f - x) / half, -1.0f, 1.0f), a = std::asin(u) / kPi + 0.5f;  // 0..1 across the visible half
            const float g = a * gores * 0.5f + turn, seam = std::fabs(fract(g) - 0.5f) * 2.0f;
            const int gore = static_cast<int>(std::floor(g)) & 1;
            Rgb c = gore ? d.a : d.b;
            if (d.kind == 1)
                c = std::fabs(v + 0.05f) < 0.20f ? (gore ? d.c : d.b) : std::fabs(v + 0.05f) < 0.29f ? d.b : d.a;
            else if (d.kind == 2) {
                const float z = v + 0.18f * (seam - 0.5f);
                c = z < -0.42f ? d.a : z < -0.20f ? d.b : z < 0.06f ? d.c : z < 0.28f ? d.b : d.a;
            }
            else if (d.kind == 3)
                c = static_cast<int>(std::floor(g + v * 1.6f + 20.0f)) & 1
                        ? d.a
                        : (static_cast<int>(std::floor(g + v * 1.6f + 20.0f)) & 2 ? d.b : d.c);
            if (v < -0.90f || v > mouth - 0.12f)
                c = d.c;
            const float round = std::sqrt(std::max(0.0f, 1.0f - u * u));
            float f = 0.62f + 0.30f * round - 0.22f * v + 0.30f * p.side * u;
            if (r > 6)
                f *= 0.86f + 0.16f * std::min(1.0f, (1.0f - seam) * 5.0f);  // stitched seams
            f += 0.40f * p.sun() * std::exp(-((u - 0.42f * p.side) * (u - 0.42f * p.side) + (v + 0.42f) * (v + 0.42f)) * 9.0f);
            Rgb out = p.lit(scale(p.snowy(c, 0.55f * std::max(0.0f, -v - 0.45f)), f));
            const float inside = glow * (0.42f + 0.80f * std::exp(-(mouth - v) * 1.1f)) * (0.55f + 0.45f * round);
            const Rgb fire = tinted(c, {1.35f, 0.92f, 0.52f});
            out = {out.r + fire.r * inside, out.g + fire.g * inside, out.b + fire.b * inside};
            cv_.blend(px, py, out, std::min(1.0f, edge));
        }
    }
    // Burner flame, ropes and the wicker basket with its passengers.
    const float my = y + mouth * r, bw = std::max(0.8f, r * 0.19f), by = my + r * 0.34f, bh = std::max(1.2f, r * 0.24f);
    if (r > 6) {
        const Rgb rope = p.lit({0.44f, 0.36f, 0.30f});
        cv_.capsule(x - r * 0.24f, my, 0.25f, x - bw, by, 0.25f, rope, 0.8f);
        cv_.capsule(x + r * 0.24f, my, 0.25f, x + bw, by, 0.25f, rope, 0.8f);
        if (burner > 0.55f)
            cv_.capsule(x, by - r * 0.10f, r * 0.05f, x, my - r * 0.22f * burner, r * 0.02f, {1.0f, 0.86f, 0.48f}, std::min(1.0f, burner));
        for (int i = 0; i < (r > 12 ? 3 : 2); ++i) {
            const float q = x + (i - (r > 12 ? 1.0f : 0.5f)) * bw * 0.75f;
            cv_.ellipse(q, by - r * 0.03f, r * 0.05f + 0.25f, r * 0.055f + 0.3f, 0, p.lit({0.90f, 0.66f, 0.52f}));
        }
    }
    for (int j = 0; j < static_cast<int>(std::ceil(bh)); ++j)
        for (int i = static_cast<int>(std::floor(x - bw)); i <= static_cast<int>(x + bw); ++i) {
            Rgb c = scale(p.lit({0.66f, 0.42f, 0.22f}), j == 0 ? 1.35f : (i + j) % 2 ? 0.80f : 1.02f);
            c = mix(c, {0.95f, 0.58f, 0.28f}, 0.35f * glow * (j == 0 ? 1.0f : 0.4f));
            cv_.set(i, static_cast<int>(by) + j, c);
        }
    if (glow > 0.05f)
        cv_.glow(x, y + r * 0.5f, r * 2.1f, {1.0f, 0.58f, 0.26f}, 0.10f * glow);
}

bool BalloonFestivalScene::render(rgb_matrix::FrameCanvas* canvas)
{
    float dt = 0.0f;
    begin_frame(dt);
    const float raw = std::clamp(static_cast<float>(frame_context().delta_seconds), 0.0f, 0.1f);
    const auto& L = env();
    if (environment_changed(backdropKey_) || backdrop_.empty())
        build_backdrop();
    cv_.px = backdrop_;
    paint_clouds_behind(cv_, backdrop_, sky_, L, t_, Horizon, 6, 46, 11);

    // The river glitters and carries the light of the balloons.
    const MaskedLight river(cv_, water_);
    for (uint32_t i = 0; i < 26; ++i) {
        const float cycle = t_ * (0.35f + 0.3f * hash01(i)) + hash01(i + 50),
                    y = 87 + 24 * hash01(i + 90 + 31 * static_cast<uint32_t>(cycle));
        river.streak(river_x(y) + (hash01(i + 130) - 0.5f) * 2 * river_half(y), y, 1.0f + 2.5f * river_half(y) / 9,
                     subject({0.9f, 0.95f, 1.0f}), 0.32f * std::sin(fract(cycle) * kPi));
    }

    // Balloons cross on their own height and pace; each one's burner roars
    // now and then and lifts it a little.
    for (size_t i = 0; i < std::size(Balloons); ++i) {
        const auto& b = Balloons[i];
        // Fog lies over the valley and the far balloons, not over the near ones.
        if (b.depth < 0.5f && Balloons[i - 1].depth >= 0.5f)
            Environment::paint_fog(surface(), L, t_, 56, 118, -0.45f * L.fog);
        const float span = 128 + 5 * b.r, seed = static_cast<float>(i) * 2.39f;
        const float x = std::fmod(b.x + t_ * b.speed * (1.0f + 0.7f * L.wind) + 2.5f * b.r, span) - 2.5f * b.r;
        const float beat = fract(t_ * 0.085f + hash01(static_cast<uint32_t>(i) + 3) + 0.12f * std::sin(t_ * 0.05f + seed));
        const float roar = smoothstep(0.0f, 0.03f, beat) * smoothstep(0.30f, 0.20f, beat);
        const float burner = 0.42f + roar * (0.55f + 0.08f * std::sin(t_ * 23.0f + seed));
        const float y = b.y + b.r * 0.16f * std::sin(t_ * 0.21f + seed) + 0.6f * std::sin(t_ * 0.5f + seed);
        draw_balloon(x, y, b.r, b.design, b.depth, t_ * 0.02f + seed, burner);
    }
    // One is held on the ground by the crew, ready to go.
    draw_balloon(88 + 0.6f * std::sin(t_ * 0.4f), 91 - 0.5f * std::sin(t_ * 0.31f), 10.5f, 1, 0.03f, 0.3f,
                 0.5f + 0.45f * std::max(0.0f, std::sin(t_ * 0.9f)));

    drift_.update(raw, L, 128, 128, [](float) { return 120.0f; }, 0.7f);
    drift_.draw(surface(), L);
    paint_weather(raw, Horizon);
    present(canvas);
    wait_until_next_frame();
    return true;
}

Scenes::SceneDescriptor BalloonFestivalScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "balloons";
    d.tags = {"scenery", "landscape", "calm", "fits:dawn", "fits:day", "fits:dusk", "fits:clear"};
    d.intensity = 0.18f;
    d.motion = 0.16f;
    d.music_affinity = 0.05f;
    d.performance_cost = 0.3f;
    environment_->add_variants(d);
    return d;
}

}  // namespace Hobbies
