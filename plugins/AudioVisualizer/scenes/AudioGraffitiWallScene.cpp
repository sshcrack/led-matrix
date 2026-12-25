#include <algorithm>
#include <cmath>

#include "HipHopScenes.h"

namespace Scenes {
using namespace Painting;
using AudioKit::feature;
using Painting::Point;
using Painting::Rgb;

namespace {
constexpr int MuralW = AudioGraffitiWallScene::MuralW, MuralH = AudioGraffitiWallScene::MuralH;
constexpr int MuralX = 6, MuralY = 20;
constexpr int WallTop = 14, Ground = 105;
constexpr int ShadeW = 148, ShadeH = 112;
constexpr float RestSeconds = 13.0f;
constexpr float FeetOnGround = 119.0f;

float deg(float d)
{
    return d * kPi / 180.0f;
}

// Paints shapes over each other and remembers which pixel belongs to which.
struct Sketch {
    AudioGraffitiWallScene::Mural m;
    uint8_t next = 0;

    Sketch()
    {
        m.art.resize(MuralW, MuralH);
        m.label.assign(static_cast<size_t>(MuralW * MuralH), 0);
    }
    template <typename In, typename Shade>
    void add(In&& in, Shade&& shade, bool own_label = true)
    {
        if (own_label)
            ++next;
        for (int y = 0; y < MuralH; ++y)
            for (int x = 0; x < MuralW; ++x)
                if (in(x + 0.5f, y + 0.5f)) {
                    m.art.set(x, y, shade(x + 0.5f, y + 0.5f));
                    m.label[static_cast<size_t>(y * MuralW + x)] = next;
                }
    }
    // An ellipse shaded from its upper left.
    void oval(float cx, float cy, float rx, float ry, float angle, Rgb c, bool own_label = true)
    {
        const float ca = std::cos(angle), sa = std::sin(angle);
        add(
            [&](float x, float y) {
                const float u = ((x - cx) * ca + (y - cy) * sa) / rx, v = (-(x - cx) * sa + (y - cy) * ca) / ry;
                return u * u + v * v < 1.0f;
            },
            [&](float x, float y) {
                const float light = -((x - cx) + (y - cy)) / (rx + ry);
                return scale(c, 1.0f + 0.24f * light + 0.08f * (grain(static_cast<int>(x), static_cast<int>(y), next) - 0.5f));
            },
            own_label);
    }
    // A leaf from its stalk to its tip, with a midrib and lighter upper half.
    void leaf(float x0, float y0, float x1, float y1, float width, Rgb c)
    {
        const float dx = x1 - x0, dy = y1 - y0, l2 = dx * dx + dy * dy, l = std::sqrt(l2);
        auto coords = [&](float x, float y) { return Point{((x - x0) * dx + (y - y0) * dy) / l2, (-(x - x0) * dy + (y - y0) * dx) / l}; };
        add(
            [&](float x, float y) {
                const auto p = coords(x, y);
                return p.x > 0 && p.x < 1 && std::fabs(p.y) < width * std::pow(std::sin(kPi * std::pow(p.x, 0.75f)), 0.8f);
            },
            [&](float x, float y) {
                const auto p = coords(x, y);
                const bool rib = std::fabs(p.y) < 0.55f || std::fabs(Painting::fract((p.x * l - std::fabs(p.y) * 0.8f) / 5.0f)) < 0.16f;
                return scale(c, rib ? 1.45f : p.y < 0 ? 1.12f : 0.84f);
            });
    }
    void blossom(float cx, float cy, float r, Rgb petal, Rgb heart)
    {
        add(
            [&](float x, float y) {
                const float a = std::atan2(y - cy, x - cx);
                return std::hypot(x - cx, y - cy) < r * (0.78f + 0.24f * std::cos(a * 5.0f));
            },
            [&](float x, float y) {
                const float d = std::hypot(x - cx, y - cy) / r, a = std::atan2(y - cy, x - cx);
                return scale(petal, 0.72f + 0.42f * d + 0.10f * std::cos(a * 5.0f));
            });
        oval(cx, cy, r * 0.28f, r * 0.28f, 0, heart);
    }
    // The can works through the wall in three stations, shape by shape, the
    // figures before the background and the black outline last.
    AudioGraffitiWallScene::Mural finish()
    {
        const size_t n = static_cast<size_t>(MuralW * MuralH);
        m.line.assign(n, 0);
        m.order.assign(n, 0xFFFF);
        for (int y = 0; y < MuralH - 1; ++y)
            for (int x = 0; x < MuralW - 1; ++x) {
                const size_t i = static_cast<size_t>(y * MuralW + x);
                m.line[i] = m.label[i] != m.label[i + 1] || m.label[i] != m.label[i + MuralW];
            }
        auto cover = [&](int x0, int x1, int step, int reach, auto&& wanted) {
            bool flip = false;
            for (int y = step / 2; y < MuralH + step / 2; y += step) {
                for (int k = x0; k < x1; ++k) {
                    const int x = flip ? x1 - 1 - (k - x0) : k, row = std::min(y, MuralH - 1);
                    bool hit = false;
                    for (int j = std::max(0, row - reach); j <= std::min(MuralH - 1, row + reach); ++j)
                        for (int i = std::max(x0, x - 2); i <= std::min(x1 - 1, x + 2); ++i) {
                            const size_t p = static_cast<size_t>(j * MuralW + i);
                            if (m.order[p] == 0xFFFF && wanted(p)) {
                                if (!hit)
                                    travel(x, row);
                                hit = true;
                                m.order[p] = static_cast<uint16_t>(m.path.size());
                            }
                        }
                    if (hit)
                        m.path.push_back({static_cast<uint8_t>(x), static_cast<uint8_t>(row), true});
                }
                flip = !flip;
            }
        };
        constexpr int stations[] = {0, 40, 78, MuralW};
        for (int s = 0; s < 3; ++s)
            for (int id = next; id >= 1; --id)
                cover(stations[s], stations[s + 1], 5, 2, [&](size_t p) { return m.label[p] == id && !m.line[p]; });
        for (int s = 2; s >= 0; --s) cover(stations[s], stations[s + 1], 9, 4, [&](size_t p) { return m.line[p] != 0; });
        for (size_t i = 0; i < n; ++i)
            if (m.line[i])
                m.art.set(static_cast<int>(i % MuralW), static_cast<int>(i / MuralW), {0.10f, 0.08f, 0.16f});
        return std::move(m);
    }
    void travel(int x, int y)
    {
        if (m.path.empty())
            return;
        const auto from = m.path.back();
        const int gap = std::max(std::abs(x - from.x), std::abs(y - from.y)) / 5;
        for (int k = 1; k < gap; ++k)
            m.path.push_back(
                {static_cast<uint8_t>(from.x + (x - from.x) * k / gap), static_cast<uint8_t>(from.y + (y - from.y) * k / gap), false});
    }
};

AudioGraffitiWallScene::Mural koi()
{
    Sketch s;
    // Water in fans, a red sun, the fish in a long bend, a lotus.
    s.add([](float, float) { return true; },
          [](float x, float y) {
              const int row = static_cast<int>(y / 5.5f);
              const float cx = std::fmod(x + (row % 2 ? 6.5f : 0.0f), 13.0f) - 6.5f, d = std::hypot(cx, (row + 1) * 5.5f - y + 1.0f);
              const Rgb deep = mix({0.10f, 0.52f, 0.62f}, {0.06f, 0.28f, 0.48f}, y / MuralH);
              return std::fmod(d, 3.0f) < 1.0f ? mix(deep, {0.60f, 0.90f, 0.86f}, 0.45f) : deep;
          });
    s.oval(28, 26, 20, 20, 0, {0.96f, 0.32f, 0.24f});
    std::array<Point, 48> spine;
    for (size_t i = 0; i < spine.size(); ++i) {
        const float t = i / 47.0f;
        spine[i] = {18.0f + 74.0f * t, 42.0f + 15.0f * std::sin(0.5f + t * 4.6f) - 4.0f * t};
    }
    s.leaf(20, 50, 2, 34, 6, {1.0f, 0.62f, 0.34f});
    s.leaf(20, 50, 5, 68, 6, {1.0f, 0.54f, 0.28f});
    s.leaf(56, 38, 48, 14, 6, {1.0f, 0.70f, 0.42f});
    s.leaf(72, 36, 66, 58, 6, {1.0f, 0.70f, 0.42f});
    auto nearness = [&](float x, float y) {
        float best = 1e9f, t = 0, side = 0;
        for (size_t i = 0; i < spine.size(); ++i) {
            const float d = std::hypot(x - spine[i].x, y - spine[i].y);
            if (d < best)
                best = d, t = i / 47.0f, side = y - spine[i].y;
        }
        return std::array<float, 3>{best, t, side};
    };
    s.add(
        [&](float x, float y) {
            const auto p = nearness(x, y);
            return p[0] < 3.0f + 8.5f * std::pow(std::sin(kPi * std::min(1.0f, 0.10f + p[1] * 0.80f)), 0.8f);
        },
        [&](float x, float y) {
            const auto p = nearness(x, y);
            const float patch = std::sin(p[1] * 15.0f + 0.9f) + 0.35f * std::sin(x * 0.5f);
            Rgb c = patch > 0.15f && p[2] < 4.5f ? Rgb{0.98f, 0.42f, 0.14f} : Rgb{0.99f, 0.94f, 0.86f};
            const float scale_x = std::fmod(p[1] * 74.0f + (static_cast<int>(p[2] + 20) / 3 % 2) * 2.0f, 4.0f);
            if (p[1] < 0.80f && scale_x < 1.0f)
                c = scale(c, 0.80f);
            return scale(c, 1.04f - 0.024f * p[2]);
        });
    s.oval(92.5f, 22, 1.7f, 1.7f, 0, {0.08f, 0.06f, 0.12f});
    s.oval(98, 68, 17, 6, 0, {0.24f, 0.64f, 0.38f});
    s.leaf(98, 68, 84, 56, 4, {1.0f, 0.56f, 0.70f});
    s.leaf(98, 68, 112, 56, 4, {1.0f, 0.56f, 0.70f});
    s.leaf(98, 68, 91, 50, 4, {1.0f, 0.66f, 0.78f});
    s.leaf(98, 68, 106, 50, 4, {1.0f, 0.66f, 0.78f});
    s.leaf(98, 69, 98, 48, 4.5f, {1.0f, 0.80f, 0.86f});
    return s.finish();
}

AudioGraffitiWallScene::Mural toucan()
{
    Sketch s;
    // A sunburst, big leaves and a toucan that looks to the right.
    s.add([](float, float) { return true; },
          [](float x, float y) {
              const float a = std::atan2(y - 40.0f, x - 48.0f), d = std::hypot(x - 48.0f, y - 40.0f) / 80.0f;
              const bool ray = Painting::fract(a / kTau * 14.0f) < 0.5f;
              return ray ? mix({1.0f, 0.86f, 0.40f}, {1.0f, 0.60f, 0.30f}, d) : mix({1.0f, 0.74f, 0.36f}, {0.98f, 0.42f, 0.36f}, d);
          });
    s.leaf(0, 70, 26, 34, 10, {0.12f, 0.56f, 0.42f});
    s.leaf(2, 32, 28, 6, 8, {0.24f, 0.70f, 0.36f});
    s.leaf(0, 50, 20, 24, 7, {0.08f, 0.42f, 0.44f});
    s.leaf(116, 78, 92, 48, 10, {0.14f, 0.58f, 0.40f});
    s.leaf(116, 56, 98, 40, 7, {0.30f, 0.72f, 0.34f});
    s.leaf(110, 0, 92, 14, 6, {0.10f, 0.48f, 0.44f});
    s.leaf(44, 60, 26, 78, 6, {0.20f, 0.26f, 0.52f});
    s.oval(47, 47, 15, 22, deg(18), {0.15f, 0.16f, 0.32f});
    s.leaf(46, 36, 33, 66, 8, {0.24f, 0.30f, 0.58f});
    s.oval(54, 24, 13, 12, 0, {0.17f, 0.18f, 0.36f});
    s.oval(58, 34, 9, 12, deg(-14), {1.0f, 0.97f, 0.86f});
    s.oval(57, 46, 7, 3, 0, {0.92f, 0.24f, 0.24f});
    // The beak: a long bow in bands of colour.
    s.add(
        [](float x, float y) {
            const float t = (x - 62.0f) / 41.0f;
            if (t < 0 || t > 1)
                return false;
            const float mid = 22.0f + 10.0f * t * t, half = 9.0f * std::pow(1.0f - t * t, 0.55f) + 0.6f;
            return std::fabs(y - mid) < half;
        },
        [](float x, float y) {
            const float t = (x - 62.0f) / 41.0f, mid = 22.0f + 10.0f * t * t;
            Rgb c = t < 0.10f   ? Rgb{0.14f, 0.14f, 0.24f}
                    : t < 0.42f ? mix({0.44f, 0.84f, 0.34f}, {1.0f, 0.86f, 0.24f}, (t - 0.10f) / 0.32f)
                    : t < 0.82f ? mix({1.0f, 0.86f, 0.24f}, {1.0f, 0.40f, 0.18f}, (t - 0.42f) / 0.40f)
                                : Rgb{0.80f, 0.14f, 0.22f};
            if (std::fabs(y - mid - 2.0f) < 0.6f)
                return scale(c, 0.45f);
            return scale(c, y < mid - 3 ? 1.16f : y > mid + 3 ? 0.84f : 1.0f);
        });
    s.oval(57, 20, 4.6f, 4.6f, 0, {0.32f, 0.80f, 0.96f});
    s.oval(57.5f, 20, 2.2f, 2.2f, 0, {0.05f, 0.05f, 0.10f});
    s.m.art.set(56, 18, {1, 1, 1});
    s.leaf(10, 72, 112, 62, 3.0f, {0.52f, 0.32f, 0.22f});
    s.blossom(82, 66, 9, {0.98f, 0.30f, 0.50f}, {1.0f, 0.86f, 0.36f});
    s.blossom(16, 68, 7, {0.62f, 0.36f, 0.86f}, {1.0f, 0.86f, 0.36f});
    s.blossom(97, 72, 6, {1.0f, 0.98f, 0.90f}, {1.0f, 0.66f, 0.24f});
    return s.finish();
}

AudioGraffitiWallScene::Mural whale()
{
    Sketch s;
    // A humpback leaps in front of an enormous moon.
    s.add([](float, float) { return true; },
          [](float x, float y) {
              Rgb c = mix({0.22f, 0.16f, 0.50f}, {0.78f, 0.36f, 0.62f}, y / 62.0f);
              const float h = grain(static_cast<int>(x), static_cast<int>(y), 91);
              return h > 0.985f && y < 46 ? Rgb{1.0f, 0.94f, 0.76f} : c;
          });
    s.add([](float x, float y) { return std::hypot(x - 52.0f, y - 34.0f) < 31.0f; },
          [](float x, float y) {
              const float crater = soft_noise(x * 0.12f, y * 0.12f, 17);
              return mix({1.0f, 0.90f, 0.56f}, {0.98f, 0.70f, 0.38f}, smoothstep(0.42f, 0.66f, crater) * 0.8f + 0.2f * y / 60.0f);
          });
    for (auto [x, y, r] : {std::array{12.0f, 18.0f, 7.0f}, {22.0f, 20.0f, 9.0f}, {33.0f, 22.0f, 6.0f}})
        s.oval(x, y, r * 1.2f, r * 0.62f, 0, {0.98f, 0.66f, 0.72f}, x == 12.0f);
    for (auto [x, y, r] : {std::array{96.0f, 50.0f, 6.0f}, {106.0f, 48.0f, 8.0f}})
        s.oval(x, y, r * 1.2f, r * 0.6f, 0, {0.96f, 0.56f, 0.70f}, x == 96.0f);
    // Body along an arc, nose to the upper right.
    std::array<Point, 40> spine;
    for (size_t i = 0; i < spine.size(); ++i) {
        const float t = i / 39.0f, a = deg(196.0f + 104.0f * t);
        spine[i] = {74.0f + 48.0f * std::cos(a), 62.0f + 46.0f * std::sin(a)};
    }
    s.leaf(30, 52, 8, 40, 5, {0.16f, 0.36f, 0.66f});
    s.leaf(30, 52, 20, 30, 5, {0.16f, 0.36f, 0.66f});
    auto nearness = [&](float x, float y) {
        float best = 1e9f, t = 0, side = 0;
        for (size_t i = 0; i < spine.size(); ++i) {
            const float d = std::hypot(x - spine[i].x, y - spine[i].y);
            if (d < best)
                best = d, t = i / 39.0f, side = std::hypot(x - 74.0f, y - 62.0f) - 47.0f;
        }
        return std::array<float, 3>{best, t, side};
    };
    auto width = [](float t) { return 2.0f + 18.0f * std::pow(t, 0.8f) * std::pow(std::max(0.0f, 1.10f - t), 0.28f); };
    s.add(
        [&](float x, float y) {
            const auto p = nearness(x, y);
            return p[0] < width(p[1]);
        },
        [&](float x, float y) {
            const auto p = nearness(x, y);
            return scale(mix({0.10f, 0.30f, 0.58f}, {0.26f, 0.58f, 0.82f}, 0.5f + p[2] * 0.05f),
                         0.96f + 0.12f * grain(static_cast<int>(x / 2), static_cast<int>(y / 2), 8));
        });
    s.add(
        [&](float x, float y) {
            const auto p = nearness(x, y);
            return p[0] < width(p[1]) && p[2] < -4.5f && p[1] > 0.30f;
        },
        [&](float x, float y) {
            const auto p = nearness(x, y);
            return static_cast<int>(-p[2]) % 3 == 0 ? Rgb{0.56f, 0.68f, 0.82f} : Rgb{0.96f, 0.94f, 0.92f};
        });
    s.leaf(79, 21, 60, 53, 6, {0.12f, 0.36f, 0.66f});
    s.oval(93, 20, 1.7f, 1.7f, 0, {0.05f, 0.05f, 0.12f});
    // Waves with curling crests.
    auto wave = [&](float base, float phase, Rgb c) {
        s.add([=](float x, float y) { return y > base - 5.0f * std::fabs(std::sin(x * 0.115f + phase)); },
              [=](float x, float y) {
                  const float crest = y - (base - 5.0f * std::fabs(std::sin(x * 0.115f + phase)));
                  return crest < 1.8f ? Rgb{0.94f, 0.98f, 1.0f} : static_cast<int>(crest) % 4 == 0 ? scale(c, 1.35f) : c;
              });
    };
    wave(63, 0.4f, {0.14f, 0.48f, 0.70f});
    wave(71, 1.7f, {0.08f, 0.36f, 0.62f});
    return s.finish();
}

AudioGraffitiWallScene::Mural tiger()
{
    Sketch s;
    // A tiger looks out of magenta leaves; the face is symmetrical.
    constexpr float cx = 58.0f;
    s.add([](float, float) { return true; },
          [](float x, float y) { return mix({0.12f, 0.62f, 0.66f}, {0.08f, 0.34f, 0.56f}, (y + 0.3f * std::fabs(x - 58.0f)) / 90.0f); });
    for (int side : {-1, 1}) {
        auto at = [&](float dx) { return cx + side * dx; };
        s.leaf(at(26), 78, at(56), 40, 10, {0.80f, 0.20f, 0.52f});
        s.leaf(at(30), 40, at(58), 6, 9, {0.94f, 0.36f, 0.56f});
        s.leaf(at(20), 30, at(40), 0, 7, {0.52f, 0.18f, 0.56f});
        s.leaf(at(34), 60, at(60), 62, 7, {0.34f, 0.24f, 0.66f});
        s.oval(at(24), 14, 9, 9, 0, {0.98f, 0.54f, 0.16f});
        s.oval(at(24), 15, 5, 5.5f, 0, {1.0f, 0.86f, 0.80f});
    }
    // Head with stripes.
    s.add(
        [&](float x, float y) {
            const float u = (x - cx) / 33.0f, v = (y - 42.0f) / 33.0f;
            return std::pow(std::fabs(u), 2.4f) + std::pow(std::fabs(v), 2.4f) < 1.0f;
        },
        [&](float x, float y) {
            const float dx = std::fabs(x - cx);
            Rgb c = mix({1.0f, 0.62f, 0.18f}, {0.96f, 0.42f, 0.12f}, dx / 34.0f);
            if (dx > 21 && y > 36)
                c = {1.0f, 0.92f, 0.82f};  // ruff
            const bool brow = y < 30 && dx < 11 - (y - 12) * 0.35f && std::fmod(y + dx * 0.45f, 5.0f) < 2.0f && dx > 1.0f;
            const bool cheek = dx > 19 + 3.0f * std::sin(y * 0.4f) && std::fmod(y - dx * 0.30f + 20, 8.0f) < 3.0f;
            return brow || cheek || (dx < 1.2f && y < 24) ? Rgb{0.14f, 0.10f, 0.18f} : c;
        });
    for (int side : {-1, 1}) {
        s.oval(cx + side * 13.0f, 31, 8, 5.5f, deg(side * 14.0f), {1.0f, 0.95f, 0.86f});
        s.oval(cx + side * 12.5f, 35, 5.4f, 4.4f, deg(side * 10.0f), {0.44f, 0.94f, 0.50f});
        s.oval(cx + side * 12.0f, 35, 2.0f, 3.2f, 0, {0.04f, 0.04f, 0.08f});
        s.m.art.set(static_cast<int>(cx + side * 12.0f) - 1, 33, {1, 1, 1});
        s.oval(cx + side * 8.0f, 57, 10, 8.5f, 0, {1.0f, 0.95f, 0.88f}, side < 0);
    }
    s.oval(cx, 69, 7, 4.5f, 0, {1.0f, 0.90f, 0.82f});
    s.add([&](float x, float y) { return y > 46 && y < 53.5f && std::fabs(x - cx) < 6.5f - (y - 46) * 0.75f; },
          [](float, float y) { return scale({0.96f, 0.44f, 0.50f}, y < 48 ? 1.15f : 0.95f); });
    for (int k = -1; k <= 1; k += 2)
        for (int i = 0; i < 3; ++i) s.m.art.set(static_cast<int>(cx) + k * (7 + i * 3), 56 + (i % 2) * 3, {0.14f, 0.10f, 0.18f});
    s.add(
        [&](float x, float y) {
            return (std::fabs(x - cx) < 0.7f && y > 53 && y < 59) ||
                   (std::fabs(y - 59.0f - 1.6f * std::sin(std::fabs(x - cx) * 0.36f)) < 0.7f && std::fabs(x - cx) < 9);
        },
        [](float, float) { return Rgb{0.14f, 0.10f, 0.18f}; });
    return s.finish();
}
}  // namespace

void AudioGraffitiWallScene::register_properties()
{
    add_property(sensitivity_);
    add_property(paintSpeed_);
}

void AudioGraffitiWallScene::paint_wall()
{
    Canvas& cv = wall_;
    cv.resize(128, 128);
    const Environment::Look day;
    const auto look = studio(day);
    Painter p(cv, look);
    p.side = -1.0f;
    for (int y = 0; y < WallTop; ++y)
        for (int x = 0; x < 128; ++x) cv.set(x, y, mix({0.38f, 0.66f, 0.92f}, {0.74f, 0.88f, 0.96f}, y / 14.0f));
    // Whitewashed bricks: worn, patched, stained below the coping.
    relief_.assign(128 * 128, 1.0f);
    for (int y = WallTop; y < Ground; ++y)
        for (int x = 0; x < 128; ++x) {
            const float brick = Painter::texture(Texture::Brick, x, y, 4);
            const float relief = 0.55f + 0.45f * brick;
            relief_[static_cast<size_t>(y * 128 + x)] = std::min(1.06f, relief);
            const float bare = smoothstep(0.60f, 0.70f, fbm(x * 0.07f, y * 0.11f, 22)) * (y > 84 || y < 22 ? 1.0f : 0.35f);
            Rgb c = mix({0.90f, 0.86f, 0.78f}, {0.74f, 0.42f, 0.32f}, bare);
            const float stain = y < 30 ? 0.86f + 0.14f * (y - WallTop) / 16.0f + 0.05f * grain(x, 0, 5) : 1.0f;
            const float foot = y > 96 ? 1.0f - 0.03f * (y - 96) : 1.0f;
            cv.set(x, y, scale(c, relief * stain * foot));
        }
    for (int x = 0; x < 128; ++x) {
        const float slab = x % 21 == 0 ? 0.7f : 0.94f + 0.12f * grain(x, 2, 6);
        cv.set(x, WallTop - 2, scale({0.92f, 0.88f, 0.80f}, slab));
        cv.set(x, WallTop - 1, scale({0.80f, 0.76f, 0.70f}, slab));
        cv.set(x, WallTop, scale({0.70f, 0.66f, 0.60f}, slab)), cv.set(x, WallTop + 1, scale({0.46f, 0.40f, 0.40f}, slab));
    }
    // Trees lean over the wall.
    p.foliage(10, 2, 24, 13, {0.34f, 0.60f, 0.22f}, 7);
    p.foliage(46, -4, 18, 9, {0.28f, 0.54f, 0.24f}, 8);
    p.foliage(112, 1, 22, 12, {0.38f, 0.64f, 0.24f}, 9);
    // Pavement slabs with a kerb and weeds in the cracks.
    for (int y = Ground; y < 128; ++y)
        for (int x = 0; x < 128; ++x) {
            const float v = (y - Ground) / 23.0f;
            const int skew = static_cast<int>((x - 64) * (1.0f + 0.35f * v)) + 640;
            const bool joint = skew % 26 == 0 || y == Ground + 9;
            const float f = (joint ? 0.74f : 1.0f) * (0.82f + 0.12f * v + 0.14f * fbm(x * 0.09f, y * 0.2f, 31) + 0.08f * grain(x, y, 32));
            Rgb c = scale({0.78f, 0.72f, 0.66f}, f);
            if (y < Ground + 2)
                c = scale(c, 0.66f);
            if (y >= 125)
                c = scale({0.84f, 0.80f, 0.74f}, y == 125 ? 1.1f : 0.72f);
            cv.set(x, y, c);
        }
    for (int i = 0; i < 46; ++i) {
        const int x = static_cast<int>(hash01(i * 13u + 1u) * 128), tall = 1 + static_cast<int>(4.5f * hash01(i * 17u + 2u));
        for (int j = 0; j < tall; ++j)
            cv.set(x + (j > 2 ? (i % 2 ? 1 : -1) : 0), Ground + 1 - j,
                   scale({0.36f, 0.58f, 0.24f}, 0.75f + 0.14f * j + 0.2f * hash01(i * 5u)));
    }
    // A crate of cans and two buckets on the right.
    for (int y = 110; y <= 120; ++y)
        for (int x = 104; x <= 121; ++x) {
            const bool gap = (y - 110) % 4 == 3 && x > 105 && x < 120;
            cv.set(x, y, scale(gap ? Rgb{0.20f, 0.14f, 0.16f} : Rgb{0.24f, 0.46f, 0.72f}, x == 104 ? 1.3f : x == 121 ? 0.7f : 1.0f));
        }
    static constexpr Rgb caps[] = {
        {0.98f, 0.36f, 0.40f}, {1.0f, 0.78f, 0.26f}, {0.34f, 0.80f, 0.56f}, {0.62f, 0.40f, 0.86f}, {1.0f, 0.56f, 0.26f}};
    for (int k = 0; k < 5; ++k) {
        const int x = 105 + k * 3 + (k > 2);
        fill(cv, x, 105 + k % 2, x + 1, 106 + k % 2, caps[k]), fill(cv, x, 107 + k % 2, x + 1, 109, {0.84f, 0.84f, 0.88f});
    }
    for (int x = 102; x < 124; ++x) cv.blend(x, 121, {0.24f, 0.20f, 0.28f}, 0.6f), cv.blend(x + 1, 122, {0.24f, 0.20f, 0.28f}, 0.3f);
    // Old splashes on the pavement.
    for (int i = 0; i < 40; ++i)
        cv.blend(static_cast<int>(28 + 72 * hash01(i * 3u + 7u)), static_cast<int>(Ground + 4 + 16 * hash01(i * 5u + 2u)), caps[i % 5],
                 0.7f);

    // Shadow of the tree, as light through leaves.
    shade_.resize(static_cast<size_t>(ShadeW * ShadeH));
    for (int y = 0; y < ShadeH; ++y)
        for (int x = 0; x < ShadeW; ++x) {
            const float n = fbm(x * 0.075f + y * 0.02f, y * 0.085f, 51),
                        reach = 1.0f - 0.55f * smoothstep(30.0f, 96.0f, static_cast<float>(y));
            const float side = 0.35f + 0.65f * smoothstep(20.0f, 78.0f, std::fabs(x - 80.0f));
            shade_[static_cast<size_t>(y * ShadeW + x)] = 1.05f - 0.40f * smoothstep(0.47f, 0.56f, n) * reach * side;
        }
}

// The painter from behind: cap, headphones, yellow jacket; on a step ladder
// whenever the can has to go higher than an arm can reach.
void AudioGraffitiWallScene::draw_painter(bool spraying, Rgb paint)
{
    Canvas& cv = frame_;
    const float x = bodyX_, bob = beat_.v * 1.2f, feet = feetY_;
    const Rgb jacket{0.98f, 0.74f, 0.20f}, jeans{0.22f, 0.32f, 0.54f}, skin{0.62f, 0.40f, 0.29f}, shoe{0.96f, 0.94f, 0.92f};
    if (feet < FeetOnGround - 3.0f) {
        const Rgb rail{0.86f, 0.40f, 0.22f}, step{0.94f, 0.88f, 0.80f};
        const float base = 121.0f, spread = 4.5f + (base - feet) * 0.10f;
        for (int k : {-1, 1}) {
            cv.capsule(x + k * 3.6f + 2.0f, feet, 0.45f, x + k * spread + 6.0f, base - 3, 0.45f, scale(rail, 0.55f));
            cv.capsule(x + k * 4.4f, feet - 1, 0.8f, x + k * spread, base, 0.8f, rail);
        }
        for (float y = feet + 1.0f; y < base - 2; y += 6.0f) {
            const float half = 4.0f + (spread - 4.4f) * (y - feet) / (base - feet);
            fill(cv, static_cast<int>(x - half), static_cast<int>(y), static_cast<int>(x + half), static_cast<int>(y), step);
        }
    }
    else
        for (int i = -8; i <= 9; ++i) cv.blend(static_cast<int>(x) + i, static_cast<int>(feet) + 1, {0.24f, 0.20f, 0.28f}, 0.5f);
    const float walk = std::sin(step_) * (phase_ == Phase::Prime ? 2.6f : 0.0f);
    const float hip = feet - 12.0f, shoulder = hip - 11.0f + bob * 0.6f, head = shoulder - 5.6f + bob;
    cv.capsule(x - 2.4f, hip, 2.4f, x - 2.8f - walk, feet - 1.0f, 1.7f, jeans);
    cv.capsule(x + 2.4f, hip, 2.4f, x + 2.8f + walk, feet - 1.0f, 1.7f, scale(jeans, 0.84f));
    cv.capsule(x - 3.4f - walk, feet - 0.3f, 1.1f, x - 2.2f - walk, feet - 0.3f, 1.1f, shoe);
    cv.capsule(x + 2.4f + walk, feet - 0.3f, 1.1f, x + 3.8f + walk, feet - 0.3f, 1.1f, shoe);
    cv.capsule(x, shoulder + 1.0f, 4.7f, x, hip, 4.0f, jacket);
    cv.capsule(x - 2.6f, shoulder, 1.8f, x - 2.8f, hip, 1.4f, scale(jacket, 1.14f), 0.8f);
    cv.ellipse(x, shoulder + 1.2f, 3.2f, 2.0f, 0, scale(jacket, 0.78f));  // the hood
    // Working arm towards the can, the other one hangs or holds the pole.
    const float dir = canX_ > x ? 1.0f : -1.0f, sx = x + dir * 4.2f, sy = shoulder + 0.6f;
    float dx = canX_ - sx, dy = canY_ + 2.0f - sy;
    const float d = std::max(0.1f, AudioKit::len(dx, dy)), reach = std::min(d, 14.0f);
    dx *= reach / d, dy *= reach / d;
    const float ex = sx + dx * 0.5f + dir * 0.6f, ey = sy + dy * 0.5f + 1.6f;
    cv.capsule(sx, sy, 1.9f, ex, ey, 1.6f, scale(jacket, 0.92f));
    cv.capsule(ex, ey, 1.6f, sx + dx, sy + dy, 1.3f, jacket);
    cv.capsule(x - dir * 4.4f, shoulder + 0.8f, 1.8f, x - dir * 6.0f, hip - 2.0f + bob, 1.4f, scale(jacket, 0.86f));
    cv.ellipse(x - dir * 6.2f, hip - 0.4f + bob, 1.4f, 1.4f, 0, skin);
    const float hx = sx + dx, hy = sy + dy;
    if (phase_ == Phase::Prime) {
        cv.capsule(hx, hy + 4.0f, 0.5f, canX_, canY_ + 6.0f, 0.5f, {0.60f, 0.42f, 0.28f});
        fill(cv, static_cast<int>(canX_) - 2, static_cast<int>(canY_) - 6, static_cast<int>(canX_) + 1, static_cast<int>(canY_) + 6,
             {0.98f, 0.96f, 0.92f});
        fill(cv, static_cast<int>(canX_) + 1, static_cast<int>(canY_) - 6, static_cast<int>(canX_) + 1, static_cast<int>(canY_) + 6,
             {0.74f, 0.72f, 0.72f});
    }
    else if (phase_ == Phase::Paint) {
        fill(cv, static_cast<int>(hx) - 1, static_cast<int>(hy) - 4, static_cast<int>(hx) + 1, static_cast<int>(hy) - 1,
             {0.88f, 0.88f, 0.92f});
        fill(cv, static_cast<int>(hx) - 1, static_cast<int>(hy) - 6, static_cast<int>(hx) + 1, static_cast<int>(hy) - 5, paint);
        if (spraying)
            cv.capsule(hx, hy - 6.0f, 0.4f, canX_, canY_, 2.2f + 1.6f * beat_.v, mix(paint, {1, 1, 1}, 0.25f), 0.40f);
    }
    cv.ellipse(hx, hy, 1.5f, 1.5f, 0, skin);
    // Head from behind: cap with its peak at the back, headphones.
    cv.capsule(x, head + 3.0f, 1.6f, x, shoulder, 1.8f, scale(skin, 0.86f));
    cv.ellipse(x, head, 3.7f, 4.0f, 0, skin);
    cv.ellipse(x, head - 1.2f, 4.1f, 3.4f, 0, {0.90f, 0.26f, 0.30f});
    cv.capsule(x - 2.2f, head + 1.6f, 0.9f, x + 2.2f, head + 1.6f, 0.9f, {0.70f, 0.16f, 0.24f});
    for (int k : {-1, 1}) cv.capsule(x + k * 4.0f, head - 0.4f, 1.3f, x + k * 4.0f, head + 1.4f, 1.3f, {0.20f, 0.20f, 0.28f});
    cv.capsule(x - 3.2f, head - 3.4f, 0.4f, x + 3.2f, head - 3.4f, 0.4f, {0.20f, 0.20f, 0.28f});
}

// The painter's dog keeps time with its tail.
void AudioGraffitiWallScene::draw_dog()
{
    Canvas& cv = frame_;
    const Rgb coat{0.86f, 0.58f, 0.32f}, white{0.98f, 0.94f, 0.88f}, dark{0.42f, 0.24f, 0.18f};
    const float x = 15.0f, y = 121.0f, nod = beat_.v * 1.6f, tail = std::sin(wag_) * 3.2f;
    for (int i = -8; i <= 8; ++i) cv.blend(static_cast<int>(x) + i, static_cast<int>(y), {0.24f, 0.20f, 0.28f}, 0.5f);
    cv.capsule(x - 5.0f, y - 2.5f, 1.2f, x - 9.0f, y - 6.0f + tail, 0.8f, coat);
    cv.ellipse(x - 1.8f, y - 4.0f, 4.8f, 4.2f, 0, coat);
    cv.capsule(x + 1.0f, y - 9.0f, 2.8f, x - 1.0f, y - 4.0f, 3.6f, coat);
    cv.capsule(x + 2.4f, y - 8.0f, 1.6f, x + 2.8f, y - 0.8f, 1.1f, white);
    cv.capsule(x + 0.2f, y - 5.0f, 1.3f, x + 0.4f, y - 0.8f, 1.0f, scale(coat, 0.84f));
    cv.ellipse(x + 2.4f, y - 13.0f + nod, 3.5f, 3.2f, 0, coat);
    cv.capsule(x + 4.0f, y - 12.2f + nod, 1.7f, x + 6.6f, y - 11.8f + nod, 1.2f, white);
    cv.set(static_cast<int>(x + 7.4f), static_cast<int>(y - 12.4f + nod), {0.12f, 0.08f, 0.12f});
    cv.set(static_cast<int>(x + 3.4f), static_cast<int>(y - 13.8f + nod), {0.12f, 0.08f, 0.12f});
    cv.capsule(x - 0.2f, y - 15.2f + nod, 1.2f, x - 1.4f, y - 11.0f + nod * 0.4f, 1.3f, dark);
    cv.capsule(x - 0.4f, y - 9.4f, 0.6f, x + 3.4f, y - 9.0f, 0.6f, {0.20f, 0.56f, 0.86f});
}

bool AudioGraffitiWallScene::render(rgb_matrix::FrameCanvas* canvas)
{
    AudioState::Snapshot audio;
    float dt = 0;
    canvas->Clear();
    if (!begin_frame(audio, dt))
        return false;
    if (murals_.empty()) {
        paint_wall();
        murals_ = {koi(), toucan(), whale(), tiger()};
        now_ = static_cast<size_t>(rnd() * 3.99f);
        before_ = (now_ + 1) % murals_.size();
        // Open on a piece that is well under way.
        progress_ = murals_[now_].path.size() * 0.55f;
        const auto& at = murals_[now_].path[static_cast<size_t>(progress_)];
        bodyX_ = canX_ = static_cast<float>(MuralX + at.x);
        canY_ = static_cast<float>(MuralY + at.y);
        feetY_ = std::clamp(canY_ + 32.0f, 70.0f, FeetOnGround);
    }
    spectrum_.update(audio, dt, 0.04f, 0.25f);
    const float snare = feature(audio, AudioProtocol::Feature::Snare), kick = feature(audio, AudioProtocol::Feature::Kick);
    const float energy = spectrum_.level;
    if (events_.beatHit) {
        beat_.hit(0.6f + 0.4f * kick);
        if (ripple_ > 90.0f)
            ripple_ = 0.0f;
    }
    if (events_.onsetHit && kick > 0.35f)
        kick_.hit(kick);
    if (events_.dropHit) {
        drop_.hit();
        for (int i = 0; i < 7 && leaves_.size() < 14; ++i)
            leaves_.push_back({rnd() * 128.0f, 6.0f - rnd() * 14.0f, -4.0f - rnd() * 8.0f, rnd() * kTau, static_cast<uint8_t>(rnd() * 3)});
    }
    beat_.decay(dt, 0.22f);
    kick_.decay(dt, 0.28f);
    drop_.decay(dt, 1.5f);
    ripple_ += dt * 85.0f;
    wag_ += dt * (5.0f + 7.0f * energy + 9.0f * beat_.v);
    step_ += dt * 7.0f;

    // --- the work: bursts of paint land on the beat ---
    const Mural& mural = murals_[now_];
    bool spraying = false;
    Rgb paint{0.9f, 0.9f, 0.9f};
    float goal_x = bodyX_, goal_feet = FeetOnGround;
    switch (phase_) {
        case Phase::Prime: {
            primed_ += dt * paintSpeed_->get() * (12.0f + 14.0f * energy + 26.0f * beat_.v);
            canX_ = MuralX + std::min(primed_, static_cast<float>(MuralW));
            canY_ = MuralY + MuralH * 0.5f - (MuralH * 0.5f - 7.0f) * std::cos(primed_ * 0.42f);
            goal_x = canX_ - 10.0f;
            if (primed_ >= MuralW + 2) {
                primed_ = 1e3f;
                phase_ = Phase::Paint;
            }
            break;
        }
        case Phase::Paint: {
            progress_ += dt * paintSpeed_->get() * (45.0f + 60.0f * energy + 190.0f * beat_.v + 60.0f * drop_.v);
            if (progress_ >= mural.path.size() + 16.0f) {
                phase_ = Phase::Rest;
                rest_ = 0.0f;
                break;
            }
            const auto& at = mural.path[std::min(static_cast<size_t>(progress_), mural.path.size() - 1)];
            const float follow = 1.0f - std::exp(-dt / 0.05f);
            canX_ += (MuralX + at.x - canX_) * follow;
            canY_ += (MuralY + at.y - canY_) * follow;
            spraying = at.spray;
            const float* c = &mural.art.px[static_cast<size_t>((at.y * MuralW + at.x) * 3)];
            paint = {c[0], c[1], c[2]};
            // Stand beside the work, so the fresh paint stays in view.
            const float station = MuralX + (at.x < 40 ? 20.0f : at.x < 78 ? 59.0f : 97.0f);
            goal_x = station + (canX_ > station ? -9.0f : 9.0f) * 0.9f;
            if (std::fabs(goal_x - bodyX_) < 16.0f && std::fabs(bodyX_ - canX_) < 15.0f)
                goal_x = bodyX_;  // no need to move for every line
            goal_feet = canY_ + 33.0f;
            // Drips run from fresh paint on snares.
            if (spraying && events_.onsetHit && snare > 0.42f && drips_.size() < 14)
                drips_.push_back({static_cast<int>(at.x), static_cast<float>(at.y), std::min<float>(MuralH, at.y + 5.0f + rnd() * 9.0f)});
            break;
        }
        case Phase::Rest:
            rest_ += dt;
            goal_x = 92.0f;
            canX_ = bodyX_ + 7.0f;
            canY_ = feetY_ - 13.0f;
            if (rest_ > RestSeconds && (events_.beatHit || rest_ > RestSeconds * 1.3f)) {
                before_ = now_;
                now_ = (now_ + 1) % murals_.size();
                progress_ = primed_ = 0.0f;
                drips_.clear();
                phase_ = Phase::Prime;
            }
            break;
    }
    goal_x = std::clamp(goal_x, 9.0f, 119.0f);
    const float stride = 34.0f * dt;
    bodyX_ += std::clamp(goal_x - bodyX_, -stride, stride);
    goal_feet = std::clamp(goal_feet, 76.0f, FeetOnGround);
    feetY_ += std::clamp(goal_feet - feetY_, -stride, stride);

    // --- wall and paint ---
    frame_ = wall_;
    const Mural &top = murals_[now_], &under = murals_[before_];
    // Every shape listens to its own part of the spectrum.
    std::array<float, 64> glow;
    for (size_t i = 0; i < glow.size(); ++i) {
        const float from = static_cast<float>(i * 5 % 8) / 8.0f;
        glow[i] = 0.90f + 0.34f * spectrum_.band(from, from + 0.125f) + 0.10f * drop_.v;
    }
    const float edge = primed_, ring = ripple_, ring_level = 0.26f * std::max(0.0f, 1.0f - ripple_ / 90.0f);
    for (int y = 0; y < MuralH; ++y)
        for (int x = 0; x < MuralW; ++x) {
            const size_t i = static_cast<size_t>(y * MuralW + x);
            const size_t w = static_cast<size_t>((MuralY + y) * 128 + MuralX + x);
            const float wobble = edge < 900.0f ? 2.5f * std::sin(y * 0.9f) : 0.0f;
            const bool fresh = x < edge + wobble;
            const Mural& m = fresh ? top : under;
            float a = fresh ? std::clamp((progress_ - m.order[i]) * 0.10f, 0.0f, 1.0f) : 1.0f;
            const float* c = &m.art.px[i * 3];
            float level = glow[m.label[i] % glow.size()];
            if (ring_level > 0.01f && a > 0.0f) {
                const float dx = x - MuralW * 0.5f, dy = y - MuralH * 0.5f, d = AudioKit::len(dx, dy) - ring;
                if (std::fabs(d) < 7.0f)
                    level += ring_level * (1.0f - std::fabs(d) / 7.0f);
            }
            // Primer with the chalk sketch below the colours.
            const Rgb ground = m.line[i] ? Rgb{0.42f, 0.50f, 0.78f} : Rgb{0.95f, 0.93f, 0.88f};
            // Uneven edge of the painted field.
            const int border = std::min({x, MuralW - 1 - x, y, MuralH - 1 - y});
            const float hold = border < 2 ? (grain(x, y, 60) > 0.30f * (2 - border) ? 1.0f : 0.25f) : 1.0f;
            const float rel = relief_[w];
            float* p = &frame_.px[w * 3];
            const float g[3] = {ground.r, ground.g, ground.b};
            for (int k = 0; k < 3; ++k) {
                const float v = (g[k] + (c[k] * level - g[k]) * a) * rel;
                p[k] += (std::min(1.0f, v) - p[k]) * hold;
            }
        }
    for (auto& d : drips_) {
        d.y = std::min(d.end, d.y + dt * 9.0f);
        const float* c = &top.art.px[static_cast<size_t>((std::min(MuralH - 1, static_cast<int>(d.end) - 5) * MuralW + d.x) * 3)];
        for (int y = static_cast<int>(d.y) - 5; y < static_cast<int>(d.y); ++y)
            if (y >= 0 && y < MuralH)
                frame_.blend(MuralX + d.x, MuralY + y, {c[0] * 0.9f, c[1] * 0.9f, c[2] * 0.9f}, 0.8f);
    }
    // --- light through the leaves, swaying ---
    const float wind = time_ * 0.55f;
    const int ox = 10 + static_cast<int>(std::lround(5.0f * std::sin(wind) + 3.0f * std::sin(wind * 2.3f))),
              oy = static_cast<int>(std::lround(1.5f + 1.5f * std::sin(wind * 1.4f)));
    for (int y = WallTop; y < Ground; ++y)
        for (int x = 0; x < 128; ++x) {
            const float s = shade_[static_cast<size_t>((y + oy) * ShadeW + x + ox)];
            float* p = frame_.at(x, y);
            p[0] = std::min(1.0f, p[0] * s);
            p[1] = std::min(1.0f, p[1] * s);
            p[2] = std::min(1.0f, p[2] * (0.35f + 0.65f * s));  // shade is bluish
        }

    draw_dog();
    if (spraying) {
        // Mist where the paint lands; it billows on the beat.
        frame_.puff(canX_, canY_, 7.0f + 9.0f * beat_.v, mix(paint, {1, 1, 1}, 0.15f), 0.55f + 0.25f * beat_.v);
        for (int k = 0; k < 10; ++k) {
            const float a = rnd() * kTau, r = 3.0f + rnd() * (5.0f + 8.0f * beat_.v);
            frame_.blend(static_cast<int>(canX_ + std::cos(a) * r), static_cast<int>(canY_ + std::sin(a) * r), paint, 0.7f);
        }
    }
    draw_painter(spraying, paint);

    // --- a few leaves always sail down, more on a drop ---
    if (leaves_.size() < 4)
        leaves_.push_back({rnd() * 140.0f, 8.0f, -3.0f - rnd() * 5.0f, rnd() * kTau, static_cast<uint8_t>(rnd() * 3)});
    static constexpr Rgb tones[] = {{0.42f, 0.66f, 0.24f}, {0.66f, 0.76f, 0.28f}, {0.30f, 0.54f, 0.24f}};
    for (auto& l : leaves_) {
        l.phase += dt * 2.6f;
        l.x += (l.vx + 9.0f * std::sin(l.phase)) * dt;
        l.y += (9.0f + 4.0f * std::cos(l.phase * 2.0f)) * dt;
        const int x = static_cast<int>(l.x), y = static_cast<int>(l.y);
        frame_.set(x, y, tones[l.tone % 3]);
        frame_.set(x + (std::sin(l.phase) > 0 ? 1 : -1), y + (std::cos(l.phase) > 0.3f), scale(tones[l.tone % 3], 0.8f));
    }
    std::erase_if(leaves_, [](const Leaf& l) { return l.y > 126.0f || l.x < -3.0f; });
    show(frame_);
    present_picture(canvas);
    return true;
}

SceneDescriptor AudioGraffitiWallScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "graffiti";
    d.tags = {"music", "street", "day", "urban", "art", "mural", "audio-reactive", "beat-driven", "music-showcase", "style:hiphop"};
    d.intensity = 0.35f;
    d.motion = 0.3f;
    d.music_affinity = 1.0f;
    d.performance_cost = 0.3f;
    return d;
}
}  // namespace Scenes
