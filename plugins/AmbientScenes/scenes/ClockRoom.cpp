#include "ClockRoom.h"

#include <shared/matrix/environment/paint.h>
#include <shared/matrix/painter/Painter.h>

#include <algorithm>
#include <cmath>

namespace AmbientScenes::ClockRoom {
using namespace Painting;

namespace {

// Only the strip above the tubes and the gaps between them stay in view, so the
// roofs and gables stand high in the window.
void paint_town(Painter& p)
{
    struct House {
        int x0, x1, ridge, eaves;
        Rgb wall, roof;
        bool gable;
    };
    p.depth = 0.75f;  // church and roofs in the distance
    p.wall(78, 27, 90, 87, {0.50f, 0.48f, 0.54f}, Texture::Stone, 4);
    p.wall(80, 17, 86, 87, {0.56f, 0.54f, 0.60f}, Texture::Stone, 3);
    for (int y = 3; y < 17; ++y) {
        const int half = (y - 3) * 4 / 14;
        for (int x = 83 - half; x <= 83 + half; ++x) p.dot(x, y, scale({0.32f, 0.44f, 0.48f}, x < 83 ? 1.15f : 0.80f));
    }
    p.lamp(83, 21, {1.0f, 0.84f, 0.52f}, p.lamps());
    p.roof(20, 44, 58, 27, 40, 62, {0.44f, 0.34f, 0.40f}, false, 5);
    p.wall(42, 28, 62, 87, {0.60f, 0.54f, 0.56f}, Texture::Plaster, 6);

    p.depth = 0.22f;
    static constexpr House houses[] = {{8, 30, 11, 22, {0.72f, 0.36f, 0.28f}, {0.40f, 0.26f, 0.30f}, false},
                                       {31, 45, 13, 27, {0.86f, 0.68f, 0.40f}, {0.52f, 0.27f, 0.20f}, true},
                                       {63, 78, 17, 26, {0.44f, 0.56f, 0.66f}, {0.34f, 0.30f, 0.40f}, false},
                                       {90, 104, 11, 25, {0.80f, 0.56f, 0.50f}, {0.46f, 0.24f, 0.22f}, true},
                                       {105, 120, 14, 23, {0.62f, 0.48f, 0.68f}, {0.34f, 0.28f, 0.38f}, false}};
    uint32_t id = 20;
    for (const auto& h : houses) {
        ++id;
        p.wall(h.x0, h.eaves, h.x1, 87, h.wall, id % 2 ? Texture::Brick : Texture::Plaster, id);
        const int mid = (h.x0 + h.x1) / 2;
        if (h.gable) {
            for (int y = h.ridge; y < h.eaves; ++y) {  // the gable end below its roof edge
                const int half = (y - h.ridge) * (h.x1 - h.x0 + 2) / (2 * (h.eaves - h.ridge));
                for (int x = mid - half; x <= mid + half; ++x) {
                    const int edge = half - std::abs(x - mid);
                    if (edge < 2)
                        p.dot(x, y, p.snowy(scale(h.roof, x < mid ? 1.3f : 0.9f), 0.95f));
                    else
                        p.dot(x, y, scale(h.wall, 0.72f + 0.2f * grain(x, y, id)));
                }
            }
            p.window(mid - 1, h.eaves - 6, 3, 4, {0.90f, 0.86f, 0.76f}, {1.0f, 0.78f, 0.42f});
        }
        else {
            p.roof(h.ridge, h.x0 + 3, h.x1 - 3, h.eaves, h.x0 - 1, h.x1 + 1, h.roof, false, id);
            const int cx = h.x0 + 5;
            p.box(cx, h.ridge - 4, cx + 2, h.ridge + 2, {0.50f, 0.30f, 0.26f});
            p.box(cx - 1, h.ridge - 5, cx + 3, h.ridge - 5, p.snowy({0.60f, 0.40f, 0.34f}, 0.9f));
        }
        for (int row = 0; row < 5; ++row)
            for (int col = 0; col < 2 + (h.x1 - h.x0 > 18 ? 1 : 0); ++col) {
                const float on = hash01(id * 31u + static_cast<uint32_t>(row * 7 + col)) > 0.34f ? 1.0f : 0.0f;
                p.window(h.x0 + 3 + col * 7, h.eaves + 4 + row * 12, 3, 5, {0.88f, 0.84f, 0.76f},
                         on > 0 && (row + col) % 3 == 0 ? Rgb{1.0f, 0.66f, 0.30f} : Rgb{1.0f, 0.80f, 0.46f}, on);
            }
    }
    p.depth = 0.0f;
}

}  // namespace

void paint(Canvas& cv, std::vector<uint8_t>& glass, const Environment::Look& look)
{
    cv.resize(Size, Size);
    glass.assign(static_cast<size_t>(Size * Size), 0);
    const Environment::Surface s{cv.px.data(), Size, Size, 1.0f};
    Environment::paint_sky(s, look, 60.0f);
    Environment::paint_stars(s, look, 30.0f, 0.0f, 7, 60);
    Environment::paint_moon(s, look, {55.0f, 8.0f}, 4.5f);
    Environment::paint_clouds(s, look, 0.0f, 1.0f, 16.0f);
    Painter town(cv, look);
    paint_town(town);
    Environment::paint_fog(s, look, 0.0f, 6.0f, 88.0f);

    // Indoors: daylight from the window, otherwise a lamp somewhere behind us.
    const auto a = look.ambient;
    const float day = look.daylight;
    const Rgb light = mix({0.52f, 0.36f, 0.26f}, {0.80f * a.r + 0.10f, 0.80f * a.g + 0.09f, 0.80f * a.b + 0.08f}, day);
    const auto put = [&](int x, int y, Rgb albedo, float f) { cv.set(x, y, scale(tinted(albedo, light), f)); };

    for (int y = 0; y < Size; ++y)
        for (int x = 0; x < Size; ++x) {
            const bool in_window = x >= GlassX0 && x <= GlassX1 && y <= GlassY1;
            const int bar = std::min({x - GlassX0, GlassX1 - x, GlassY1 - y});
            const int cross = std::min(x - 63, 65 - x);  // the bar between the casements
            if (in_window && bar >= 3 && cross < -1 && y > 1) {
                glass[static_cast<size_t>(y * Size + x)] = 1;
                continue;
            }
            if (in_window) {  // painted wooden frame, lit from outside along its inner edge
                const bool inner = bar == 2 || cross == -1 || y == 1;
                put(x, y, {0.94f, 0.88f, 0.76f}, (inner ? 1.15f : 0.78f) * (0.92f + 0.14f * grain(x, y / 4, 3)));
                continue;
            }
            // Wallpaper: deep green with a faint stripe and small sprigs.
            const bool stripe = x % 10 < 5;
            float f = (stripe ? 0.92f : 1.06f) * (0.90f + 0.16f * soft_noise(x * 0.2f, y * 0.2f, 5));
            Rgb c{0.17f, 0.36f, 0.31f};
            if ((x % 10 == 2 && y % 8 == 3) || (std::abs(x % 10 - 2) == 1 && y % 8 == 4))
                c = {0.62f, 0.56f, 0.32f};
            put(x, y, c, f);
        }
    // Window sill.
    for (int y = GlassY1 + 1; y < GlassY1 + 5; ++y)
        for (int x = GlassX0 - 3; x <= GlassX1 + 3; ++x) put(x, y, {0.94f, 0.88f, 0.76f}, y == GlassY1 + 1 ? 1.2f : 0.62f);

    // Heavy curtains drawn aside: folds as light and dark bands, a gold hem.
    for (int side : {0, 1})
        for (int y = 0; y < 112; ++y) {
            const float tie = 1.0f - 0.45f * std::exp(-std::pow((y - 70.0f) / 16.0f, 2.0f));
            const int width = static_cast<int>(19.0f * tie + 1.6f * std::sin(y * 0.09f));
            for (int i = 0; i < width; ++i) {
                const float u = static_cast<float>(i) / width;
                const float fold = 0.62f + 0.40f * std::sin(u * 17.0f + 0.7f * std::sin(y * 0.05f)) * (0.6f + 0.4f * u);
                const bool hem = i >= width - 2;
                const int x = side ? Size - 1 - i : i;
                put(x, y, hem ? Rgb{0.86f, 0.62f, 0.26f} : Rgb{0.68f, 0.13f, 0.16f},
                    (hem ? 0.95f : fold) * (0.92f + 0.16f * grain(x, y, 7)));
                glass[static_cast<size_t>(y * Size + x)] = 0;
            }
        }
    // The desk.
    for (int y = 114; y < Size; ++y)
        for (int x = 0; x < Size; ++x) {
            const float flow = std::sin(y * 1.9f + 3.0f * soft_noise(x * 0.05f, y * 0.4f, 9) + x * 0.03f);
            put(x, y, {0.56f, 0.32f, 0.18f}, (0.72f + 0.16f * flow + 0.12f * grain(x / 3, y, 4)) * (y == 114 ? 1.4f : 1.0f));
        }
}

}  // namespace AmbientScenes::ClockRoom
