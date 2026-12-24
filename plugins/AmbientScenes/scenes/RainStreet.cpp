#include "RainStreet.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

using namespace AudioKit;

namespace AmbientScenes::RainStreet {
namespace {

constexpr RGB WarmLight{255, 190, 104};
constexpr RGB DeepOrange{255, 150, 66};
constexpr RGB PaleLight{250, 222, 160};
constexpr RGB DarkGlass{34, 44, 74};

float noise(int x, int y)
{
    return hash(static_cast<uint32_t>(x) * 73856093u ^ static_cast<uint32_t>(y) * 19349663u);
}

class Painter {
    std::vector<RGB>& px_;
    RGB air_{};
    float haze_ = 0.0f;

public:
    explicit Painter(std::vector<RGB>& px) : px_(px) {}

    /// Everything painted from now on fades towards the colour of the air by `amount`.
    void distance(const RGB& air, float amount)
    {
        air_ = air;
        haze_ = amount;
    }
    void dot(int x, int y, const RGB& c, float a = 1.0f)
    {
        if (x < 0 || y < 0 || x >= Size || y >= Size)
            return;
        auto& p = px_[static_cast<size_t>(y * Size + x)];
        p = lerp(p, lerp(c, air_, haze_), a);
    }
    /// A lamp or lit window: light cuts through the haze better than a wall does.
    void lit(int x, int y, const RGB& c)
    {
        if (x >= 0 && y >= 0 && x < Size && y < Size)
            px_[static_cast<size_t>(y * Size + x)] = lerp(c, air_, haze_ * 0.45f);
    }
    /// Filled box; x1 and y1 are inclusive.
    void box(int x0, int y0, int x1, int y1, const RGB& c)
    {
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) dot(x, y, c);
    }
    void glow(float cx, float cy, float radius, const RGB& c, float strength)
    {
        const float reach = radius * 2.4f;
        const float inv = 1.0f / (radius * radius);
        for (int y = std::max(0, static_cast<int>(cy - reach)); y <= std::min(Size - 1, static_cast<int>(cy + reach)); ++y)
            for (int x = std::max(0, static_cast<int>(cx - reach)); x <= std::min(Size - 1, static_cast<int>(cx + reach)); ++x) {
                const float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
                auto& p = px_[static_cast<size_t>(y * Size + x)];
                p = p + c * (strength * std::exp(-(dx * dx + dy * dy) * inv));
            }
    }
};

/// Plastered or brick wall, darker towards the roof and warmed from below by the shops.
void wall(Painter& p, int x0, int x1, int top, const RGB& c, bool brick)
{
    for (int y = top; y < Ground; ++y) {
        const float up = static_cast<float>(Ground - y) / (Ground - top);
        const float warm = smoothstep(40.0f, 72.0f, static_cast<float>(y));
        for (int x = x0; x <= x1; ++x) {
            float shade = 1.0f - 0.22f * up;
            if (brick) {
                const bool joint = y % 3 == 0 || (x + (y / 3 % 2) * 3) % 6 == 0;
                shade *= joint ? 0.86f : 0.97f + 0.12f * noise((x + (y / 3 % 2) * 3) / 6, y / 3);
            }
            else {
                shade *= 0.97f + 0.06f * noise(x / 2, y / 3);
            }
            if (x == x0)
                shade *= 1.22f;
            if (x == x1)
                shade *= 0.62f;
            p.dot(x, y, c * shade + RGB{30, 14, 2} * warm);
        }
    }
}

void window(Painter& p, int x, int y, int w, int h, const RGB& light, bool on, const RGB& frame)
{
    p.box(x - 1, y - 1, x + w, y + h, frame * 0.62f);
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i) {
            const bool bar = i == w / 2 || j == h / 3;
            if (!on) {
                p.dot(x + i, y + j, bar ? frame * 0.7f : DarkGlass * (1.35f - 0.5f * static_cast<float>(j) / h));
            }
            else if (bar) {
                p.dot(x + i, y + j, light * 0.48f);
            }
            else {
                const bool curtain = i == 0 || i == w - 1;
                p.lit(x + i, y + j, light * ((curtain ? 0.72f : 0.92f) + 0.08f * noise(x + i, y + j)));
            }
        }
    p.box(x - 1, y + h, x + w, y + h, frame * 1.35f);  // sill
}

void awning(Painter& p, const Eave& e, const RGB& a, const RGB& b)
{
    constexpr int Rise = 7;
    for (int j = 0; j <= Rise; ++j)
        for (int x = e.x0; x <= e.x1; ++x) {
            if (j == 0 && (x == e.x0 || x == e.x1))
                continue;
            const int stripe = (x - e.x0) / 3 % 2;
            if (j == Rise && (x - e.x0) % 3 == 1)
                continue;  // scalloped edge
            p.dot(x, e.y - Rise + j, (stripe ? a : b) * (j < 2 ? 1.05f : j >= Rise - 1 ? 0.62f : 0.86f));
        }
}

/// A lit shop front below an awning: bright glass, darker sill, a plinth at the foot.
void shop(Painter& p, int x0, int x1, int top, const RGB& light, const RGB& frame)
{
    p.box(x0, top, x1, Ground - 1, frame);
    for (int y = top; y < Ground - 4; ++y)
        for (int x = x0 + 1; x < x1; ++x) {
            const float fall = 1.0f - 0.25f * static_cast<float>(y - top) / (Ground - 4 - top);
            p.lit(x, y, light * (fall * (0.95f + 0.05f * noise(x, y))));
        }
    p.box(x0, Ground - 4, x1, Ground - 4, frame * 1.7f);
}

void door(Painter& p, int x, int top, const RGB& c, const RGB& light)
{
    p.box(x, top, x + 6, Ground - 1, c * 0.55f);
    p.box(x + 1, top + 1, x + 5, Ground - 1, c);
    for (int y = top + 2; y < top + 8; ++y)
        for (int i = 2; i <= 4; ++i) p.lit(x + i, y, light * 0.85f);
    p.lit(x + 5, top + 9, PaleLight);
}

void roof(Painter& p, int x0, int x1, int top, int base, int inset, const RGB& c)
{
    for (int y = top; y < base; ++y) {
        const float t = static_cast<float>(base - y) / (base - top);
        const int in = static_cast<int>(std::lround(t * inset));
        for (int x = x0 + in; x <= x1 - in; ++x) {
            const bool edge = y == top || x == x0 + in;
            const float tile = (y + x / 2) % 3 == 0 ? 0.85f : 1.0f;
            p.dot(x, y, c * (edge ? 1.65f : tile));  // the wet edge catches the sky
        }
    }
}

void person(Painter& p, int x, int foot, const RGB& coat)
{
    p.box(x, foot - 7, x + 2, foot - 2, coat);
    p.box(x, foot - 1, x, foot, coat * 0.6f);
    p.box(x + 2, foot - 1, x + 2, foot, coat * 0.6f);
    p.box(x, foot - 10, x + 2, foot - 8, {196, 140, 104});
    p.box(x, foot - 10, x + 2, foot - 10, {48, 30, 28});
}

void paint_far_street(Painter& p, const RGB& air, float fog, float storm)
{
    // Roofs far behind the row, a church tower and the lights of the side street.
    p.distance(air, 0.35f + 0.45f * fog);
    const RGB distant{58, 62, 104};
    p.box(54, 48, 60, Ground, distant * 0.9f);
    p.box(67, 51, 74, Ground, distant * 0.82f);
    p.box(56, 26, 64, 60, distant * 1.08f);
    p.box(56, 26, 56, 60, distant * 1.4f);
    for (int j = 0; j < 14; ++j) {
        const int half = j * 5 / 14;
        p.box(60 - half, 12 + j, 60 + half, 12 + j, distant * 0.8f);
        p.dot(60 - half, 12 + j, distant * 1.4f);
    }
    p.box(60, 9, 60, 12, distant);
    p.box(56, 38, 64, 38, distant * 0.7f);
    for (int y = -3; y <= 3; ++y)
        for (int x = -3; x <= 3; ++x)
            if (x * x + y * y <= 10)
                p.lit(60 + x, 32 + y, x * x + y * y >= 9 ? DeepOrange * 0.7f : PaleLight * 0.92f);
    p.dot(60, 31, {60, 44, 40});
    p.dot(60, 30, {60, 44, 40});
    p.dot(60, 32, {60, 44, 40});
    p.dot(61, 32, {60, 44, 40});
    p.distance(air, 0.2f + 0.5f * fog);
    const RGB middle{52, 52, 86};
    p.box(54, 56, 58, Ground, middle);
    p.box(70, 58, 74, Ground, middle * 0.9f);
    for (int j = 0; j < 4; ++j) p.box(54, 52 + j, 54 + j, 52 + j, middle * 0.8f);
    for (const auto& [x, y] : {std::pair{55, 60}, {55, 67}, {57, 74}, {71, 62}, {72, 69}, {57, 60}}) {
        p.lit(x, y, WarmLight * 0.85f);
        p.lit(x, y + 1, WarmLight * 0.75f);
    }
    // The alley floor shines towards a warm glow at its far end.
    for (int y = 76; y < Ground; ++y)
        for (int x = 54 + (Ground - y) / 3; x <= 74 - (Ground - y) / 3; ++x)
            p.lit(x, y, lerp(RGB{80, 66, 86}, RGB{196, 124, 84}, 1.0f - std::fabs(x - 64.0f) / 8.0f) * (0.85f - 0.2f * storm));
}

void paint_houses(Painter& p, const RGB& air, float fog, float storm)
{
    // Fog bleaches the houses; a cloudburst veils them in blue-grey water.
    p.distance(lerp(air, RGB{42, 58, 98}, storm), 0.02f + 0.52f * fog + 0.36f * storm);
    // The café: red brick, striped awning.
    const RGB brick{138, 62, 60};
    roof(p, 0, 35, 8, 18, 3, {70, 72, 108});
    p.box(6, 3, 10, 12, brick * 0.62f);
    p.box(5, 3, 11, 3, brick * 1.1f);
    wall(p, 0, 35, 18, brick, true);
    p.box(0, 18, 35, 19, RGB{196, 146, 122} * 0.8f);
    p.box(0, 38, 35, 38, brick * 0.7f);
    for (int f = 0; f < 2; ++f)
        for (int i = 0; i < 3; ++i)
            window(p, 4 + i * 11, 24 + f * 18, 5, 9, i == 1 ? PaleLight : WarmLight, (f * 3 + i) % 5 != 2, {176, 126, 108});
    p.box(0, 59, 35, 62, {30, 62, 60});
    p.box(0, 59, 35, 59, {92, 140, 122});
    shop(p, 1, 25, 68, {255, 184, 92}, {52, 36, 40});
    door(p, 27, 69, {42, 92, 86}, WarmLight);
    for (const int x : {5, 13, 21}) {
        p.dot(x, 72, {120, 66, 40});
        p.lit(x, 73, {255, 246, 206});
    }
    // Guests at the café tables.
    const RGB guest{92, 46, 42};
    for (const int x : {4, 10, 18}) {
        p.box(x, 76, x + 1, 77, guest);
        p.box(x - 1, 78, x + 2, 81, guest * 0.9f);
    }
    p.box(6, 80, 9, 80, guest * 0.7f);
    awning(p, Eaves[0], {206, 54, 50}, {240, 212, 176});

    // A narrow blue house with a stepped gable.
    const RGB blue{66, 92, 134};
    wall(p, 36, 53, 30, blue, false);
    for (int j = 0; j < 6; ++j) {
        const int in = (5 - j) * 3 / 2;
        p.box(36 + in, 18 + j * 2, 53 - in, 19 + j * 2, blue * 0.86f);
        p.box(36 + in, 18 + j * 2, 53 - in, 18 + j * 2, blue * 1.55f);
    }
    for (int y = -1; y <= 1; ++y)
        for (int x = -1; x <= 2; ++x) p.lit(44 + x, 26 + y, WarmLight * 0.95f);
    window(p, 39, 34, 4, 8, WarmLight, true, {128, 152, 186});
    window(p, 47, 34, 4, 8, WarmLight, false, {128, 152, 186});
    window(p, 39, 49, 4, 8, WarmLight, false, {128, 152, 186});
    window(p, 47, 49, 4, 8, {120, 200, 214}, true, {128, 152, 186});
    p.box(36, 62, 53, 63, blue * 1.4f);
    shop(p, 37, 45, 67, {104, 214, 204}, {30, 42, 66});
    for (int x = 39; x <= 43; x += 2) p.box(x, 77 - (x % 3), x, 81, {32, 92, 104});
    door(p, 46, 68, {168, 74, 58}, PaleLight);

    // An ochre house over a flower shop.
    const RGB ochre{164, 116, 70};
    roof(p, 74, 99, 15, 27, 4, {78, 70, 104});
    p.box(84, 18, 89, 26, ochre * 0.8f);
    window(p, 85, 20, 4, 5, WarmLight, true, {150, 122, 102});
    wall(p, 74, 99, 27, ochre, false);
    p.box(74, 27, 99, 28, ochre * 1.25f);
    for (int f = 0; f < 2; ++f)
        for (int i = 0; i < 3; ++i)
            window(p, 77 + i * 8, 33 + f * 15, 4, 8, i == 2 ? DeepOrange : WarmLight, (f + i * 2) % 3 != 1, {212, 176, 126});
    p.box(74, 61, 99, 62, ochre * 1.2f);
    shop(p, 75, 91, 67, {255, 206, 170}, {40, 62, 50});
    door(p, 92, 69, {70, 120, 78}, PaleLight);
    static constexpr std::array<RGB, 4> Blooms{{{236, 74, 116}, {250, 186, 62}, {214, 92, 196}, {244, 236, 226}}};
    for (int x = 77; x <= 89; ++x) {
        p.dot(x, 80 - x % 2, Blooms[static_cast<size_t>(x / 2 % 4)]);
        p.dot(x, 81 - x % 2, Blooms[static_cast<size_t>(x / 2 % 4)] * 0.8f);
        p.dot(x, 82, {54, 116, 62});
        p.dot(x, 83, {44, 88, 56});
    }
    for (const int x : {78, 83, 88}) {
        p.box(x - 1, 72, x + 1, 73, {70, 136, 78});
        p.dot(x, 71, {236, 96, 120});
        p.box(x, 74, x, 75, {150, 96, 84});
    }
    awning(p, Eaves[1], {54, 138, 92}, {214, 226, 188});

    // A tall plum house with a bookshop.
    const RGB plum{112, 72, 124};
    wall(p, 100, 127, 13, plum, true);
    roof(p, 100, 127, 4, 13, 2, {66, 70, 106});
    p.box(100, 13, 127, 14, plum * 1.5f);
    p.box(116, 0, 121, 8, plum * 0.55f);
    for (int f = 0; f < 3; ++f)
        for (int i = 0; i < 3; ++i)
            window(p, 103 + i * 9, 19 + f * 14, 5, 8, f == 1 ? PaleLight : WarmLight, (f * 2 + i) % 4 != 1, {164, 126, 168});
    p.box(100, 60, 127, 61, plum * 1.4f);
    shop(p, 101, 119, 67, {255, 198, 116}, {66, 38, 46});
    static constexpr std::array<RGB, 5> Books{{{188, 58, 52}, {52, 122, 130}, {226, 158, 60}, {84, 88, 150}, {124, 62, 104}}};
    for (int x = 103; x <= 117; ++x) {
        p.box(x, 72, x, 74, Books[static_cast<size_t>(noise(x, 1) * 4.99f)]);
        p.box(x, 78, x, 81, Books[static_cast<size_t>(noise(x, 2) * 4.99f)]);
    }
    p.box(103, 75, 117, 75, {110, 62, 40});
    door(p, 120, 69, {60, 76, 130}, WarmLight);
    awning(p, Eaves[2], {58, 92, 160}, {222, 206, 184});

    if (storm > 0.5f) {
        // Two people wait out the cloudburst below the awnings.
        person(p, 22, Ground - 1, {64, 86, 140});
        person(p, 94, Ground - 1, {150, 62, 60});
    }
}

void paint_ground(Painter& p, const RGB& air, float fog)
{
    for (int y = Ground; y < Size; ++y) {
        const bool pavement = y < Kerb;
        p.distance(air, fog * std::max(0.0f, 0.42f - (y - Ground) * 0.011f));
        // Paving rows get taller towards the viewer.
        const int depth = y - Kerb;
        const int row = static_cast<int>(std::sqrt(std::max(0, depth) * 5.0f));
        const bool joint = depth > 0 && row != static_cast<int>(std::sqrt((depth - 1) * 5.0f));
        const int stone = 5 + row / 2;
        for (int x = 0; x < Size; ++x) {
            RGB c;
            if (pavement) {
                c = RGB{70, 66, 92} * ((x * 2 + y) % 14 < 1 ? 0.8f : 1.0f);
                if (y == Kerb - 1)
                    c = {104, 98, 126};
            }
            else {
                const int column = x + (row % 2) * stone / 2;
                c = RGB{35, 40, 66} * (0.88f + 0.3f * noise(column / stone, row));
                if (depth <= 0 || joint || column % stone == 0)
                    c = c * 0.72f;
            }
            p.dot(x, y, c);
        }
    }
}

void paint_lamp(Painter& p, float fog)
{
    p.distance({}, 0.0f);
    const int x = static_cast<int>(LampX), y = static_cast<int>(LampY);
    const RGB iron{26, 26, 42}, rim{128, 92, 70};
    p.box(x, y + 6, x + 1, Kerb - 1, iron);
    p.box(x, y + 6, x, Kerb - 3, rim * 0.75f);
    p.box(x - 1, Kerb - 8, x + 2, Kerb - 1, iron);
    p.box(x - 2, Kerb - 2, x + 3, Kerb, iron);
    p.box(x - 1, Kerb - 8, x - 1, Kerb - 2, rim * 0.6f);
    p.box(x - 3, y + 8, x + 4, y + 8, iron);
    // Lantern: a hood, four panes and the flame.
    p.box(x, y - 7, x + 1, y - 6, iron);
    p.box(x - 1, y - 5, x + 2, y - 5, iron);
    p.box(x - 3, y - 4, x + 4, y - 4, rim * 0.5f);
    for (int j = 0; j < 9; ++j) {
        const int in = j / 4;
        for (int i = -3 + in; i <= 4 - in; ++i) {
            const bool edge = i == -3 + in || i == 4 - in;
            p.lit(x + i, y - 3 + j, edge ? iron : lerp(RGB{255, 206, 120}, RGB{255, 250, 224}, 1.0f - std::fabs(i - 0.5f) / 3.0f));
        }
    }
    p.box(x - 1, y + 6, x + 2, y + 6, iron);
    p.glow(LampX + 0.5f, LampY + 1, 8.0f + 3.0f * fog, {255, 176, 92}, 0.42f);
    p.glow(LampX + 0.5f, LampY + 1, 22.0f + 9.0f * fog, {255, 156, 80}, 0.20f);
}

/// Mirrors the houses onto the ground, drawn out downwards and stronger in puddles.
void mirror(Picture& out, float fog)
{
    for (int y = Ground; y < Size; ++y) {
        const int down = y - Ground;
        const float centre = Ground - 1 - down * 1.3f;
        const int smear = 2 + down / 5;
        for (int x = 0; x < Size; ++x) {
            RGB sum;
            float total = 0;
            for (int j = -smear; j <= smear; ++j)
                for (int i = -1; i <= 1; ++i) {
                    const int sx = std::clamp(x + i, 0, Size - 1);
                    const int sy = std::clamp(static_cast<int>(centre) + j, 0, Ground - 1);
                    const float weight = i == 0 ? 2.0f : 1.0f;
                    const RGB& c = out.scene[static_cast<size_t>(sy * Size + sx)];
                    sum = sum + RGB{std::min(c.r, 255.0f), std::min(c.g, 255.0f), std::min(c.b, 255.0f)} * weight;
                    total += weight;
                }
            sum = sum * (1.0f / total);
            const float bright = std::max({sum.r, sum.g, sum.b}) / 255.0f;
            // Wet stone swallows grey light and keeps the colours.
            const float grey = std::min({sum.r, sum.g, sum.b});
            sum = {sum.r - 0.35f * grey, sum.g - 0.35f * grey, sum.b - 0.35f * grey};
            const float puddle = smoothstep(0.15f, 0.7f, std::sin(x * 0.075f + y * 0.05f + 0.8f) * std::sin(y * 0.24f - x * 0.03f));
            const float wet = y < Kerb ? 0.30f : 0.52f + 0.40f * puddle;
            // The lamp draws a long, broken column of light towards the viewer.
            const float off = (x + 0.5f - LampX - 0.5f) / (2.2f + down * 0.09f);
            const float column =
                std::exp(-off * off) * smoothstep(4.0f, 14.0f, static_cast<float>(down)) * (0.55f + 0.45f * noise(3, y / 2));
            out.reflection[static_cast<size_t>(y * Size + x)] =
                sum * (wet * (0.25f + 1.15f * bright) * (1.0f - 0.38f * fog)) + RGB{255, 176, 96} * (0.62f * column);
        }
    }
}

}  // namespace

Picture paint(const Weather& weather)
{
    const float fog = std::clamp(weather.fog, 0.0f, 1.0f), storm = std::clamp(weather.storm, 0.0f, 1.0f);
    Picture out;
    constexpr size_t Count = static_cast<size_t>(Size * Size);
    out.scene.assign(Count, {});
    out.reflection.assign(Count, {});
    out.light.assign(Count, 0.0f);

    // Dusk: blue overhead, a band of violet and the town's own glow behind the roofs.
    const RGB high = lerp(lerp(RGB{26, 40, 88}, RGB{20, 28, 58}, storm), RGB{70, 82, 122}, fog);
    const RGB low = lerp(lerp(RGB{122, 88, 134}, RGB{66, 68, 104}, storm), RGB{142, 132, 158}, fog);
    for (int y = 0; y < Ground; ++y) {
        const RGB c = lerp(high, low, smoothstep(-6.0f, 62.0f, static_cast<float>(y)));
        for (int x = 0; x < Size; ++x) {
            // Heavy cloud bellies, one step lighter or darker than the sky.
            const float cloud = std::sin(x * 0.07f + 1.4f * std::sin(y * 0.16f)) * std::sin(y * 0.33f + x * 0.02f);
            out.scene[static_cast<size_t>(y * Size + x)] = c * (1.0f + (0.10f + 0.10f * storm) * cloud * (1.0f - 0.7f * fog));
        }
    }
    Painter p(out.scene);
    const RGB air = lerp(low, RGB{146, 140, 166}, fog);
    paint_far_street(p, air, fog, storm);
    paint_houses(p, air, fog, storm);
    paint_ground(p, air, fog);
    p.distance({}, 0.0f);
    // Light spilling out of the shops, wider and softer in mist.
    const float spread = 1.0f + 0.6f * fog;
    p.glow(14, 79, 13 * spread, {255, 150, 70}, 0.16f);
    p.glow(41, 76, 7 * spread, {70, 210, 200}, 0.16f);
    p.glow(83, 78, 10 * spread, {255, 160, 130}, 0.14f);
    p.glow(111, 78, 12 * spread, {255, 166, 84}, 0.15f);
    paint_lamp(p, fog);
    mirror(out, fog);

    for (int y = 0; y < Size; ++y) {
        const float below = y + 0.5f - LampY;
        const float half = 5.0f + std::max(0.0f, below) * 0.62f;
        const float reach = below < 0 ? std::exp(-below * below * 0.012f) : std::exp(-below / 80.0f);
        const float shops = 0.35f * smoothstep(50.0f, 76.0f, static_cast<float>(y));
        for (int x = 0; x < Size; ++x) {
            const float dx = (x + 0.5f - LampX) / half;
            const float cone = std::exp(-dx * dx * 1.2f) * reach;
            const size_t i = static_cast<size_t>(y * Size + x);
            out.light[i] = std::min(1.0f, cone + shops);
            // The wet air below the lamp glows.
            if (below > 0 && y < Ground + 12)
                out.scene[i] =
                    out.scene[i] + RGB{255, 172, 96} * ((0.075f + 0.03f * fog) * cone * smoothstep(98.0f, 80.0f, static_cast<float>(y)));
        }
    }
    return out;
}

}  // namespace AmbientScenes::RainStreet
