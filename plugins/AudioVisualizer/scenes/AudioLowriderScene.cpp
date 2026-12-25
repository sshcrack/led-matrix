#include <algorithm>
#include <cmath>

#include "HipHopScenes.h"

namespace Scenes {
using namespace Painting;
using AudioKit::feature;
using Painting::Rgb;

namespace {
constexpr int StreetW = 384;       // length of the shop row; it repeats
constexpr int Pavement = 96;       // shop fronts end here
constexpr int Kerb = 101;          // the wet road starts here
constexpr float GroundY = 118.0f;  // where the tyres touch
constexpr float WheelR = 8.0f;
constexpr float RearX = 34.0f, FrontX = 95.0f;
constexpr float Travel = 9.0f;  // suspension travel before the wheels leave the road
constexpr float ShopSpeed = 13.0f, NearSpeed = 38.0f;
constexpr float NearGap = 128.0f;  // palms and lamps share this spacing

enum Part : uint8_t { None, Paint, Fixed, Glass, Tail, Lamp };

// Outline of the car at rest, facing right: a long sixties two-door.
float roof_line(float x)
{
    if (x < 38)
        return 1e3f;
    if (x < 52)
        return 88.0f - 14.0f * std::sin((x - 38.0f) / 14.0f * kPi * 0.5f);
    if (x < 71)
        return 73.6f + 0.004f * (x - 60.0f) * (x - 60.0f);
    if (x < 82)
        return 74.0f + (x - 71.0f) * 1.27f;
    return 1e3f;
}
float belt_line(float x)
{
    if (x < 13)
        return 90.5f - (x - 7.0f) * 0.2f;
    if (x > 84)
        return 88.0f + (x - 84.0f) * 0.045f + std::max(0.0f, x - 116.0f) * 0.5f;
    return 88.6f - 0.6f * smoothstep(13.0f, 40.0f, x);
}
}  // namespace

void AudioLowriderScene::register_properties()
{
    add_property(sensitivity_);
    add_property(timing_.bpm);
    add_property(bounce_);
    add_property(underglow_);
}

void AudioLowriderScene::paint_sky()
{
    sky_.resize(128, 128);
    for (int y = 0; y < 104; ++y)
        for (int x = 0; x < 128; ++x) {
            const float v = y / 84.0f + 0.05f * (grain(x, y, 1) - 0.5f);
            const Rgb c = v < 0.5f ? mix({0.07f, 0.08f, 0.24f}, {0.30f, 0.16f, 0.42f}, v / 0.5f)
                                   : mix({0.30f, 0.16f, 0.42f}, {0.98f, 0.45f, 0.36f}, (v - 0.5f) / 0.5f);
            sky_.set(x, y, c);
        }
    for (int i = 0; i < 26; ++i)
        sky_.set(static_cast<int>(hash01(i * 7u + 1u) * 128), static_cast<int>(hash01(i * 11u + 3u) * 26),
                 scale({0.80f, 0.80f, 1.0f}, 0.4f + 0.6f * hash01(i * 5u)));
    paint_cloud_bank(sky_, 4, 44, 0.52f, {0.86f, 0.36f, 0.50f}, {0.26f, 0.14f, 0.38f}, 61, 0.8f);
    paint_cloud_bank(sky_, 34, 70, 0.55f, {1.0f, 0.56f, 0.42f}, {0.58f, 0.24f, 0.44f}, 75, 0.75f);
    sky_.ellipse(104.5f, 17.5f, 6.5f, 6.5f, 0, {1.0f, 0.90f, 0.76f});
    sky_.ellipse(101.8f, 16.0f, 5.6f, 5.6f, 0, {0.17f, 0.12f, 0.32f});
    sky_.glow(105.0f, 18.0f, 20.0f, {0.6f, 0.4f, 0.5f}, 0.30f);
    // Far hills with a few lights.
    for (int x = 0; x < 128; ++x) {
        const int top = 70 - static_cast<int>(12.0f * hill(x * 1.3f, 2.4f));
        for (int y = top; y < 104; ++y) sky_.set(x, y, mix({0.26f, 0.12f, 0.34f}, {0.62f, 0.26f, 0.38f}, (y - top) / 30.0f));
        for (int y = top + 2; y < 76; ++y)
            if (grain(x, y, 9) > 0.965f)
                sky_.set(x, y, {1.0f, 0.72f, 0.42f});
    }
}

// Shops along the boulevard. Their signs are pictures in neon, never words.
void AudioLowriderScene::paint_street()
{
    street_.resize(StreetW, 104);
    neon_.resize(StreetW, 104);
    street_mask_.assign(static_cast<size_t>(StreetW * 104), 0);
    neon_band_.assign(static_cast<size_t>(StreetW * 104), 0);
    Canvas& cv = street_;
    auto cover = [&](int x0, int y0, int x1, int y1) {
        for (int y = std::max(0, y0); y <= y1; ++y)
            for (int x = std::max(0, x0); x <= std::min(StreetW - 1, x1); ++x) street_mask_[static_cast<size_t>(y * StreetW + x)] = 1;
    };
    int band = 0;
    // A glass tube: a bright core in the picture that render() lights.
    auto tube = [&](float x0, float y0, float x1, float y1, Rgb c) {
        const int n = static_cast<int>(std::max(std::fabs(x1 - x0), std::fabs(y1 - y0)) * 1.5f) + 1;
        for (int i = 0; i <= n; ++i) {
            const int x = static_cast<int>(x0 + (x1 - x0) * i / n), y = static_cast<int>(y0 + (y1 - y0) * i / n);
            if (x < 0 || y < 0 || x >= StreetW || y >= 104)
                continue;
            neon_.set(x, y, c);
            neon_band_[static_cast<size_t>(y * StreetW + x)] = static_cast<uint8_t>(band);
            cv.set(x, y, scale(c, 0.32f));
            cover(x, y, x, y);
        }
    };
    auto ring = [&](float cx, float cy, float rx, float ry, Rgb c, float from = 0.0f, float to = kTau) {
        const int n = static_cast<int>((rx + ry) * 2.0f) + 6;
        for (int i = 0; i < n; ++i) {
            const float a = from + (to - from) * i / n, b = from + (to - from) * (i + 1) / n;
            tube(cx + std::cos(a) * rx, cy + std::sin(a) * ry, cx + std::cos(b) * rx, cy + std::sin(b) * ry, c);
        }
    };
    struct Shop {
        int width, top;
        Rgb wall, awning, light;
        Texture kind;
    };
    static constexpr Shop shops[] = {{52, 62, {0.30f, 0.50f, 0.54f}, {0.90f, 0.34f, 0.40f}, {1.0f, 0.78f, 0.46f}, Texture::Plaster},
                                     {40, 51, {0.60f, 0.28f, 0.28f}, {0.24f, 0.56f, 0.52f}, {1.0f, 0.66f, 0.34f}, Texture::Brick},
                                     {58, 66, {0.66f, 0.46f, 0.52f}, {0.30f, 0.34f, 0.64f}, {0.70f, 0.96f, 0.98f}, Texture::Plaster},
                                     {36, 46, {0.38f, 0.32f, 0.52f}, {0.92f, 0.62f, 0.28f}, {1.0f, 0.72f, 0.40f}, Texture::Brick},
                                     {54, 60, {0.70f, 0.50f, 0.34f}, {0.70f, 0.24f, 0.44f}, {1.0f, 0.82f, 0.52f}, Texture::Planks},
                                     {44, 54, {0.34f, 0.44f, 0.36f}, {0.86f, 0.78f, 0.60f}, {1.0f, 0.62f, 0.46f}, Texture::Brick},
                                     {56, 64, {0.56f, 0.30f, 0.44f}, {0.24f, 0.60f, 0.62f}, {1.0f, 0.76f, 0.44f}, Texture::Plaster}};
    int x0 = 0, id = 0;
    for (const auto& s : shops) {
        const int x1 = x0 + s.width - 1;
        cover(x0, s.top, x1, 103);
        for (int y = s.top; y < Pavement; ++y)
            for (int x = x0; x <= x1; ++x) {
                const float night = 0.40f + 0.50f * (y - s.top) / (Pavement - s.top);  // street light from below
                float f = night * Painter::texture(s.kind, x, y, 30 + id);
                if (y == s.top)
                    f *= 1.9f;
                else if (y < s.top + 3)
                    f *= 1.25f;
                else if (y == s.top + 3)
                    f *= 0.5f;
                if (x == x0 || x == x1)
                    f *= 0.55f;
                cv.set(x, y, tinted(scale(s.wall, f), {1.02f, 0.88f, 1.10f}));
            }
        // Rooms upstairs.
        for (int y = s.top + 7; y < 70; y += 11)
            for (int x = x0 + 6; x + 5 < x1; x += 11) {
                const bool on = grain(x, y, 40) > 0.45f;
                fill(cv, x - 1, y - 1, x + 5, y + 6, scale(s.wall, 0.34f));
                for (int j = 0; j < 6; ++j)
                    for (int i = 0; i < 5; ++i)
                        cv.set(x + i, y + j,
                               i == 2 || j == 2 ? scale(s.wall, 0.26f)
                               : on             ? scale({1.0f, 0.70f, 0.36f}, 0.92f - 0.07f * j)
                                                : Rgb{0.16f, 0.16f, 0.32f});
            }
        // Shop window with shelves, a door, a striped awning.
        const int sill = 92, head = 80, door = id % 2 ? x0 + 5 : x1 - 12;
        for (int y = head; y <= sill; ++y)
            for (int x = x0 + 4; x <= x1 - 4; ++x) {
                const bool is_door = x >= door && x < door + 8;
                const float in = 1.02f - 0.030f * (y - head) + 0.10f * (grain(x, y, 50) - 0.5f);
                Rgb c = scale(s.light, in * 0.92f);
                if (!is_door && y > head + 2 && (y - head) % 5 != 0 && grain(x / 3, (y - head) / 5, 52 + id) > 0.35f) {
                    static constexpr Rgb goods[] = {
                        {0.64f, 0.24f, 0.24f}, {0.24f, 0.44f, 0.50f}, {0.80f, 0.52f, 0.22f}, {0.46f, 0.26f, 0.46f}};
                    c = scale(goods[static_cast<size_t>(grain(x / 3, (y - head) / 5, 53) * 3.99f)], 0.95f);
                }
                if ((x - x0 - 4) % 15 == 0 || y == sill || x == door || x == door + 7)
                    c = scale(s.wall, 0.36f);
                cv.set(x, y, c);
            }
        for (int x = door + 1; x < door + 7; ++x)
            for (int y = sill; y < Pavement; ++y) cv.set(x, y, scale(s.light, 0.55f));
        for (int j = 0; j < 7; ++j)
            for (int x = x0 + 2 - j / 3; x <= x1 - 2 + j / 3; ++x) {
                const bool stripe = ((x - x0) / 4) % 2 == 0;
                const Rgb c = stripe ? s.awning : Rgb{0.92f, 0.84f, 0.76f};
                if (j < 6 || (x - x0) % 4 < 3)
                    if (x >= 0 && x < StreetW)
                        cv.set(x, 74 + j, scale(c, (0.86f - 0.07f * j) * (0.94f + 0.12f * grain(x, j, 3))));
            }
        // The sign, on the roof or the wall. Each listens to another band.
        band = id % 6;
        const float cx = x0 + s.width * 0.5f, y = static_cast<float>(s.top);
        const Rgb pink{1.0f, 0.24f, 0.56f}, cyan{0.24f, 0.92f, 1.0f}, gold{1.0f, 0.74f, 0.22f}, green{0.34f, 1.0f, 0.50f};
        for (float px : {cx - 8.0f, cx + 8.0f})
            for (int j = 1; j < 5; ++j)
                cv.set(static_cast<int>(px), s.top - j, {0.12f, 0.08f, 0.18f}),
                    cover(static_cast<int>(px), s.top - j, static_cast<int>(px), s.top - j);
        switch (id) {
            case 0:  // cactus
                tube(cx - 2, y - 4, cx - 2, y - 20, green), tube(cx + 2, y - 4, cx + 2, y - 20, green);
                ring(cx, y - 20, 2, 3, green, kPi, kTau);
                tube(cx - 2, y - 9, cx - 7, y - 9, green), tube(cx - 7, y - 9, cx - 7, y - 15, green);
                tube(cx + 2, y - 11, cx + 7, y - 11, green), tube(cx + 7, y - 11, cx + 7, y - 17, green);
                tube(cx - 11, y - 3, cx + 11, y - 3, pink);
                break;
            case 1:  // crown
                tube(cx - 9, y - 4, cx + 9, y - 4, gold), tube(cx - 9, y - 4, cx - 10, y - 14, gold),
                    tube(cx + 9, y - 4, cx + 10, y - 14, gold);
                tube(cx - 10, y - 14, cx - 5, y - 8, gold), tube(cx - 5, y - 8, cx, y - 16, gold), tube(cx, y - 16, cx + 5, y - 8, gold);
                tube(cx + 5, y - 8, cx + 10, y - 14, gold);
                break;
            case 2:  // drink with a straw
                tube(cx - 7, y - 16, cx + 7, y - 16, cyan), tube(cx - 7, y - 16, cx - 4, y - 4, cyan),
                    tube(cx + 7, y - 16, cx + 4, y - 4, cyan);
                tube(cx - 4, y - 4, cx + 4, y - 4, cyan), tube(cx + 1, y - 16, cx + 5, y - 23, pink),
                    tube(cx + 5, y - 23, cx + 9, y - 23, pink);
                ring(cx - 5, y - 18, 3, 3, gold);
                break;
            case 3:  // record
                ring(cx, y - 12, 9, 9, pink), ring(cx, y - 12, 3, 3, gold);
                ring(cx, y - 12, 6, 6, cyan, 3.6f, 5.0f), ring(cx, y - 12, 6, 6, cyan, 0.5f, 1.9f);
                break;
            case 4:  // flamingo
                ring(cx, y - 11, 5, 3, pink), tube(cx + 5, y - 11, cx + 7, y - 17, pink),
                    ring(cx + 5, y - 19, 2.4f, 2.4f, pink, kPi, kTau + 0.6f);
                tube(cx + 2, y - 18, cx + 2, y - 16, gold), tube(cx - 1, y - 8, cx - 1, y - 2, pink),
                    tube(cx + 1, y - 8, cx + 3, y - 5, pink);
                tube(cx - 10, y - 2, cx + 10, y - 2, cyan);
                break;
            case 5:  // star
                for (int k = 0; k < 5; ++k) {
                    const float a = -kPi * 0.5f + k * kTau * 0.4f, b = a + kTau * 0.4f;
                    tube(cx + std::cos(a) * 9, y - 11 + std::sin(a) * 9, cx + std::cos(b) * 9, y - 11 + std::sin(b) * 9, gold);
                }
                break;
            default:  // palm and sun
                ring(cx + 4, y - 11, 6, 6, gold);
                tube(cx - 5, y - 3, cx - 4, y - 15, cyan);
                for (int k = 0; k < 5; ++k) tube(cx - 4, y - 15, cx - 4 + (k - 2) * 3.0f, y - 18 + std::abs(k - 2) * 2.5f, green);
                break;
        }
        // Tubes along the eaves.
        band = (id + 3) % 6;
        const Rgb trim = id % 3 == 0 ? cyan : id % 3 == 1 ? pink : gold;
        tube(x0 + 3.0f, 72.0f, x1 - 3.0f, 72.0f, trim);
        x0 += s.width;
        ++id;
    }
    // Alley between the last shop and the first one: a fence and a tree.
    cover(x0, 82, StreetW - 1, 103);
    for (int x = x0; x < StreetW; ++x)
        for (int y = 82; y < Pavement; ++y) cv.set(x, y, scale({0.30f, 0.20f, 0.32f}, x % 4 == 3 ? 0.6f : 0.9f + 0.2f * grain(x, y, 3)));
    // Pavement: warm in front of the windows.
    for (int y = Pavement; y < 104; ++y)
        for (int x = 0; x < StreetW; ++x) {
            const Rgb window{cv.at(x, 86)[0], cv.at(x, 86)[1], cv.at(x, 86)[2]};
            const Rgb stone = scale({0.40f, 0.31f, 0.44f}, (x % 13 == 0 ? 0.7f : 1.0f) * (0.80f + 0.24f * grain(x, y, 70)));
            cv.set(x, y, y >= Kerb - 1 ? Rgb{0.50f, 0.42f, 0.54f} : plus(stone, scale(window, 0.24f)));
            cover(x, y, x, y);
        }
    // Every tube throws its colour on the wall behind it.
    for (int y = 0; y < 104; ++y)
        for (int x = 0; x < StreetW; ++x) {
            const float* n = neon_.at(x, y);
            if (n[0] + n[1] + n[2] <= 0.0f)
                continue;
            for (int j = -4; j <= 4; ++j)
                for (int i = -4; i <= 4; ++i) {
                    const int px = x + i, py = y + j;
                    if (px < 0 || py < 0 || px >= StreetW || py >= 104 || !street_mask_[static_cast<size_t>(py * StreetW + px)])
                        continue;
                    const float fall = std::max(0.0f, 1.0f - AudioKit::len(static_cast<float>(i), static_cast<float>(j)) / 4.8f);
                    cv.add(px, py, {n[0], n[1], n[2]}, 0.035f * fall);
                }
        }
}

void AudioLowriderScene::paint_car()
{
    car_.assign(128 * 128, {});
    auto put = [&](int x, int y, Part part, float shade, Rgb own = {}) {
        if (x >= 0 && y >= 0 && x < 128 && y < 128)
            car_[static_cast<size_t>(y * 128 + x)] = {static_cast<uint8_t>(part), shade, own};
    };
    const float wheel_y = GroundY - WheelR;
    for (int y = 70; y < 114; ++y)
        for (int x = 6; x < 123; ++x) {
            const float gx = x + 0.5f, gy = y + 0.5f, belt = belt_line(gx), roof = roof_line(gx);
            // Cabin: roof skin, pillars and glass.
            if (gy >= roof && gy < belt + 1.0f) {
                if (gy < roof + 1.0f)
                    put(x, y, Paint, 1.75f);
                else if (gy < roof + 2.4f && gx > 45 && gx < 75)
                    put(x, y, Paint, 1.05f);
                else if (gy < roof + 3.4f && gx > 44 && gx < 77)
                    put(x, y, Fixed, 0, {0.90f, 0.84f, 0.92f});
                else if (std::fabs(gx - 61.5f) < 0.8f || (gx < 50 && gy < 88 - (gx - 38) * 0.45f) ||
                         gx - 71.0f > (gy - 75.0f) / 1.27f - 0.6f)
                    put(x, y, gx < 50 ? Paint : Fixed, 0.72f, {0.74f, 0.68f, 0.80f});
                else {
                    const float t = (gy - 75.0f) / 13.0f;
                    Rgb g = mix({0.42f, 0.24f, 0.50f}, {0.12f, 0.08f, 0.20f}, t);
                    const float slant = gx + gy * 0.8f;
                    if (std::fmod(slant, 21.0f) < 4.0f)
                        g = plus(g, {0.12f, 0.12f, 0.16f});
                    put(x, y, Glass, 0, g);
                }
                continue;
            }
            const float rocker = 108.5f - std::max(0.0f, 13.0f - gx) * 0.6f - std::max(0.0f, gx - 114.0f) * 0.7f;
            if (gy < belt || gy >= rocker || gx < 7 || gx >= 121)
                continue;
            // Wheel openings, the rear one half covered by a skirt.
            const float dr = std::hypot(gx - RearX, gy - wheel_y), df = std::hypot(gx - FrontX, gy - wheel_y);
            if ((dr < 10.2f && gy > 102.0f) || df < 10.2f) {
                put(x, y, Fixed, 0, df < 10.2f && df > 9.3f ? Rgb{0.80f, 0.74f, 0.84f} : Rgb{0.05f, 0.03f, 0.08f});
                continue;
            }
            const float t = (gy - belt) / (rocker - belt);
            // Candy paint: bright shoulder, a dark waist, light from the road below.
            float shade = t < 0.10f ? 1.70f : t < 0.24f ? 1.22f : t < 0.42f ? 0.94f : t < 0.52f ? 0.62f : t < 0.72f ? 0.80f : 0.52f;
            shade *= 0.97f + 0.08f * grain(x, y, 5);
            if (std::fabs(gx - 61.5f) < 0.6f || std::fabs(gx - 82.5f) < 0.6f)
                shade *= 0.55f;  // door seams
            if (x == 7 || x == 120)
                shade *= 0.7f;
            put(x, y, Paint, shade);
            // Chrome spear, narrowing towards the front, with a white inlay above.
            const float spear = 97.6f - (gx - 60.0f) * 0.012f;
            if (std::fabs(gy - spear) < 0.6f && gx > 11 && gx < 118)
                put(x, y, Fixed, 0, scale({0.98f, 0.92f, 1.0f}, 0.66f + 0.34f * std::fabs(std::sin(gx * 0.17f))));
            else if (gy < spear && gy > spear - 0.6f - 2.6f * (gx - 60.0f) / -48.0f && gx < 58)
                put(x, y, Fixed, 0, {0.96f, 0.86f, 0.78f});
            // Gold leaf scallops on the flanks.
            const float leaf = std::fabs(std::sin((gx - 40.0f) * 0.30f));
            if (gx > 46 && gx < 82 && gy > spear + 1.6f && std::fabs(gy - (spear + 3.0f + 3.4f * leaf)) < 0.55f)
                put(x, y, Fixed, 0, {1.0f, 0.78f, 0.34f});
            if (gy > rocker - 1.6f)
                put(x, y, Fixed, 0, scale({0.90f, 0.84f, 0.96f}, 0.55f + 0.35f * std::fabs(std::sin(gx * 0.11f))));
        }
    // Bumpers, lamps, door handle, mirror.
    for (int x = 4; x <= 11; ++x)
        for (int y = 101; y <= 104; ++y)
            put(x, y, Fixed, 0, y == 101 ? Rgb{1.0f, 0.96f, 1.0f} : y == 104 ? Rgb{0.34f, 0.28f, 0.42f} : Rgb{0.72f, 0.66f, 0.78f});
    for (int x = 115; x <= 123; ++x)
        for (int y = 100; y <= 103; ++y)
            put(x, y, Fixed, 0, y == 100 ? Rgb{1.0f, 0.96f, 1.0f} : y == 103 ? Rgb{0.34f, 0.28f, 0.42f} : Rgb{0.72f, 0.66f, 0.78f});
    for (int y = 92; y <= 96; ++y) {
        put(7, y, Tail, 1), put(8, y, Tail, 0.8f);
        put(119, y, Lamp, 1), put(120, y, Lamp, 1), put(118, y, Fixed, 0, {0.84f, 0.78f, 0.88f});
    }
    for (int x = 64; x <= 67; ++x) put(x, 92, Fixed, 0, {1.0f, 0.95f, 1.0f});
    put(80, 86, Fixed, 0, {0.92f, 0.86f, 0.96f}), put(81, 86, Fixed, 0, {0.92f, 0.86f, 0.96f});
}

void AudioLowriderScene::hit(Axle& a, float amount)
{
    a.vel += amount * 10.0f * bounce_->get();
}

void AudioLowriderScene::step(Axle& a, float target, float dt, float x)
{
    // Hydraulic ram: a stiff spring towards the target height, gravity takes
    // over once the wheels have left the road.
    const float above = std::max(0.0f, a.lift - Travel);
    const float accel = -60.0f * (std::min(a.lift, Travel) - target) - 6.0f * a.vel - (above > 0.0f ? 140.0f : 0.0f);
    a.vel += accel * dt;
    a.lift += a.vel * dt;
    if (a.lift < -1.5f) {
        if (a.vel < -45.0f)
            for (int i = 0; i < 10; ++i)
                sparks_.push_back(
                    {x + (rnd() - 0.5f) * 10.0f, 110.5f, -(30.0f + rnd() * 50.0f), -(10.0f + rnd() * 30.0f), 0.3f + rnd() * 0.4f});
        a.lift = -1.5f;
        a.vel = -a.vel * 0.25f;
    }
    a.air = std::max(0.0f, a.lift - Travel);
}

// Shops, palms, street lamps, the wet road.
void AudioLowriderScene::draw_street()
{
    std::array<float, 6> lights;
    for (size_t b = 0; b < lights.size(); ++b)
        lights[b] = std::min(1.0f, 0.42f + 0.62f * spectrum_.band(b / 6.0f, (b + 1) / 6.0f) + 0.22f * beat_.v + 0.25f * drop_.v);
    const int from = static_cast<int>(scroll_) % StreetW;
    for (int y = 18; y < 104; ++y)
        for (int x = 0; x < 128; ++x) {
            const int sx = (x + from) % StreetW;
            const size_t i = static_cast<size_t>(y * StreetW + sx);
            if (!street_mask_[i])
                continue;
            const float *c = &street_.px[i * 3], *n = &neon_.px[i * 3];
            float* p = frame_.at(x, y);
            const float on = lights[neon_band_[i]];
            for (int k = 0; k < 3; ++k) p[k] = std::min(1.0f, c[k] + n[k] * on);
        }
    // Palms and lamps slide by between the shops and the car.
    const float nearness = std::fmod(scrollNear_, NearGap);
    for (int k = 0; k < 3; ++k) {
        const float px = k * NearGap - nearness + 20.0f;
        if (px > -26 && px < 154) {
            const float sway = std::sin(time_ * 0.9f + k) * 1.2f, top = 26.0f, tx = px + 4.0f + sway;
            for (int y = static_cast<int>(top); y < Kerb; ++y) {
                const float t = (Kerb - y) / (Kerb - top), x = px + (4.0f + sway) * t * t;
                for (int i = -1; i <= 1; ++i) {
                    const float ring = y % 3 == 0 ? 0.65f : 1.0f;
                    frame_.set(static_cast<int>(x) + i, y, scale(i > 0 ? Rgb{0.48f, 0.22f, 0.36f} : Rgb{0.20f, 0.11f, 0.24f}, ring));
                }
            }
            for (int f = 0; f < 9; ++f) {
                const float a = -kPi - 0.35f + f * (kPi + 0.7f) / 8.0f, reach = 15.0f + 2.5f * std::sin(f * 1.9f);
                for (float s = 0.05f; s < 1.0f; s += 0.055f) {
                    const float fx = tx + std::cos(a) * reach * s, fy = top + std::sin(a) * reach * s * 0.62f + 10.0f * s * s;
                    const int hang = static_cast<int>(3.2f * std::sin(s * kPi) + 1.0f);
                    const Rgb leaf = f % 2 ? Rgb{0.13f, 0.24f, 0.30f} : Rgb{0.18f, 0.32f, 0.34f};
                    frame_.set(static_cast<int>(fx), static_cast<int>(fy), {0.42f, 0.44f, 0.42f});
                    for (int j = 1; j <= hang; ++j) frame_.set(static_cast<int>(fx), static_cast<int>(fy) + j, leaf);
                }
            }
        }
        const float lx = px + NearGap * 0.5f;
        if (lx > -20 && lx < 148) {
            const int x = static_cast<int>(lx);
            for (int y = 50; y < Kerb; ++y) frame_.set(x, y, {0.14f, 0.10f, 0.20f}), frame_.set(x + 1, y, {0.40f, 0.30f, 0.44f});
            for (int i = 0; i < 8; ++i) frame_.set(x - i, 49 - (i > 1 && i < 7), {0.24f, 0.18f, 0.30f});
            fill(frame_, x - 10, 49, x - 6, 50, {1.0f, 0.90f, 0.66f});
            frame_.glow(x - 8.0f, 51.0f, 15.0f, {1.0f, 0.62f, 0.32f}, 0.55f);
        }
    }
}

void AudioLowriderScene::draw_car(Rgb candy, Rgb glow, float glow_level)
{
    const float treble = spectrum_.band(0.6f, 1.0f), nod = beat_.v * 1.4f;
    const float street_lamp = std::fmod(20.0f + NearGap * 0.5f - 8.0f - std::fmod(scrollNear_, NearGap) + NearGap, NearGap);
    auto lift_at = [&](float gx) { return rear_.lift + (front_.lift - rear_.lift) * (gx - RearX) / (FrontX - RearX); };
    const uint32_t twinkle = static_cast<uint32_t>(time_ * 6.0f) * 13u;
    for (int x = 3; x < 125; ++x) {
        const int lift = static_cast<int>(std::lround(lift_at(x + 0.5f)));
        for (int ry = 70; ry < 114; ++ry) {
            const auto& q = car_[static_cast<size_t>(ry * 128 + x)];
            const int y = ry - lift;
            if (q.part == None || y < 0 || y > 127)
                continue;
            Rgb c;
            switch (q.part) {
                case Paint: {
                    c = scale(candy, std::min(1.0f, q.shade));
                    if (q.shade > 1.0f)
                        c = mix(c, {1.0f, 0.90f, 0.92f}, (q.shade - 1.0f) * 0.62f);
                    const float d = x - street_lamp - (ry - 90) * 0.5f;  // the street lamps slide along the paint
                    c = plus(c, scale({1.0f, 0.78f, 0.56f}, 0.55f * std::max(0.0f, 1.0f - std::fabs(d) / 5.0f)));
                    const float flake = hash01(static_cast<uint32_t>(x * 92821 + ry * 68917) + twinkle);
                    if (flake > 0.94f)
                        c = plus(c, scale({1, 1, 1}, (flake - 0.94f) * 8.0f * (0.2f + treble)));
                    if (ry > 103)
                        c = plus(c, scale(glow, 0.30f * glow_level));
                    break;
                }
                case Glass: {
                    c = q.own;
                    // Two people low in their seats, nodding.
                    for (const float hx : {56.5f, 69.5f}) {
                        const float hy = 81.5f + (hx > 60 ? nod : beat_.v * 0.7f), dx = x + 0.5f - hx, dy = ry + 0.5f - hy;
                        if (dx * dx + dy * dy < 6.5f)
                            c = dy < -0.6f ? (hx > 60 ? Rgb{0.90f, 0.82f, 0.74f} : Rgb{0.72f, 0.20f, 0.30f}) : Rgb{0.46f, 0.26f, 0.22f};
                        else if (hx > 60 && dy > -1.4f && dy < 0.0f && dx > 0 && dx < 4.2f)
                            c = {0.90f, 0.82f, 0.74f};  // brim of the hat
                        else if (std::fabs(dx) < 4.2f && dy > 2.4f)
                            c = hx > 60 ? Rgb{0.20f, 0.30f, 0.44f} : Rgb{0.52f, 0.36f, 0.24f};
                    }
                    break;
                }
                case Tail:
                    c = {1.0f, 0.16f, 0.16f};
                    break;
                case Lamp:
                    c = {1.0f, 0.95f, 0.80f};
                    break;
                default:
                    c = q.own;
                    break;
            }
            frame_.set(x, y, {std::min(1.0f, c.r), std::min(1.0f, c.g), std::min(1.0f, c.b)});
        }
        // Rams and frame show under the raised body.
        for (const float ax : {RearX, FrontX})
            if (std::fabs(x + 0.5f - ax) < 1.2f)
                for (int y = 108 - lift; y < 110; ++y) frame_.set(x, y, {0.70f, 0.64f, 0.76f});
    }
    frame_.glow(7.0f, 94.0f - lift_at(7.0f), 7.0f, {1.0f, 0.12f, 0.14f}, 0.55f);
    frame_.glow(121.0f, 94.0f - lift_at(121.0f), 9.0f, {1.0f, 0.86f, 0.60f}, 0.55f);

    // Wheels: whitewalls, wire spokes, a gold knock-off.
    for (const float cx : {RearX, FrontX}) {
        const float cy = GroundY - WheelR - (cx < 64 ? rear_.air : front_.air);
        for (int y = static_cast<int>(cy - WheelR); y <= static_cast<int>(cy + WheelR); ++y)
            for (int x = static_cast<int>(cx - WheelR); x <= static_cast<int>(cx + WheelR); ++x) {
                const float dx = x + 0.5f - cx, dy = y + 0.5f - cy, d = std::sqrt(dx * dx + dy * dy);
                if (d > WheelR)
                    continue;
                Rgb c{0.07f, 0.05f, 0.10f};
                if (d < 1.7f)
                    c = {1.0f, 0.80f, 0.36f};
                else if (d < 4.6f) {
                    const float spoke = std::sin((std::atan2(dy, dx) - wheel_) * 5.0f);
                    c = spoke > 0.1f ? Rgb{0.92f, 0.86f, 0.96f} : Rgb{0.34f, 0.26f, 0.40f};
                }
                else if (d < 5.4f)
                    c = {0.62f, 0.54f, 0.66f};
                else if (d < 6.9f)
                    c = scale({0.98f, 0.94f, 0.92f}, dy > 0 ? 0.84f : 1.0f);
                frame_.set(x, y, c);
            }
    }
}

bool AudioLowriderScene::render(rgb_matrix::FrameCanvas* canvas)
{
    AudioState::Snapshot audio;
    float dt = 0;
    canvas->Clear();
    if (!begin_frame(audio, dt))
        return false;
    if (sky_.w == 0) {
        paint_sky();
        paint_street();
        paint_car();
    }
    spectrum_.update(audio, dt, 0.04f, 0.22f);

    const float kick = feature(audio, AudioProtocol::Feature::Kick), bass = spectrum_.band(0.0f, 0.18f);
    if (timing_.hit(frame_context(), events_.beatHit)) {
        beat_.hit();
        // Hitting the switches: front, back, front, back; a hard kick lifts both.
        if (kick > 0.7f) {
            hit(front_, 5.0f);
            hit(rear_, 5.0f);
        }
        else if (beatCount_ % 2 == 0)
            hit(front_, 3.0f + 2.0f * kick);
        else
            hit(rear_, 3.0f + 2.0f * kick);
        ++beatCount_;
    }
    if (events_.onsetHit && kick > 0.5f)
        kick_.hit(kick);
    if (events_.dropHit) {
        drop_.hit();
        hit(front_, 23.0f);  // the big front hop: the front wheels leave the road
        paint_.next();
    }
    beat_.decay(dt, 0.2f);
    kick_.decay(dt, 0.14f);
    glowPulse_.hit(std::max(bass * 0.8f, kick_.v));
    glowPulse_.decay(dt, 0.35f);
    drop_.decay(dt, 1.6f);
    paint_.update(dt, 2.5f);
    const float sit = 0.2f + bass * 2.0f * bounce_->get();
    step(front_, sit, dt, FrontX);
    step(rear_, sit * 0.8f, dt, RearX);
    scroll_ = std::fmod(scroll_ + dt * ShopSpeed, static_cast<float>(StreetW));
    scrollNear_ = std::fmod(scrollNear_ + dt * NearSpeed, NearGap * 48.0f);
    wheel_ = std::fmod(wheel_ + dt * NearSpeed / WheelR, kTau);

    frame_ = sky_;
    draw_street();
    for (int y = Kerb; y < 128; ++y)
        for (int x = 0; x < 128; ++x)
            frame_.set(x, y, scale({0.13f, 0.10f, 0.19f}, 0.85f + 0.3f * grain(x + static_cast<int>(scrollNear_), y, 80)));
    const Rgb candy = hue(paint_.value, 0.80f, 0.96f), glow = hue(paint_.value - 145.0f, 0.78f, 1.0f);
    const float level = underglow_->get() ? 0.30f + 0.70f * glowPulse_.v : 0.0f;

    // --- the wet road mirrors shops, car and lamps in broken strips ---
    mirror_.resize(128);
    auto reflect = [&](int y0, int y1, int edge, float strength) {
        for (int y = y0; y < y1; ++y) {
            const int source = std::max(0, edge - (y - y0) * 3);
            const int shift = static_cast<int>(std::lround(1.6f * std::sin(y * 1.7f + time_ * 2.2f)));
            for (int x = 0; x < 128; ++x) {
                const float* p = frame_.at(std::clamp(x + shift, 0, 127), source);
                mirror_[static_cast<size_t>(x)] = {p[0], p[1], p[2]};
            }
            // Puddles: noise at every eighth pixel, straight lines between.
            std::array<float, 17> puddle;
            for (size_t i = 0; i < puddle.size(); ++i)
                puddle[i] = 0.35f + 0.55f * soft_noise((i * 8.0f + scrollNear_) * 0.06f, y * 0.35f, 90);
            for (int x = 0; x < 128; ++x) {
                const size_t cell = static_cast<size_t>(x / 8);
                const float wet = puddle[cell] + (puddle[cell + 1] - puddle[cell]) * (x % 8) * 0.125f;
                const Rgb &l = mirror_[static_cast<size_t>(std::max(0, x - 1))], &m = mirror_[static_cast<size_t>(x)],
                          &r = mirror_[static_cast<size_t>(std::min(127, x + 1))];
                frame_.add(x, y, {l.r + m.r + r.r, l.g + m.g + r.g, l.b + m.b + r.b}, strength * wet);
            }
        }
    };
    const int front_road = static_cast<int>(GroundY);
    reflect(Kerb, 128, Kerb - 5, 0.26f);
    // Shadow and underglow under the car, a pool of light that swells with the bass.
    const float reach = 9.0f + 3.0f * glowPulse_.v;
    for (int y = 104; y < 128; ++y)
        for (int x = 0; x < 128; ++x) {
            const float u = (x + 0.5f - 64.0f) / 62.0f, v = (y + 0.5f - 116.0f) / (y < 116 ? 12.0f : 7.0f);
            const float dark = 1.0f - u * u * u * u - v * v;
            if (dark > 0.0f)
                frame_.blend(x, y, {0.03f, 0.02f, 0.07f}, std::min(0.85f, dark * 1.6f));
            const float w = (y + 0.5f - 116.0f) / reach, a = (1.0f - u * u) * (1.0f - w * w);
            if (level > 0.0f && a > 0.0f && std::fabs(w) < 1.0f)
                frame_.add(x, y, glow, 0.85f * a * a * level);
        }
    // Headlight on the road ahead: a cone that widens.
    for (int x = 112; x < 128; ++x) {
        const float half = 3.0f + (x - 112) * 0.55f;
        for (int y = 102; y < 126; ++y) {
            const float v = (y - 110.0f + front_.lift * 0.4f) / half;
            frame_.add(x, y, {1.0f, 0.82f, 0.52f},
                       0.34f * std::max(0.0f, 1.0f - v * v) * smoothstep(110.0f, 119.0f, static_cast<float>(x)));
        }
    }
    draw_car(candy, glow, level);
    reflect(front_road, 128, front_road - 2, 0.20f);
    for (int x = 0; x < 128; ++x)
        if (std::fmod(x + scrollNear_, 32.0f) < 15.0f)
            frame_.blend(x, 125, {0.96f, 0.80f, 0.56f}, 0.75f), frame_.blend(x, 126, {0.96f, 0.80f, 0.56f}, 0.45f);
    // --- sparks from a hard landing ---
    for (auto& s : sparks_) {
        s.vy += 120.0f * dt;
        s.x += s.vx * dt;
        s.y += s.vy * dt;
        if (s.y > GroundY) {
            s.y = GroundY;
            s.vy *= -0.3f;
        }
        s.life -= dt;
        frame_.add(static_cast<int>(s.x), static_cast<int>(s.y), {1.0f, 0.75f, 0.30f}, std::clamp(s.life * 4.0f, 0.0f, 1.0f));
    }
    std::erase_if(sparks_, [](const Spark& s) { return s.life <= 0.0f; });
    show(frame_);
    present_picture(canvas);
    return true;
}

SceneDescriptor AudioLowriderScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "lowrider";
    d.tags = {"music",          "street",      "dusk",        "urban",          "car",          "neon",
              "audio-reactive", "beat-driven", "bass-driven", "music-showcase", "style:hiphop", "style:party"};
    d.intensity = 0.5f;
    d.motion = 0.55f;
    d.music_affinity = 1.0f;
    d.performance_cost = 0.35f;
    return d;
}
}  // namespace Scenes
