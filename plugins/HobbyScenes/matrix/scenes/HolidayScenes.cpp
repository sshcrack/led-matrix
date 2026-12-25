#include "HolidayScenes.h"

#include <vector>

#include "Backdrop.h"
#include "Draw.h"
#include "SceneryDraw.h"

using namespace Hobbies;

// Both scenes are painted in the 128x128 art space of Painter.h.
namespace {
Environment::Adapt winter_night()
{
    Environment::Adapt adapt;
    adapt.time = false;    // the lights only work after dark
    adapt.season = false;  // always winter
    adapt.weather_allowed = {Environment::Weather::Clear, Environment::Weather::PartlyCloudy, Environment::Weather::Overcast,
                             Environment::Weather::Fog, Environment::Weather::Snow, Environment::Weather::Drizzle};
    return adapt;
}

constexpr Rgb kWarm{1.0f, 0.72f, 0.36f}, kPale{1.0f, 0.86f, 0.58f}, kSnow{0.94f, 0.96f, 1.0f};
constexpr Rgb kBulbs[] = {{1.0f, 0.80f, 0.42f}, {1.0f, 0.27f, 0.20f}, {0.42f, 1.0f, 0.50f}, {0.40f, 0.62f, 1.0f}, {1.0f, 0.62f, 0.20f}};

// The night over a lit town is blue to violet and warm above the roofs.
void violet_dusk(Canvas& cv, const Environment::Look& look, float horizon, float strength)
{
    for (int y = 0; y < static_cast<int>(horizon); ++y) {
        const float v = y / horizon;
        const Rgb tone = v < 0.55f ? mix({0.07f, 0.07f, 0.20f}, {0.20f, 0.15f, 0.36f}, v / 0.55f)
                                   : mix({0.20f, 0.15f, 0.36f}, {0.52f, 0.30f, 0.38f}, (v - 0.55f) / 0.45f);
        for (int x = 0; x < cv.w; ++x) cv.add(x, y, tone, strength * (1.0f - 0.35f * look.overcast));
    }
}

// Steep gable with snow on both slopes, over a wall x0..x1 that starts at y.
void gable(Painter& p, int x0, int x1, int y, int height, Rgb wall, Texture kind, Rgb roof, uint32_t seed)
{
    const float cx = (x0 + x1) * 0.5f, half = (x1 - x0) * 0.5f + 1.0f;
    for (int j = 0; j <= height; ++j) {
        const float reach = half * (j + 0.6f) / height;
        const int row = y - height + j;
        for (int x = static_cast<int>(std::floor(cx - reach)); x <= static_cast<int>(std::ceil(cx + reach)); ++x) {
            const float edge = reach - std::fabs(x - cx);
            if (edge < 1.2f)
                p.dot(x, row, mix(roof, kSnow, 0.85f * p.look.snow_cover));
            else if (edge < 2.4f)
                p.dot(x, row, scale(roof, 0.75f));
            else
                p.dot(x, row, scale(wall, Painter::texture(kind, x, row, seed) * (0.74f + 0.02f * j)));
        }
    }
}
}  // namespace

// ================================================================ market
namespace {
constexpr float kSquare = 88;      // foot of the houses
constexpr float kStallBase = 112;  // foot of the stalls
constexpr float kTreeX = 64, kTreeBase = 101, kTreeH = 68;
struct Stall {
    int x0, x1;
    Rgb a, b;  // awning stripes
    bool wine;
};
constexpr Stall kStalls[] = {{2, 39, {0.80f, 0.18f, 0.16f}, {0.96f, 0.88f, 0.76f}, false},
                             {89, 126, {0.14f, 0.44f, 0.34f}, {0.96f, 0.88f, 0.76f}, true}};
// Half width of the tree at height v (0 top .. 1 foot), without its ragged edge.
float tree_half(float v)
{
    return kTreeH * 0.27f * v * 0.80f;
}
}  // namespace

ChristmasMarketScene::ChristmasMarketScene()
{
    // Fog only dims the lights here; keep the market clear or snowy.
    auto adapt = winter_night();
    std::erase(adapt.weather_allowed, Environment::Weather::Fog);
    use_environment({Environment::TimeOfDay::Night, Environment::Weather::Snow, Environment::Season::Winter, std::nullopt, std::nullopt}, adapt);
}

void ChristmasMarketScene::initialize(int width, int height)
{
    AudioHobbyScene::initialize(width, height);
    use_art_canvas();
    backdrop_.clear();
    steam_.clear();
    people_.clear();
    for (int i = 0; i < 6; ++i)
        people_.push_back({8.0f + 21.0f * i + 6 * rnd(), 3.4f + 1.6f * rnd(), rnd(), i % 2 ? 1.12f + 0.10f * rnd() : 0.92f + 0.08f * rnd(),
                           i % 2 ? -1.0f : 1.0f, i, i == 1 || i == 4 ? 7.0f : 0.0f});
    std::sort(people_.begin(), people_.end(), [](const Stroller& a, const Stroller& b) { return a.scale < b.scale; });
    for (int i = 0; i < 9; ++i) steam_.push_back({104.0f + 9 * (i % 2), 0.3f * i, hash01(i * 3u)});
}

void ChristmasMarketScene::build_backdrop()
{
    const auto& L = env();
    Canvas bg;
    bg.resize(128, 128);
    const Environment::Surface s{bg.px.data(), 128, 128, 1.0f};
    Environment::paint_sky(s, L, kSquare);
    Environment::paint_moon(s, L, {22, 13}, 4.5f);
    violet_dusk(bg, L, 62, 0.75f);
    Painter p(bg, L);
    p.side = 1.0f;
    const float snow = L.snow_cover;

    // Roofs and the church tower behind the square, soft in the lit haze.
    p.depth = 0.30f;
    p.fill = {0.24f, 0.19f, 0.24f};
    for (int i = 0; i < 9; ++i)
        gable(p, i * 15 - 6, i * 15 + 7, 50 - i % 3 * 3, 11, {0.34f, 0.32f, 0.46f}, Texture::Plaster, {0.30f, 0.30f, 0.46f}, 5U + i);
    const Rgb stone{0.62f, 0.54f, 0.56f};
    p.wall(80, 26, 91, 70, stone, Texture::Stone, 8);
    p.box(79, 25, 92, 25, scale(stone, 1.3f));
    p.snow_ledge(79, 92, 24);
    for (int j = 0; j < 21; ++j) {
        const int half = static_cast<int>((21 - j) * 0.30f);
        for (int x = 85 - half; x <= 86 + half; ++x)
            p.dot(x, 24 - j, mix(scale({0.26f, 0.44f, 0.42f}, x > 86 ? 1.25f : 0.80f), kSnow, x > 86 + half - 2 ? 0.55f * snow : 0.0f));
    }
    p.lamp(85, 2, kPale, 0.9f);
    p.lamp(86, 2, kPale, 0.9f);
    for (int y = -4; y <= 4; ++y)  // the clock: a glowing face, two hands
        for (int x = -4; x <= 4; ++x)
            if (x * x + y * y <= 17)
                p.lamp(86 + x, 33 + y, x * x + y * y >= 12 ? Rgb{0.80f, 0.46f, 0.22f} : kPale, 1.0f);
    for (int j = 0; j < 3; ++j) p.cv.set(86, 33 - j, {0.22f, 0.14f, 0.14f});
    p.cv.set(87, 34, {0.22f, 0.14f, 0.14f});
    p.cv.set(88, 34, {0.22f, 0.14f, 0.14f});
    for (int x : {83, 87}) p.window(x, 44, 2, 6, scale(stone, 0.8f), kWarm, 0.8f, false);
    p.mist(34, 74, 0.26f, 5);

    // Old houses round the square: brick, plaster and timber, snow on the
    // roofs, a light in most of the rooms.
    p.depth = 0.06f;
    p.fill = {0.24f, 0.15f, 0.12f};
    struct House {
        int x0, x1, top, peak;
        Rgb wall, roof;
        Texture kind;
        bool timber;
    };
    static constexpr House houses[] = {{-6, 20, 45, 22, {0.66f, 0.30f, 0.26f}, {0.34f, 0.24f, 0.30f}, Texture::Brick, false},
                                       {21, 42, 38, 19, {0.86f, 0.66f, 0.40f}, {0.38f, 0.22f, 0.24f}, Texture::Plaster, true},
                                       {43, 60, 50, 15, {0.42f, 0.54f, 0.70f}, {0.30f, 0.28f, 0.38f}, Texture::Plaster, false},
                                       {61, 78, 47, 16, {0.72f, 0.42f, 0.36f}, {0.32f, 0.24f, 0.30f}, Texture::Brick, false},
                                       {92, 111, 40, 18, {0.86f, 0.78f, 0.62f}, {0.40f, 0.22f, 0.22f}, Texture::Plaster, true},
                                       {112, 134, 46, 21, {0.50f, 0.62f, 0.52f}, {0.30f, 0.26f, 0.34f}, Texture::Plaster, false},
                                       {79, 91, 56, 11, {0.62f, 0.50f, 0.68f}, {0.30f, 0.26f, 0.36f}, Texture::Plaster, false}};
    for (uint32_t i = 0; i < std::size(houses); ++i) {
        const auto& h = houses[i];
        gable(p, h.x0, h.x1, h.top, h.peak, h.wall, h.kind, h.roof, i + 20);
        p.wall(h.x0, h.top + 1, h.x1, static_cast<int>(kSquare), h.wall, h.kind, i + 20);
        const Rgb beam{0.34f, 0.20f, 0.14f}, frame = mix(h.wall, {0.96f, 0.92f, 0.84f}, 0.6f);
        const int cx = (h.x0 + h.x1) / 2;
        if (h.timber) {
            for (int y = h.top + 1; y < 74; ++y)
                for (int x : {h.x0, h.x0 + 1, cx, cx + 1, h.x1 - 1, h.x1}) p.dot(x, y, scale(beam, 0.8f + 0.3f * grain(x, y / 3)));
            for (int y : {h.top + 1, h.top + 14, h.top + 27})
                for (int x = h.x0; x <= h.x1; ++x) p.dot(x, y, beam);
            for (int j = 0; j < 8; ++j) {
                p.dot(cx - 1 - j, h.top - j + 0, beam);
                p.dot(cx + 2 + j, h.top - j + 0, beam);
            }
        }
        p.window(cx - 1, h.top - h.peak / 2, 4, 5, frame, kWarm, i % 3 == 1 ? 0.0f : 1.0f);
        const int columns = h.x1 - h.x0 > 19 ? 3 : 2, step = (h.x1 - h.x0) / columns;
        for (int row = 0; row < 3; ++row)
            for (int c = 0; c < columns; ++c) {
                const int x = h.x0 + step / 2 - 1 + c * step + (h.timber && c * 2 >= columns ? 1 : 0), y = h.top + 5 + row * 13;
                if (y > 74 || (h.timber && std::abs(x + 1 - cx) < 3))
                    continue;
                const float mood = hash01(i * 31 + row * 7 + c);
                p.window(x, y, 4, 6, frame,
                         mood < 0.35f  ? kPale
                         : mood < 0.9f ? kWarm
                                       : Rgb{0.62f, 0.86f, 0.90f},
                         hash01(i * 17 + row * 5 + c) < 0.22f ? 0.0f : 1.0f);
            }
    }
    p.mist(66, 96, 0.13f, 9);

    // The square: snowed-over cobbles, trodden dark along the middle.
    p.depth = 0.0f;
    p.fill = {0.15f, 0.11f, 0.12f};
    for (int y = static_cast<int>(kSquare); y < 128; ++y) {
        const float v = (y - kSquare) / 40.0f;
        const int course = static_cast<int>(11.0f * std::log(1.0f + v * 2.2f));
        const bool seam = course != static_cast<int>(11.0f * std::log(1.0f + (v + 0.025f) * 2.2f));
        const float size = 2.6f + 4.2f * v;
        for (int x = 0; x < 128; ++x) {
            const float across = (x - 64) / size + 40 + 0.5f * (course % 2);
            const bool joint = seam || fract(across) < 0.9f / size;
            const float cobble = joint ? 0.52f : 0.80f + 0.34f * grain(static_cast<int>(across), course, 3);
            const float trodden =
                smoothstep(0.42f, 0.66f, soft_noise(x * 0.06f, y * 0.13f, 12)) * (0.45f + 0.55f * smoothstep(0.1f, 0.5f, v));
            const float lies = snow * (1.0f - 0.92f * trodden) * (joint ? 1.0f : 0.90f);
            Rgb c = mix(scale({0.48f, 0.42f, 0.46f}, cobble),
                        scale({0.84f, 0.87f, 0.98f}, 0.80f + 0.20f * soft_noise(x * 0.3f, y * 0.5f, 6)), lies);
            p.dot(x, y, c);
        }
    }
    const std::vector<float> above = bg.px;
    p.mirror(static_cast<int>(kSquare), 128, above, [&](int x, int y) {  // meltwater shines between the snow
        const float trodden = smoothstep(0.45f, 0.70f, soft_noise(x * 0.06f, y * 0.13f, 12));
        return (0.20f + 0.35f * L.wetness) * trodden * std::min(1.0f, (y - kSquare) / 10.0f);
    });

    // The great fir with snow on its boughs.
    p.fill = {0.24f, 0.20f, 0.14f};
    bg.ellipse(kTreeX, kTreeBase + 1, 17, 2.6f, 0, {0.03f, 0.03f, 0.06f}, 0.55f);
    p.box(62, 95, 65, 102, {0.32f, 0.20f, 0.13f});
    p.conifer(kTreeX, kTreeBase, kTreeH, 21, {0.10f, 0.34f, 0.20f});
    for (int i = 0; i < 5; ++i) {  // presents at its foot
        static constexpr Rgb paper[] = {
            {0.82f, 0.18f, 0.18f}, {0.22f, 0.46f, 0.80f}, {0.92f, 0.78f, 0.34f}, {0.30f, 0.62f, 0.36f}, {0.84f, 0.84f, 0.90f}};
        const int x = 52 + i * 5, y = 101 + i % 2, w = 3 + i % 2;
        p.box(x, y - w + 1, x + w, y + 1, paper[i]);
        p.box(x + w / 2, y - w + 1, x + w / 2, y + 1, paper[(i + 2) % 5]);
    }

    // Two big stalls: a striped awning, goods in warm light, a keeper.
    for (const auto& st : kStalls) {
        const int base = static_cast<int>(kStallBase), top = base - 31, cx = (st.x0 + st.x1) / 2;
        p.fill = {0.16f, 0.10f, 0.08f};
        bg.ellipse(static_cast<float>(cx), kStallBase + 0.5f, 21, 2.0f, 0, {0.03f, 0.02f, 0.05f}, 0.5f);
        for (int y = top + 8; y < base - 9; ++y)  // the lit inside
            for (int x = st.x0 + 1; x < st.x1; ++x) {
                const float side = std::fabs(x - cx) / 19.0f, down = (y - top - 8) / 14.0f;
                bg.set(x, y, scale({1.0f, 0.66f, 0.32f}, (0.92f - 0.30f * side * side - 0.24f * down) * (x % 4 == 0 ? 0.86f : 1.0f)));
            }
        const Rgb wood{0.48f, 0.31f, 0.20f};
        // Keeper behind the counter in a woolly hat.
        const int kx = st.wine ? cx + 8 : cx - 7;
        bg.ellipse(kx + 0.5f, base - 11.0f, 3.4f, 4.6f, 0, st.wine ? Rgb{0.22f, 0.32f, 0.52f} : Rgb{0.40f, 0.50f, 0.34f});
        bg.ellipse(kx + 0.5f, base - 17.0f, 2.1f, 2.2f, 0, {0.92f, 0.66f, 0.50f});
        bg.ellipse(kx + 0.5f, base - 18.6f, 2.3f, 1.4f, 0, st.wine ? Rgb{0.78f, 0.16f, 0.16f} : Rgb{0.88f, 0.84f, 0.74f});
        bg.set(kx, base - 21, {0.96f, 0.94f, 0.90f});
        // Goods: hearts and stars on ribbons and a row of candles, or a copper
        // kettle, mugs and a tray of doughnuts.
        for (int i = 0; i < 7; ++i) {
            const int x = st.x0 + 4 + i * 5, y = top + 12 + 2 * (i % 2);
            if (std::abs(x - kx) < 4 && y > base - 21)
                continue;
            for (int j = top + 8; j < y - 1; ++j) bg.set(x, j, {0.80f, 0.24f, 0.20f});
            const Rgb g = st.wine ? (i % 3 == 0   ? Rgb{0.86f, 0.20f, 0.18f}
                                     : i % 3 == 1 ? Rgb{0.96f, 0.86f, 0.46f}
                                                  : Rgb{0.30f, 0.46f, 0.78f})
                                  : Rgb{0.50f, 0.24f, 0.10f};
            if (st.wine) {  // glass baubles
                bg.ellipse(x + 0.5f, y + 0.5f, 1.6f, 1.6f, 0, g);
                bg.set(x, y - 0, mix(g, {1, 1, 1}, 0.75f));
            }
            else {  // gingerbread hearts with icing
                for (int px : {x - 1, x + 1}) bg.set(px, y - 1, g);
                for (int px = x - 1; px <= x + 1; ++px) bg.set(px, y, g);
                bg.set(x, y + 1, g);
                bg.set(x, y, {1.0f, 0.92f, 0.90f});
            }
        }
        p.box(st.x0 - 1, base - 9, st.x1 + 1, base - 9, scale(wood, 1.7f));
        p.wall(st.x0, base - 8, st.x1, base, wood, Texture::Planks, 31);
        for (int i = 0; i < 7; ++i) {
            const int x = st.x0 + 3 + i * 5;
            if (st.wine && i < 3) {  // the kettle
                if (i == 1) {
                    bg.ellipse(x + 0.5f, base - 11.5f, 4.2f, 2.8f, 0, {0.72f, 0.38f, 0.20f});
                    bg.ellipse(x + 1.6f, base - 12.4f, 1.4f, 0.9f, 0, {1.0f, 0.78f, 0.52f});
                    bg.capsule(x - 3.5f, base - 14, 0.5f, x + 4.5f, base - 14, 0.5f, {0.42f, 0.14f, 0.16f});
                }
                continue;
            }
            if (st.wine) {
                p.cv.set(x, base - 11, {0.90f, 0.22f, 0.20f});
                p.cv.set(x + 1, base - 11, {0.90f, 0.22f, 0.20f});
                p.cv.set(x, base - 10, {0.98f, 0.94f, 0.88f});
                p.cv.set(x + 1, base - 10, {0.80f, 0.18f, 0.18f});
            }
            else {
                p.cv.set(x, base - 10, {0.96f, 0.92f, 0.82f});
                p.cv.set(x, base - 11, {0.96f, 0.92f, 0.82f});
                p.cv.set(x, base - 12, {1.0f, 0.96f, 0.70f});
                p.cv.set(x + 2, base - 10, {0.72f, 0.40f, 0.20f});
                p.cv.set(x + 3, base - 10, {0.72f, 0.40f, 0.20f});
            }
        }
        for (int x : {st.x0 - 1, st.x1 + 1}) p.box(x, top + 6, x, base, scale(wood, 1.25f));
        // Garland of fir along the counter.
        for (int x = st.x0; x <= st.x1; ++x) {
            const int sag = static_cast<int>(1.6f * std::fabs(std::sin((x - st.x0) * kPi / 9.5f)));
            p.dot(x, base - 8 + sag, {0.16f, 0.44f, 0.22f});
            p.dot(x, base - 7 + sag, {0.10f, 0.30f, 0.16f});
        }
        // Striped awning with a scalloped edge and snow on top.
        for (int j = 0; j <= 9; ++j)
            for (int x = st.x0 - 3 + (9 - j) / 3; x <= st.x1 + 3 - (9 - j) / 3; ++x) {
                const int stripe = (x - st.x0 + 40) / 4 % 2;
                if (j == 9 && (x - st.x0 + 40) % 4 == 0)
                    continue;
                Rgb c = scale(stripe ? st.a : st.b, j < 3 ? 1.05f : j > 7 ? 0.62f : 0.86f);
                p.dot(x, top + j, mix(c, scale(kSnow, 0.95f), snow * smoothstep(5.2f, 3.0f, j + 2.5f * soft_noise(x * 0.35f, 2, 4))));
            }
        p.snow_ledge(st.x0 - 1, st.x1 + 1, top - 1);
        p.shine(static_cast<float>(cx), base + 3.0f, 30, 14, {1.0f, 0.64f, 0.30f}, 1.0f);
    }
    // Lanterns hang from two iron posts beside the tree.
    p.fill = {0.10f, 0.08f, 0.08f};
    for (int x : {44, 84}) {
        p.box(x, 74, x, 104, {0.14f, 0.14f, 0.20f});
        p.box(x - 1, 104, x + 1, 105, {0.14f, 0.14f, 0.20f});
        p.box(x - 2, 66, x + 2, 66, {0.14f, 0.14f, 0.20f});
        for (int y = 67; y < 73; ++y)
            for (int i = -2; i <= 2; ++i)
                p.cv.set(x + i, y, std::abs(i) == 2 ? Rgb{0.16f, 0.15f, 0.20f} : i == 0 ? Rgb{1.0f, 0.95f, 0.76f} : kWarm);
        p.box(x - 2, 73, x + 2, 73, {0.14f, 0.14f, 0.20f});
        p.snow_ledge(x - 2, x + 2, 65);
        p.shine(static_cast<float>(x), 70, 22, 22, kWarm, 0.55f);
        bg.glow(static_cast<float>(x), 70, 15, kWarm, 0.30f);
        p.shine(static_cast<float>(x), 107, 20, 8, kWarm, 0.6f);
    }
    backdrop_ = std::move(bg.px);
}

bool ChristmasMarketScene::render(rgb_matrix::FrameCanvas* canvas)
{
    float dt, rdt;
    begin_audio_frame(dt, rdt);
    const auto& L = env();
    if (environment_changed(backdropKey_) || backdrop_.empty())
        build_backdrop();
    cv_.px = backdrop_;
    const float beat = audio_.beat * std::min(1.0f, audio_.amount);
    Painter p(cv_, L);

    // Lights strung from the houses to the tree.
    auto strand = [&](Point a, Point b, float sag, int bulbs, int seed) {
        for (int i = 0; i <= static_cast<int>(std::fabs(b.x - a.x)); ++i) {
            const float u = i / std::fabs(b.x - a.x);
            cv_.blend(static_cast<int>(a.x + (b.x - a.x) * u), static_cast<int>(a.y + (b.y - a.y) * u + sag * 4 * u * (1 - u)),
                      {0.05f, 0.05f, 0.09f}, 0.55f);
        }
        for (int i = 0; i < bulbs; ++i) {
            const float u = (i + 0.5f) / bulbs, x = a.x + (b.x - a.x) * u, y = a.y + (b.y - a.y) * u + sag * 4 * u * (1 - u) + 1;
            const float on = 0.80f + 0.20f * std::sin(t_ * 1.3f + i * 2.1f + seed) + 0.5f * beat;
            const Rgb c = kBulbs[(i + seed) % 5];
            cv_.glow(x + 0.5f, y + 0.5f, 3.4f, c, 0.30f * on);
            cv_.set(static_cast<int>(x), static_cast<int>(y), mix(c, {1, 1, 1}, 0.25f * on));
        }
    };
    strand({0, 38}, {56, 60}, 5, 10, 0);
    strand({128, 36}, {72, 60}, 5, 10, 2);
    strand({0, 59}, {50, 76}, 4, 9, 1);
    strand({128, 58}, {78, 76}, 4, 9, 3);

    // The tree: garlands that swing round it, each bulb breathing on its own.
    for (int g = 0; g < 7; ++g) {
        const float v0 = 0.17f + 0.115f * g;
        const int count = 3 + g * 2;
        for (int b = 0; b < count; ++b) {
            const float u = (b + 0.5f) / count, v = v0 + 0.045f * std::sin(u * kPi) + (g % 2 ? 0.03f * u : 0.03f * (1 - u));
            const float half = tree_half(v), x = kTreeX - half + 2 * half * u, y = kTreeBase - kTreeH + kTreeH * v;
            const float on = std::max(0.25f, 0.65f + 0.35f * std::sin(t_ * (1.2f + 0.2f * g) + b * 1.9f + g) + 0.6f * beat);
            const Rgb c = kBulbs[(b + g) % 5];
            cv_.glow(x + 0.5f, y + 0.5f, 3.2f, c, 0.34f * on);
            cv_.set(static_cast<int>(x), static_cast<int>(y), mix(scale(c, 0.75f + 0.25f * on), {1, 1, 1}, 0.35f * on));
        }
    }
    const float star = kTreeBase - kTreeH - 2;
    cv_.glow(kTreeX, star, 15, {1.0f, 0.78f, 0.36f}, 0.50f + 0.06f * std::sin(t_ * 1.1f) + 0.35f * beat);
    for (int i = 0; i < 5; ++i) {
        const float a = -kPi / 2 + kTau * i / 5.0f;
        cv_.capsule(kTreeX, star, 1.2f, kTreeX + std::cos(a) * 4.0f, star + std::sin(a) * 4.0f, 0.3f, {1.0f, 0.90f, 0.52f});
    }
    p.shine(kTreeX, 106, 34, 10, {1.0f, 0.74f, 0.44f}, 0.42f + 0.05f * std::sin(t_ * 0.9f) + 0.4f * beat);
    if (beat > 0.02f)
        for (const auto& st : kStalls) p.shine((st.x0 + st.x1) * 0.5f, 100, 26, 20, kWarm, 0.30f * beat);

    // Candle flames and the kettle's steam.
    for (int i = 0; i < 7; ++i) {
        const float x = 5.5f + i * 5, flick = 0.7f + 0.3f * std::sin(t_ * (6.0f + i) + i * 2.0f);
        cv_.glow(x, 99.5f, 2.6f, {1.0f, 0.70f, 0.28f}, 0.45f * flick);
    }
    steamCarry_ += rdt * 3.0f;
    while (steamCarry_ >= 1.0f) {
        steamCarry_ -= 1.0f;
        steam_.push_back({rnd() < 0.65f ? 97.0f + 3 * rnd() : 108.0f + 14 * rnd(), 0.0f, rnd()});
    }
    for (auto& q : steam_) {
        q.life += rdt;
        cv_.puff(q.x + std::sin(q.life * 1.6f + q.seed * 6.0f) * 1.4f + L.wind * 1.2f * q.life, 97.0f - 6.5f * q.life, 1.4f + 1.5f * q.life,
                 {0.98f, 0.88f, 0.80f}, 0.42f * std::min(1.0f, q.life * 3.0f) * std::max(0.0f, 1.0f - q.life / 3.0f));
    }
    std::erase_if(steam_, [](const Puff& q) { return q.life > 3.0f; });

    // People strolling in winter coats; some stop at a stall for a while.
    static const Rgb coats[] = {{0.78f, 0.18f, 0.18f}, {0.22f, 0.34f, 0.62f}, {0.36f, 0.48f, 0.34f},
                                {0.80f, 0.60f, 0.36f}, {0.52f, 0.28f, 0.52f}, {0.26f, 0.46f, 0.50f}};
    static const Rgb hats[] = {{0.94f, 0.92f, 0.86f}, {0.86f, 0.24f, 0.22f}, {0.92f, 0.74f, 0.30f},
                               {0.40f, 0.26f, 0.20f}, {0.92f, 0.88f, 0.84f}, {0.88f, 0.44f, 0.22f}};
    for (auto& q : people_) {
        const bool stopped = q.pause > 0.0f;
        if (stopped) {
            q.pause -= dt;
        }
        else {
            q.x += q.dir * q.speed * dt;
            q.phase = std::fmod(q.phase + dt * q.speed / (6.6f * q.scale), 1.0f);
            const bool by_stall = (q.x > 8 && q.x < 34) || (q.x > 94 && q.x < 120);
            if (by_stall && rnd() < dt * 0.06f)
                q.pause = 5.0f + rnd() * 6.0f;
        }
        if (q.x > 138)
            q.x = -10;
        if (q.x < -10)
            q.x = 138;
        const float z = q.scale, ground = 114 + 34 * (z - 0.92f), facing = stopped ? (q.x < 64 ? -1.0f : 1.0f) : q.dir;
        // Warm light from the stalls and the tree, cooler towards the viewer.
        const float warm = 0.72f + 0.20f * std::exp(-std::pow((q.x - 20) / 22, 2.0f)) + 0.20f * std::exp(-std::pow((q.x - 107) / 22, 2.0f));
        auto tone = [&](Rgb c, float f = 1.0f) { return tinted(scale(c, f * warm), {1.0f, 0.86f, 0.74f}); };
        const Rgb coat = tone(coats[q.look]), dark = tone(coats[q.look], 0.58f), hat = tone(hats[q.look]),
                  skin = tone({0.96f, 0.72f, 0.56f});
        cv_.ellipse(q.x, ground + 0.4f, 5.0f * z, 1.1f * z, 0, {0.03f, 0.03f, 0.06f}, 0.45f);
        const float bob = stopped ? 0.0f : 0.35f * std::fabs(std::sin(q.phase * kTau)) * z;
        const float hip = ground - 5.6f * z - bob, neck = hip - 6.4f * z;
        for (int leg = 0; leg < 2; ++leg) {  // boots under a long coat
            const float a = stopped ? (leg ? 0.10f : -0.10f) : 0.42f * std::sin(kTau * (q.phase + 0.5f * leg));
            const float fx = q.x + facing * std::sin(a) * 6.0f * z,
                        lift = stopped ? 0.0f : std::max(0.0f, std::cos(kTau * (q.phase + 0.5f * leg))) * 0.9f * z;
            cv_.capsule(q.x, hip, 1.1f * z, fx, ground - 0.9f * z - lift, 0.9f * z, tone({0.24f, 0.20f, 0.24f}, leg ? 1.0f : 0.7f));
            cv_.capsule(fx, ground - 0.7f * z - lift, 0.7f * z, fx + facing * 1.1f * z, ground - 0.6f * z - lift, 0.6f * z,
                        tone({0.34f, 0.22f, 0.16f}, leg ? 1.0f : 0.7f));
        }
        cv_.capsule(q.x, neck + 1.0f * z, 1.7f * z, q.x, hip + 1.4f * z, 2.5f * z, dark);  // coat, lit from the stalls' side
        cv_.capsule(q.x + 0.5f * z * (q.x < 64 ? -1 : 1), neck + 1.0f * z, 1.3f * z, q.x + 0.5f * z * (q.x < 64 ? -1 : 1), hip + 1.0f * z,
                    1.8f * z, coat);
        const float swing = stopped ? 0.9f : 0.5f * std::sin(kTau * (q.phase + 0.5f));
        const Point hand{q.x + facing * std::sin(swing) * 4.6f * z, neck + (stopped ? 3.4f : 1.6f + 4.2f * std::cos(swing)) * z};
        cv_.capsule(q.x, neck + 1.6f * z, 0.9f * z, hand.x, hand.y, 0.8f * z, scale(coat, 0.85f));
        cv_.capsule(q.x - 1.5f * z, neck + 0.1f * z, 0.8f * z, q.x + 1.5f * z, neck + 0.1f * z, 0.8f * z, hat);  // scarf
        cv_.capsule(q.x - facing * 1.5f * z, neck, 0.6f * z, q.x - facing * 2.6f * z, neck + 2.6f * z, 0.5f * z, hat);
        cv_.ellipse(q.x + facing * 0.2f * z, neck - 2.4f * z, 1.9f * z, 2.0f * z, 0, skin);
        cv_.ellipse(q.x - facing * 0.3f * z, neck - 3.5f * z, 2.2f * z, 1.4f * z, 0, hat);  // bobble hat
        cv_.ellipse(q.x - facing * 0.3f * z, neck - 5.2f * z, 0.8f * z, 0.8f * z, 0, tone({0.98f, 0.95f, 0.92f}));
        if (stopped)  // a hot mug
            cv_.ellipse(hand.x + 0.8f * facing * z, hand.y - 0.4f, 0.9f * z, 1.1f * z, 0, tone({0.92f, 0.24f, 0.20f}));
    }

    paint_weather(rdt, 60, [](float x) { return 92.0f + 35.0f * hash01(static_cast<uint32_t>(std::max(0.0f, x) * 5.0f)); });
    present(canvas);
    wait_until_next_frame();
    return true;
}

Scenes::SceneDescriptor ChristmasMarketScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "christmas";
    d.tags = {"christmas", "holidays", "occasion:christmas", "fits:winter", "fits:night", "scenery", "cozy", "city", "calm",
              "audio-reactive"};
    d.intensity = 0.3f;
    d.motion = 0.3f;
    d.music_affinity = 0.25f;
    d.performance_cost = 0.35f;
    environment_->add_variants(d);
    return d;
}

// ================================================================ sleigh night
ChristmasSleighScene::ChristmasSleighScene()
{
    // Thick fog would hide the sleigh and the village it flies over.
    auto adapt = winter_night();
    std::erase(adapt.weather_allowed, Environment::Weather::Fog);
    use_environment({Environment::TimeOfDay::Night, Environment::Weather::Clear, Environment::Season::Winter, std::nullopt, std::nullopt}, adapt);
    use_music_layer();
}

void ChristmasSleighScene::initialize(int width, int height)
{
    HobbySceneBase::initialize(width, height);
    use_art_canvas();
    backdrop_.clear();
    smoke_.clear();
    trail_.clear();
    // Start with the sleigh already on its way so short previews show it.
    sleighT_ = 0.30f;
    sleighWait_ = 0.0f;
}

namespace {
constexpr float kValley = 80;  // where the village meets the hills
struct SleighHouse {
    int x0, x1, base, tall;
    Rgb wall;
};
constexpr SleighHouse kHouses[] = {{2, 18, 90, 9, {0.70f, 0.46f, 0.34f}},   {22, 36, 85, 8, {0.66f, 0.60f, 0.52f}},
                                   {40, 53, 89, 8, {0.58f, 0.40f, 0.32f}},  {77, 91, 86, 8, {0.70f, 0.58f, 0.42f}},
                                   {95, 108, 91, 9, {0.62f, 0.38f, 0.32f}}, {112, 127, 87, 9, {0.60f, 0.56f, 0.54f}}};
constexpr int kLit[] = {0, 2, 3, 4};  // houses with a fire going
float rise(float x)
{
    return 106.0f - 6.0f * std::sin(x / 128 * 2.6f + 0.3f);
}
}  // namespace

void ChristmasSleighScene::build_backdrop()
{
    const auto& L = env();
    Canvas bg;
    bg.resize(128, 128);
    const Environment::Surface s{bg.px.data(), 128, 128, 1.0f};
    Environment::paint_sky(s, L, kValley);
    violet_dusk(bg, L, kValley, 0.62f);
    // A big moon low over the village, round enough to frame the sleigh.
    Environment::Look moonLook = L;
    moonLook.moon_phase = std::clamp(L.moon_phase, 0.35f, 0.65f);
    bg.glow(90, 30, 40, {0.46f, 0.50f, 0.78f}, 0.35f * (1.0f - 0.7f * L.overcast));
    Environment::paint_moon(s, moonLook, {90, 30}, 11.0f);
    const std::vector<float> skyStage = bg.px;
    Painter p(bg, L);
    p.side = 1.0f;

    // Mountains in moonlight, then wooded hills fading into the valley mist.
    p.depth = 0.55f;
    p.fill = {0.15f, 0.16f, 0.21f};
    for (int x = 0; x < 128; ++x) {
        const float ridge =
            58 - 17 * hill(static_cast<float>(x), 0.6f) - 4 * soft_noise(x * 0.16f, 1, 5) - 2.5f * soft_noise(x * 0.4f, 2, 5);
        const float next = 58 - 17 * hill(x + 1.0f, 0.6f) - 4 * soft_noise((x + 1) * 0.16f, 1, 5);
        for (int y = static_cast<int>(ridge); y < 86; ++y) {
            const float rock = soft_noise(x * 0.22f + y * 0.16f, y * 0.10f - x * 0.06f, 7);
            const float light = (next > ridge ? 1.12f : 0.80f) * (0.86f + 0.20f * rock);
            p.dot(x, y, scale(mix({0.42f, 0.44f, 0.58f}, {0.86f, 0.89f, 1.0f}, rock > 0.34f ? 0.8f : 0.2f), light));
        }
    }
    p.mist(56, 84, 0.42f, 3);
    p.depth = 0.35f;
    p.fill = {0.13f, 0.14f, 0.22f};
    for (int row = 0; row < 2; ++row)
        for (int i = 0; i < 26; ++i) {
            const uint32_t id = static_cast<uint32_t>(row * 100 + i);
            p.conifer(i * 5.2f + 4 * hash01(id), kValley - 4 + row * 5 + 2 * std::sin(i * 0.7f), 9 + 6 * hash01(id + 7) + row * 2, id);
        }
    p.mist(66, 90, 0.30f, 6);

    // The village on its snowy slope.
    p.depth = 0.12f;
    p.fill = {0.17f, 0.17f, 0.21f};
    for (int x = 0; x < 128; ++x)
        for (int y = static_cast<int>(kValley + 2 * std::sin(x * 0.03f + 0.4f)); y < 128; ++y)
            p.dot(x, y, scale({0.80f, 0.85f, 1.0f}, 0.84f + 0.18f * soft_noise(x * 0.09f, y * 0.24f, 8)));
    const Rgb stone{0.66f, 0.60f, 0.60f};
    p.wall(58, 72, 72, 90, stone, Texture::Stone, 4);  // church
    for (int j = 0; j < 8; ++j)
        for (int x = 57 + j; x <= 73; ++x) p.dot(x, 71 - j, mix({0.34f, 0.30f, 0.38f}, kSnow, 0.90f));
    p.wall(55, 56, 62, 90, scale(stone, 1.05f), Texture::Stone, 5);
    for (int j = 0; j < 17; ++j) {
        const float half = (17 - j) * 0.29f;
        for (int x = static_cast<int>(58.5f - half); x <= static_cast<int>(58.5f + half); ++x)
            p.dot(x, 55 - j, mix(scale({0.28f, 0.42f, 0.46f}, x > 58 ? 1.2f : 0.75f), kSnow, x > 58 + half - 1.5f ? 0.6f : 0.12f));
    }
    p.snow_ledge(54, 63, 55);
    for (int y : {60, 61, 62}) {
        p.lamp(58, y, kPale, 0.95f);
        p.lamp(59, y, kPale, 0.95f);
    }
    for (int x : {65, 69}) p.window(x, 77, 2, 6, stone, x == 65 ? Rgb{1.0f, 0.62f, 0.34f} : Rgb{0.56f, 0.80f, 1.0f}, 1.0f, false);
    for (uint32_t i = 0; i < std::size(kHouses); ++i) {
        const auto& h = kHouses[i];
        const int eave = h.base - h.tall, cx = (h.x0 + h.x1) / 2;
        const Rgb brick{0.52f, 0.30f, 0.26f};
        p.wall(h.x1 - 5, eave - 11, h.x1 - 3, eave, brick, Texture::Brick, 3);
        p.snow_ledge(h.x1 - 5, h.x1 - 3, eave - 12);
        p.wall(h.x0, eave, h.x1, h.base, h.wall, i % 2 ? Texture::Plaster : Texture::Planks, i);
        p.roof(eave - 8, h.x0 + 4, h.x1 - 4, eave, h.x0 - 2, h.x1 + 2, {0.42f, 0.28f, 0.26f}, false, i + 3);
        p.snow_ledge(h.x0 - 2, h.x1 + 2, eave, true);
        for (int x : {h.x0 + 2, h.x1 - 5})
            p.window(x, eave + 3, 4, 3, {0.50f, 0.36f, 0.28f}, hash01(i * 5 + x) < 0.5f ? kWarm : kPale, 1.0f);
        p.box(cx, h.base - 5, cx + 1, h.base, {0.44f, 0.20f, 0.16f});
        p.shine(static_cast<float>(cx), h.base + 2.0f, 13, 6, kWarm, 0.85f);
    }
    p.mist(80, 100, 0.10f, 9);

    // The near rise: drifts with blue shadows, a fence, firs under snow.
    p.depth = 0.0f;
    p.fill = {0.12f, 0.12f, 0.17f};
    for (int x = 0; x < 128; ++x) {
        const float top = rise(x + 0.5f);
        for (int y = static_cast<int>(top); y < 128; ++y) {
            const float v = (y - top) / 26, drift = soft_noise(x * 0.045f + y * 0.03f, y * 0.17f, 14);
            p.dot(x, y,
                  scale(mix({0.92f, 0.95f, 1.0f}, {0.56f, 0.63f, 0.92f}, 0.15f + 0.45f * v + 0.45f * smoothstep(0.45f, 0.75f, drift)),
                        y == static_cast<int>(top) ? 1.15f : 0.97f + 0.05f * grain(x, y)));
        }
    }
    for (int i = 0; i < 26; ++i) {  // footprints lead down to the village
        const float v = i / 26.0f, x = 60 + 10 * std::sin(v * 3.0f) + (i % 2 ? 1.6f : -1.6f) * (1 - 0.5f * v), y = 127 - 24 * v;
        bg.ellipse(x, y, 1.1f - 0.4f * v, 0.7f - 0.25f * v, 0, p.lit({0.40f, 0.46f, 0.74f}), 0.75f);
    }
    const Rgb wood{0.44f, 0.31f, 0.24f};
    for (int x = 3; x < 50; x += 9) {
        const int y = static_cast<int>(rise(static_cast<float>(x)));
        p.box(x, y - 6, x + 1, y + 2, wood);
        p.box(x + 1, y - 6, x + 1, y + 2, scale(wood, 1.4f));
        p.snow_ledge(x, x + 1, y - 7);
    }
    for (int x = 0; x < 50; ++x)
        for (int rail : {-4, -1}) {
            p.dot(x, static_cast<int>(rise(static_cast<float>(x))) + rail, scale(wood, 1.05f));
            if (rail == -4)
                p.dot(x, static_cast<int>(rise(static_cast<float>(x))) + rail - 1, kSnow, 0.8f);
        }
    p.conifer(98, 112, 27, 41);
    p.conifer(125, 116, 34, 43);
    p.conifer(112, 119, 31, 47, {0.12f, 0.36f, 0.22f});
    sky_ = open_sky(bg, skyStage);
    backdrop_ = std::move(bg.px);
}

bool ChristmasSleighScene::render(rgb_matrix::FrameCanvas* canvas)
{
    float dt;
    begin_frame(dt);
    const float rdt = dt / std::max(0.05f, speed_->get());
    const auto& L = env();
    constexpr float W = 128, H = 128, k = 1;
    if (environment_changed(backdropKey_) || backdrop_.empty())
        build_backdrop();
    cv_.px = backdrop_;
    paint_music_layer(&sky_, music_bars(kValley - 8, 40.0f));
    const auto s = surface();
    Environment::paint_stars(s, L, 40, t_, 13, 80);

    Painter p(cv_, L);
    smokeCarry_ += rdt * 3.2f;
    while (smokeCarry_ >= 1.0f) {
        smokeCarry_ -= 1.0f;
        const auto& hs = kHouses[kLit[static_cast<int>(rnd() * 3.99f)]];
        smoke_.push_back({hs.x1 - 4.0f, hs.base - hs.tall - 13.0f, rnd(), 0.0f});
    }
    for (auto& q : smoke_) {
        q.life += rdt;
        cv_.puff(q.x + (L.wind * 2.5f + 0.5f) * q.life + 0.8f * std::sin(q.life * 1.3f + q.r * 6), q.y - 3.4f * q.life,
                 1.3f + 0.8f * q.life, {0.52f, 0.50f, 0.66f}, 0.50f * std::min(1.0f, q.life * 2) * std::max(0.0f, 1.0f - q.life / 5.0f));
    }
    std::erase_if(smoke_, [](const Puff& q) { return q.life > 5.0f; });
    // Someone walks past a window now and then.
    for (uint32_t i = 0; i < std::size(kHouses); ++i) {
        const float pass = fract(t_ * 0.045f + hash01(i * 9u)) * 14.0f;
        const int x = kHouses[i].x0 + 2 + static_cast<int>(pass);
        if (pass < 4.0f)
            for (int y = 4; y < 6; ++y) cv_.blend(x, kHouses[i].base - kHouses[i].tall + y, {0.22f, 0.10f, 0.08f}, 0.65f);
    }

    // The sleigh: an arc across the sky that passes in front of the moon.
    if (sleighT_ < 0.0f) {
        sleighWait_ -= rdt;
        if (sleighWait_ <= 0.0f && L.fog < 0.5f)
            sleighT_ = 0.0f;
    } else {
        sleighT_ += rdt / 14.0f;
        const float u = sleighT_;
        const float sx = -30.0f * k + (W + 60.0f * k) * u;
        const float sy = H * (0.36f - 0.22f * std::sin(u * kPi)) + 1.5f * k * std::sin(t_ * 3.0f);
        const float q = 1.7f * k;  // sleigh scale
        trail_.push_back({sx - 5 * q, sy + 1 * q, 0.0f});
        // Sleigh body: a curled runner, a red box, a sack and the driver.
        cv_.capsule(sx - 5 * q, sy + 2.2f * q, 0.35f * q, sx + 3 * q, sy + 2.2f * q, 0.35f * q, {0.75f, 0.62f, 0.30f});
        cv_.capsule(sx + 3 * q, sy + 2.2f * q, 0.35f * q, sx + 4.4f * q, sy + 0.6f * q, 0.3f * q, {0.75f, 0.62f, 0.30f});
        cv_.capsule(sx - 5 * q, sy + 2.2f * q, 0.35f * q, sx - 5.6f * q, sy + 1.0f * q, 0.3f * q, {0.75f, 0.62f, 0.30f});
        cv_.ellipse(sx - 1 * q, sy, 3.8f * q, 1.7f * q, 0, {0.62f, 0.08f, 0.08f});
        cv_.capsule(sx - 4.6f * q, sy - 1.2f * q, 0.6f * q, sx - 4.6f * q, sy + 0.8f * q, 0.6f * q, {0.55f, 0.06f, 0.06f});
        cv_.ellipse(sx - 3.0f * q, sy - 2.4f * q, 1.8f * q, 1.6f * q, 0, {0.52f, 0.40f, 0.24f});
        cv_.ellipse(sx + 0.4f * q, sy - 2.4f * q, 1.2f * q, 1.6f * q, 0, {0.70f, 0.10f, 0.10f});
        cv_.ellipse(sx + 0.6f * q, sy - 4.4f * q, 0.8f * q, 0.8f * q, 0, {0.85f, 0.62f, 0.50f});
        cv_.ellipse(sx + 0.3f * q, sy - 4.0f * q, 0.9f * q, 0.6f * q, 0, {0.95f, 0.95f, 0.95f});
        cv_.capsule(sx + 0.2f * q, sy - 5.0f * q, 0.7f * q, sx - 0.8f * q, sy - 5.8f * q, 0.3f * q, {0.70f, 0.10f, 0.10f});
        cv_.glow(sx, sy - 1 * q, 10 * q, {1.0f, 0.85f, 0.55f}, 0.10f);
        // Reindeer in a line ahead, galloping.
        const Rgb coat{0.42f, 0.30f, 0.20f}, belly{0.62f, 0.50f, 0.38f}, dark{0.22f, 0.15f, 0.10f};
        for (int r = 0; r < 3; ++r) {
            const float rx = sx + (8.5f + 6.5f * r) * q, ry = sy - (0.6f + 0.5f * r) * q + 0.5f * q * std::sin(t_ * 9.0f + r);
            cv_.capsule(sx + 4 * q, sy, 0.12f * q, rx - 1.0f * q, ry - 1.0f * q, 0.12f * q, {0.75f, 0.62f, 0.30f}, 0.7f);
            deer(cv_, rx, ry + 3.2f * q, 0.42f * q, 1.0f, t_ * 2.4f + r * 0.25f, 1.0f, 0.0f, coat, belly, dark);
            if (r == 2)
                cv_.glow(rx + 2.8f * q, ry - 1.8f * q, 1.6f * q, {1.0f, 0.2f, 0.15f}, 0.9f);  // a red nose leads the way
        }
        if (sleighT_ >= 1.0f) {
            sleighT_ = -1.0f;
            sleighWait_ = 18.0f + rnd() * 14.0f;
        }
    }
    for (auto& q : trail_) {
        q.life += rdt;
        const float a = std::max(0.0f, 1.0f - q.life / 1.6f);
        cv_.add(static_cast<int>(q.x + (hash01(static_cast<uint32_t>(q.x * 13)) - 0.5f) * 2 * k), static_cast<int>(q.y + q.life * 3 * k),
                {1.0f, 0.90f, 0.55f}, a * 0.8f);
    }
    std::erase_if(trail_, [](const Spark& q) { return q.life > 1.6f; });

    // The middle fir wears lights and a star, and a lantern hangs on the fence.
    for (int g = 0; g < 5; ++g)
        for (int b = 0; b < 2 + g; ++b) {
            const float u = (b + 0.5f) / (2 + g), v = 0.20f + 0.16f * g + 0.04f * std::sin(u * kPi), half = 31 * 0.27f * v * 0.85f;
            const float x = 112 - half + 2 * half * u, y = 119 - 31 + 31 * v, on = 0.65f + 0.35f * std::sin(t_ * 1.4f + b * 2.1f + g);
            const Rgb c = kBulbs[(b + g) % 5];
            cv_.glow(x + 0.5f, y + 0.5f, 3.4f, c, 0.34f * on);
            cv_.set(static_cast<int>(x), static_cast<int>(y), mix(c, {1, 1, 1}, 0.3f * on));
        }
    cv_.glow(112.5f, 87.5f, 9, {1.0f, 0.82f, 0.42f}, 0.6f);
    cv_.capsule(110, 87.5f, 0.3f, 115, 87.5f, 0.3f, {1.0f, 0.92f, 0.60f});
    cv_.capsule(112.5f, 85, 0.3f, 112.5f, 90, 0.3f, {1.0f, 0.92f, 0.60f});
    p.shine(112, 119, 20, 7, {1.0f, 0.74f, 0.44f}, 0.7f);
    const float flame = 0.92f + 0.08f * std::sin(t_ * 7.0f) * std::sin(t_ * 3.1f), ly = rise(31) - 8;
    for (int y = 0; y < 4; ++y)
        for (int x = 30; x <= 32; ++x) cv_.set(x, static_cast<int>(ly) + y, x == 31 ? kPale : scale(kWarm, flame));
    cv_.capsule(30, ly - 0.5f, 0.4f, 33, ly - 0.5f, 0.4f, {0.16f, 0.14f, 0.18f});
    cv_.glow(31.5f, ly + 2, 13, kWarm, 0.34f * flame);
    p.shine(31.5f, ly + 11, 26, 11, kWarm, 0.85f * flame);

    Environment::paint_fog(s, L, t_, kValley - 16, 128, 0.0f);
    paint_weather(rdt, kValley, [](float x) { return rise(x) + 14 * hash01(static_cast<uint32_t>(std::max(0.0f, x) * 5.0f)); });
    present(canvas);
    wait_until_next_frame();
    return true;
}

Scenes::SceneDescriptor ChristmasSleighScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "christmas";
    d.tags = {"christmas", "holidays", "occasion:christmas", "fits:winter", "fits:night", "scenery", "landscape", "night",
              "calm", "moon"};
    d.intensity = 0.15f;
    d.motion = 0.2f;
    d.music_affinity = 0.05f;
    d.performance_cost = 0.25f;
    environment_->add_variants(d);
    music_layer_->describe(d);
    return d;
}
