#pragma once
#include "Print.h"

namespace SongScenes::Astra {
// Storm fronts move in layers. Quantise the shading into bands of ink,
// leaving a bright ragged edge on the sunward side of each cloud.
inline void sky(Print& frame, float t, float heat, float light = 1)
{
    Color top = lerp(deep, plum, heat), middle = lerp(teal, red, heat), low = lerp(foam, orange, heat);
    for (int y = 0; y < side; y += 2) {
        float h = y / 180.f;
        Color base = lerp(lerp(top, middle, ease(-.25f, .76f, h)), low, ease(.51f, 1, h));
        for (int x = 0; x < side; x += 2) {
            float u = x * .011f + t * .128f, v = y * .03f;
            float n = noise(u, v) * .62f + noise(u * 2.7f + t * .16f, v * 3) * .26f + noise(10 * u, 11 * v) * .12f;
            float shade = n - .12f * h;
            Color c = lerp(base, top, shade > .58f ? .75f : shade > .47f ? .46f : shade > .41f ? .2f : 0);
            if (shade > .38f && shade < .41f)
                c = lerp(base, cream, .21f);
            c = c * light;
            frame.image.at(x, y) = frame.image.at(x + 1, y) = frame.image.at(x, y + 1) = frame.image.at(x + 1, y + 1) = c;
        }
    }
}

// Spirals of hot plasma follow the limb. The photosphere is also the iris,
// the watch crystal and, at the end of the film, the centre of a flower.
inline void sun(Pen p, float t, float radius, float cover, float power, float cold = 0)
{
    P m = p.origin;
    float r = radius * p.right.len();
    if (r <= 0)
        return;
    Color hot = lerp(vermilion, teal, cold), fire = lerp(orange, foam, cold);
    for (int y = 0; y < side; ++y) {
        float dy = (y + .5f) * .5f - m.y;
        for (int x = 0; x < side; ++x) {
            float dx = (x + .5f) * .5f - m.x, d = std::sqrt(dx * dx + dy * dy);
            if (d > r * 3 + 12)
                continue;
            Color& c = p.page.image.at(x, y);
            if (d < r * cover - 1) {
                c = ink * .32f;
                continue;
            }
            float h = (d - r) / r;
            float a = std::atan2(dy, dx) + h * .93f;
            float v = std::sin(a * 7 - t * 1.6f + std::sin(3 * a + t)) * .42f + std::sin(a * 19 + t * 2 + h * 8) * .21f +
                      std::sin(a * 46 - t * 3) * .14f + std::sin(a * 121 + t * 4) * .11f;
            float f = std::max(0.f, h) * (3.3f - 2 * v) / (power + .42f);
            c = c + hot * (1.55f / (1 + f * f));
            float corona = h - (.045f + v * .11f) * power;
            if (corona < .18f)
                c = lerp(c, fire, ease(.18f, .015f, corona));
            if (h < .042f + v * .042f * power)
                c = lerp(paper, cream, sat(-h) * 1.6f);
            if (d < r * cover)
                c = ink * .32f;
        }
    }
    for (int i = 0; i < 38; ++i) {
        float a = t * .3f + i * 2.4f, arc = .03f + .38f * rand01(i + 187), phase = fract(rand01(i + 72) + t * (.13f + .4f * rand01(i)));
        float height = std::sin(phase * tau * .5f) * power * (.08f + .42f * rand01(i + 51));
        P prev = dir(a) * radius;
        for (int j = 1; j <= 14; ++j) {
            float u = j / 14.f;
            P pt = dir(a + arc * (u + .3f * std::sin(u * 3.14f))) * (radius * (1 + height * 4 * u * (1 - u)));
            p.line(prev, pt, .32f + rand01(i + 700) * .74f, lerp(cream, hot, 4 * u * (1 - u) * .82f));
            prev = pt;
        }
    }
    P gleam = dir(3.9f + .25f * std::sin(t)) * radius;
    p.glow(gleam, 15, paper * .62f);
    p.star(gleam, 3 + 4 * power, paper);
}

inline void tower(Pen p, float t, float pulse)
{
    float a = std::sin(1.43f * t - 1);
    Color light = lerp(cream, paper, pulse);
    // Fog scatters the light near the lantern. Fade the two cones into
    // the backdrop, including over the black disc.
    P lamp = p.map({0, -51});
    P axis = p.right * (1 / std::max(.001f, p.right.len()));
    float reach = 115 * std::abs(a) * p.right.len();
    for (int y = 0; y < side; ++y)
        for (int x = 0; x < side; ++x) {
            P d = P{x * .5f + .25f, y * .5f + .25f} - lamp;
            float along = d.x * axis.x + d.y * axis.y;
            float h = std::abs(d.y * axis.x - d.x * axis.y);
            float dist = std::abs(along);
            float width = 1.8f + .124f * dist;
            if (dist > reach || h > width)
                continue;
            float strength = (along * a > 0 ? .67f : .4f) * ease(reach + .01f, 0, dist) * ease(width, width * .69f, h);
            p.page.image.add(x, y, cream * strength);
        }
    p.poly(ink, {{-10, 0},
                 {-6, -43},
                 {-9, -46},
                 {-6, -46},
                 {-6, -55},
                 {-9, -55},
                 {0, -63},
                 {9, -55},
                 {6, -55},
                 {6, -46},
                 {9, -46},
                 {6, -43},
                 {10, 0}});
    p.poly(cream, {{-8, 0}, {-5, -43}, {1, -43}, {1, 0}});
    p.poly(red, {{-7, -11}, {-6, -20}, {1, -24}, {1, -15}});
    p.poly(red, {{-6, -30}, {-5, -38}, {1, -41}, {1, -33}});
    for (int i = 0; i < 3; i++) p.line({3, -9.f - 12 * i}, {3, -13.f - 12 * i}, 1.6f, orange);
    p.line({0, -61}, {0, -67}, 1, ink);
    p.line({0, -54}, {0, -47}, 9, light);
    p.line({-9, -45}, {9, -45}, 1, vermilion);
    for (int i = -2; i <= 2; ++i) p.line({i * 4.f, -46}, {i * 4.f, -49}, .7f, ink);
    p.line({-8, -49}, {8, -49}, .6f, ink);
    p.glow({0, -51}, 16, orange * (.46f + .45f * pulse));
    p.star({0, -51}, 3 + 7 * sq(a), paper);
}

inline void house(Pen p, int seed, float lit)
{
    Color sideWall = lerp(plum, blue, rand01(seed));
    p.poly(ink, {{-10, 1}, {-10, -15}, {-13, -15}, {-3, -29}, {10, -26}, {14, -13}, {12, -13}, {12, 1}});
    p.poly(sideWall, {{4, 0}, {4, -14}, {11, -13}, {11, 0}});
    p.poly(lerp(blue, wine, rand01(seed + 24)), {{-9, 0}, {-9, -15}, {-3, -26}, {3, -15}, {3, 0}});
    p.poly(ink, {{5, -22}, {5, -31}, {8, -31}, {8, -20}});
    p.path(lerp(red, orange, lit), 1, {{-13, -15}, {-3, -29}, {10, -26}});
    p.line({-3, -28}, {5, -15}, 1, ink);
    p.dot({-3, -19}, 1.6f, orange);
    p.line({-3, 0}, {-3, -8}, 3.5f, ink);
    for (int i = 0; i < 8; i++) {
        float x = i % 4 * 5.f - 7, y = i / 4 * 7.f - 13;
        p.line({x, y}, {x, y + 3.6f}, 2.4f, rand01(seed * 13 + i) > .36f ? lerp(vermilion, cream, lit) : ink);
        p.line({x - 1, y + 1.6f}, {x + 1, y + 1.6f}, .6f, ink);
    }
}

inline void coast(Pen p, float t, float pulse, float lift = 0, float pan = 0)
{
    for (int i = -2; i < 16; ++i) {
        float x = i * 12.f - pan * .45f;
        float y = 81 + 8 * std::sin(i * .87f) + rand01(i) * 6;
        p.poly(deep, {{x - 13, 99}, {x - 13, y + 9}, {x, y}, {x + 12, y + 5}, {x + 15, 99}});
    }
    for (int i = -1; i < 10; ++i) {
        float z = rand01(i + 47), dy = lift * (.36f + z) * 65;
        float x = i * 18.f - pan;
        house(p.at({mix(x, 64, sat(dy / 130)), 99 - dy + z * 4}, (.64f + .37f * z) * (1 - dy * .005f), lift * (z - .5f) * 3), i + 17,
              .55f + .4f * pulse);
    }
    p.poly(ink, {{-2, 102}, {-2, 95}, {11, 90}, {27, 91}, {40, 84}, {46, 91}, {76, 97}, {96, 88}, {108, 83}, {132, 88}, {132, 105}});
    tower(p.at({106 - pan, 89 - 62 * sq(lift)}, .82f, -lift * .38f), t, pulse);
}

inline void sea(Print& page, float t, float level, float rage = 0)
{
    int start = std::clamp(int(2 * level), 0, side);
    for (int y = start; y < side; y += 2) {
        float h = (y - start) * .5f;
        float dr = std::sin(h * 1.4f - t * 3) + .53f * std::sin(h * 2.5f - t * 4.4f);
        int dy = std::clamp(int(start - h * 2.1f + dr * 4), 0, std::max(0, start - 1));
        for (int x = 0; x < side; ++x) {
            float w = noise(x * .035f + t * .53f, h * 1.54f - t * 1.6f);
            int dx = std::clamp(int(x + (dr + 3 * w - 1.5f) * (3 + rage * 7 + h * .18f)), 0, side - 1);
            Color c = lerp(deep, page.image.at(dx, dy), .36f + .48f * w);
            if (w > .81f || h < .6f)
                c = lerp(c, foam, .68f);
            if (w < .24f)
                c = c * .58f;
            page.image.at(x, y) = c;
            if (y + 1 < side)
                page.image.at(x, y + 1) = c;
        }
    }
}

inline void spray(Pen p, float t, float speed, float density, bool rain = false)
{
    for (int i = 0; i < int(150 * density); ++i) {
        float z = rand01(i + 180), u = fract(rand01(i + 39) + t * speed * (.3f + .7f * z)), x = rand01(i + 393) * 156 - 14;
        P pt{x + 12 * std::sin(u * 4 + i), u * 152 - 12};
        Color c = lerp(teal, cream, z);
        if (rain)
            p.line(pt, pt + P{std::cos(u * 4 + i) * 3, 9} * z, .45f + z * .55f, c);
        else
            p.dot(pt, (.4f + z * z) * (.7f + .4f * std::sin(t * 3 + i)), c);
    }
}
}  // namespace SongScenes::Astra
