#include "GenreVistaScenes.h"
#include "kit/GenreVistaKit.h"
#include "kit/SceneryKit.h"

namespace Scenes {
using namespace AudioKit;
using namespace SceneryKit;

namespace {
constexpr int LawnY = 82, TerraceY = 98;
constexpr RGB Warm{255, 186, 104};  // incandescent bulb

// Coloured glass that swells in after a drop.
constexpr std::array<RGB, 5> Festive{RGB{255, 74, 58}, RGB{255, 190, 50}, RGB{70, 170, 255}, RGB{255, 92, 170}, RGB{110, 220, 90}};

struct Garland {
    float x0, y0, x1, y1, sag, size;
    int bulbs;
};
// From the gable to the tree; the first rows hang nearest.
constexpr std::array<Garland, 5> Garlands{{{-4.0f, 10.0f, 132.0f, 8.0f, 19.0f, 2.1f, 12},
                                           {34.0f, 36.0f, 101.0f, 40.0f, 17.0f, 1.8f, 8},
                                           {38.0f, 52.0f, 104.0f, 57.0f, 13.0f, 1.5f, 8},
                                           {30.0f, 24.0f, 131.0f, 18.0f, 14.0f, 1.6f, 11},
                                           {40.0f, 62.0f, 106.0f, 66.0f, 9.0f, 1.0f, 9}}};

// Round glow without a square root per pixel; there are many bulbs.
void halo(Buffer& b, float cx, float cy, float r, const RGB& c)
{
    const float inv = 1.0f / (r * r);
    const int x0 = std::max(0, static_cast<int>(cx - r)), x1 = std::min(Side - 1, static_cast<int>(cx + r));
    const int y0 = std::max(0, static_cast<int>(cy - r)), y1 = std::min(Side - 1, static_cast<int>(cy + r));
    for (int y = y0; y <= y1; ++y) {
        const float dy = static_cast<float>(y) + 0.5f - cy;
        for (int x = x0; x <= x1; ++x) {
            const float dx = static_cast<float>(x) + 0.5f - cx, a = 1.0f - (dx * dx + dy * dy) * inv;
            if (a > 0.0f)
                b.add(x, y, c * (a * a * a));
        }
    }
}

float hang(const Garland& g, float t, float sag)
{
    return g.y0 + (g.y1 - g.y0) * t + sag * 4.0f * t * (1.0f - t);
}
}  // namespace

void AudioStringLightsScene::register_properties()
{
    add_property(sensitivity_);
    add_property(rows_);
    add_property(fireflies_);
}

// A garden pixel: `ambient` is its share of the dusk light, the rest comes from the bulbs.
void AudioStringLightsScene::put(int x, int y, const RGB& albedo, float ambient)
{
    if (!base_.inside(x, y))
        return;
    const RGB dusk{0.52f, 0.54f, 0.92f};
    base_.at(x, y) = {albedo.r * dusk.r * ambient, albedo.g * dusk.g * ambient, albedo.b * dusk.b * ambient};
    albedo_.at(x, y) = {albedo.r * Warm.r / 255.0f, albedo.g * Warm.g / 255.0f, albedo.b * Warm.b / 255.0f};
}

void AudioStringLightsScene::paint_house()
{
    // Whitewashed cottage end with a tiled gable, a window and an open door.
    static constexpr std::array<RGB, 4> Wall{RGB{150, 128, 116}, RGB{180, 156, 136}, RGB{204, 180, 154}, RGB{224, 202, 174}};
    static constexpr std::array<RGB, 4> Tile{RGB{96, 44, 44}, RGB{132, 58, 48}, RGB{164, 78, 56}, RGB{194, 102, 68}};
    for (int y = 14; y < TerraceY + 1; ++y)
        for (int x = 0; x < 42; ++x) {
            const int edge = 12 + (y - 14);  // roof line falls to the right
            const int eave = std::min(41, edge);
            if (y < 42 && x <= eave) {
                const int row = (y + x / 9) / 3;
                const bool seam = (x + (row % 2) * 2) % 5 == 0 || (y + x / 9) % 3 == 0;
                put(x, y,
                    tone(Tile,
                         (seam ? 0.15f : 0.62f) + (hash(static_cast<std::uint32_t>(row * 71 + (x + (row % 2) * 2) / 5)) - 0.5f) * 0.5f, x,
                         y, 0.3f),
                    0.34f);
            }
            else if (y >= 42 && x < 36) {
                const float plaster = noise(static_cast<float>(x) * 0.35f, static_cast<float>(y) * 0.35f, 5);
                put(x, y, y < 45 ? RGB{84, 62, 62} : tone(Wall, 0.6f + (plaster - 0.5f) * 0.9f, x, y, 0.5f), 0.36f);
            }
        }
    const auto shine = [&](int x, int y, const RGB& c) {  // light from inside does not depend on the garlands
        base_.at(x, y) = c;
        albedo_.at(x, y) = {};
    };
    // Window with crossbars, shutters and a flower box.
    for (int y = 52; y < 66; ++y)
        for (int x = 5; x < 15; ++x) {
            const bool bar = x == 5 || x == 14 || y == 52 || y == 65 || x == 9 || y == 58;
            if (bar)
                put(x, y, RGB{96, 66, 52}, 0.5f);
            else
                shine(x, y, lerp(RGB{255, 206, 112}, RGB{226, 132, 56}, static_cast<float>(y - 52) / 13.0f));
        }
    for (int y = 52; y < 66; ++y)
        for (int x = 0; x < 4; ++x) {
            put(x, y, y % 2 == 0 ? RGB{62, 104, 100} : RGB{84, 134, 124}, 0.4f);
            put(16 + x - 1, y, y % 2 == 0 ? RGB{62, 104, 100} : RGB{84, 134, 124}, 0.4f);
        }
    for (int x = 3; x < 17; ++x) {
        put(x, 68, RGB{122, 78, 54}, 0.4f);
        put(x, 69, RGB{96, 60, 46}, 0.4f);
        const float f = hash(static_cast<std::uint32_t>(x * 37));
        put(x, 67, RGB{70, 120, 60}, 0.4f);
        put(x, 66, f > 0.66f ? RGB{236, 84, 96} : f > 0.33f ? RGB{250, 160, 170} : RGB{80, 134, 66}, 0.45f);
    }
    // Open door: a warm room, light falling on the step.
    for (int y = 60; y <= TerraceY; ++y)
        for (int x = 22; x < 34; ++x) {
            if (x == 22 || x == 33 || y == 60)
                put(x, y, RGB{104, 70, 52}, 0.5f);
            else
                shine(x, y, lerp(RGB{255, 196, 104}, RGB{190, 98, 44}, static_cast<float>(y - 60) / 40.0f) * (x > 30 ? 0.72f : 1.0f));
        }
    // Climbing roses round the corner.
    for (int y = 40; y < TerraceY; ++y)
        for (int x = 33; x < 41; ++x) {
            const float leaf = noise(static_cast<float>(x) * 0.6f, static_cast<float>(y) * 0.45f, 17);
            const float reach = 37.0f + 3.5f * noise(3.0f, static_cast<float>(y) * 0.16f, 18);
            if (static_cast<float>(x) > reach || (x < 36 && leaf < 0.45f))
                continue;
            const float f = hash(static_cast<std::uint32_t>(x * 131 + y * 17));
            put(x, y, f > 0.90f ? RGB{250, 126, 140} : lerp(RGB{38, 74, 44}, RGB{92, 140, 70}, leaf), 0.34f);
        }
}

void AudioStringLightsScene::paint_tree()
{
    // An old apple tree: a forked trunk under leaf clusters lit from below.
    const auto limb = [&](float x0, float y0, float x1, float y1, float w0, float w1) {
        trace(x0, y0, x1, y1, [&](int x, int y) {
            const float t = std::clamp((static_cast<float>(y) - y0) / (y1 - y0 == 0.0f ? 1.0f : y1 - y0), 0.0f, 1.0f);
            const int w = static_cast<int>(w0 + (w1 - w0) * t);
            for (int k = -w; k <= w; ++k) {
                const float bark = hash(static_cast<std::uint32_t>((x + k) * 7 + (y / 3) * 131));
                put(x + k, y,
                    lerp(RGB{150, 108, 80}, RGB{70, 48, 48}, static_cast<float>(k + w) / static_cast<float>(2 * w + 1)) *
                        (0.8f + 0.35f * bark),
                    0.30f);
            }
        });
    };
    limb(113.0f, 97.0f, 110.0f, 62.0f, 5.0f, 3.0f);
    limb(110.0f, 64.0f, 97.0f, 40.0f, 2.6f, 1.0f);
    limb(111.0f, 62.0f, 121.0f, 34.0f, 2.6f, 1.0f);
    struct Clump {
        float x, y, r;
    };
    static constexpr std::array<Clump, 11> Clumps{{{122.0f, 22.0f, 14.0f},
                                                   {106.0f, 19.0f, 12.0f},
                                                   {95.0f, 28.0f, 9.0f},
                                                   {115.0f, 9.0f, 11.0f},
                                                   {126.0f, 38.0f, 11.0f},
                                                   {90.0f, 38.0f, 7.0f},
                                                   {103.0f, 32.0f, 10.0f},
                                                   {116.0f, 31.0f, 10.0f},
                                                   {98.0f, 42.0f, 6.0f},
                                                   {123.0f, 48.0f, 7.0f},
                                                   {109.0f, 41.0f, 7.0f}}};
    static constexpr std::array<RGB, 5> Leaf{RGB{26, 48, 44}, RGB{40, 76, 52}, RGB{66, 108, 60}, RGB{104, 146, 72}, RGB{156, 186, 92}};
    std::vector<uint8_t> leaves(Pixels, 0);
    for (const auto& c : Clumps)
        for (int y = static_cast<int>(c.y - c.r - 2); y <= static_cast<int>(c.y + c.r + 2); ++y)
            for (int x = static_cast<int>(c.x - c.r - 2); x <= static_cast<int>(c.x + c.r + 2); ++x) {
                const float dx = (static_cast<float>(x) + 0.5f - c.x) / c.r, dy = (static_cast<float>(y) + 0.5f - c.y) / (c.r * 0.85f);
                const float rough = noise(static_cast<float>(x) * 0.6f, static_cast<float>(y) * 0.6f, 27);
                const float d = len(dx, dy) + (rough - 0.5f) * 0.5f;
                if (d > 1.0f)
                    continue;
                if (x >= 0 && y >= 0 && x < Side && y < Side)
                    leaves[index(x, y)] = 1;
                const float v = 0.34f + 0.26f * dy - 0.22f * dx + (rough - 0.5f) * 0.9f;
                put(x, y,
                    hash(static_cast<std::uint32_t>(x * 53 + y * 977)) > 0.988f && dy > 0.0f ? RGB{230, 70, 60} : tone(Leaf, v, x, y, 0.5f),
                    0.34f);
            }
    // Leaves the breeze can move: the crown and the hedge.
    flutter_.clear();
    for (int y = 0; y < LawnY; ++y)
        for (int x = 42; x + 1 < Side; ++x)
            if ((leaves[index(x, y)] && leaves[index(x + 1, y)]) || (y > 74 && x < 103))
                flutter_.push_back({static_cast<uint16_t>(index(x, y)),
                                    static_cast<float>(x) * 0.017f - static_cast<float>(y) * 0.023f +
                                        0.55f * noise(static_cast<float>(x) * 0.30f, static_cast<float>(y) * 0.30f, 63)});
}

void AudioStringLightsScene::paint_terrace()
{
    // Lawn with flower borders, then flagstones in perspective.
    static constexpr std::array<RGB, 4> Grass{RGB{40, 74, 48}, RGB{56, 98, 56}, RGB{80, 126, 62}, RGB{112, 156, 76}};
    static constexpr std::array<RGB, 4> Stone{RGB{150, 124, 116}, RGB{182, 154, 138}, RGB{212, 182, 156}, RGB{240, 210, 176}};
    for (int y = LawnY; y < Side; ++y)
        for (int x = 0; x < Side; ++x) {
            const float fx = static_cast<float>(x), fy = static_cast<float>(y);
            if (y < TerraceY) {
                const float blade = noise(fx * 0.9f, fy * 0.6f, 37);
                put(x, y, tone(Grass, 0.25f + 0.03f * static_cast<float>(y - LawnY) + (blade - 0.5f) * 0.8f, x, y), 0.28f);
                continue;
            }
            const float depth = 1.0f + static_cast<float>(y - TerraceY) * 0.062f;
            const float v = std::log(depth) * 4.6f;
            const int course = static_cast<int>(v);
            const float u = (fx - 64.0f) / (12.0f * depth) + 20.0f + 0.5f * static_cast<float>(course % 2);
            const int slab = static_cast<int>(u);
            const float above = std::log(depth - 0.062f) * 4.6f;  // one pixel wide joints
            const bool joint = u - static_cast<float>(slab) < 1.0f / (12.0f * depth) || (y > TerraceY && static_cast<int>(above) != course);
            const float t = 0.35f + 0.5f * hash(static_cast<std::uint32_t>(slab * 71 + course * 997)) +
                            (noise(fx * 0.5f, fy * 0.7f, 38) - 0.5f) * 0.35f;
            put(x, y, joint ? RGB{92, 82, 78} : tone(Stone, t, x, y, 0.5f), 0.36f);
        }
    // Light from the open door spills over the step.
    for (int y = TerraceY + 1; y < 116; ++y)
        for (int x = 20; x < 60; ++x) {
            const float t = static_cast<float>(y - TerraceY) / 18.0f;
            const float left = 23.0f + 5.0f * t, right = 33.0f + 18.0f * t;
            if (static_cast<float>(x) > left && static_cast<float>(x) < right)
                base_.at(x, y) = base_.at(x, y) + RGB{118, 66, 26} * (1.0f - t);
        }
    // Lavender and white daisies between house and tree.
    for (int k = 0; k < 46; ++k) {
        const std::uint32_t seed = static_cast<std::uint32_t>(k * 91 + 5);
        const int x = 42 + static_cast<int>(hash(seed) * 62.0f), y = 88 + static_cast<int>(hash(seed + 1) * 6.0f);
        const bool lavender = hash(seed + 2) > 0.22f;
        for (int s = 0; s < (lavender ? 5 : 3); ++s)
            put(x, y - s, s < 2 ? RGB{76, 116, 62} : lavender ? RGB{168, 132, 226} : RGB{255, 240, 214}, 0.42f);
        if (!lavender) {
            put(x - 1, y - 2, RGB{240, 226, 206}, 0.42f);
            put(x + 1, y - 2, RGB{240, 226, 206}, 0.42f);
        }
    }
    // Round table with a cloth, a lantern, a bottle and glasses; two chairs.
    const auto chair = [&](int x, int dir) {
        const RGB wood{246, 172, 110};
        for (int y = 86; y < 105; ++y) {
            put(x, y, wood, 0.32f);
            put(x + dir, y, wood * 0.6f, 0.32f);
        }
        for (int y = 87; y < 101; y += 4)
            for (int k = 0; k < 2; ++k) put(x - dir * k, y, wood * 0.85f, 0.32f);
        for (int k = 0; k <= 11; ++k) {
            put(x + dir * k, 104, wood * 1.25f, 0.34f);
            put(x + dir * k, 105, wood * 0.8f, 0.32f);
        }
        for (int y = 106; y < 119; ++y) {
            put(x, y, wood * 0.8f, 0.3f);
            put(x + dir * 11, y, wood * 0.65f, 0.3f);
        }
        for (int k = 1; k < 11; ++k) put(x + dir * k, 112, wood * 0.55f, 0.3f);
    };
    const auto shadow = [&](float cx, float cy, float rx, float ry) {
        for (int y = static_cast<int>(cy - ry); y <= static_cast<int>(cy + ry); ++y)
            for (int x = static_cast<int>(cx - rx); x <= static_cast<int>(cx + rx); ++x)
                if (base_.inside(x, y) && len((static_cast<float>(x) + 0.5f - cx) / rx, (static_cast<float>(y) + 0.5f - cy) / ry) < 1.0f) {
                    base_.at(x, y) = base_.at(x, y) * 0.55f;
                    albedo_.at(x, y) = albedo_.at(x, y) * 0.45f;
                }
    };
    shadow(70.0f, 120.0f, 36.0f, 5.0f);
    chair(41, 1);
    chair(99, -1);
    for (int y = 98; y < 118; ++y) {
        const int half = y < 101 ? 19 : 17 - (y - 101) / 6;
        for (int x = 70 - half; x <= 70 + half; ++x) {
            const float fold = 0.5f + 0.5f * std::sin(static_cast<float>(x) * 0.95f + 0.6f * std::sin(static_cast<float>(y) * 0.2f));
            if (y >= 115 && fold < 0.35f)
                continue;
            const RGB cloth = y < 101 ? RGB{255, 238, 214} : lerp(RGB{168, 138, 134}, RGB{240, 214, 190}, fold);
            put(x, y, x % 6 < 2 && y > 100 ? RGB{cloth.r, cloth.g * 0.62f, cloth.b * 0.60f} : cloth, 0.40f);
        }
    }
    for (int y = 84; y < 99; ++y)  // bottle
        for (int x = 0; x < (y < 89 ? 2 : 4); ++x)
            put(80 + x + (y < 89 ? 1 : 0), y, x == 0 ? RGB{120, 176, 116} : y > 91 && y < 96 ? RGB{236, 214, 176} : RGB{44, 92, 62}, 0.45f);
    for (const int gx : {57, 86})  // glasses
        for (int y = 91; y < 99; ++y) {
            if (y < 95) {
                for (int x = 0; x < 4; ++x)
                    put(gx + x, y, y == 91 ? RGB{230, 220, 220} : x == 0 ? RGB{255, 220, 210} : RGB{196, 58, 70}, 0.5f);
            }
            else {
                put(gx + 1, y, RGB{214, 200, 196}, 0.5f);
                if (y == 98)
                    for (int x = 0; x < 4; ++x) put(gx + x, y, RGB{200, 186, 184}, 0.5f);
            }
        }
    // Terracotta pots beside the door and by the tree.
    for (const int px : {38, 116})
        for (int y = 0; y < 17; ++y)
            for (int x = -6; x <= 6; ++x) {
                const int py = 106 - 8 + y - 8;
                if (y < 9) {
                    const float d = len(static_cast<float>(x) / 6.0f, static_cast<float>(y - 5) / 5.0f);
                    const float f = hash(static_cast<std::uint32_t>(x * 19 + y * 83 + px));
                    if (d + f * 0.25f < 1.0f)
                        put(px + x, py, f > 0.72f ? RGB{255, 206, 90} : f > 0.5f ? RGB{250, 124, 84} : RGB{76, 124, 62}, 0.42f);
                }
                else if (std::abs(x) <= 5 - (y - 9) / 3)
                    put(px + x, py, lerp(RGB{212, 126, 82}, RGB{122, 62, 52}, static_cast<float>(x + 5) / 10.0f), 0.36f);
            }
    // A cat dozes on the doorstep.
    static constexpr std::array<const char*, 7> Cat{"...........o.o..", "...........ooo..", "....ssooso.obobo", "..oosoosooooooo.",
                                                    ".ooooooooooowww.", "ooossssooooowwo.", "oooooooooooooo.."};
    for (int y = 0; y < 7; ++y)
        for (int x = 0; x < 16; ++x) {
            const char c = Cat[static_cast<std::size_t>(y)][x];
            if (c != '.')
                put(17 + x, 107 + y,
                    c == 'b'   ? RGB{40, 26, 24}
                    : c == 'w' ? RGB{255, 250, 236}
                    : c == 's' ? RGB{150, 128, 132}
                               : RGB{244, 226, 206},
                    0.62f);
            // It chose the warm patch in front of the door.
            if (c != '.')
                base_.at(17 + x, 107 + y) = c == 'b' ? RGB{36, 20, 16} : c == 's' ? RGB{120, 74, 50} : RGB{196, 142, 96};
        }
}

void AudioStringLightsScene::hang_garlands()
{
    builtRows_ = rows_->get();
    bulbs_.clear();
    int band = 0;
    for (int r = 0; r < builtRows_; ++r) {
        const auto& g = Garlands[static_cast<std::size_t>(r)];
        for (int b = 0; b < g.bulbs; ++b) {
            const float t = (static_cast<float>(b) + 0.5f) / static_cast<float>(g.bulbs);
            const int bin = band++ * 5 % static_cast<int>(spectrum_.value.size());
            bulbs_.push_back({t, 0.0f, 0.0f, hash(static_cast<std::uint32_t>(band * 37)), bin, r});
        }
    }
    // How much light reaches every spot from the left, middle and right bulbs.
    light_.assign(Pixels, {});
    for (const auto& b : bulbs_) {
        const auto& g = Garlands[static_cast<std::size_t>(b.row)];
        const float bx = g.x0 + (g.x1 - g.x0) * b.x, by = hang(g, b.x, g.sag);
        const std::size_t zone = static_cast<std::size_t>(std::clamp(static_cast<int>(bx * 3.0f / Side), 0, 2));
        for (int y = 0; y < Side; ++y)
            for (int x = 0; x < Side; ++x) {
                const float dx = static_cast<float>(x) - bx, dy = static_cast<float>(y) - by;
                light_[index(x, y)][zone] += g.size * 0.115f / (1.0f + (dx * dx + dy * dy) * 0.0032f);
            }
    }
    const float even = 3.0f / static_cast<float>(builtRows_);  // more rows should not wash the garden out
    for (auto& l : light_)
        for (auto& v : l) v *= even;
}

void AudioStringLightsScene::init_world()
{
    art_.resize(Side, Side);
    base_.resize(Side, Side);
    albedo_.resize(Side, Side);
    static constexpr std::array<RGB, 5> Sky{RGB{22, 28, 78}, RGB{44, 40, 104}, RGB{98, 58, 120}, RGB{178, 88, 108}, RGB{240, 146, 92}};
    for (int y = 0; y < Side; ++y)
        for (int x = 0; x < Side; ++x) {
            const float fx = static_cast<float>(x), fy = static_cast<float>(y);
            const float t = fy / 78.0f;
            RGB c = gradient(Sky, t * 0.75f + t * t * 0.25f);
            const float cloud = fbm(fx * 0.04f + 2.0f, fy * 0.17f, 41);
            c = lerp(c, lerp(RGB{84, 54, 118}, RGB{255, 160, 120}, t),
                     smoothstep(0.56f, 0.66f, cloud) * smoothstep(0.25f, 0.6f, t) * 0.55f);
            if (t < 0.55f && hash(static_cast<std::uint32_t>(x * 6151 + y * 389)) > 0.9935f)
                c = c + RGB{130, 126, 140} * (1.0f - t);
            base_.at(x, y) = c;
            // Far hill, then the hedge at the end of the garden.
            const float hill = 68.0f - 4.0f * std::sin(fx * 0.045f + 0.6f);
            if (fy > hill)
                base_.at(x, y) = lerp(RGB{104, 58, 104}, RGB{74, 46, 92}, (fy - hill) / 12.0f);
            const float hedge = 74.0f - 5.0f * noise(fx * 0.16f, 0.0f, 43) - 2.0f * noise(fx * 0.5f, 0.0f, 44);
            if (fy > hedge) {
                const float leaf = noise(fx * 0.55f, fy * 0.6f, 45);
                put(x, y, lerp(RGB{34, 62, 52}, RGB{84, 122, 74}, leaf), 0.30f);
            }
        }
    // A thin moon over the hedge.
    for (int y = -5; y <= 5; ++y)
        for (int x = -5; x <= 5; ++x) {
            const float fx = static_cast<float>(x), fy = static_cast<float>(y);
            if (len(fx, fy) < 4.8f && len(fx + 2.4f, fy + 1.2f) > 4.5f)
                base_.at(68 + x, 15 + y) = RGB{255, 238, 196};
        }
    paint_terrace();
    paint_house();
    paint_tree();
    hang_garlands();
    flies_.clear();
    for (int i = 0; i < 14; ++i) flies_.push_back({38.0f + rnd() * 86.0f, 62.0f + rnd() * 42.0f, rnd() * Tau, 0.5f + rnd() * 0.6f});
}

bool AudioStringLightsScene::render(rgb_matrix::FrameCanvas* canvas)
{
    AudioState::Snapshot audio;
    float dt = 0;
    canvas->Clear();
    if (!begin_frame(audio, dt))
        return false;
    if (art_.px.empty())
        init_world();
    if (builtRows_ != rows_->get())
        hang_garlands();
    spectrum_.update(audio, dt, 0.07f, 0.35f);

    const float kickF = feature(audio, AudioProtocol::Feature::Kick);
    if (events_.beatHit) {
        beat_.hit(0.5f + 0.5f * kickF);
        sway_.hit(0.6f);
    }
    if (events_.dropHit)
        drop_.hit();
    if (events_.dropHit || events_.sectionHit)
        palette_.next();
    beat_.decay(dt, 0.35f);
    drop_.decay(dt, 3.0f);
    sway_.decay(dt, 1.2f);
    palette_.update(dt, 2.0f);

    // Every bulb follows its own part of the spectrum; together they light the garden.
    std::array<float, 3> zone{};
    std::array<float, 3> count{};
    for (auto& b : bulbs_) {
        const float target = spectrum_.value[static_cast<std::size_t>(b.band)];
        b.level += (target - b.level) * (1.0f - std::exp(-dt / 0.12f));
        const auto& g = Garlands[static_cast<std::size_t>(b.row)];
        const float bx = g.x0 + (g.x1 - g.x0) * b.x;
        const std::size_t z = static_cast<std::size_t>(std::clamp(static_cast<int>(bx * 3.0f / Side), 0, 2));
        zone[z] += b.level;
        count[z] += 1.0f;
    }
    // The garden brightens and dims like dimmed lamps, never in one step.
    const float ease = 1.0f - std::exp(-dt / 0.40f);
    festive_ += (drop_.v - festive_) * ease;
    pulse_ += (beat_.v - pulse_) * (1.0f - std::exp(-dt / 0.12f));
    for (std::size_t z = 0; z < 3; ++z) {
        const float target = 0.64f + 0.55f * zone[z] / std::max(1.0f, count[z]) + 0.06f * pulse_ + 0.10f * festive_;
        zone_[z] += (target - zone_[z]) * ease;
    }
    const RGB party = hsv(palette_.value, 0.75f, 1.0f) * (1.0f / 255.0f);
    const RGB tint =
        lerp(RGB{1.0f, 1.0f, 1.0f}, RGB{0.55f + 0.8f * party.r, 0.55f + 0.8f * party.g, 0.55f + 0.8f * party.b}, 0.30f * festive_);

    for (std::size_t i = 0; i < Pixels; ++i) {
        const RGB &a = albedo_.px[i], &b = base_.px[i];
        if (a.r <= 0.0f) {  // sky and lit windows
            art_.px[i] = b;
            continue;
        }
        const auto& l = light_[i];
        const float k = l[0] * zone_[0] + l[1] * zone_[1] + l[2] * zone_[2];
        art_.px[i] = {b.r + a.r * k * tint.r, b.g + a.g * k * tint.g, b.b + a.b * k * tint.b};
    }

    // A breeze wanders through the leaves: patches shift by a pixel and swing back.
    const float breeze = time_ * 0.21f;
    for (const auto& f : flutter_)
        if (fract(f.phase + breeze) > 0.72f)
            art_.px[f.pixel] = art_.px[f.pixel + 1u];
    // Now and then a leaf sails down onto the lawn.
    const float glide = fract(time_ / 7.0f + 0.35f) * 1.25f;
    if (glide < 1.0f) {
        const float lx = 101.0f + 5.0f * std::sin(glide * 15.0f) - 9.0f * glide, ly = 44.0f + 48.0f * glide;
        art_.set(static_cast<int>(lx), static_cast<int>(ly), RGB{206, 200, 92});
        art_.set(static_cast<int>(lx) + 1, static_cast<int>(ly) + (std::cos(glide * 15.0f) > 0.0f ? 0 : 1), RGB{150, 164, 72});
    }
    // The hem of the tablecloth swings, the top stays put.
    for (int y = 104; y < 118; ++y) {
        const float loose = static_cast<float>(y - 102) / 16.0f;
        const int shift =
            static_cast<int>(std::lround(loose * (1.5f * std::sin(time_ * 1.25f - loose * 1.6f) + 0.8f * std::sin(time_ * 0.53f))));
        if (shift == 0)
            continue;
        std::array<RGB, 39> row;
        for (int x = 0; x < 39; ++x) row[static_cast<std::size_t>(x)] = art_.at(51 + x, y);
        for (int x = 3; x < 36; ++x) art_.at(51 + x, y) = row[static_cast<std::size_t>(std::clamp(x - shift, 0, 38))];
    }
    // The cat's tail curls up and lies down again.
    const RGB fur = art_.at(24, 111);
    const float curl = 0.5f + 0.5f * std::sin(time_ * 1.1f) * std::sin(time_ * 0.37f + 1.0f);
    float tailX = 17.0f, tailY = 112.0f;
    for (int k = 0; k < 7; ++k) {
        const float angle = Pi + 0.2f + (0.20f + 0.34f * curl) * static_cast<float>(k);
        art_.set(static_cast<int>(tailX), static_cast<int>(tailY), k > 4 ? RGB{255, 236, 196} : fur * 0.92f);
        tailX += std::cos(angle);
        tailY += std::sin(angle);
    }

    // Lantern on the table: the flame leans and breathes, but never flashes.
    const float flame = 0.86f + 0.09f * std::sin(time_ * 5.3f) + 0.05f * std::sin(time_ * 8.9f + 1.0f);
    glow(art_, 70.0f, 91.0f, 17.0f, RGB{190, 96, 30} * (0.62f * flame));
    for (int y = 84; y < 99; ++y)
        for (int x = 66; x < 75; ++x) {
            const bool frame = y == 86 || y == 98 || x == 66 || x == 74;
            if (y < 86) {
                if (std::abs(x - 70) <= y - 83)
                    art_.set(x, y, RGB{92, 60, 52});
            }
            else
                art_.set(x, y,
                         frame ? RGB{104, 68, 54}
                               : lerp(RGB{255, 190, 86}, RGB{216, 110, 40}, std::fabs(static_cast<float>(x) - 70.0f) / 5.0f) * flame);
        }
    for (int y = 93; y < 97; ++y) art_.set(70, y, RGB{255, 232, 190});
    const float lean = std::sin(time_ * 2.7f) + 0.6f * std::sin(time_ * 4.9f + 0.7f);
    const int tall = 3 + static_cast<int>(1.5f + 1.4f * std::sin(time_ * 3.9f));
    for (int k = 0; k < tall; ++k)
        art_.set(70 + static_cast<int>(std::lround(lean * 0.22f * static_cast<float>(k))), 92 - k,
                 k < 2 ? RGB{255, 246, 190} : RGB{255, 214, 120});

    // --- garlands: cable, then warm glass bulbs ---
    const auto droop = [&](const Garland& g, int r) {
        return g.sag * (1.0f + (0.035f + 0.05f * sway_.v) * std::sin(time_ * 1.7f + static_cast<float>(r) * 1.9f));
    };
    for (int r = builtRows_ - 1; r >= 0; --r) {
        const auto& g = Garlands[static_cast<std::size_t>(r)];
        const float sag = droop(g, r);
        const int from = std::max(0, static_cast<int>(g.x0)), to = std::min(Side - 1, static_cast<int>(g.x1));
        for (int x = from; x <= to; ++x)
            art_.set(x, static_cast<int>(hang(g, (static_cast<float>(x) - g.x0) / (g.x1 - g.x0), sag)), RGB{40, 30, 48});
    }
    for (std::size_t n = bulbs_.size(); n-- > 0;) {
        const auto& b = bulbs_[n];
        const auto& g = Garlands[static_cast<std::size_t>(b.row)];
        const float x = std::floor(g.x0 + (g.x1 - g.x0) * b.x) + 0.5f, y = std::floor(hang(g, b.x, droop(g, b.row))) + 2.5f + 0.5f * g.size;
        const float bright = 0.80f + 0.26f * b.level + 0.08f * pulse_;
        // Warm glass by default, festive colours swell in after a drop.
        const RGB glass = lerp(Warm, RGB{255, 158, 66}, b.tint);
        const RGB colour = lerp(glass, Festive[(n + palette_.index) % Festive.size()], 0.75f * festive_);
        halo(art_, x, y, 4.0f + 3.2f * g.size + 3.0f * b.level, colour * (0.30f * bright));
        art_.set(static_cast<int>(x), static_cast<int>(y - g.size) - 1, RGB{70, 52, 54});
        art_.disc(x, y, g.size, colour * bright, false);
        art_.set(static_cast<int>(x), static_cast<int>(y), lerp(colour, RGB{255, 248, 220}, 0.70f));
        if (g.size > 1.7f)
            art_.set(static_cast<int>(x) - 1, static_cast<int>(y) - 1, lerp(colour, RGB{255, 248, 220}, 0.45f));
    }

    // --- fireflies over the lawn, brighter with the high notes ---
    if (fireflies_->get()) {
        const float treble = spectrum_.band(0.55f, 1.0f);
        for (auto& f : flies_) {
            f.phase += dt * f.speed;
            f.x += std::cos(f.phase * 0.7f) * dt * 5.0f * f.speed;
            f.y += std::sin(f.phase * 1.1f) * dt * 3.5f;
            if (f.x < 36.0f)
                f.x += 92.0f;
            if (f.x > Side + 3.0f)
                f.x -= 92.0f;
            f.y = std::clamp(f.y, 58.0f, 108.0f);
            const float wave = std::max(0.0f, std::sin(f.phase * 1.6f));
            const float blink = wave * wave * (0.65f + 0.5f * treble);
            glow(art_, f.x, f.y, 4.0f, RGB{150, 220, 70} * (0.55f * blink));
            art_.mix(static_cast<int>(f.x), static_cast<int>(f.y), RGB{236, 255, 150}, std::min(1.0f, blink * 1.3f));
        }
    }
    present(art_, buf_, canvas);
    return true;
}

SceneDescriptor AudioStringLightsScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "string-lights";
    d.tags = {"music", "garden", "evening", "calm", "cozy", "audio-reactive", "beat-driven", "music-showcase",
              "style:acoustic", "style:chill"};
    d.intensity = 0.32f;
    d.motion = 0.28f;
    d.music_affinity = 0.9f;
    d.performance_cost = 0.40f;
    return d;
}
}  // namespace Scenes
