#include "ReefArt.h"

#include <shared/matrix/painter/Painter.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace AmbientScenes::Reef {
using namespace Painting;

namespace {

/// The water behind everything: turquoise under the surface, blue in the depth.
Rgb water_at(float x, float y)
{
    const float v = y / Size;
    Rgb c = v < 0.42f ? mix({0.13f, 0.62f, 0.72f}, {0.03f, 0.33f, 0.56f}, v / 0.42f)
                      : mix({0.03f, 0.33f, 0.56f}, {0.02f, 0.19f, 0.42f}, (v - 0.42f) / 0.58f);
    const float side = (x - 70.0f) / 78.0f;
    c = scale(c, 1.12f - 0.42f * side * side);
    return scale(c, 0.93f + 0.14f * soft_noise(x * 0.05f, y * 0.09f, 3));
}

template <typename F>
Layer bake(F&& paint)
{
    // The same strokes over black and over white tell colour and coverage apart.
    Canvas black, white;
    black.resize(Size, Size);
    white.resize(Size, Size);
    std::fill(white.px.begin(), white.px.end(), 1.0f);
    paint(black, true);
    paint(white, false);
    Layer out;
    for (int i = 0; i < Size * Size * 3; i += 3) {
        const float* b = &black.px[static_cast<size_t>(i)];
        const float* w = &white.px[static_cast<size_t>(i)];
        const float keep = std::clamp((w[0] - b[0] + w[1] - b[1] + w[2] - b[2]) / 3.0f, 0.0f, 1.0f);
        if (keep < 0.995f)
            out.pixels.push_back({i, keep, {b[0], b[1], b[2]}});
    }
    return out;
}

/// Paints reef life onto a canvas; collects the polyps that can light up.
class ReefPainter {
public:
    Canvas& cv;
    std::vector<LightPixel>* polyps;

    void polyp(float x, float y, float band, Rgb c)
    {
        const int px = static_cast<int>(std::floor(x)), py = static_cast<int>(std::floor(y));
        if (polyps && px >= 0 && py >= 0 && px < Size && py < Size)
            polyps->push_back({(py * Size + px) * 3, px, py, band, c});
    }

    void rock(float cx, float cy, float rx, float ry, Rgb albedo, uint32_t seed)
    {
        for (int y = static_cast<int>(cy - ry * 1.2f); y <= static_cast<int>(cy + ry * 1.2f); ++y)
            for (int x = static_cast<int>(cx - rx * 1.2f); x <= static_cast<int>(cx + rx * 1.2f); ++x) {
                const float u = (x + 0.5f - cx) / rx, v = (y + 0.5f - cy) / ry;
                const float edge = std::sqrt(u * u + v * v) * (0.84f + 0.34f * soft_noise(x * 0.22f, y * 0.22f, seed));
                if (edge > 1.0f)
                    continue;
                const float lump = soft_noise(x * 0.30f, y * 0.34f, seed + 1);
                float f = 0.40f + 0.62f * std::clamp(0.42f - 0.62f * v - 0.18f * u + 0.75f * (lump - 0.5f), 0.0f, 1.0f);
                f *= 0.86f + 0.28f * grain(x, y, seed);
                const float crack = std::fabs(soft_noise(x * 0.17f + 9.0f, y * 0.21f, seed + 2) - 0.5f);
                if (crack < 0.035f)
                    f *= 0.55f;
                Rgb c = scale(albedo, f);
                // Pink and green crusts grow on the lit parts.
                const float crust = soft_noise(x * 0.14f, y * 0.17f, seed + 3);
                if (f > 0.55f && crust > 0.60f)
                    c = mix(c, scale({0.72f, 0.30f, 0.50f}, f * 1.15f), 0.75f);
                else if (f > 0.50f && crust < 0.34f)
                    c = mix(c, scale({0.24f, 0.55f, 0.38f}, f * 1.1f), 0.70f);
                cv.blend(x, y, c, std::clamp((1.0f - edge) * 6.0f, 0.0f, 1.0f));
            }
    }

    void brain(float cx, float base, float rx, float ry, Rgb ridge, Rgb groove, float band, uint32_t seed)
    {
        for (int y = static_cast<int>(base - ry); y <= static_cast<int>(base + 1); ++y)
            for (int x = static_cast<int>(cx - rx); x <= static_cast<int>(cx + rx); ++x) {
                const float u = (x + 0.5f - cx) / rx, v = (y + 0.5f - base) / ry;
                const float d = u * u + v * v;
                if (d > 1.0f)
                    continue;
                const float maze = std::sin(13.0f * soft_noise(x * 0.23f, y * 0.25f, seed) + u * 5.0f);
                const float round = 0.45f + 0.62f * std::sqrt(1.0f - d) * std::clamp(0.35f - v, 0.0f, 1.2f);
                const Rgb c = mix(groove, ridge, 0.5f + 0.5f * maze);
                cv.blend(x, y, scale(c, round), std::clamp((1.0f - d) * 5.0f, 0.0f, 1.0f));
                if (maze > 0.72f && v < -0.25f)
                    polyp(static_cast<float>(x), static_cast<float>(y), band, scale(ridge, 0.55f));
            }
    }

    void branch(float x, float y, float angle, float length, float r, Rgb col, Rgb tip, float band, uint32_t seed, int depth)
    {
        const float x1 = x + std::cos(angle) * length, y1 = y - std::sin(angle) * length;
        cv.capsule(x + 0.5f, y + 0.4f, r + 0.35f, x1 + 0.5f, y1 + 0.4f, r * 0.8f + 0.3f, scale(col, 0.42f));
        cv.capsule(x, y, r, x1, y1, r * 0.8f, col);
        cv.capsule(x - r * 0.4f, y - r * 0.2f, r * 0.3f, x1 - r * 0.4f, y1 - r * 0.2f, r * 0.25f, mix(col, tip, 0.5f), 0.8f);
        if (depth == 0) {
            cv.ellipse(x1, y1, r * 0.95f, r * 0.95f, 0, tip);
            polyp(x1, y1, band, tip);
            polyp(x1, y1 + 1.0f, band, scale(tip, 0.6f));
            return;
        }
        const int arms = 2 + (hash01(seed) > 0.55f ? 1 : 0);
        for (int i = 0; i < arms; ++i) {
            const float spread = (static_cast<float>(i) - (arms - 1) * 0.5f) * 0.80f + 0.35f * (hash01(seed * 7U + i) - 0.5f);
            const float next = angle + spread + (kPi * 0.5f - angle) * 0.18f;
            branch(x1, y1, next, length * (0.70f + 0.25f * hash01(seed * 13U + i)), r * 0.80f, col, tip, band, seed * 5U + i + 1,
                   depth - 1);
        }
    }

    void fan(float cx, float base, float radius, float lean, Rgb col, float band, uint32_t seed)
    {
        for (int y = static_cast<int>(base - radius * 1.05f); y <= static_cast<int>(base); ++y)
            for (int x = static_cast<int>(cx - radius); x <= static_cast<int>(cx + radius); ++x) {
                const float dx = x + 0.5f - cx, dy = base - (y + 0.5f);
                const float r = std::sqrt(dx * dx + dy * dy), a = std::atan2(dx, dy) - lean;
                const float edge = radius * (0.80f + 0.26f * soft_noise(a * 4.0f + 7.0f, 1.0f, seed));
                if (r > edge || std::fabs(a) > 1.15f)
                    continue;
                const float t = r / radius;
                const float ribs = std::fabs(std::sin(a * (t > 0.45f ? 15.0f : 7.5f) + 1.3f * soft_noise(x * 0.25f, y * 0.25f, seed)));
                const float rings = std::fabs(std::sin(r * 0.95f + a * 3.0f));
                const float net = std::max(1.0f - ribs * 1.5f, (1.0f - rings * 2.2f) * 0.7f);
                const float f = 0.55f + 0.55f * t;
                cv.blend(x, y, scale(col, f * (0.55f + 0.6f * std::max(0.0f, net))), 0.42f + 0.58f * std::clamp(net * 1.6f, 0.0f, 1.0f));
                if (r > edge - 1.6f)
                    polyp(static_cast<float>(x), static_cast<float>(y), band, col);
            }
        cv.capsule(cx, base + 1, 1.0f, cx + std::sin(lean) * radius * 0.5f, base - radius * 0.5f, 0.5f, scale(col, 0.7f));
    }

    void tubes(float cx, float base, int count, float height, Rgb col, float band, uint32_t seed)
    {
        for (int i = 0; i < count; ++i) {
            const float x = cx + (static_cast<float>(i) - (count - 1) * 0.5f) * 4.6f;
            const float tall = height * (0.55f + 0.45f * hash01(seed * 17U + i));
            const float top = base - tall, sway = (hash01(seed * 19U + i) - 0.5f) * 4.0f;
            cv.capsule(x + 0.6f, base, 2.4f, x + sway + 0.6f, top, 2.3f, scale(col, 0.38f));
            cv.capsule(x, base, 1.9f, x + sway, top, 2.0f, scale(col, 0.78f));
            cv.capsule(x - 0.9f, base - 1, 0.6f, x + sway - 0.9f, top, 0.7f, mix(col, {1, 1, 0.9f}, 0.25f), 0.85f);
            cv.ellipse(x + sway, top - 0.6f, 2.3f, 1.3f, 0, mix(col, {1, 1, 0.9f}, 0.35f));
            cv.ellipse(x + sway, top - 0.5f, 1.3f, 0.7f, 0, scale(col, 0.18f));
            for (int k = -2; k <= 2; ++k) polyp(x + sway + k, top - 1.4f, band, scale(col, 0.8f));
        }
    }

    void table(float cx, float y, float rx, Rgb col, Rgb tip, float band, uint32_t seed)
    {
        cv.capsule(cx, y + rx * 0.45f, 1.8f, cx + 1, y, 2.6f, scale(col, 0.40f));
        cv.ellipse(cx, y + 1.3f, rx * 0.94f, 1.9f, 0, scale(col, 0.40f));
        for (int x = static_cast<int>(cx - rx); x <= static_cast<int>(cx + rx); ++x) {
            const float u = (x + 0.5f - cx) / rx, bow = 1.6f * u * u;
            const float rise = 1.4f + 1.9f * grain(x, 1, seed) * (1.0f - 0.5f * u * u);
            cv.capsule(x + 0.5f, y + 0.8f - bow * 0.2f, 0.7f, x + 0.5f, y - rise + bow * 0.4f, 0.55f,
                       scale(col, 0.72f + 0.4f * grain(x, 2, seed)));
            if (x % 2 == 0) {
                cv.blend(x, static_cast<int>(y - rise + bow * 0.4f), tip, 0.85f);
                polyp(static_cast<float>(x), y - rise + bow * 0.4f, band, scale(tip, 0.8f));
            }
        }
    }

    /// A mat of round button polyps with bright centres.
    void buttons(float cx, float cy, float rx, float ry, Rgb rim, Rgb heart, float band, uint32_t seed)
    {
        const int count = static_cast<int>(rx * ry * 0.34f);
        for (int i = 0; i < count; ++i) {
            const float a = kTau * hash01(seed * 29U + i), d = std::sqrt(hash01(seed * 31U + i));
            const float x = cx + std::cos(a) * d * rx, y = cy + std::sin(a) * d * ry;
            const float f = 0.75f + 0.35f * hash01(seed * 37U + i) - 0.2f * std::sin(a) * d;
            cv.ellipse(x + 0.4f, y + 0.6f, 1.9f, 1.5f, 0, scale(rim, 0.35f));
            cv.ellipse(x, y, 1.7f, 1.3f, 0, scale(rim, f));
            cv.blend(static_cast<int>(x), static_cast<int>(y), heart, 0.9f);
            polyp(x, y, band, heart);
        }
    }
};

void paint_distance(Canvas& cv)
{
    for (int y = 0; y < Size; ++y)
        for (int x = 0; x < Size; ++x) cv.set(x, y, water_at(static_cast<float>(x), static_cast<float>(y)));

    // Two ridges of far reef dissolving into the blue, with corals on them.
    const auto ridge = [&](float base, float amp, float seed, float haze, uint32_t id) {
        for (int x = 0; x < Size; ++x) {
            const float valley = std::exp(-std::pow((x - 72.0f) / 26.0f, 2.0f));
            const float top =
                base - amp * hill(static_cast<float>(x) * 1.4f, seed) + 11.0f * valley - 3.5f * soft_noise(x * 0.33f, 2.0f, id);
            for (int y = static_cast<int>(top); y < Size; ++y) {
                const float n = soft_noise(x * 0.20f, y * 0.24f, id + 4);
                const float light = std::clamp(1.0f - (y - top) / 16.0f, 0.0f, 1.0f);
                Rgb c = scale(n > 0.55f ? Rgb{0.60f, 0.34f, 0.66f} : Rgb{0.20f, 0.52f, 0.62f}, 0.45f + 0.75f * light * (0.6f + 0.6f * n));
                c = mix(c, water_at(static_cast<float>(x), y - 6.0f), haze);
                cv.blend(x, y, c, 1.0f);
            }
        }
    };
    ridge(90.0f, 24.0f, 1.7f, 0.66f, 11);
    ridge(103.0f, 22.0f, 4.1f, 0.36f, 23);

    // Sand: pale at the front, blue in the distance, rippled by the tide.
    for (int x = 0; x < Size; ++x) {
        const float top = sand_line(static_cast<float>(x));
        for (int y = static_cast<int>(top); y < Size; ++y) {
            const float v = std::clamp((y - top) / (Size - top), 0.0f, 1.0f);
            const float wave = std::sin((y - top) * (1.75f - 0.75f * v) + 5.0f * soft_noise(x * 0.055f, y * 0.10f, 5) + x * 0.07f);
            float f = 0.70f + 0.17f * wave + 0.14f * (grain(x, y, 6) - 0.5f) + 0.22f * v;
            if (y == static_cast<int>(top))
                f *= 1.12f;
            const Rgb sand = mix({0.24f, 0.44f, 0.52f}, {0.82f, 0.72f, 0.50f}, 0.15f + 0.85f * v);
            const float shade = 1.0f - 0.35f * std::pow(std::fabs(x - 70.0f) / 70.0f, 2.0f);
            cv.set(x, y, scale(sand, f * shade));
        }
    }
    for (int i = 0; i < 46; ++i) {
        const float x = hash01(500U + i) * Size, y = sand_line(x) + 2.0f + hash01(900U + i) * 16.0f;
        const float r = 0.5f + 0.9f * hash01(1300U + i) * (y - 104.0f) / 20.0f;
        const Rgb c = hash01(1700U + i) > 0.6f ? Rgb{0.86f, 0.80f, 0.70f} : Rgb{0.40f, 0.38f, 0.40f};
        cv.ellipse(x + 0.5f, y + 0.6f, r + 0.3f, r * 0.7f, 0, scale({0.36f, 0.32f, 0.26f}, 0.7f), 0.8f);
        cv.ellipse(x, y, r, r * 0.7f, 0, c);
    }
    // A starfish resting on the open sand.
    for (int i = 0; i < 5; ++i) {
        const float a = kTau * i / 5.0f - 0.3f, x = 73.0f, y = 119.0f;
        cv.capsule(x + 0.5f, y + 0.8f, 1.5f, x + 0.5f + std::cos(a) * 4.6f, y + 0.8f + std::sin(a) * 3.0f, 0.7f, {0.34f, 0.24f, 0.18f},
                   0.8f);
    }
    for (int i = 0; i < 5; ++i) {
        const float a = kTau * i / 5.0f - 0.3f, x = 73.0f, y = 119.0f;
        cv.capsule(x, y, 1.4f, x + std::cos(a) * 4.6f, y + std::sin(a) * 3.0f, 0.6f, {0.96f, 0.36f, 0.16f});
        cv.blend(static_cast<int>(x + std::cos(a) * 2.6f), static_cast<int>(y + std::sin(a) * 1.7f), {1.0f, 0.78f, 0.52f}, 0.9f);
    }
}

void paint_banks(ReefPainter& p)
{
    const Rgb stone{0.56f, 0.46f, 0.56f};
    // Left bank: tall, with a fan and staghorn on its shoulders.
    p.fan(14.0f, 66.0f, 23.0f, 0.22f, {0.94f, 0.22f, 0.62f}, 0.75f, 5);
    p.rock(6.0f, 88.0f, 19.0f, 28.0f, stone, 11);
    p.rock(27.0f, 99.0f, 17.0f, 16.0f, scale(stone, 0.92f), 12);
    p.rock(12.0f, 112.0f, 24.0f, 13.0f, scale(stone, 0.80f), 13);
    p.branch(27.0f, 86.0f, 1.35f, 6.6f, 1.55f, {0.98f, 0.46f, 0.14f}, {1.0f, 0.86f, 0.52f}, 0.45f, 3, 3);
    p.tubes(5.0f, 80.0f, 2, 14.0f, {0.98f, 0.82f, 0.20f}, 0.20f, 4);
    p.brain(38.0f, 101.0f, 9.0f, 8.0f, {0.42f, 0.92f, 0.46f}, {0.07f, 0.30f, 0.26f}, 0.05f, 6);
    p.buttons(18.0f, 97.0f, 9.0f, 5.0f, {0.18f, 0.50f, 0.60f}, {0.52f, 1.0f, 0.82f}, 0.60f, 7);

    // Right bank: lower, a table coral over violet branches.
    p.rock(121.0f, 98.0f, 17.0f, 20.0f, scale(stone, 0.95f), 21);
    p.rock(103.0f, 107.0f, 16.0f, 11.0f, scale(stone, 0.88f), 22);
    p.rock(118.0f, 115.0f, 18.0f, 11.0f, scale(stone, 0.76f), 23);
    p.table(114.0f, 74.0f, 13.0f, {0.30f, 0.66f, 0.72f}, {0.72f, 1.0f, 0.94f}, 0.85f, 24);
    p.branch(98.0f, 98.0f, 1.75f, 5.4f, 1.35f, {0.58f, 0.32f, 0.94f}, {0.90f, 0.78f, 1.0f}, 0.35f, 9, 3);
    p.buttons(116.0f, 96.0f, 8.0f, 5.0f, {0.74f, 0.20f, 0.34f}, {1.0f, 0.74f, 0.30f}, 0.10f, 26);
}

void paint_front(ReefPainter& p)
{
    // Close to the glass: darker, larger shapes that frame the view.
    const Rgb stone{0.40f, 0.33f, 0.42f};
    p.rock(2.0f, 124.0f, 20.0f, 11.0f, stone, 31);
    p.rock(126.0f, 125.0f, 17.0f, 10.0f, stone, 32);
    p.rock(47.0f, 128.0f, 13.0f, 7.0f, stone, 33);
    p.branch(5.0f, 116.0f, 1.45f, 5.0f, 1.5f, {0.92f, 0.26f, 0.46f}, {1.0f, 0.72f, 0.74f}, 0.55f, 15, 2);
    p.tubes(121.0f, 121.0f, 3, 12.0f, {0.98f, 0.50f, 0.16f}, 0.28f, 14);
    p.brain(22.0f, 124.0f, 9.5f, 7.0f, {0.98f, 0.70f, 0.30f}, {0.46f, 0.14f, 0.16f}, 0.02f, 16);
    p.buttons(105.0f, 123.0f, 7.0f, 3.2f, {0.16f, 0.56f, 0.34f}, {0.80f, 1.0f, 0.36f}, 0.66f, 17);
}

}  // namespace

float sand_line(float x)
{
    return 107.0f + 2.6f * std::sin(x * 0.043f + 0.6f) + 1.2f * std::sin(x * 0.115f + 2.0f);
}

Picture paint_picture()
{
    Picture out;
    out.water.resize(Size, Size);
    paint_distance(out.water);
    out.banks = bake([&](Canvas& cv, bool first) {
        ReefPainter p{cv, first ? &out.polyps : nullptr};
        paint_banks(p);
    });
    out.front = bake([&](Canvas& cv, bool first) {
        ReefPainter p{cv, first ? &out.polyps : nullptr};
        paint_front(p);
    });
    // Light dances on what faces up: the sand and the tops of the banks.
    std::array<int, Size> top;
    top.fill(Size);
    for (const auto& px : out.banks.pixels)
        if (px.keep < 0.2f) {
            const int i = px.index / 3;
            top[static_cast<size_t>(i % Size)] = std::min(top[static_cast<size_t>(i % Size)], i / Size);
        }
    for (int x = 0; x < Size; ++x) {
        for (int y = static_cast<int>(sand_line(static_cast<float>(x))); y < Size; ++y)
            if (y < top[static_cast<size_t>(x)])
                out.caustics.push_back({(y * Size + x) * 3, x, y, 0.0f, {0.30f, 0.34f, 0.24f}});
        for (int y = top[static_cast<size_t>(x)]; y < std::min(Size, top[static_cast<size_t>(x)] + 14); ++y) {
            const float f = 1.0f - (y - top[static_cast<size_t>(x)]) / 14.0f;
            out.caustics.push_back({(y * Size + x) * 3, x, y, 0.0f, scale({0.16f, 0.26f, 0.22f}, f)});
        }
    }
    return out;
}

// ------------------------------------------------------------------- fish

namespace {

constexpr int Points = 11;  // outline samples from the tail root (0) to the nose (1)
using Outline = std::array<float, Points>;

float along(const Outline& o, float t)
{
    const float f = std::clamp(t, 0.0f, 1.0f) * (Points - 1);
    const int i = std::min(Points - 2, static_cast<int>(f));
    const float u = f - i;
    // Catmull-Rom keeps the backs round.
    const float a = o[static_cast<size_t>(std::max(0, i - 1))], b = o[static_cast<size_t>(i)], c = o[static_cast<size_t>(i + 1)],
                d = o[static_cast<size_t>(std::min(Points - 1, i + 2))];
    return b + 0.5f * u * (c - a + u * (2 * a - 5 * b + 4 * c - d + u * (3 * (b - c) + d - a)));
}

struct Shape {
    Outline top, bottom;          // body
    Outline fin_top, fin_bottom;  // body with fins
    float tail_span, tail_notch;  // half height of the tail at its end, depth of its fork
};

const Shape& shape_of(Species s)
{
    static const Shape clown{{0.05f, 0.075f, 0.105f, 0.135f, 0.155f, 0.165f, 0.165f, 0.155f, 0.13f, 0.09f, 0.02f},
                             {0.05f, 0.075f, 0.105f, 0.135f, 0.155f, 0.165f, 0.165f, 0.15f, 0.125f, 0.085f, 0.02f},
                             {0.05f, 0.13f, 0.20f, 0.225f, 0.20f, 0.215f, 0.235f, 0.19f, 0.13f, 0.09f, 0.02f},
                             {0.05f, 0.13f, 0.215f, 0.21f, 0.165f, 0.17f, 0.23f, 0.18f, 0.125f, 0.085f, 0.02f},
                             0.13f,
                             -0.05f};
    static const Shape tang{{0.035f, 0.08f, 0.14f, 0.185f, 0.21f, 0.22f, 0.215f, 0.195f, 0.16f, 0.105f, 0.02f},
                            {0.035f, 0.08f, 0.14f, 0.185f, 0.205f, 0.21f, 0.20f, 0.18f, 0.145f, 0.09f, 0.02f},
                            {0.035f, 0.16f, 0.235f, 0.265f, 0.275f, 0.275f, 0.265f, 0.235f, 0.16f, 0.105f, 0.02f},
                            {0.035f, 0.15f, 0.225f, 0.25f, 0.255f, 0.24f, 0.20f, 0.18f, 0.145f, 0.09f, 0.02f},
                            0.17f,
                            0.10f};
    static const Shape yellow{{0.04f, 0.11f, 0.19f, 0.24f, 0.265f, 0.265f, 0.25f, 0.215f, 0.155f, 0.075f, 0.025f},
                              {0.04f, 0.11f, 0.19f, 0.24f, 0.26f, 0.255f, 0.235f, 0.195f, 0.135f, 0.07f, 0.025f},
                              {0.04f, 0.24f, 0.35f, 0.385f, 0.39f, 0.37f, 0.33f, 0.25f, 0.155f, 0.075f, 0.025f},
                              {0.04f, 0.23f, 0.33f, 0.36f, 0.35f, 0.30f, 0.235f, 0.195f, 0.135f, 0.07f, 0.025f},
                              0.13f,
                              0.03f};
    static const Shape idol{{0.04f, 0.12f, 0.20f, 0.25f, 0.275f, 0.275f, 0.25f, 0.20f, 0.13f, 0.055f, 0.03f},
                            {0.04f, 0.12f, 0.20f, 0.25f, 0.27f, 0.26f, 0.23f, 0.18f, 0.115f, 0.055f, 0.03f},
                            {0.04f, 0.16f, 0.27f, 0.36f, 0.44f, 0.50f, 0.42f, 0.20f, 0.13f, 0.055f, 0.03f},
                            {0.04f, 0.18f, 0.32f, 0.39f, 0.36f, 0.28f, 0.23f, 0.18f, 0.115f, 0.055f, 0.03f},
                            0.12f,
                            0.02f};
    static const Shape anthias{{0.04f, 0.075f, 0.105f, 0.13f, 0.145f, 0.15f, 0.15f, 0.14f, 0.115f, 0.07f, 0.02f},
                               {0.04f, 0.075f, 0.105f, 0.13f, 0.145f, 0.15f, 0.145f, 0.13f, 0.105f, 0.07f, 0.02f},
                               {0.04f, 0.13f, 0.18f, 0.20f, 0.20f, 0.20f, 0.21f, 0.15f, 0.115f, 0.07f, 0.02f},
                               {0.04f, 0.14f, 0.18f, 0.15f, 0.145f, 0.17f, 0.16f, 0.13f, 0.105f, 0.07f, 0.02f},
                               0.19f,
                               0.16f};
    switch (s) {
        case Species::BlueTang:
            return tang;
        case Species::YellowTang:
            return yellow;
        case Species::Idol:
            return idol;
        case Species::Anthias:
            return anthias;
        default:
            return clown;
    }
}

float band(float x, float centre, float half, float soft = 0.012f)
{
    return smoothstep(half + soft, half - soft, std::fabs(x - centre));
}

Rgb skin(Species s, float u, float v, float body)
{
    const Rgb white{1.0f, 0.98f, 0.94f}, black{0.02f, 0.02f, 0.04f};
    switch (s) {
        case Species::Clown: {
            Rgb c = mix({1.0f, 0.36f, 0.04f}, {1.0f, 0.60f, 0.10f}, 0.5f - v * 2.0f);
            const float bulge = 0.05f * (1.0f - 30.0f * v * v);
            for (const auto& [at, half] : {std::pair{0.225f, 0.045f}, {-0.02f + bulge, 0.055f}, {-0.245f, 0.028f}}) {
                c = mix(c, black, band(u, at, half + 0.022f));
                c = mix(c, white, band(u, at, half));
            }
            if (body < 1.0f)
                c = mix(c, black, smoothstep(0.35f, 0.95f, 1.0f - body) * 0.9f);
            return c;
        }
        case Species::BlueTang: {
            Rgb c = mix({0.05f, 0.22f, 0.95f}, {0.14f, 0.50f, 1.0f}, 0.5f + v * 1.6f);
            // The black palette mark: a sickle from the eye over the back to the tail.
            const float arch = std::fabs(v - (0.135f - 1.1f * (u - 0.02f) * (u - 0.02f)));
            const float top = smoothstep(0.055f, 0.030f, arch) * (u < 0.36f && u > -0.32f ? 1.0f : 0.0f);
            const float low =
                smoothstep(0.045f, 0.020f, std::fabs(v + 0.02f + 0.25f * (u + 0.10f))) * (u < 0.10f && u > -0.32f ? 1.0f : 0.0f);
            c = mix(c, black, std::max(top, low) * 0.92f);
            if (u < -0.30f) {
                c = {1.0f, 0.84f, 0.08f};
                c = mix(c, black, smoothstep(0.055f, 0.10f, std::fabs(v) + (u + 0.42f) * 0.35f) * 0.85f);
            }
            return c;
        }
        case Species::YellowTang: {
            Rgb c = mix({1.0f, 0.72f, 0.02f}, {1.0f, 0.95f, 0.22f}, 0.5f + v * 1.3f);
            c = mix(c, white, band(u, -0.27f, 0.035f) * band(v, 0.0f, 0.014f));
            if (body < 1.0f)
                c = scale(c, 0.74f + 0.16f * std::sin(u * 70.0f));
            return c;
        }
        case Species::Idol: {
            Rgb c = mix(white, {1.0f, 0.84f, 0.16f}, smoothstep(0.10f, -0.22f, u));
            c = mix(c, black, band(u + v * 0.12f, 0.265f, 0.055f));
            c = mix(c, black, band(u - v * 0.10f, -0.13f, 0.060f));
            c = mix(c, black, smoothstep(-0.32f, -0.34f, u) * smoothstep(-0.49f, -0.46f, u));
            if (u > 0.36f)
                c = mix(c, {1.0f, 0.52f, 0.08f}, 0.9f);
            return c;
        }
        default: {
            const Rgb c = mix({1.0f, 0.34f, 0.44f}, {1.0f, 0.62f, 0.26f}, 0.5f - v * 3.0f);
            return u < -0.26f ? mix(c, {0.78f, 0.36f, 0.94f}, 0.65f) : c;
        }
    }
}

float distance(float x, float y)
{
    return std::sqrt(x * x + y * y);
}

constexpr int PerLength = 56;  // sprite pixels per body length
constexpr float HalfSpan = 0.62f;

}  // namespace

Sprite paint_fish(Species species)
{
    Sprite s;
    const Shape& shape = shape_of(species);
    s.w = s.h = static_cast<int>(2.0f * HalfSpan * PerLength);
    s.length = 2.0f * HalfSpan;
    s.rgba.assign(static_cast<size_t>(s.w * s.h * 4), 0.0f);
    for (int y = 0; y < s.h; ++y)
        for (int x = 0; x < s.w; ++x) {
            const float u = (x + 0.5f) / PerLength - HalfSpan, v = HalfSpan - (y + 0.5f) / PerLength;
            constexpr float TailRoot = -0.30f;
            float body = 0.0f, cover = 0.0f;  // body 1 inside the trunk, below it on a fin
            if (u >= TailRoot && u <= 0.5f) {
                const float t = (u - TailRoot) / (0.5f - TailRoot);
                const float trunk = v > 0 ? along(shape.top, t) : along(shape.bottom, t);
                const float fins = std::max(trunk, v > 0 ? along(shape.fin_top, t) : along(shape.fin_bottom, t));
                const float d = std::fabs(v);
                cover = smoothstep(fins + 0.006f, fins - 0.012f, d);
                body = d <= trunk ? 1.0f : std::clamp(1.0f - (d - trunk) / std::max(0.02f, fins - trunk), 0.0f, 0.99f);
            }
            else if (u < TailRoot && u > -0.5f) {
                const float t = (TailRoot - u) / 0.20f;
                const float span = shape.top[0] + (shape.tail_span - shape.top[0]) * std::pow(t, 0.8f);
                const float end = 1.0f - shape.tail_notch * 5.0f * (1.0f - std::fabs(v) / std::max(0.01f, shape.tail_span));
                cover = smoothstep(span + 0.006f, span - 0.012f, std::fabs(v)) * smoothstep(end + 0.03f, end - 0.05f, t);
                body = 0.75f - 0.4f * t;
            }
            // The idol trails a long white streamer from its back fin.
            bool streamer = false;
            if (species == Species::Idol) {
                const float t = (0.18f - u) / 0.74f;
                if (t > 0.0f && t < 1.0f) {
                    const float at = 0.47f + 0.10f * std::sin(t * 2.6f) - 0.22f * t * t;
                    const float line = smoothstep(0.022f, 0.008f, std::fabs(v - at)) * (1.0f - 0.5f * t);
                    if (line > cover) {
                        cover = line;
                        streamer = true;
                    }
                }
            }
            if (cover <= 0.0f)
                continue;
            Rgb c = streamer ? Rgb{1.0f, 0.98f, 0.92f} : skin(species, u, v, body);
            // Light from above rounds the body; fins stay thin and a little clear.
            const float half = u >= TailRoot ? std::max(0.03f, along(v > 0 ? shape.top : shape.bottom, (u - TailRoot) / 0.8f)) : 0.1f;
            const float n = std::clamp(v / half, -1.0f, 1.0f);
            if (body >= 1.0f)
                c = scale(c, 0.80f + 0.32f * n - 0.18f * n * n * n * n);
            else if (!streamer)
                c = scale(c, 0.78f);
            if (body >= 1.0f) {
                const float shine = band(n, 0.52f, 0.12f, 0.12f) * smoothstep(-0.2f, 0.1f, u) * smoothstep(0.42f, 0.25f, u);
                c = mix(c, {1, 1, 1}, 0.28f * shine);
                // Gill cover and a side fin.
                const float gill = band(distance(u - 0.33f, v), 0.155f, 0.007f, 0.008f) * (u < 0.24f ? 1.0f : 0.0f);
                c = scale(c, 1.0f - 0.30f * gill);
                const float fx = (u - 0.055f) / 0.085f, fy = (v + 0.045f + (u - 0.055f) * 0.35f) / 0.045f;
                if (fx * fx + fy * fy < 1.0f && species != Species::Anthias)
                    c = species == Species::BlueTang ? Rgb{1.0f, 0.80f, 0.10f} : scale(mix(c, {1, 1, 1}, 0.18f), 0.90f);
            }
            const float ex = u - 0.365f, ey = v - 0.035f, eye = std::sqrt(ex * ex + ey * ey);
            const float size = species == Species::Anthias ? 0.050f : 0.036f;
            if (eye < size + 0.016f && body >= 1.0f)
                c = eye < size ? Rgb{0.01f, 0.01f, 0.02f} : mix(c, {1.0f, 0.92f, 0.70f}, 0.8f);
            if (distance(ex - 0.012f, ey - 0.014f) < size * 0.34f)
                c = {1, 1, 1};
            float* o = &s.rgba[static_cast<size_t>((y * s.w + x) * 4)];
            const float a = cover * (body >= 1.0f || streamer ? 1.0f : 0.90f);
            o[0] = c.r * a;
            o[1] = c.g * a;
            o[2] = c.b * a;
            o[3] = a;
        }
    return s;
}

void draw_fish(Canvas& cv, const Sprite& sprite, const Pose& pose, Rgb water)
{
    const float dir = pose.facing < 0.0f ? -1.0f : 1.0f;
    const float squeeze = 0.22f + 0.78f * std::fabs(pose.facing);  // seen from the front in a turn
    const float half_w = 0.5f * sprite.length * pose.length * squeeze + 1.0f, half_h = 0.5f * sprite.length * pose.length + 1.0f;
    const float inv_x = dir * sprite.w / (sprite.length * pose.length * squeeze), inv_y = sprite.h / (sprite.length * pose.length);
    const float swing = 1.0f / (1.0f - 0.17f * (0.5f + 0.5f * pose.tail)), mid = sprite.w * 0.5f, joint = mid - 0.10f * sprite.w;
    const int x0 = std::max(0, static_cast<int>(pose.x - half_w)), x1 = std::min(cv.w - 1, static_cast<int>(pose.x + half_w));
    const int y0 = std::max(0, static_cast<int>(pose.y - half_h)), y1 = std::min(cv.h - 1, static_cast<int>(pose.y + half_h));
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) {
            float r = 0, g = 0, b = 0, a = 0;
            for (int k = 0; k < 4; ++k) {
                const float dx = x + (k & 1 ? 0.75f : 0.25f) - pose.x, dy = y + (k & 2 ? 0.75f : 0.25f) - pose.y;
                float sx = mid + dx * inv_x;
                const float sy = sprite.h * 0.5f + (dy + dx * dir * pose.tilt) * inv_y;
                // The tail end sweeps sideways, which shortens it from here.
                if (sx < joint)
                    sx = joint + (sx - joint) * swing;
                const int ix = static_cast<int>(sx), iy = static_cast<int>(sy);
                if (sx < 0 || sy < 0 || ix >= sprite.w || iy >= sprite.h)
                    continue;
                const float* p = &sprite.rgba[static_cast<size_t>((iy * sprite.w + ix) * 4)];
                r += p[0];
                g += p[1];
                b += p[2];
                a += p[3];
            }
            if (a <= 0.0f)
                continue;
            a *= 0.25f;
            const float clear = 0.25f * (1.0f - pose.haze), fog = pose.haze * a;
            float* o = cv.at(x, y);
            o[0] = o[0] * (1.0f - a) + r * clear + water.r * fog;
            o[1] = o[1] * (1.0f - a) + g * clear + water.g * fog;
            o[2] = o[2] * (1.0f - a) + b * clear + water.b * fog;
        }
}

}  // namespace AmbientScenes::Reef
