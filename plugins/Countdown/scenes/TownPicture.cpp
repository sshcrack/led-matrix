#include "TownPicture.h"

#include "shared/matrix/environment/paint.h"
#include "shared/matrix/painter/Painter.h"

using namespace Painting;

namespace TownPicture {
namespace {
constexpr Rgb kWarm{1.0f, 0.72f, 0.36f}, kPale{1.0f, 0.86f, 0.58f}, kSnow{0.94f, 0.96f, 1.0f};

struct House {
    int x0, x1, eaves, ridge;
    Rgb wall, roof;
    Texture kind;
    bool gable;  // the gable faces the square
};
constexpr House kHouses[] = {
    {-5, 15, 97, 84, {0.70f, 0.32f, 0.26f}, {0.36f, 0.24f, 0.30f}, Texture::Brick, false},
    {16, 32, 95, 83, {0.90f, 0.70f, 0.42f}, {0.42f, 0.24f, 0.24f}, Texture::Plaster, true},
    {33, 54, 99, 88, {0.44f, 0.56f, 0.72f}, {0.32f, 0.28f, 0.38f}, Texture::Plaster, false},
    {55, 70, 96, 84, {0.86f, 0.80f, 0.68f}, {0.48f, 0.24f, 0.22f}, Texture::Plaster, true},
    {71, 88, 99, 87, {0.62f, 0.30f, 0.30f}, {0.32f, 0.26f, 0.34f}, Texture::Brick, false},
    {89, 105, 98, 88, {0.56f, 0.64f, 0.46f}, {0.40f, 0.24f, 0.26f}, Texture::Plaster, false},
};

void paint_gable(Painter& p, const House& h, uint32_t seed)
{
    const float cx = (h.x0 + h.x1) * 0.5f, half = (h.x1 - h.x0) * 0.5f + 1.0f;
    const int tall = h.eaves - h.ridge;
    for (int j = 0; j <= tall; ++j) {
        const float reach = half * (j + 0.6f) / tall;
        for (int x = static_cast<int>(std::floor(cx - reach)); x <= static_cast<int>(std::ceil(cx + reach)); ++x) {
            const float edge = reach - std::fabs(x - cx);
            const int y = h.ridge + j;
            if (edge < 1.3f)
                p.dot(x, y, scale(kSnow, 0.92f + 0.08f * grain(x, y)));
            else if (edge < 2.3f)
                p.dot(x, y, scale(h.roof, 0.8f));
            else
                p.dot(x, y, scale(h.wall, Painter::texture(h.kind, x, y, seed) * 0.92f));
        }
    }
    p.window(static_cast<int>(cx) - 1, h.eaves - 5, 3, 4, scale(h.wall, 0.6f), kPale, 1.0f, false);
}
}  // namespace

Environment::Look winter_night()
{
    Environment::Conditions c;
    c.forced_time = Environment::TimeOfDay::Night;
    c.forced_weather = Environment::Weather::Clear;
    c.forced_season = Environment::Season::Winter;
    auto look = Environment::target_look(c, {}, {}, Environment::TimeChoice::AUTO, Environment::WeatherChoice::AUTO,
                                         Environment::SeasonChoice::AUTO);
    look.snow_cover = 1.0f;
    look.wind = 0.12f;
    return look;
}

void paint(Canvas& cv, std::vector<uint8_t>& sky, const Environment::Look& look)
{
    // Deep blue overhead, violet and a warm glow of the town above the roofs.
    for (int y = 0; y < kSize; ++y) {
        const float v = std::min(1.0f, y / 96.0f);
        const Rgb c = v < 0.55f ? mix({0.030f, 0.045f, 0.165f}, {0.125f, 0.100f, 0.330f}, v / 0.55f)
                                : mix({0.125f, 0.100f, 0.330f}, {0.520f, 0.270f, 0.360f}, (v - 0.55f) / 0.45f);
        for (int x = 0; x < kSize; ++x)
            cv.set(x, y, scale(c, 0.88f + 0.24f * soft_noise(x * 0.04f + y * 0.03f, y * 0.16f, 12) + 0.03f * (grain(x, y, 2) - 0.5f)));
    }
    const auto open = cv.px;
    Painter p(cv, look);
    p.side = 1.0f;

    // Roofs further back dissolve in the lit haze.
    p.depth = 0.35f;
    p.fill = {0.22f, 0.17f, 0.24f};
    for (int i = 0; i < 9; ++i) {
        const int x = i * 15 - 6, top = 80 + 3 * (i * 7 % 3);
        p.roof(top, x + 4, x + 9, top + 8, x - 1, x + 14, {0.38f, 0.32f, 0.44f}, false, 30U + i);
        p.box(x, top + 9, x + 13, 104, {0.34f, 0.30f, 0.42f});
        if (i % 2)
            p.box(x + 9, top - 2, x + 11, top + 4, {0.36f, 0.28f, 0.36f});
    }

    // The church tower with its clock, the one thing that rises into the sky.
    p.depth = 0.08f;
    p.fill = {0.24f, 0.16f, 0.15f};
    const Rgb stone{0.74f, 0.64f, 0.60f}, copper{0.26f, 0.48f, 0.44f};
    p.wall(106, 68, 121, kSquare, stone, Texture::Stone, 8);
    for (int j = 0; j < 23; ++j) {
        const float half = 0.6f + j * 0.33f;
        for (int x = static_cast<int>(std::floor(114.0f - half)); x < static_cast<int>(std::ceil(114.0f + half)); ++x) {
            const bool snow = x >= static_cast<int>(114.0f + half) - 1 || grain(x, j, 6) > 0.86f;
            p.dot(x, 45 + j, snow ? scale(kSnow, 0.9f) : scale(copper, (x > 114 ? 1.25f : 0.85f) * (j % 4 == 3 ? 0.75f : 1.0f)));
        }
    }
    p.lamp(113, 43, kPale, 1.0f);
    p.lamp(114, 43, kPale, 1.0f);
    p.lamp(113, 44, kWarm, 0.8f);
    p.lamp(114, 44, kWarm, 0.8f);
    p.box(105, 67, 122, 67, scale(stone, 1.3f));
    p.snow_ledge(105, 122, 66);
    for (int y = -7; y <= 7; ++y)
        for (int x = -7; x <= 7; ++x) {
            const float d = std::sqrt((x + 0.5f) * (x + 0.5f) + (y + 0.5f) * (y + 0.5f));
            if (d < 6.6f)
                p.lamp(static_cast<int>(kClock.x) + x, static_cast<int>(kClock.y) + y, d > 5.4f ? Rgb{0.62f, 0.34f, 0.18f} : kPale, 1.0f);
        }
    p.window(109, 90, 3, 8, scale(stone, 0.7f), kWarm, 1.0f, false);
    p.window(116, 90, 3, 8, scale(stone, 0.7f), kWarm, 1.0f, false);
    p.box(110, 105, 117, kSquare, scale(stone, 0.5f));
    p.box(111, 106, 116, kSquare, {0.46f, 0.26f, 0.16f});
    p.wall(122, 92, 128, kSquare, scale(stone, 0.9f), Texture::Stone, 9);
    p.snow_ledge(122, 127, 91);

    // Old houses round the square, a light in most of the rooms.
    p.depth = 0.03f;
    p.fill = {0.26f, 0.17f, 0.13f};
    uint32_t seed = 40;
    for (const auto& h : kHouses) {
        ++seed;
        if (!h.gable) {
            p.wall(h.x1 - 6, h.ridge - 4, h.x1 - 4, h.ridge + 4, scale(h.wall, 0.8f), Texture::Brick, seed);
            p.snow_ledge(h.x1 - 6, h.x1 - 4, h.ridge - 5);
        }
        p.wall(h.x0, h.eaves, h.x1, kSquare, h.wall, h.kind, seed);
        if (h.gable)
            paint_gable(p, h, seed);
        else {
            p.roof(h.ridge, h.x0 + 2, h.x1 - 2, h.eaves, h.x0 - 1, h.x1 + 1, h.roof, false, seed);
            p.snow_ledge(h.x0 - 1, h.x1 + 1, h.eaves, true);
        }
        const int door = (h.x0 + h.x1) / 2 - 1;
        for (int x = h.x0 + 3; x + 3 < h.x1; x += 6) {
            const float on = hash01(seed * 3U + static_cast<uint32_t>(x)) > 0.20f ? 1.0f : 0.12f;
            p.window(x, h.eaves + 3, 3, 4, scale(h.wall, 0.62f), hash01(seed + static_cast<uint32_t>(x)) > 0.5f ? kWarm : kPale, on, false);
            if (std::abs(x + 1 - door) > 4)
                p.window(x, h.eaves + 10, 3, 4, scale(h.wall, 0.62f), kWarm, 1.0f, false);
        }
        p.box(door, kSquare - 6, door + 3, kSquare, {0.30f, 0.17f, 0.12f});
        p.lamp(door + 1, kSquare - 8, kPale, 1.0f);
    }

    // The square under trodden snow, warm where the windows look out.
    p.depth = 0.0f;
    for (int y = kSquare + 1; y < kSize; ++y)
        for (int x = 0; x < kSize; ++x)
            p.dot(x, y,
                  scale({0.70f, 0.74f, 0.88f}, 0.80f + 0.28f * soft_noise(x * 0.14f, y * 0.5f, 21) + 0.10f * (grain(x, y, 22) - 0.5f)));
    for (int i = 0; i < 6; ++i) p.shine(8.0f + 22.0f * i, kSquare + 3.0f, 15.0f, 9.0f, {1.0f, 0.62f, 0.28f}, 0.75f);
    p.shine(113.0f, 80.0f, 17.0f, 17.0f, {1.0f, 0.74f, 0.40f}, 0.45f);

    sky.assign(static_cast<size_t>(kSize * kSize), 0);
    for (int x = 0; x < kSize; ++x)
        for (int y = 0; y < kSquare; ++y) {
            const auto i = static_cast<size_t>(y * kSize + x);
            if (cv.px[i * 3] != open[i * 3] || cv.px[i * 3 + 1] != open[i * 3 + 1])
                break;
            sky[i] = 1;
        }
}
}  // namespace TownPicture
