#include "KoiPondScene.h"

#include "Backdrop.h"

namespace Hobbies {
namespace {

// The pond in the 128x128 art space: seen from above at a slant, so stones,
// the lantern and the maple show their fronts while the koi show their backs.
constexpr float CX = 64.0f, CY = 81.0f, HalfW = 60.0f, HalfH = 47.0f;
constexpr Point Lantern{109.0f, 41.0f};  // foot of the stone lantern
constexpr Point Flame{109.0f, 25.5f};    // its light box
constexpr int FallX0 = 73, FallX1 = 81;  // the little waterfall, inclusive columns
constexpr int FallTop = 13, FallFoot = 37;
constexpr float SpineGap = 1.45f;
constexpr std::array<float, 9> BodyRadius{1.35f, 1.95f, 2.25f, 2.25f, 2.0f, 1.6f, 1.15f, 0.75f, 0.45f};

// Koi markings: `along` runs 0 (nose) .. 8 (tail), `across` -1 .. 1.
Rgb koi_color(int pattern, uint32_t id, float along, float across)
{
    const Rgb white{0.98f, 0.95f, 0.90f}, red{0.95f, 0.20f, 0.08f}, black{0.09f, 0.09f, 0.13f};
    const float n = soft_noise(along * 0.62f + id * 9.0f, across * 0.8f + id * 5.0f, 71u + id);
    const float m = soft_noise(along * 0.9f + id * 3.0f, across * 1.1f + 20.0f, 97u + id);
    switch (pattern) {
        case 0:
            return std::sin(along * 1.75f + 0.5f) + 1.6f * (n - 0.5f) > 0.0f && along < 7.2f ? red : white;  // kohaku
        case 1:
            return mix({1.0f, 0.46f, 0.06f}, {1.0f, 0.70f, 0.24f}, std::fabs(across) * 0.8f);  // orange ogon
        case 2:
            return m > 0.60f ? black : n > 0.50f ? red : white;  // showa
        case 3:
            return mix({1.0f, 0.78f, 0.20f}, {1.0f, 0.93f, 0.58f}, std::fabs(across) * 0.7f);  // yamabuki
        case 4: {  // asagi: a netted blue back over orange flanks
            if (std::fabs(across) > 0.62f)
                return {0.95f, 0.42f, 0.16f};
            const bool net = (static_cast<int>(along * 2.2f) + static_cast<int>((across + 2.0f) * 2.5f)) % 2 == 0;
            return along < 1.3f ? Rgb{0.80f, 0.86f, 0.92f} : net ? Rgb{0.36f, 0.50f, 0.68f} : Rgb{0.60f, 0.72f, 0.84f};
        }
        default: {  // tancho: white with one red disc on the head
            const float dx = along - 1.9f, dy = across * 1.3f;
            return dx * dx + dy * dy < 1.0f ? red : white;
        }
    }
}

// A repeating pattern of soft bright ridges: two copies sliding over each
// other give the net of light on the pond floor.
constexpr int NetSize = 64;
const std::vector<float>& light_net()
{
    static const std::vector<float> net = [] {
        std::vector<float> t(NetSize * NetSize);
        const auto wrapped = [](float x, float y, int cells, uint32_t seed) {
            const int ix = static_cast<int>(x), iy = static_cast<int>(y);
            const float u = smoothstep(0, 1, x - ix), v = smoothstep(0, 1, y - iy);
            const auto at = [&](int i, int j) { return grain((ix + i) % cells, (iy + j) % cells, seed); };
            const float a = at(0, 0) + (at(1, 0) - at(0, 0)) * u, b = at(0, 1) + (at(1, 1) - at(0, 1)) * u;
            return a + (b - a) * v;
        };
        for (int y = 0; y < NetSize; ++y)
            for (int x = 0; x < NetSize; ++x) {
                const float n = 0.72f * wrapped(x / 8.0f, y / 6.4f, 8, 3u) + 0.28f * wrapped(x / 4.0f, y / 3.2f, 16, 9u);
                t[static_cast<size_t>(y * NetSize + x)] = 1.0f - std::min(1.0f, std::fabs(n - 0.5f) * 5.0f);
            }
        return t;
    }();
    return net;
}
float net_at(float x, float y)
{
    const int ix = static_cast<int>(std::floor(x)) & (NetSize - 1), iy = static_cast<int>(std::floor(y)) & (NetSize - 1);
    return light_net()[static_cast<size_t>(iy * NetSize + ix)];
}

// A rounded boulder: a lit top, a darker front, moss and lying snow.
void rock(Painter& p, float x, float y, float rx, float ry, uint32_t seed, float moss = 0.5f)
{
    const Rgb stone = mix({0.40f, 0.40f, 0.42f}, {0.54f, 0.49f, 0.43f}, hash01(seed * 3u + 1u));
    for (int py = static_cast<int>(y - ry - 1); py <= static_cast<int>(y + ry + 1); ++py)
        for (int px = static_cast<int>(x - rx - 1); px <= static_cast<int>(x + rx + 1); ++px) {
            const float u = (px + 0.5f - x) / rx, v = (py + 0.5f - y) / ry;
            const float lump = soft_noise(px * 0.42f, py * 0.5f, seed);
            const float r = u * u + v * v + (lump - 0.5f) * 0.42f;
            if (r > 1.0f)
                continue;
            float f = 0.74f - 0.46f * v + 0.22f * p.side * u + 0.55f * (lump - 0.5f) + 0.12f * (grain(px, py, seed) - 0.5f);
            if (v < -0.35f && r > 0.62f)
                f += 0.16f + 0.20f * p.sun();  // the upper edge catches the sky
            if (v > 0.5f)
                f *= 0.72f;
            Rgb c = scale(stone, std::max(0.22f, f));
            const float green = moss * smoothstep(0.42f, 0.62f, soft_noise(px * 0.3f, py * 0.35f, seed + 7)) * smoothstep(0.65f, -0.2f, v);
            c = mix(c, scale(p.grass({0.30f, 0.44f, 0.14f}), std::max(0.4f, f)), green);
            c = mix(c, {0.92f, 0.95f, 1.0f}, p.look.snow_cover * smoothstep(0.25f, -0.25f, v + (lump - 0.5f)));
            p.dot(px, py, c, std::clamp((1.0f - r) * 5.0f, 0.35f, 1.0f));
        }
}

}  // namespace

KoiPondScene::KoiPondScene()
{
    Environment::Adapt adapt;
    // The pond is seen from straight above: no fog bank, no storm sky.
    adapt.weather_allowed = {Environment::Weather::Clear,   Environment::Weather::PartlyCloudy, Environment::Weather::Overcast,
                             Environment::Weather::Drizzle, Environment::Weather::Rain,         Environment::Weather::Snow};
    use_environment({Environment::TimeOfDay::Day, Environment::Weather::Clear, Environment::Season::Summer, 45.0f, 0.35f}, adapt);
}

float KoiPondScene::inside(float x, float y) const
{
    const float dx = (x - CX) / HalfW, dy = (y - CY) / HalfH;
    const float d2 = dx * dx + dy * dy;
    // Squarer than an ellipse, so the water fills the picture.
    const float round = std::sqrt(std::sqrt(dx * dx * dx * dx + dy * dy * dy * dy + 0.9f * dx * dx * dy * dy));
    const float a = std::atan2(dy, dx);
    const float wobble = 1.0f + 0.045f * std::sin(3.0f * a + 0.6f) + 0.03f * std::sin(5.0f * a + 2.0f);
    return (1.0f - round / wobble) * (HalfH + (HalfW - HalfH) * dx * dx / std::max(0.01f, d2));
}

void KoiPondScene::initialize(int width, int height)
{
    HobbySceneBase::initialize(width, height);
    use_art_canvas();
    backdrop_.clear();
    ripples_.clear();
    floaters_.clear();
    floatClock_ = 0.0f;
    splashClock_ = 0.0f;
    seeded_ = false;
    fly_ = {};
    fly_.wait = 4.0f;

    koi_.clear();
    constexpr std::array<float, 6> sizes{2.05f, 1.75f, 1.9f, 1.45f, 1.6f, 1.3f};
    for (size_t i = 0; i < sizes.size(); ++i) {
        Koi k{};
        const float a = kTau * (i + 0.5f * rnd()) / sizes.size();
        k.heading = a + kPi * 0.5f + 0.6f * (rnd() - 0.5f);  // circling, not all facing the bank
        k.speed = 5.5f + 4.0f * rnd();
        k.turn = 0.0f;
        k.wander = rnd() * 100.0f;
        k.size = sizes[i];
        k.pattern = static_cast<int>(i);
        const Point head{CX + std::cos(a) * 32.0f, CY + 2.0f + std::sin(a) * 24.0f};
        for (size_t s = 0; s < k.spine.size(); ++s)
            k.spine[s] = {head.x - std::cos(k.heading) * SpineGap * k.size * s, head.y - std::sin(k.heading) * SpineGap * k.size * s};
        koi_.push_back(k);
    }
}

void KoiPondScene::build_backdrop()
{
    const auto& L = env();
    Canvas bg;
    bg.resize(128, 128);
    Painter p(bg, L);
    p.fill = scale({0.10f, 0.13f, 0.21f}, L.night);  // a clear summer night's skylight
    depth_.assign(128 * 128, 0.0f);
    const float freeze = std::clamp((3.0f - L.temperature) / 7.0f, 0.0f, 1.0f) * std::max(L.winter, L.snow_cover);
    const float green = std::clamp(1.0f - L.winter * 1.3f, 0.0f, 1.0f), bare = 1.0f - L.snow_cover;

    // The mossy garden floor, in soft patches with tufts.
    for (int y = 0; y < 128; ++y)
        for (int x = 0; x < 128; ++x) {
            const float patch = soft_noise(x * 0.10f, y * 0.14f, 5), fine = grain(x, y, 5);
            Rgb c = mix(p.grass({0.15f, 0.29f, 0.11f}), p.grass({0.36f, 0.48f, 0.17f}), patch * 0.8f + 0.25f * fine);
            c = scale(c, 0.82f + 0.25f * fine);
            p.dot(x, y, p.snowy(c, 0.78f + 0.22f * patch));
        }
    for (int i = 0; i < 240; ++i) {
        const int x = static_cast<int>(128 * hash01(i * 3u + 1u)), y = static_cast<int>(128 * hash01(i * 5u + 2u));
        const Rgb blade = p.grass(scale({0.42f, 0.58f, 0.20f}, 0.7f + 0.5f * hash01(i * 7u)));
        for (int j = 0; j < 2 + i % 2; ++j) p.dot(x, y - j, blade, 0.75f * bare);
        p.dot(x + 1, y, p.grass({0.10f, 0.20f, 0.08f}), 0.5f * bare);
    }

    // The water: a stony shelf along the edge that sinks into deep green-blue.
    const Rgb sky = from_env(L.sky(0.45f));
    for (int y = 0; y < 128; ++y)
        for (int x = 0; x < 128; ++x) {
            const float in = inside(x + 0.5f, y + 0.5f) + 2.2f * (soft_noise(x * 0.3f, y * 0.3f, 13) - 0.5f);
            if (in <= 0.0f)
                continue;
            const float d = std::clamp(in / 27.0f, 0.0f, 1.0f), sink = std::sqrt(d);
            depth_[static_cast<size_t>(y * 128 + x)] = std::max(0.02f, d);
            Rgb c = mix({0.26f, 0.42f, 0.34f}, {0.035f, 0.20f, 0.27f}, smoothstep(0.05f, 0.95f, sink));
            // Pebbles on the floor: each one a lit top and a dark foot.
            const int yy = y + static_cast<int>(5.0f * soft_noise(x * 0.13f, y * 0.10f, 14)), row = yy / 3,
                      stone = (x + (row % 2) * 2 + static_cast<int>(3 * grain(row, 1, 4))) / 4;
            const float kind = grain(stone, row, 17);
            const float pebble = (yy % 3 == 0 ? 1.25f : yy % 3 == 2 ? 0.70f : 1.0f) * (0.75f + 0.5f * kind);
            c = mix(c, scale(mix({0.42f, 0.44f, 0.36f}, {0.52f, 0.42f, 0.30f}, grain(stone, row, 19)), pebble), 0.62f * (1.0f - sink));
            c = scale(c, 0.82f + 0.42f * soft_noise(x * 0.07f, y * 0.10f, 23));
            // The sky lies on the far water, broken into flat patches.
            const float sheen = smoothstep(0.46f, 0.70f, soft_noise(x * 0.055f, y * 0.17f, 29));
            Rgb lit_water = mix(lit(c), sky, 0.07f + 0.20f * sheen * (1.0f - 0.5f * y / 128.0f));
            // At dawn and dusk the water holds the violet of the sky overhead
            // and burning patches of its horizon.
            lit_water =
                mix(lit_water, L.morning ? Rgb{0.36f, 0.36f, 0.58f} : Rgb{0.20f, 0.17f, 0.42f}, 0.55f * L.twilight * (0.4f + 0.6f * sink));
            lit_water = mix(lit_water, L.morning ? Rgb{0.95f, 0.66f, 0.62f} : Rgb{0.96f, 0.46f, 0.24f},
                            0.62f * L.twilight * sheen * (1.0f - 0.6f * L.overcast) * (1.1f - y / 128.0f));
            if (in < 2.4f)
                lit_water = scale(lit_water, 0.50f + 0.20f * in);  // the bank's shadow
            bg.set(x, y, lit_water);
        }

    const std::vector<float> water = bg.px;

    // Azaleas along the back, blossoming in spring.
    struct Bush {
        float x, y, rx, ry, tone;
    };
    for (const auto& [x, y, rx, ry, tone] : {Bush{52, 5, 14, 9, 0.75f}, Bush{94, 3, 13, 9, 0.7f}, Bush{122, 7, 12, 11, 0.8f},
                                             Bush{58, 15, 9, 6, 1.0f}, Bush{121, 20, 9, 7, 1.05f}, Bush{95, 13, 8, 6, 1.0f}}) {
        const auto seed = static_cast<uint32_t>(x * 3 + y);
        p.foliage(x, y, rx, ry, scale(p.leaves({0.20f, 0.40f, 0.17f}, 0.45f), tone), seed, 1.0f - 0.25f * L.winter);
        const float bloom = std::min(1.0f, L.spring + 0.35f * L.summer) * bare;
        for (int i = 0; i < 26; ++i) {
            const float a = kTau * hash01(seed * 7u + i), r = std::sqrt(hash01(seed * 11u + i)) * 0.95f;
            const int fx = static_cast<int>(x + std::cos(a) * r * rx), fy = static_cast<int>(y + std::sin(a) * r * ry);
            p.dot(fx, fy, {0.98f, 0.42f, 0.62f}, bloom);
            p.dot(fx + 1, fy, {1.0f, 0.72f, 0.82f}, bloom * 0.8f);
        }
    }

    // The bank's stones. Far ones first; the near ones are added on top of
    // the fish below, with everything else that stands in front of the water.
    // The waterfall runs down between the two tallest.
    p.box(FallX0 - 1, FallTop - 2, FallX1 + 1, FallFoot - 1, {0.13f, 0.17f, 0.18f});
    for (const auto& [x, y, rx, ry] : {std::array<float, 4>{67, 13, 7, 7},
                                       {87, 14, 7, 8},
                                       {77, 8, 7, 4},
                                       {66, 25, 7, 8},
                                       {88, 27, 7, 8},
                                       {69, 34, 5, 5},
                                       {85, 36, 5, 5}})
        rock(p, x, y, rx, ry, static_cast<uint32_t>(x * 5 + y), 0.8f);
    for (int s = 0; s < 34; ++s) {
        const float a = kPi * 1.02f + kPi * 0.98f * s / 33.0f;  // over the far half
        const float dx = std::cos(a), dy = std::sin(a);
        float reach = 30.0f;
        while (reach < 75.0f && inside(CX + dx * reach, CY + dy * reach) > -1.0f) reach += 0.5f;
        const float x = CX + dx * reach, y = CY + dy * reach, h = hash01(s * 13u + 5u);
        if (x > 63 && x < 91 && y < 45)
            continue;
        rock(p, x, y, 2.6f + 3.4f * h, 2.2f + 2.5f * h, static_cast<uint32_t>(s * 7 + 300), 0.6f);
    }

    // A stone lantern on the far bank, looking out over the water.
    {
        const int x = static_cast<int>(Lantern.x), y = static_cast<int>(Lantern.y);
        const Rgb stone{0.56f, 0.54f, 0.50f};
        const auto slab = [&](int half, int y0, int y1, float tone) {
            for (int py = y0; py <= y1; ++py)
                for (int px = x - half; px <= x + half; ++px) {
                    const float u = (px - x) / (half + 0.5f);
                    const float f = tone * (0.86f + 0.28f * grain(px, py, 41)) * (1.0f + 0.26f * p.side * u) *
                                    (py == y0   ? 1.25f
                                     : py == y1 ? 0.75f
                                                : 1.0f);
                    p.dot(px, py, p.snowy(scale(stone, f), py == y0 && py < y - 10 ? 0.6f : 0.0f));
                }
        };
        bg.ellipse(Lantern.x + 0.5f, Lantern.y + 0.5f, 8.5f, 2.2f, 0, {0.02f, 0.04f, 0.03f}, 0.45f);
        slab(6, y - 2, y, 0.85f);
        slab(4, y - 4, y - 3, 1.0f);
        slab(2, y - 11, y - 5, 0.9f);
        slab(5, y - 13, y - 12, 1.05f);
        slab(4, y - 18, y - 14, 0.85f);
        slab(7, y - 20, y - 19, 0.80f);  // the roof, flaring to its eaves
        slab(5, y - 22, y - 21, 1.0f);
        slab(3, y - 24, y - 23, 1.1f);
        slab(1, y - 27, y - 25, 1.1f);
        p.dot(x - 8, y - 21, scale(stone, 1.1f));
        p.dot(x + 8, y - 21, scale(stone, 1.1f));
        p.snow_ledge(x - 6, x + 6, y - 21);
        for (int py = y - 17; py <= y - 15; ++py)
            for (int px = x - 2; px <= x + 2; ++px) {
                if (px == x)
                    continue;
                p.dot(px, py, {0.10f, 0.09f, 0.09f});
                p.lamp(px, py, {1.0f, 0.78f, 0.40f}, p.lamps());
            }
    }

    // Stones and the lantern's foot that stand in the water are no water.
    for (size_t i = 0; i < depth_.size(); ++i)
        if (!unchanged(bg, water, i))
            depth_[i] = 0.0f;

    // The far bank stands on its head in the still water below it.
    {
        const std::vector<float> above = bg.px;
        for (int x = 0; x < 128; ++x) {
            int shore = 20;
            while (shore < 90 && depth_[static_cast<size_t>(shore * 128 + x)] <= 0.0f) ++shore;
            for (int k = 0; k < 24 && shore + k < 128; ++k) {
                const int from = std::max(0, shore - 1 - k),
                          sway = static_cast<int>(std::lround(1.3f * (grain(0, shore + k, 77) - 0.5f) * 2.0f));
                const size_t i = static_cast<size_t>((shore + k) * 128 + x);
                if (depth_[i] <= 0.0f)
                    continue;
                const float* c = &above[static_cast<size_t>((from * 128 + std::clamp(x + sway, 0, 127)) * 3)];
                bg.blend(x, shore + k, scale({c[0], c[1], c[2]}, 0.75f), 0.42f * (1.0f - k / 24.0f) * (k % 5 == 3 ? 0.4f : 1.0f));
            }
        }
    }

    // Everything the koi swim under: lily pads, the near bank, the maple.
    const std::vector<float> below = bg.px;
    const float pads = std::clamp(1.0f - L.winter * 1.3f, 0.0f, 1.0f);
    struct Pad {
        float x, y, r, angle;
        bool flower;
    };
    constexpr std::array<Pad, 9> spots{{{26, 66, 7.5f, 0.6f, true},
                                        {37, 60, 5.0f, 2.4f, false},
                                        {17, 77, 5.0f, 5.2f, false},
                                        {103, 88, 8.0f, 3.6f, true},
                                        {113, 78, 5.5f, 1.2f, false},
                                        {92, 98, 5.0f, 5.6f, false},
                                        {112, 99, 4.5f, 0.2f, false},
                                        {44, 110, 6.5f, 4.4f, true},
                                        {56, 116, 4.5f, 1.8f, false}}};
    if (pads > 0.02f) {
        for (const auto& l : spots) bg.ellipse(l.x + 1.2f, l.y + 2.0f, l.r, l.r * 0.78f, 0, {0.01f, 0.05f, 0.07f}, 0.42f * pads);
        for (size_t n = 0; n < spots.size(); ++n) {
            const auto& l = spots[n];
            const Rgb leaf = p.leaves(mix({0.20f, 0.46f, 0.18f}, {0.36f, 0.56f, 0.20f}, hash01(static_cast<uint32_t>(n) * 7u)), 0.35f);
            for (int y = static_cast<int>(l.y - l.r); y <= static_cast<int>(l.y + l.r); ++y)
                for (int x = static_cast<int>(l.x - l.r - 1); x <= static_cast<int>(l.x + l.r + 1); ++x) {
                    const float dx = x + 0.5f - l.x, dy = (y + 0.5f - l.y) / 0.78f, d = std::sqrt(dx * dx + dy * dy);
                    if (d > l.r)
                        continue;
                    const float a = std::remainder(std::atan2(dy, dx) - l.angle, kTau);
                    if (std::fabs(a) < 0.30f && d > 0.15f * l.r)
                        continue;  // the notch
                    float f = 0.84f + 0.18f * p.side * dx / l.r - 0.16f * dy / l.r + 0.16f * (grain(x, y, 51) - 0.5f);
                    f *= std::fabs(std::remainder(a, kTau / 9.0f)) * d < 0.55f && d > 1.0f ? 1.24f : 1.0f;  // veins
                    if (d > l.r - 1.1f)
                        f *= dy < 0 ? 1.30f : 0.72f;  // a turned-up rim
                    p.dot(x, y, scale(leaf, f), pads);
                }
        }
        const float bloom = std::clamp((L.summer - 0.2f) * 1.6f + 0.3f * L.spring, 0.0f, 1.0f);
        if (bloom > 0.05f)
            for (const auto& l : spots) {
                if (!l.flower)
                    continue;
                const float x = l.x - 0.5f, y = l.y - 1.5f;
                bg.ellipse(x + 0.6f, y + 2.0f, 4.2f, 1.6f, 0, {0.03f, 0.10f, 0.06f}, 0.45f * bloom);
                // Back petals, then a cup of paler ones round a golden heart.
                for (int i = 0; i < 7; ++i) {
                    const float a = kPi * (1.0f + i / 6.0f);
                    bg.ellipse(x + std::cos(a) * 2.8f, y + std::sin(a) * 2.2f, 1.9f, 0.95f, a,
                               p.lit(scale({0.96f, 0.46f, 0.66f}, 0.82f + 0.05f * i)), bloom);
                }
                for (int i = 0; i < 5; ++i) {
                    const float a = kPi * (0.02f + 0.24f * i);
                    bg.ellipse(x + std::cos(a) * 2.1f, y + std::sin(a) * 1.1f, 1.8f, 0.9f, a, p.lit({1.0f, 0.78f, 0.87f}), bloom);
                }
                bg.ellipse(x, y - 0.4f, 1.3f, 0.9f, 0, p.lit({1.0f, 0.86f, 0.34f}), bloom);
            }
    }

    // Ice shelves reach in from the rim, leaving open water for the koi.
    std::vector<float> thin(128 * 128, 1.0f);
    if (freeze > 0.02f)
        for (int y = 0; y < 128; ++y)
            for (int x = 0; x < 128; ++x) {
                const size_t i = static_cast<size_t>(y * 128 + x);
                if (depth_[i] <= 0.0f)
                    continue;
                const float shelf = freeze * (3.0f + 15.0f * soft_noise(x * 0.06f, y * 0.08f, 61)), in = inside(x + 0.5f, y + 0.5f);
                const float a = std::clamp((shelf - in) / 1.6f, 0.0f, 1.0f);
                if (a <= 0.0f)
                    continue;
                const bool crack = std::fabs(soft_noise(x * 0.14f, y * 0.18f, 63) - 0.5f) < 0.018f;
                const float f = 0.80f + 0.22f * soft_noise(x * 0.2f, y * 0.35f, 67) + (shelf - in < 1.8f ? 0.14f : 0.0f);
                p.dot(x, y, crack ? Rgb{0.42f, 0.56f, 0.66f} : scale({0.70f, 0.82f, 0.90f}, f));
                thin[i] = 0.80f * a;
            }

    // The near bank: a rim of boulders, with irises growing between them.
    for (int s = 0; s < 21; ++s) {
        const float a = kPi * 0.02f + kPi * 0.96f * s / 20.0f, dx = std::cos(a), dy = std::sin(a);
        float reach = 25.0f;
        while (reach < 80.0f && inside(CX + dx * reach, CY + dy * reach) > -1.5f) reach += 0.5f;
        const float h = hash01(s * 19u + 2u);
        rock(p, CX + dx * reach, CY + dy * reach + 0.5f, 3.4f + 3.8f * h, 2.8f + 2.8f * h, static_cast<uint32_t>(s * 11 + 500), 0.7f);
    }
    const auto iris = [&](float x, float y, float height, uint32_t seed) {
        const float tall = height * (0.45f + 0.55f * green);
        for (int i = 0; i < 9; ++i) {
            const float lean = (i - 4) * 0.13f + 0.12f * (hash01(seed + i) - 0.5f), len = tall * (0.65f + 0.4f * hash01(seed * 3u + i));
            const float mx = x + (i - 4) * 0.8f + lean * len * 0.45f, my = y - len * 0.6f;
            const float tone = 0.62f + 0.09f * (p.side * (i - 4) + 4);
            const Rgb blade = p.snowy(scale(p.leaves({0.26f, 0.50f, 0.22f}, 0.7f), tone), 0.25f);
            bg.capsule(x + (i - 4) * 0.8f, y, 0.75f, mx, my, 0.65f, p.lit(blade));
            bg.capsule(mx, my, 0.65f, mx + lean * len * 0.8f, y - len, 0.2f, p.lit(scale(blade, 1.25f)));
        }
        const float bloom = std::min(1.0f, L.spring * 0.7f + L.summer) * bare;
        for (int i = 0; i < 3; ++i) {
            const float fx = x + (i - 1) * 4.6f, fy = y - tall * (0.92f + 0.14f * hash01(seed * 5u + i));
            bg.capsule(x + (i - 1), y - 4, 0.4f, fx, fy, 0.35f, p.lit({0.28f, 0.48f, 0.20f}), bloom);
            bg.ellipse(fx, fy, 1.9f, 1.1f, 0, p.lit({0.40f, 0.26f, 0.86f}), bloom);
            bg.ellipse(fx, fy - 1.2f, 0.9f, 1.3f, 0, p.lit({0.62f, 0.48f, 0.98f}), bloom);
            p.dot(static_cast<int>(fx), static_cast<int>(fy), {1.0f, 0.86f, 0.35f}, bloom);
        }
    };
    iris(8, 122, 25, 81);
    iris(20, 130, 20, 83);
    iris(120, 125, 27, 85);
    iris(107, 131, 17, 87);

    // The maple leans in from the top left; a cherry in spring.
    {
        const Rgb bark{0.26f, 0.18f, 0.15f};
        p.bough(-6, 30, 0.42f, 24, 3.0f, bark, 91, 3);
        p.bough(-5, 44, 0.05f, 15, 1.9f, bark, 95, 2);
        p.bough(-4, 14, 0.18f, 27, 2.1f, bark, 97, 3);
        const float cover = 1.0f - std::clamp(L.winter * 1.08f, 0.0f, 1.0f);
        Rgb crown = p.leaves({0.30f, 0.50f, 0.18f});
        crown = mix(crown, {0.84f, 0.24f, 0.09f}, 0.80f * L.autumn);
        crown = mix(crown, {0.96f, 0.62f, 0.74f}, 0.82f * L.spring);
        struct Mass {
            float x, y, rx, ry, tone;
        };
        for (const auto& [x, y, rx, ry, tone] : {Mass{6, 6, 21, 13, 0.62f},
                                                 {30, 4, 15, 8, 0.72f},
                                                 {4, 24, 14, 10, 0.72f},
                                                 {24, 16, 13, 7, 0.92f},
                                                 {42, 10, 8, 5, 1.0f},
                                                 {6, 41, 10, 6, 0.9f},
                                                 {27, 29, 9, 5, 1.05f},
                                                 {16, 35, 7, 4, 1.10f},
                                                 {39, 21, 6, 3.5f, 1.12f},
                                                 {5, 54, 6, 4, 1.05f}})
            p.foliage(x, y, rx, ry, scale(crown, tone), static_cast<uint32_t>(x * 7 + y * 3 + 400), cover, 1.3f);
    }

    cover_.clear();
    for (size_t i = 0; i < 128 * 128; ++i)
        if (!unchanged(bg, below, i))
            cover_.push_back({static_cast<int>(i), {bg.px[i * 3], bg.px[i * 3 + 1], bg.px[i * 3 + 2]}, depth_[i] > 0.0f ? thin[i] : 1.0f});
    backdrop_ = below;
}

void KoiPondScene::update_koi(float dt)
{
    const auto& L = env();
    const float chill = 1.0f - 0.55f * std::clamp((6.0f - L.temperature) / 10.0f, 0.0f, 1.0f);
    for (size_t n = 0; n < koi_.size(); ++n) {
        auto& k = koi_[n];
        k.wander += dt * 0.35f;
        // Gentle wandering, plus a firm turn back towards open water near the edge.
        float steer = 0.6f * std::sin(k.wander * 1.7f + n) + 0.4f * std::sin(k.wander * 0.63f + n * 2.3f);
        const Point ahead{k.spine[0].x + std::cos(k.heading) * 13.0f, k.spine[0].y + std::sin(k.heading) * 13.0f};
        // Keep clear of the other fish: look at their whole body, not only the
        // head, and ease away early, harder the closer they are.
        for (size_t m = 0; m < koi_.size(); ++m) {
            if (m == n)
                continue;
            for (size_t s : {0u, 3u, 6u}) {
                const float dx = koi_[m].spine[s].x - ahead.x, dy = koi_[m].spine[s].y - ahead.y, d2 = dx * dx + dy * dy;
                if (d2 < 420.0f) {
                    const float push = 1.8f * (1.0f - d2 / 420.0f);
                    steer += std::remainder(std::atan2(dy, dx) - k.heading, kTau) > 0 ? -push : push;
                }
            }
        }
        // Near the bank, turning back to open water beats everything else.
        if (inside(ahead.x, ahead.y) < 13.0f) {
            const float toCenter = std::atan2(CY - k.spine[0].y, CX - k.spine[0].x);
            const float diff = std::remainder(toCenter - k.heading, kTau);
            steer = diff > 0 ? 2.2f : -2.2f;
        }
        k.turn += (steer - k.turn) * std::min(1.0f, dt * 1.2f);
        const float speed = k.speed * chill * (0.75f + 0.25f * std::sin(k.wander * 2.1f + n));
        k.heading += std::clamp(k.turn, -2.2f, 2.2f) * 0.5f * dt;
        // A swimming fish swings its head a little from side to side.
        const float swing = 0.32f * std::sin(t_ * (2.2f + 0.3f * n) + n);
        k.spine[0].x += std::cos(k.heading + swing) * speed * dt;
        k.spine[0].y += std::sin(k.heading + swing) * speed * dt;
        // Never let the head cross onto the stones: ease it back, so a fish at
        // the bank slides along it instead of jumping.
        if (const float in = inside(k.spine[0].x, k.spine[0].y); in < 6.0f) {
            const float dx = CX - k.spine[0].x, dy = CY - k.spine[0].y, len = std::max(0.01f, std::sqrt(dx * dx + dy * dy));
            k.spine[0].x += dx / len * std::min(6.0f - in, 14.0f * dt);
            k.spine[0].y += dy / len * std::min(6.0f - in, 14.0f * dt);
        }
        const float gap = SpineGap * k.size;
        for (size_t s = 1; s < k.spine.size(); ++s) {
            const float dx = k.spine[s - 1].x - k.spine[s].x, dy = k.spine[s - 1].y - k.spine[s].y;
            const float len = std::sqrt(dx * dx + dy * dy);
            if (len > gap) {
                k.spine[s].x = k.spine[s - 1].x - dx / len * gap;
                k.spine[s].y = k.spine[s - 1].y - dy / len * gap;
            }
        }
        // Now and then a koi noses the surface.
        if (rnd() < dt * 0.025f && ripples_.size() < 40)
            ripples_.push_back({k.spine[0].x, k.spine[0].y, 0.5f, 1.0f, 0.8f});
    }
}

void KoiPondScene::draw_water(float dt)
{
    const auto& L = env();
    const MaskedLight water(cv_, depth_mask_);
    const Rgb sheen = mix(from_env(L.sky(0.2f)), {0.85f, 0.95f, 1.0f}, 0.4f);

    // Sunlight nets the pond floor and slides over it; by night only a hint.
    const float net = (0.05f + 0.34f * L.daylight * (1.0f - 0.75f * L.overcast) + 0.07f * L.moon_light) * (1.0f - 0.5f * L.rain);
    const Rgb ray = L.daylight > 0.3f ? mix(from_env(L.sun_color), {0.62f, 1.0f, 0.86f}, 0.45f) : Rgb{0.45f, 0.62f, 0.95f};
    const float ax = t_ * 1.7f, ay = t_ * 0.9f, bx = 31.0f - t_ * 1.3f, by = 17.0f + t_ * 1.1f;
    const int step = render_quality_scale() < 0.8f ? 2 : 1;  // two pixels at a time when the Pi is short on time
    for (int y = 26; y < 128; ++y)
        for (int x = 0; x < 128; x += step) {
            const float d = depth_[static_cast<size_t>(y * 128 + x)];
            if (d <= 0.0f)
                continue;
            const float n = std::min(net_at(x + ax, y * 1.25f + ay), net_at(x * 0.9f + bx, y * 1.15f + by));
            if (n > 0.25f)
                for (int k = 0; k < step; ++k)
                    if (depth_[static_cast<size_t>(y * 128 + x + k)] > 0.0f)
                        cv_.add(x + k, y, ray, net * (n - 0.25f) * (1.15f - 0.55f * d));
        }
    // Glints ride the surface where the light comes from.
    const float bright = std::max(L.daylight * (1.0f - 0.8f * L.overcast), 0.5f * L.moon_light);
    for (uint32_t i = 0; i < 34; ++i) {
        const float x = 128.0f * hash01(i * 5u) + 2.0f * std::sin(t_ * 0.3f + i), y = 36.0f + 84.0f * hash01(i * 5u + 1u);
        const float pulse = std::max(0.0f, std::sin(t_ * (0.6f + 0.5f * hash01(i * 5u + 2u)) + i * 2.1f));
        water.streak(x, y, 2.0f + 5.0f * hash01(i * 5u + 3u), sheen, (0.05f + 0.20f * bright) * pulse * pulse);
    }
    // The moon, or the low sun, lies on the water as a wavering column.
    const float moon = 0.55f * L.moon_light * L.night * (1.0f - 0.8f * L.overcast), low = 0.55f * L.twilight * (1.0f - 0.8f * L.overcast);
    for (int pass = 0; pass < 2; ++pass) {
        const float a = pass == 0 ? moon : low;
        if (a < 0.02f)
            continue;
        const Rgb c = pass == 0 ? Rgb{0.84f, 0.90f, 1.0f} : L.morning ? Rgb{1.0f, 0.66f, 0.50f} : Rgb{1.0f, 0.60f, 0.26f};
        const float cx = pass == 0 ? 60.0f : 40.0f + 48.0f * L.sun_x;
        for (int i = 0; i < 26; ++i) {
            const float y = 50.0f + i, v = i / 26.0f, half = (pass == 0 ? 4.5f : 7.0f) * std::sin(kPi * std::min(1.0f, 0.15f + v)) + 0.8f;
            const float shimmer = 0.5f + 0.5f * std::sin(t_ * 1.5f + i * 1.9f), sway = 1.2f * std::sin(t_ * 0.9f + i * 0.35f);
            for (float o = -half; o <= half; o += 1.0f)
                water.soft(cx + sway + o, y, c,
                           a * (0.35f + 0.65f * shimmer) * (1.0f - 0.7f * v) * (1.0f - (o * o) / (half * half + 0.5f)));
        }
    }

    // Rings: rain, the waterfall and koi that nose the surface.
    if (rnd() < dt * 16.0f * L.rain && ripples_.size() < 40)
        ripples_.push_back({10.0f + 108.0f * rnd(), 44.0f + 76.0f * rnd(), 0.8f, 1.0f, 1.0f});
    splashClock_ += dt * (1.0f - frozen());
    if (splashClock_ > 0.8f && ripples_.size() < 40) {
        splashClock_ = 0.0f;
        ripples_.push_back({FallX0 + 8.0f * rnd(), FallFoot + 3.0f, 2.5f, 1.0f, 1.0f});
    }
    for (auto& r : ripples_) {
        r.r += dt * 5.0f;
        r.life -= dt * 0.7f;
    }
    std::erase_if(ripples_, [](const Ripple& r) { return r.life <= 0.0f; });
    for (const auto& r : ripples_) {
        const float alpha =
            0.34f * r.strength * std::min(1.0f, (1.0f - r.life) * 5.0f) * r.life * (0.35f + 0.65f * std::max(bright, L.daylight));
        const int steps = std::max(12, static_cast<int>(r.r * 7.0f));
        for (int i = 0; i < steps; ++i) {
            const float a = kTau * i / steps;
            water.soft(r.x + std::cos(a) * r.r, r.y + std::sin(a) * r.r * 0.62f, sheen, alpha * (std::sin(a) < 0 ? 1.0f : 0.6f));
        }
    }
}

float KoiPondScene::frozen() const
{
    const auto& L = env();
    return std::clamp((3.0f - L.temperature) / 7.0f, 0.0f, 1.0f) * std::max(L.winter, L.snow_cover);
}

// Water falls between the stones in bright threads and foams at the foot;
// in hard frost it hangs still as ice.
void KoiPondScene::draw_waterfall()
{
    const auto& L = env();
    const float ice = frozen(), run = t_ * 26.0f * (1.0f - ice);
    const Rgb thread = subject({0.88f, 0.96f, 1.0f}), body = subject({0.34f, 0.58f, 0.66f});
    for (int y = FallTop - 3; y < FallFoot; ++y) {
        const float down = (y - FallTop) / static_cast<float>(FallFoot - FallTop);
        const int slip = y < FallTop ? 1 : 0;
        for (int x = FallX0 + slip; x <= FallX1 - slip; ++x) {
            const float n = net_at(x * 7.0f + 3.0f, (y - run) * 0.55f + 9.0f * hash01(static_cast<uint32_t>(x)));
            const float edge = x == FallX0 || x == FallX1 ? 0.55f : 1.0f;
            cv_.blend(x, y, mix(body, thread, 0.25f + 0.85f * n * edge), (0.80f + 0.15f * down) * edge);
        }
    }
    for (int i = 0; i < 16; ++i) {
        const float phase = fract(t_ * (0.9f + 0.5f * hash01(i * 3u)) * (1.0f - ice) + hash01(i * 7u));
        const float x = FallX0 - 2.0f + 13.0f * hash01(i * 11u),
                    hop = 5.0f * phase * (1.0f - phase) * 4.0f * (0.3f + 0.7f * hash01(i * 13u)) * 0.6f;
        cv_.puff(x, FallFoot + 1.0f - hop + 1.6f * hash01(i * 5u), 2.1f, thread, 0.75f * (1.0f - 0.6f * phase));
    }
    if (L.lamp() < 0.5f)
        cv_.puff(77.0f, FallFoot - 1.0f, 9.0f, thread, 0.12f);
}

void KoiPondScene::draw_koi()
{
    const auto& L = env();
    const Rgb water = lit({0.05f, 0.22f, 0.28f});
    const float chill = std::clamp((6.0f - L.temperature) / 10.0f, 0.0f, 1.0f);  // koi sink deeper in the cold
    // Shadows on the pond floor first, offset away from the light.
    const Point off{2.6f - 3.0f * L.sun_x, 4.2f};
    for (const auto& f : koi_)
        for (size_t s = 1; s < f.spine.size(); ++s)
            cv_.capsule(f.spine[s - 1].x + off.x, f.spine[s - 1].y + off.y, BodyRadius[s - 1] * f.size * 0.95f, f.spine[s].x + off.x,
                        f.spine[s].y + off.y, BodyRadius[s] * f.size * 0.95f, {0.0f, 0.04f, 0.06f}, 0.20f + 0.12f * L.daylight);

    for (size_t n = 0; n < koi_.size(); ++n) {
        const auto& f = koi_[n];
        const auto id = static_cast<uint32_t>(n);
        const float under = 0.10f + 0.16f * chill;
        const auto tone = [&](Rgb c) { return mix(subject(c), water, under); };
        const auto& sp = f.spine;
        const float beat = t_ * (3.2f + 0.3f * n) + n;
        // Veil tail: two lobes of rays that trail and flick.
        const Point tail = sp[8], peduncle = sp[7];
        const float back = std::atan2(tail.y - peduncle.y, tail.x - peduncle.x), flick = 0.30f * std::sin(beat);
        const Rgb fin = tone(mix(koi_color(f.pattern == 5 ? 0 : f.pattern, id, 7.6f, 0.9f), {1.0f, 0.96f, 0.90f}, 0.45f));
        for (int lobe = -1; lobe <= 1; lobe += 2)
            for (int ray = 0; ray < 3; ++ray) {
                const float a = back + lobe * (0.18f + 0.24f * ray) + flick, len = (3.0f + 0.9f * ray) * f.size;
                cv_.capsule(tail.x, tail.y, 0.35f * f.size, tail.x + std::cos(a) * len, tail.y + std::sin(a) * len, 0.32f * f.size, fin,
                            0.62f - 0.08f * ray);
            }
        // Pectoral fins row softly.
        const float body = std::atan2(sp[1].y - sp[3].y, sp[1].x - sp[3].x);
        for (float side : {-1.0f, 1.0f}) {
            const float a = body + side * (2.05f + 0.30f * std::sin(beat * 0.7f + side));
            for (int ray = 0; ray < 3; ++ray) {
                const float r = a + side * 0.24f * (ray - 1), len = (3.9f - 0.5f * ray) * f.size;
                cv_.capsule(sp[2].x, sp[2].y, 0.4f * f.size, sp[2].x + std::cos(r) * len, sp[2].y + std::sin(r) * len, 0.42f * f.size, fin,
                            0.45f);
            }
        }
        // The body, pixel by pixel: find the nearest stretch of spine, then
        // shade it as a round back with its markings and a wet highlight.
        float x0 = 128, x1 = 0, y0 = 128, y1 = 0;
        for (const auto& q : sp) {
            x0 = std::min(x0, q.x);
            x1 = std::max(x1, q.x);
            y0 = std::min(y0, q.y);
            y1 = std::max(y1, q.y);
        }
        const float pad = BodyRadius[2] * f.size + 1.0f;
        for (int y = std::max(0, static_cast<int>(y0 - pad)); y <= std::min(127, static_cast<int>(y1 + pad)); ++y)
            for (int x = std::max(0, static_cast<int>(x0 - pad)); x <= std::min(127, static_cast<int>(x1 + pad)); ++x) {
                float best = 1e9f, along = 0.0f, across = 0.0f, radius = 1.0f;
                for (size_t s = 1; s < sp.size(); ++s) {
                    const float dx = sp[s].x - sp[s - 1].x, dy = sp[s].y - sp[s - 1].y, len2 = std::max(1e-4f, dx * dx + dy * dy);
                    const float qx = x + 0.5f - sp[s - 1].x, qy = y + 0.5f - sp[s - 1].y;
                    const float u = std::clamp((qx * dx + qy * dy) / len2, 0.0f, 1.0f);
                    const float ex = qx - dx * u, ey = qy - dy * u, d2 = ex * ex + ey * ey;
                    const float r = (BodyRadius[s - 1] + (BodyRadius[s] - BodyRadius[s - 1]) * u) * f.size;
                    if (d2 < best * r * r) {
                        best = d2 / (r * r);
                        along = s - 1 + u;
                        across = (dx * qy - dy * qx > 0 ? 1.0f : -1.0f) * std::sqrt(best);
                        radius = r;
                    }
                }
                const float edge = std::sqrt(best);
                const float cover = std::clamp((1.0f - edge) * radius + 0.5f, 0.0f, 1.0f);
                if (cover <= 0.0f)
                    continue;
                Rgb c = koi_color(f.pattern, id, along, across);
                c = scale(c,
                          1.06f - 0.52f * best + 0.10f * (grain(static_cast<int>(along * 3), static_cast<int>(across * 4 + 8), id) - 0.5f));
                if (edge < 0.30f && along > 1.0f && along < 5.5f)
                    c = mix(c, {1, 1, 1}, 0.26f);
                cv_.blend(x, y, tone(c), cover);
            }
        // Eyes on either side of the head.
        const Point ahead{std::cos(body), std::sin(body)};
        for (float side : {-1.0f, 1.0f})
            cv_.blend(static_cast<int>(sp[0].x - ahead.x * 0.6f - ahead.y * side * 1.15f * f.size),
                      static_cast<int>(sp[0].y - ahead.y * 0.6f + ahead.x * side * 1.15f * f.size), {0.03f, 0.03f, 0.05f}, 0.85f);
    }
}

void KoiPondScene::draw_floaters(float dt)
{
    const auto& L = env();
    // Blossom in spring and leaves in autumn land on the water and drift.
    // The first frame starts with some already floating.
    const float rate = 0.7f * L.spring + 0.8f * L.autumn;
    if (!seeded_) {
        seeded_ = true;
        floatClock_ = 18.0f * (L.spring + L.autumn);
    }
    while (floatClock_ >= 1.0f && floaters_.size() < 40) {
        floatClock_ -= 1.0f;
        const bool leaf = rnd() * (L.spring + L.autumn) < L.autumn;
        // Most fall from the maple, the rest blow in from anywhere.
        const float a = rnd() * kTau, r = std::sqrt(rnd());
        Point p = rnd() < 0.6f ? Point{16.0f + 40.0f * rnd(), 44.0f + 28.0f * rnd()}
                               : Point{CX + std::cos(a) * r * 54.0f, CY + std::sin(a) * r * 40.0f};
        if (inside(p.x, p.y) > 2.0f) {
            const std::array<Rgb, 4> leaves{{{0.92f, 0.34f, 0.10f}, {0.95f, 0.66f, 0.18f}, {0.78f, 0.16f, 0.08f}, {0.86f, 0.48f, 0.14f}}};
            const Rgb petal = rnd() < 0.6f ? Rgb{1.0f, 0.66f, 0.78f} : Rgb{1.0f, 0.82f, 0.88f};
            floaters_.push_back({p.x, p.y, 0.0f, 0.0f, rnd() * kTau, 60.0f + 40.0f * rnd(),
                                 leaf ? leaves[static_cast<size_t>(rnd() * 3.99f)] : petal, leaf});
            if (seeded_ && floatClock_ < 2.0f)
                ripples_.push_back({p.x, p.y, 0.3f, 0.6f, 0.6f});
        }
    }
    floatClock_ += dt * rate;
    for (auto& f : floaters_) {
        // A slow swirl around the pond plus the wind.
        const float dx = f.x - CX, dy = f.y - CY;
        f.vx += (-dy * 0.02f + L.wind * 0.8f - f.vx) * dt * 0.5f;
        f.vy += (dx * 0.02f - f.vy) * dt * 0.5f;
        f.x += f.vx * dt;
        f.y += f.vy * dt;
        f.angle += dt * 0.1f;
        f.life -= dt;
        if (inside(f.x, f.y) < 1.5f) {
            f.vx -= dx * 0.02f;
            f.vy -= dy * 0.02f;
        }
    }
    std::erase_if(floaters_, [](const Floater& f) { return f.life <= 0.0f; });
    for (const auto& f : floaters_) {
        const float a = std::min(1.0f, f.life / 4.0f);
        if (f.leaf) {
            cv_.ellipse(f.x, f.y, 2.0f, 1.2f, f.angle, subject(f.color), a);
            cv_.capsule(f.x, f.y, 0.2f, (f.x + std::cos(f.angle) * 2.4f), (f.y + std::sin(f.angle) * 2.4f), 0.2f,
                        subject(scale(f.color, 0.6f)), a);
        }
        else {
            cv_.ellipse(f.x, f.y, 1.1f, 0.75f, f.angle, subject(f.color), a);
        }
    }
}

void KoiPondScene::draw_dragonfly(float dt)
{
    const auto& L = env();
    const bool season = L.summer > 0.5f && L.daylight > 0.5f && L.rain < 0.1f;
    if (fly_.life <= 0.0f) {
        fly_.wait -= dt;
        if (fly_.wait <= 0.0f && season) {
            fly_ = {rnd() < 0.5f ? -4.0f : 132.0f, 20.0f + 80.0f * rnd(), CX, CY, 0.0f, 8.0f + 4.0f * rnd()};
            fly_.tx = CX + (rnd() - 0.5f) * 60.0f;
            fly_.ty = CY + (rnd() - 0.5f) * 60.0f;
        }
        return;
    }
    fly_.life -= dt;
    // Darts to a spot, hovers, darts on; leaves the frame at the end.
    const float dx = fly_.tx - fly_.x, dy = fly_.ty - fly_.y, d = std::sqrt(dx * dx + dy * dy);
    if (d > 0.5f) {
        const float step = std::min(d, 55.0f * dt);
        fly_.x += dx / d * step;
        fly_.y += dy / d * step;
    }
    else if ((fly_.wait -= dt) <= 0.0f) {
        fly_.wait = 1.0f + 2.5f * rnd();
        if (fly_.life < 2.0f) {
            fly_.tx = fly_.x < CX ? -10.0f : 138.0f;
        }
        else {
            fly_.tx = std::clamp(fly_.x + (rnd() - 0.5f) * 50.0f, 15.0f, 113.0f);
            fly_.ty = std::clamp(fly_.y + (rnd() - 0.5f) * 50.0f, 15.0f, 113.0f);
        }
    }
    if (fly_.life <= 0.0f)
        fly_.wait = 40.0f + 40.0f * rnd();
    const float a = d > 0.5f ? std::atan2(dy, dx) : 0.3f * std::sin(t_);
    const float ca = std::cos(a), sa = std::sin(a);
    const float flutter = 0.4f + 0.6f * std::fabs(std::sin(t_ * 40.0f));
    for (float side : {-1.0f, 1.0f})
        for (float along : {0.6f, -0.4f}) {
            const float wx = fly_.x + ca * along - sa * side * 2.0f, wy = fly_.y + sa * along + ca * side * 2.0f;
            cv_.ellipse(wx, wy, 1.9f, 0.6f, a + side * 1.45f, {0.85f, 0.92f, 1.0f}, 0.35f * flutter);
        }
    cv_.capsule((fly_.x + ca * 1.5f), (fly_.y + sa * 1.5f), 0.7f, (fly_.x - ca * 3.5f), (fly_.y - sa * 3.5f), 0.35f,
                subject({0.15f, 0.55f, 0.65f}));
}

bool KoiPondScene::render(rgb_matrix::FrameCanvas* canvas)
{
    float dt = 0.0f;
    begin_frame(dt);
    const float raw = std::clamp(static_cast<float>(frame_context().delta_seconds), 0.0f, 0.1f);
    const auto& L = env();
    if (environment_changed(backdropKey_) || backdrop_.empty()) {
        build_backdrop();
        depth_mask_.resize(depth_.size());
        for (size_t i = 0; i < depth_.size(); ++i) depth_mask_[i] = depth_[i] > 0.0f;
    }
    cv_.px = backdrop_;

    update_koi(dt);
    draw_water(dt);
    draw_waterfall();
    draw_koi();
    draw_floaters(dt);
    // Pads, ice, the near bank and the maple lie over the water and the fish.
    for (const auto& c : cover_) cv_.blend(c.index & 127, c.index >> 7, c.color, c.alpha);

    // The lantern lights the stones around it and a broken path on the water.
    if (const float lamp = std::min(1.0f, L.lamp() * 1.4f); lamp > 0.02f) {
        const float flame = lamp * (0.92f + 0.08f * std::sin(t_ * 7.0f) * std::sin(t_ * 3.1f));
        const Rgb warm{1.0f, 0.64f, 0.28f};
        Painter p(cv_, L);
        p.shine(Flame.x, Flame.y + 4, 44, 36, warm, 1.15f * flame);
        cv_.glow(Flame.x, Flame.y, 11, warm, 0.40f * flame);
        const MaskedLight water(cv_, depth_mask_);
        for (int i = 0; i < 22; ++i) {
            const float half = 1.6f + 1.6f * hash01(i * 3u), shimmer = 0.45f + 0.55f * std::sin(t_ * 1.8f + i * 2.3f);
            water.streak(Flame.x - half - 0.03f * i + std::sin(t_ + i), 45.0f + i, 2 * half, warm,
                         0.55f * flame * shimmer * (1.0f - i / 22.0f));
        }
    }
    // Fireflies over the water on summer nights.
    if (L.summer > 0.4f && L.night > 0.3f)
        for (uint32_t i = 0; i < 10; ++i) {
            const float x = 64.0f + 56.0f * std::sin(t_ * 0.07f * (1 + hash01(i)) + i * 2.0f),
                        y = 66.0f + 50.0f * std::sin(t_ * 0.05f * (1 + hash01(i + 9u)) + i * 3.7f);
            const float pulse = std::max(0.0f, std::sin(t_ * (0.8f + 0.5f * hash01(i + 3u)) + i * 1.3f));
            cv_.glow(x, y, 3.5f, {0.85f, 1.0f, 0.4f}, 0.75f * pulse * L.summer * L.night);
        }
    draw_dragonfly(dt);

    if (L.snow > 0.02f || L.rain > 0.02f) {
        precip_.set_max(L.snow > 0.02f ? 90 : 60);  // light, so the koi stay the focus
        paint_weather(raw, 0.0f);
    }
    // Dawn is cool and lilac, dusk warm and amber, so the two read apart.
    if (L.twilight > 0.02f) {
        const float w = L.twilight * (1.0f - 0.6f * L.overcast);
        const Rgb grade =
            L.morning ? Rgb{1.0f - 0.10f * w, 1.0f - 0.04f * w, 1.0f + 0.14f * w} : Rgb{1.0f + 0.14f * w, 1.0f, 1.0f - 0.06f * w};
        for (size_t i = 0; i < cv_.px.size(); i += 3) {
            cv_.px[i] *= grade.r;
            cv_.px[i + 1] *= grade.g;
            cv_.px[i + 2] *= grade.b;
        }
    }
    present(canvas);
    wait_until_next_frame();
    return true;
}

Scenes::SceneDescriptor KoiPondScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "koi";
    d.tags = {"scenery",  "garden",    "water",       "animals",     "calm",        "nature",     "seasons",
              "fits:day", "fits:dawn", "fits:spring", "fits:summer", "fits:autumn", "fits:clear", "fits:rain"};
    d.intensity = 0.12f;
    d.motion = 0.2f;
    d.music_affinity = 0.05f;
    d.performance_cost = 0.3f;
    environment_->add_variants(d);
    return d;
}

}  // namespace Hobbies
