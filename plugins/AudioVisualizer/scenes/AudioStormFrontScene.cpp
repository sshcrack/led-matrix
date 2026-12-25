#include <array>

#include "GenreVistaScenes.h"
#include "kit/SceneryKit.h"

namespace Scenes {
using namespace AudioKit;
using SceneryKit::index;
using SceneryKit::Side;

namespace {
constexpr int SkyW = 256;
constexpr int Horizon = 70;
constexpr int Quay = 101;  // walkway of the harbour wall
constexpr float LampX = 45.0f, LampY = 92.0f;

// Left edge of the headland in row y; it steps down to the harbour.
float headland(int y)
{
    const float t = static_cast<float>(y);
    const float rough = 3.0f * Painting::soft_noise(t * 0.22f, 1.0f, 301) + 1.5f * Painting::grain(0, y / 2, 302);
    if (t < 62.0f)
        return 97.0f - (t - 46.0f) * 0.35f + rough;
    if (t < 82.0f)
        return 85.0f - (t - 62.0f) * 0.40f + rough;
    return 73.0f - (t - 82.0f) * 0.12f + rough;
}
// Ground of the headland in column x.
float ground(int x)
{
    if (x >= 94)
        return 53.0f - 1.4f * std::sin((x - 94) * 0.10f);
    if (x >= 80)
        return 76.0f - (x - 80) * 0.5f;
    return 90.0f;
}
}  // namespace

void AudioStormFrontScene::register_properties()
{
    add_property(sensitivity_);
    add_property(rainAmount_);
    add_property(boltRate_);
}

// A shelf cloud: dark billows in rolling tiers, a smooth lip, and the last
// evening light shining in underneath it.
void AudioStormFrontScene::paint_sky()
{
    using SceneryKit::fbm;
    using SceneryKit::noise;
    clouds_.resize(SkyW, Horizon);
    cloudBody_.assign(static_cast<size_t>(SkyW * Horizon), 0.0f);
    lip_.assign(SkyW, 0.0f);
    static constexpr std::array<RGB, 7> Tones{RGB{17, 22, 40},   RGB{27, 36, 58},    RGB{41, 53, 78},   RGB{60, 76, 100},
                                              RGB{88, 106, 124}, RGB{128, 142, 148}, RGB{176, 176, 164}};
    auto tiled = [](float x, auto&& f) {
        const float a = f(x), b = f(x - SkyW);
        return a + (b - a) * smoothstep(0.65f, 1.0f, x / SkyW);
    };
    for (int x = 0; x < SkyW; ++x) {
        const auto fx = static_cast<float>(x);
        lip_[static_cast<size_t>(x)] = 47.0f + 7.0f * std::sin(fx * Tau / SkyW + 0.6f) + tiled(fx, [](float q) {
                                           return 7.0f * (noise(q * 0.07f, 4.0f, 71) - 0.5f) + 3.0f * (noise(q * 0.23f, 9.0f, 72) - 0.5f);
                                       });
        const float lip = lip_[static_cast<size_t>(x)];
        for (int y = 0; y < Horizon; ++y) {
            const float up = lip - y;  // above the lip
            const float body = smoothstep(-0.5f, 1.5f, up);
            // Long rolls near the lip, heaped billows higher up.
            const float bend = std::max(0.0f, up);
            auto puff = [&](float px, float py) {
                return tiled(px, [&](float q) {
                    return 0.62f * fbm(q * 0.030f, (py - 0.0f) * 0.075f, 73, 4) + 0.38f * fbm(q * 0.085f, py * 0.17f, 74, 3);
                });
            };
            const float here = puff(fx, -bend), lower = puff(fx, -bend + 2.6f);
            float light = 0.42f + (here - lower) * 4.6f + (here - 0.5f) * 1.0f;
            light -= 0.16f * smoothstep(8.0f, 40.0f, bend);
            light += 0.34f * std::exp(-bend / 3.2f);  // the lip catches the light from below
            const float roll = std::sin(bend * 0.62f + 5.0f * noise(fx * 0.03f, 2.0f, 75));
            light += 0.10f * roll * std::exp(-bend / 16.0f);
            const size_t i = static_cast<size_t>(y * SkyW + x);
            clouds_.px[i] = SceneryKit::tone(Tones, light * 0.74f, x, y, 0.7f);
            clouds_.px[i].r += 34.0f * std::exp(-bend / 4.0f);
            clouds_.px[i].g += 12.0f * std::exp(-bend / 4.0f);
            cloudBody_[i] = body * (0.45f + 0.75f * std::clamp(light, 0.0f, 1.0f));
        }
    }
    // Clear air below the cloud, rain far out at sea and a low coast.
    glow_.resize(Side, Horizon);
    static constexpr std::array<RGB, 5> Air{RGB{74, 92, 104}, RGB{112, 126, 126}, RGB{176, 156, 124}, RGB{238, 178, 106},
                                            RGB{255, 206, 126}};
    for (int y = 0; y < Horizon; ++y)
        for (int x = 0; x < Side; ++x) {
            const float v = (y - 36.0f) / (Horizon - 36.0f);
            RGB c = SceneryKit::gradient(Air, v + 0.05f * (SceneryKit::bayer(x, y) - 0.5f));
            const float d = len((x - 30.0f) / 2.2f, y - 68.0f);
            c = c + RGB{60, 34, 8} * std::exp(-d / 13.0f);
            const float shaft = smoothstep(0.52f, 0.75f, noise((x + (y - 40) * 0.45f) * 0.075f, 6.0f, 81)) *
                                (0.35f + 0.65f * smoothstep(8.0f, 60.0f, static_cast<float>(x)));
            c = lerp(c, RGB{72, 84, 100}, shaft * 0.62f);
            const float coast = 66.5f - 4.5f * noise(x * 0.055f, 3.0f, 82) - 1.2f * noise(x * 0.3f, 3.0f, 83);
            if (y >= coast)
                c = lerp(RGB{92, 88, 104}, c, 0.18f);
            glow_.at(x, y) = c;
        }
}

// Houses climb from the quay to the church on the headland.
void AudioStormFrontScene::paint_village()
{
    using namespace Painting;
    using Painting::Rgb;
    const auto look = studio(Environment::Look{});
    Canvas art;
    art.resize(Side, Side);
    std::fill(art.px.begin(), art.px.end(), -1.0f);
    Painter p(art, look);
    p.side = -1.0f;
    panes_.clear();
    foot_.clear();

    // --- rock: tilted slabs with lit edges, grass where it is level ---
    for (int x = 60; x < Side; ++x)
        for (int y = 44; y < 122; ++y) {
            if (x < headland(y) || y < ground(x) || y > 115.0f + 7.0f * soft_noise(x * 0.16f, 5.0f, 319))
                continue;
            const float wander = 8.0f * soft_noise(x * 0.09f, y * 0.10f, 310) + 4.0f * soft_noise(x * 0.21f, y * 0.19f, 311);
            const int lean = static_cast<int>(x + y * 0.30f + wander), wide = 6 + static_cast<int>(3.9f * grain(y / 13, 4, 312));
            const int slab = lean / wide, in = lean % wide, row = static_cast<int>(y + 7 * grain(slab, 1, 313)) / 9;
            const int down = static_cast<int>(y + 7 * grain(slab, 1, 313)) % 9;
            float f = 0.52f + 0.50f * grain(slab, row, 314) + 0.30f * (soft_noise(x * 0.3f, y * 0.25f, 315) - 0.4f);
            f *= in < 2 ? 1.32f : in == wide - 1 ? 0.52f : 1.0f;
            f *= down == 0 ? 1.28f : down == 8 ? 0.62f : 1.0f;
            f *= 1.10f - 0.28f * Painting::smoothstep(80, 126, static_cast<float>(x));
            Rgb rock = scale({0.48f, 0.45f, 0.47f}, f);
            const float turf = y - ground(x);
            if (turf < 2.5f + 2.0f * grain(x, 0, 316) || (down < 2 && grain(slab, row, 317) > 0.74f))
                rock = scale({0.34f, 0.46f, 0.26f}, 0.72f + 0.55f * grain(x, y, 318));
            art.set(x, y, rock);
        }

    struct House {
        int x, base, w, h;
        Rgb wall, roof;
        Texture kind;
    };
    const Rgb slate{0.36f, 0.36f, 0.46f}, tile{0.66f, 0.32f, 0.25f};
    static constexpr Rgb white{0.90f, 0.86f, 0.80f}, ochre{0.88f, 0.64f, 0.36f}, rose{0.80f, 0.46f, 0.40f}, blue{0.44f, 0.60f, 0.70f},
        mint{0.56f, 0.70f, 0.58f};
    // Rows from the top of the village to the harbour, so lower houses stand in front.
    const std::array<House, 9> houses{{{94, 54, 9, 7, white, tile, Texture::Plaster},
                                       {119, 53, 10, 8, ochre, slate, Texture::Plaster},
                                       {84, 77, 12, 9, blue, slate, Texture::Plaster},
                                       {98, 75, 11, 10, white, tile, Texture::Plaster},
                                       {111, 77, 13, 10, rose, slate, Texture::Brick},
                                       {74, Quay, 13, 11, ochre, tile, Texture::Plaster},
                                       {88, Quay, 12, 13, rose, slate, Texture::Brick},
                                       {101, Quay, 13, 11, white, tile, Texture::Plaster},
                                       {115, Quay, 14, 14, mint, slate, Texture::Plaster}}};
    int id = 0;
    auto window = [&](int x, int y, int w, int h, int band, float bright) {
        p.box(x - 1, y - 1, x + w, y + h, {0.62f, 0.56f, 0.50f});
        for (int j = 0; j < h; ++j)
            for (int i = 0; i < w; ++i) {
                art.set(x + i, y + j, {0.16f, 0.16f, 0.22f});
                if (x + i < Side)
                    panes_.push_back({static_cast<int>(index(x + i, y + j)), band, bright * (h > 2 && j == h / 2 ? 0.70f : 1.0f)});
            }
    };
    auto stand = [&](const House& h) {
        const int x1 = h.x + h.w - 1, top = h.base - h.h, rise = 3 + h.w / 4;
        p.wall(h.x, top, x1, h.base - 1, h.wall, h.kind, 330u + static_cast<uint32_t>(id));
        p.roof(top - rise, h.x + rise / 2, x1 - rise / 2, top - 1, h.x - 1, x1 + 1, h.roof, false, 350u + static_cast<uint32_t>(id));
        const int cx = id % 2 ? h.x + 2 : x1 - 3;
        p.box(cx, top - rise - 2, cx + 1, top - rise + 1, {0.46f, 0.32f, 0.30f});
        const int columns = h.w / 5, pad = (h.w - columns * 5 + 2) / 2;
        for (int c = 0; c < columns; ++c) {
            const int band = (id * 5 + c * 2) % 12;
            window(h.x + pad + c * 5 + (columns == 1), top + 2, 2, 3, band,
                   hash01(static_cast<uint32_t>(id * 13 + c)) > 0.2f ? 1.0f : 0.25f);
        }
        if (h.h > 9) {  // a door and a low window
            const int door = h.x + (id % 2 ? 2 : h.w - 5);
            p.box(door, h.base - 5, door + 2, h.base - 1, id % 3 ? Rgb{0.30f, 0.44f, 0.46f} : Rgb{0.56f, 0.24f, 0.20f});
            window(id % 2 ? x1 - 4 : h.x + 2, h.base - 5, 3, 2, (id * 3 + 1) % 12, 0.95f);
        }
        ++id;
    };
    // The church behind the upper houses: tower, spire, arched windows.
    p.wall(104, 41, 117, 53, {0.70f, 0.66f, 0.64f}, Texture::Stone, 370);
    p.roof(35, 106, 118, 40, 103, 119, slate, false, 371);
    p.wall(103, 30, 109, 53, {0.76f, 0.72f, 0.68f}, Texture::Stone, 372);
    for (int k = 0; k < 13; ++k) {
        const float half = 4.2f * (1.0f - k / 13.0f);
        for (int x = static_cast<int>(std::ceil(106.0f - half)); x <= static_cast<int>(106.0f + half); ++x)
            art.set(x, 29 - k, scale(slate, (x < 106 ? 1.35f : 0.75f) * (k % 3 == 2 ? 0.78f : 1.0f)));
    }
    for (int y = 13; y < 17; ++y) art.set(106, y, {0.80f, 0.68f, 0.44f});
    art.set(105, 14, {0.80f, 0.68f, 0.44f});
    art.set(107, 14, {0.80f, 0.68f, 0.44f});
    window(105, 34, 2, 4, 2, 1.0f);
    window(112, 44, 1, 4, 8, 0.9f);
    window(115, 44, 1, 4, 9, 0.9f);
    for (const House& h : houses) {
        if (h.base == Quay && h.x == 74) {  // before the lowest row: the quay itself
            for (int x = 69; x < Side; ++x)
                for (int y = Quay - 1; y < 116; ++y)
                    art.set(x, y,
                            y < Quay + 1
                                ? scale({0.74f, 0.66f, 0.58f}, (y == Quay - 1 ? 1.15f : 0.85f) * (0.9f + 0.2f * grain(x / 4, 1, 380)))
                                : scale({0.52f, 0.49f, 0.50f}, Painter::texture(Texture::Stone, x, y, 381) * (1.05f - 0.03f * (y - Quay)) *
                                                                   (x < 71 ? 1.35f : 1.0f)));
        }
        stand(h);
    }
    // Steps, a lamp on the quay, barrels and nets.
    for (int i = 0; i < 9; ++i) p.box(80 - i / 2, 78 + i, 83 - i / 2, 78 + i, scale({0.74f, 0.68f, 0.62f}, i % 2 ? 0.7f : 1.1f));
    for (const auto& [x, y] : {std::pair{71, Quay - 4}, {86, Quay - 4}}) {
        p.box(x, y, x + 1, y + 2, {0.56f, 0.36f, 0.22f});
        p.box(x, y + 1, x + 1, y + 1, {0.30f, 0.24f, 0.22f});
    }
    // The mole: stone blocks out into the sea, with a harbour light at its end.
    for (int x = 40; x < 72; ++x) {
        for (int y = Quay; y < 109 + static_cast<int>(2 * grain(x / 3, 2, 390)); ++y)
            art.set(x, y,
                    y == Quay ? scale({0.76f, 0.68f, 0.60f}, 0.9f + 0.25f * grain(x / 3, 1, 391))
                              : scale({0.46f, 0.43f, 0.46f}, Painter::texture(Texture::Stone, x, y, 392) * (x < 42 ? 1.4f : 1.0f)));
    }
    for (int y = 92; y < Quay; ++y)
        for (int x = 43; x < 48; ++x)
            if (y >= 95 || (x > 43 && x < 47))
                art.set(x, y,
                        scale(y < 95        ? Rgb{0.2f, 0.2f, 0.24f}
                              : (y / 2) % 2 ? Rgb{0.82f, 0.28f, 0.24f}
                                            : white,
                              x < 45 ? 1.1f : 0.8f));
    p.box(43, 91, 47, 91, {0.66f, 0.26f, 0.22f});

    // --- light: cold storm light, warm windows, and full for a flash ---
    std::vector<float> warm(SceneryKit::Pixels, 0.0f);
    for (const Pane& w : panes_) warm[static_cast<size_t>(w.at)] += 3.2f * w.bright;
    SceneryKit::blur(warm, 3, 2);
    landAt_.clear();
    landDim_.clear();
    landWarm_.clear();
    landFull_.clear();
    onLand_.assign(SceneryKit::Pixels, 0);
    for (int y = 0; y < Side; ++y)
        for (int x = 0; x < Side; ++x) {
            const size_t i = index(x, y);
            const float* c = &art.px[i * 3];
            if (c[0] < 0.0f)
                continue;
            onLand_[i] = 1;
            landAt_.push_back(static_cast<int>(i));
            const bool edge = x > 0 && art.px[(i - 1) * 3] < 0.0f;  // the glow at the horizon catches the seaward edges
            const float low = 0.9f + 0.25f * Painting::smoothstep(110.0f, 40.0f, static_cast<float>(x));
            landDim_.push_back(RGB{c[0] * 100.0f, c[1] * 110.0f, c[2] * 142.0f} * low + (edge ? RGB{74, 52, 30} * c[0] : RGB{}));
            landWarm_.push_back(RGB{c[0] * 255.0f, c[1] * 158.0f, c[2] * 74.0f} * std::min(1.0f, warm[i]));
            landFull_.push_back(RGB{c[0] * 150.0f, c[1] * 165.0f, c[2] * 200.0f} * (0.7f + 0.3f * low));
        }
    for (int x = 38; x < Side; ++x) {
        int y = 121;
        while (y > 90 && !onLand_[index(x, y)]) --y;
        if (y > 90)
            foot_.push_back({x, y + 1});
    }
}

void AudioStormFrontScene::init_world()
{
    paint_sky();
    paint_village();
    rain_.clear();
    for (int i = 0; i < 230; ++i) rain_.push_back({rnd() * Side, rnd() * Side, 0.6f + rnd() * 0.7f});
    spray_.reserve(160);
}

void AudioStormFrontScene::strike(float x)
{
    Bolt b;
    const auto column = static_cast<size_t>(static_cast<int>(x + time_ * 1.6f) % SkyW);
    float cx = x, cy = lip_[column] - 24.0f;
    b.pts.push_back({cx, cy});
    while (cy < Horizon) {
        cy = std::min(cy + 2.5f + rnd() * 3.5f, static_cast<float>(Horizon));
        cx = std::clamp(cx + (rnd() - 0.5f) * 8.0f, 2.0f, 92.0f);
        b.pts.push_back({cx, cy});
        if (rnd() < 0.34f && cy < Horizon - 9.0f) {  // side branches fork off downwards
            float bx = cx, by = cy;
            const float dir = rnd() < 0.5f ? -1.0f : 1.0f;
            b.branch.push_back({bx, by});
            for (int k = 0; k < 4 && by < Horizon - 2.0f; ++k) {
                bx += dir * (1.5f + rnd() * 3.5f);
                by += 1.5f + rnd() * 3.0f;
                b.branch.push_back({bx, by});
            }
            b.branch.push_back({-1.0f, -1.0f});  // separator
        }
    }
    b.x = cx;
    b.life = 1.0f;
    bolts_.push_back(std::move(b));
    if (bolts_.size() > 3)
        bolts_.erase(bolts_.begin());
    sinceStrike_ = 0.0f;
}

void AudioStormFrontScene::draw_sky(float lightning)
{
    const int drift = static_cast<int>(time_ * 1.6f) % SkyW;
    const RGB tint = hsv(palette_.value, 0.45f, 1.0f);
    const RGB flash = (RGB{120, 132, 176} + tint * 0.18f) * (0.55f * lightning);
    const RGB mood = lerp(RGB{1, 1, 1}, tint * (1.0f / 255.0f), 0.22f);  // the palette only leans the greys
    const float under = 0.94f + 0.10f * energy_;
    for (int y = 0; y < Horizon; ++y)
        for (int x = 0; x < Side; ++x) {
            const int sx = (x + drift) % SkyW;
            const float above = lip_[static_cast<size_t>(sx)] - y;
            if (above <= 0.0f) {
                buf_.at(x, y) = glow_.at(x, y) * under + flash * 0.35f;
                continue;
            }
            const size_t i = static_cast<size_t>(y * SkyW + sx);
            const RGB& c = clouds_.px[i];
            buf_.at(x, y) = RGB{c.r * mood.r, c.g * mood.g, c.b * mood.b} + flash * cloudBody_[i];
        }
    // Sheet lightning shows the billows from inside.
    for (const auto& f : cloudFlashes_) {
        const RGB light = (RGB{170, 176, 225} + tint * 0.2f) * std::sin(f.life * Pi);
        const int r = static_cast<int>(f.r);
        for (int y = std::max(0, static_cast<int>(f.y) - r); y < std::min(Horizon, static_cast<int>(f.y) + r); ++y)
            for (int x = std::max(0, static_cast<int>(f.x) - 2 * r); x < std::min(Side, static_cast<int>(f.x) + 2 * r); ++x) {
                const float d2 = (x - f.x) * (x - f.x) * 0.25f + (y - f.y) * (y - f.y);
                const float a = 1.0f - d2 / (f.r * f.r);
                if (a > 0.0f)
                    buf_.add(x, y, light * (a * a * cloudBody_[static_cast<size_t>(y * SkyW + (x + drift) % SkyW)]));
            }
    }
    for (const auto& b : bolts_) {
        const float a = std::min(1.0f, b.life * 1.6f);
        const RGB core = RGB{255, 250, 255} * (1.1f * a), halo = (RGB{110, 116, 220} + tint * 0.2f) * (0.30f * a);
        for (size_t i = 1; i < b.pts.size(); ++i) glow(buf_, b.pts[i].first, b.pts[i].second, 8.0f, halo);
        for (size_t i = 1; i < b.pts.size(); ++i) {
            line(buf_, b.pts[i - 1].first, b.pts[i - 1].second, b.pts[i].first, b.pts[i].second, core);
            line(buf_, b.pts[i - 1].first + 1.0f, b.pts[i - 1].second, b.pts[i].first + 1.0f, b.pts[i].second, core * 0.45f);
        }
        for (size_t i = 1; i < b.branch.size(); ++i)
            if (b.branch[i].first >= 0.0f && b.branch[i - 1].first >= 0.0f)
                line(buf_, b.branch[i - 1].first, b.branch[i - 1].second, b.branch[i].first, b.branch[i].second, core * 0.55f);
    }
}

// Rows of swell, each with a lit crest, a dark face and foam that slides off it.
void AudioStormFrontScene::draw_sea(float lightning)
{
    constexpr int Rows = 9;
    std::array<std::array<float, Side + 1>, Rows + 1> crest;
    const float rough = 0.55f + 0.55f * energy_ + 0.55f * swell_.v;
    for (int k = 0; k < Rows; ++k) {
        const float z = static_cast<float>(k) / (Rows - 1), base = Horizon + 1.0f + 53.0f * std::pow(z, 1.35f) + 2.5f * z;
        const float amp = (0.35f + 3.6f * z) * rough, wl = 0.34f - 0.255f * std::sqrt(z), speed = 0.7f + 0.9f * z;
        for (int x = 0; x <= Side; ++x) {
            const float a = x * wl + waves_ * speed + k * 2.1f, s = std::sin(a);
            // Pointed crests, flat troughs.
            crest[static_cast<size_t>(k)][static_cast<size_t>(x)] =
                base - amp * (0.75f * (1.0f - 2.0f * std::fabs(std::sin(a * 0.5f))) * -1.0f + 0.35f * std::sin(a * 1.7f + 0.8f) + 0.1f * s);
        }
    }
    crest[Rows].fill(static_cast<float>(Side));
    for (int x = 0; x < Side; ++x) {
        const RGB distant = lerp(RGB{150, 128, 108}, RGB{74, 92, 104}, smoothstep(10.0f, 78.0f, std::fabs(x - 30.0f)));
        for (int y = Horizon; y < Horizon + 4; ++y) buf_.at(x, y) = distant;
    }
    static constexpr std::array<RGB, 6> Water{RGB{10, 26, 42}, RGB{16, 40, 58},   RGB{26, 58, 74},
                                              RGB{44, 84, 96}, RGB{78, 122, 126}, RGB{134, 164, 158}};
    const RGB flash = RGB{62, 72, 96} * lightning;
    for (int k = 0; k < Rows; ++k) {
        const float z = static_cast<float>(k) / (Rows - 1);
        const float loud = spectrum_.value[static_cast<size_t>((Rows - 1 - k) * 3)];  // near waves carry the bass
        for (int x = 0; x < Side; ++x) {
            const float top = crest[static_cast<size_t>(k)][static_cast<size_t>(x)];
            const float slope = crest[static_cast<size_t>(k)][static_cast<size_t>(x) + 1] - top;
            const int y0 = std::max(Horizon, static_cast<int>(top));
            const int y1 =
                k + 1 < Rows ? std::min<int>(Side, static_cast<int>(crest[static_cast<size_t>(k) + 1][static_cast<size_t>(x)]) + 1) : Side;
            // The evening light lies on the water below it.
            const float warm = std::exp(-std::fabs(x - 30.0f) / (12.0f + 18.0f * z)) * (1.0f - 0.72f * z);
            for (int y = y0; y < y1; ++y) {
                if (onLand_[index(x, y)])
                    continue;
                const float below = y - top;
                float v = 0.60f - 0.10f * below / (0.4f + z) + slope * 0.9f + 0.10f * (1.0f - z);
                const float grainy = SceneryKit::bayer(x + static_cast<int>(waves_ * 3.0f), y);
                RGB c = Water[static_cast<size_t>(
                    std::clamp(static_cast<int>(std::clamp(v, 0.06f, 0.82f) * 5.0f + 0.35f + grainy * 0.5f), 0, 5))];
                c = c * (1.02f - 0.22f * z) + RGB{120, 74, 30} * (warm * (below < 1.2f ? 1.0f : 0.35f));
                // Foam: a ragged cap, then streaks running down the back of the wave.
                const float run = x + waves_ * (5.0f + 9.0f * z);
                const float cap = hash(static_cast<uint32_t>(static_cast<int>(run / (1.5f + 2.5f * z)) * 73 + k * 911));
                const float amount = 0.16f + 0.42f * loud + 0.30f * swell_.v;
                if (below < 0.9f + 1.3f * z * cap && cap < amount + 0.25f)
                    c = lerp(c, RGB{206, 220, 218}, 0.45f + 0.45f * z);
                else if (z > 0.3f && below > 1.0f && below < 2.0f + 7.0f * z * cap && cap < amount * 0.55f &&
                         (y + static_cast<int>(run * 0.5f)) % 3 == 0)
                    c = lerp(c, RGB{170, 196, 198}, 0.40f);
                c = c + flash * (0.6f + 0.6f * v);
                for (const auto& b : bolts_) {
                    const float dx = std::fabs(x + 0.5f - b.x), spread = 2.0f + 9.0f * z;
                    if (dx < spread && below < 1.6f + z)
                        c = c + RGB{190, 196, 240} * (0.75f * b.life * (1.0f - dx / spread) * (1.0f - 0.6f * z));
                }
                buf_.at(x, y) = c;
            }
        }
    }
}

void AudioStormFrontScene::draw_village(float lightning)
{
    const float home = 0.80f + 0.35f * energy_ + 0.10f * kick_.v;
    for (size_t i = 0; i < landAt_.size(); ++i)
        buf_.px[static_cast<size_t>(landAt_[i])] = landDim_[i] + landWarm_[i] * home + landFull_[i] * lightning;
    std::array<float, 12> level{};
    for (int b = 0; b < 12; ++b) level[static_cast<size_t>(b)] = smoothstep(0.05f, 0.65f, spectrum_.band(b / 12.0f, (b + 1) / 12.0f));
    for (const Pane& w : panes_) {
        const float v = level[static_cast<size_t>(w.band)];
        buf_.px[static_cast<size_t>(w.at)] = lerp(RGB{196, 112, 48}, RGB{255, 214, 128}, v) * ((0.52f + 0.48f * v) * w.bright);
    }
    // The harbour light swells with the beat, never blinks off.
    const float lamp = 0.62f + 0.38f * (1.0f - clock_.lift()) * energy_ + 0.2f * kick_.v;
    glow(buf_, LampX, LampY + 1.0f, 13.0f, RGB{130, 92, 44} * lamp);
    rect(buf_, 44, 92, 47, 95, lerp(RGB{255, 190, 90}, RGB{255, 246, 210}, lamp));
    // Its light on the water in front of the mole.
    for (int y = 110; y < Side; ++y) {
        const float wide = 1.5f + 0.25f * (y - 110), shift = 1.5f * std::sin(y * 1.3f + waves_ * 2.2f);
        if ((y + static_cast<int>(waves_ * 3.0f)) % 3 == 0)
            continue;
        for (int x = static_cast<int>(LampX + shift - wide); x <= static_cast<int>(LampX + shift + wide); ++x)
            buf_.add(x, y, RGB{150, 100, 46} * (0.55f * lamp * (1.0f - (y - 110) / 22.0f)));
    }
    // Surf along the wall and the mole.
    for (const auto& [x, y] : foot_) {
        const float n = SceneryKit::noise(x * 0.35f + waves_ * 0.8f, waves_ * 0.9f, 401);
        const float high = (0.8f + 2.6f * swell_.v + 1.2f * energy_) * n * 1.5f;
        for (int k = -1; k < static_cast<int>(high) + 1; ++k)
            buf_.mix(x, y - k, RGB{204, 218, 220} + RGB{40, 40, 40} * lightning, k < 0 ? 0.45f : 0.80f - 0.16f * k);
    }
}

// A trawler heads for the harbour through the swell.
void AudioStormFrontScene::draw_trawler(float lightning)
{
    // r hull, R waterline, w white, d dark, g wheelhouse glass, m mast, y lamp
    static constexpr std::array<const char*, 15> Art{
        ".......y.............", ".......m.............", ".......mm............", "......m.m............", ".....m..m..wwwww.....",
        ".....m..m..wdddw.....", "....m...m..wggdw.....", "....m...m..wggwww....", "...mm...m.wwwwwww..w.", "wwwwwwwwwwwwwwwwwwwww",
        "rrrrrrrrrrrrrrrrrrrr.", ".rrrrrrrrrrrrrrrrrrr.", ".rrrrrrrrrrrrrrrrrr..", "..RRRRRRRRRRRRRRRR...", "...RRRRRRRRRRRRRR...."};
    const float ride = waves_ * 1.1f, tilt = 0.10f * std::sin(ride + 0.7f) * (0.6f + 0.6f * energy_ + 0.5f * swell_.v);
    const float cx = 19.0f + 5.0f * std::sin(time_ * 0.07f), cy = 103.0f + (1.0f + 1.1f * energy_ + 1.2f * swell_.v) * std::sin(ride);
    for (int y = 0; y < 15; ++y)
        for (int x = 0; x < 21; ++x) {
            const char c = Art[static_cast<size_t>(y)][x];
            if (c == '.')
                continue;
            const float shade = 1.0f - 0.016f * x - (y > 10 ? 0.10f * (y - 10) : 0.0f);
            const RGB col = c == 'r'   ? RGB{186, 62, 48}
                            : c == 'R' ? RGB{70, 34, 44}
                            : c == 'w' ? RGB{196, 190, 180}
                            : c == 'd' ? RGB{84, 86, 98}
                            : c == 'g' ? RGB{255, 206, 120}
                            : c == 'y' ? RGB{255, 240, 200}
                                       : RGB{92, 78, 78};
            const float rx = x - 10.0f, ry = y - 12.0f;
            const bool lamp = c == 'g' || c == 'y';
            buf_.set(static_cast<int>(std::lround(cx + rx - ry * tilt)), static_cast<int>(std::lround(cy + ry + rx * tilt)),
                     lamp ? col : col * (0.72f * shade) + RGB{44, 48, 64} * lightning);
        }
    glow(buf_, cx - 3.0f + 12.0f * tilt, cy - 12.0f, 6.0f, RGB{120, 104, 76});
    glow(buf_, cx + 3.0f, cy - 4.0f, 6.0f, RGB{90, 56, 20});
    // Bow wave.
    for (int x = -11; x <= 11; ++x) {
        const float n = SceneryKit::noise(x * 0.5f + waves_ * 2.0f, waves_, 402);
        const int y = static_cast<int>(std::lround(cy + 2.0f + x * tilt));
        for (int k = 0; k < 1 + static_cast<int>(2.4f * n); ++k) buf_.mix(static_cast<int>(cx) + x, y - k + 1, RGB{200, 216, 216}, 0.75f);
        buf_.mix(static_cast<int>(cx) + x, y + 2, RGB{20, 44, 58}, 0.6f);
    }
}

void AudioStormFrontScene::draw_rain(float dt, float lightning, float treble)
{
    const float share = std::clamp((0.34f + 0.75f * treble) * 0.55f * rainAmount_->get(), 0.0f, 1.0f) * render_quality_scale();
    const int active = static_cast<int>(static_cast<float>(rain_.size()) * share);
    constexpr float Slant = 0.34f;
    for (int i = 0; i < active; ++i) {
        auto& r = rain_[static_cast<size_t>(i)];
        const float fall = dt * (95.0f + 70.0f * r.speed);
        r.y += fall;
        r.x += fall * Slant;
        if (r.y > Side) {
            r.y -= Side + 6.0f;
            r.x = rnd() * Side;
        }
        if (r.x > Side)
            r.x -= Side;
        const float a = (0.20f + 0.22f * lightning) * r.speed;
        const int length = r.speed > 0.95f ? 5 : 3;
        for (int k = 0; k < length; ++k) buf_.mix(static_cast<int>(r.x - Slant * k), static_cast<int>(r.y) - k, RGB{188, 206, 224}, a);
    }
}

bool AudioStormFrontScene::render(rgb_matrix::FrameCanvas* canvas)
{
    AudioState::Snapshot audio;
    float dt = 0;
    const bool keep = begin_or_rest(audio, dt);
    if (landAt_.empty())
        init_world();
    spectrum_.update(audio, dt, 0.06f, 0.32f);
    clock_.update(audio, dt);
    energy_ += (std::clamp(spectrum_.level * 2.0f, 0.0f, 1.0f) - energy_) * (1.0f - std::exp(-dt / 0.7f));

    const float kick = feature(audio, AudioProtocol::Feature::Kick), snare = feature(audio, AudioProtocol::Feature::Snare);
    const float rate = boltRate_->get();
    sinceStrike_ += dt;
    // Bolts land on strong hits, more often in loud passages. A quiet storm
    // still sends one now and then, with or without a beat to follow.
    if (events_.onsetHit && sinceStrike_ > 2.2f / rate &&
        rnd() < (0.10f + 0.35f * std::max(kick, snare) + 0.25f * spectrum_.level) * rate) {
        strike(4.0f + 84.0f * rnd());
        flash_.hit(0.55f + 0.2f * rnd());
    }
    else if (sinceStrike_ > 9.0f / rate) {
        strike(4.0f + 84.0f * rnd());
        flash_.hit(0.45f);
    }
    if ((events_.beatHit && rnd() < 0.5f) || rnd() < dt * 0.22f) {
        if (cloudFlashes_.size() < 5)
            cloudFlashes_.push_back({rnd() * Side, 6.0f + 32.0f * rnd(), 13.0f + rnd() * 11.0f, 1.0f});
    }
    if (events_.onsetHit && kick > 0.35f) {
        kick_.hit(kick);
        swell_.hit(0.45f + 0.5f * kick);
        // Spray leaps up where the waves break on the mole.
        const int n = static_cast<int>(4 + 9 * kick);
        for (int i = 0; i < n && spray_.size() < 150; ++i) {
            const auto& f = foot_[static_cast<size_t>(rnd() * 0.45f * static_cast<float>(foot_.size() - 1))];
            spray_.push_back({f.first + 0.5f, static_cast<float>(f.second), (rnd() - 0.35f) * 13.0f,
                              -(20.0f + 26.0f * rnd()) * (0.6f + 0.6f * kick), 1.0f});
        }
    }
    if (events_.dropHit) {
        strike(10.0f + 30.0f * rnd());
        strike(52.0f + 34.0f * rnd());
        flash_.hit(0.8f);
        swell_.hit();
    }
    if (events_.dropHit || events_.sectionHit)
        palette_.next();
    flash_.decay(dt, 0.24f);
    kick_.decay(dt, 0.22f);
    swell_.decay(dt, 0.9f);
    palette_.update(dt, 2.0f);
    for (auto& b : bolts_) b.life -= dt / 0.45f;
    std::erase_if(bolts_, [](const Bolt& b) { return b.life <= 0.0f; });
    for (auto& f : cloudFlashes_) f.life -= dt / 0.55f;
    std::erase_if(cloudFlashes_, [](const CloudFlash& f) { return f.life <= 0.0f; });
    waves_ += dt * (0.9f + 0.8f * energy_ + 0.5f * swell_.v);
    const float lightning = std::min(1.0f, flash_.v);

    draw_sky(lightning);
    draw_sea(lightning);
    draw_village(lightning);
    draw_trawler(lightning);
    for (auto& sp : spray_) {
        sp.vy += 62.0f * dt;
        sp.x += sp.vx * dt;
        sp.y += sp.vy * dt;
        sp.life -= dt / 1.1f;
        buf_.mix(static_cast<int>(sp.x), static_cast<int>(sp.y), RGB{216, 228, 230}, std::clamp(sp.life * 1.2f, 0.0f, 0.9f));
    }
    std::erase_if(spray_, [](const Spray& sp) { return sp.life <= 0.0f; });
    draw_rain(dt, lightning, spectrum_.band(0.55f, 1.0f));

    present_picture(canvas);
    return keep;
}

SceneDescriptor AudioStormFrontScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "storm";
    d.tags = {"music",         "rock",           "metal",     "storm",     "weather", "coast",          "sea",
              "village",       "fits:storm",     "fits:rain", "lightning", "night",   "audio-reactive", "beat-driven",
              "drop-reactive", "music-showcase", "style:rock"};
    d.intensity = 0.72f;
    d.motion = 0.55f;
    d.music_affinity = 0.95f;
    d.performance_cost = 0.55f;
    return d;
}
}  // namespace Scenes
