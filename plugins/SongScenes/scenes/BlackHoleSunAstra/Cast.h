#pragma once
#include "Print.h"

namespace SongScenes::Astra {
inline void feather(Pen p, float length, Color edge, Color fill)
{
    auto q = p.at({0, 0}, length / 16);
    q.poly(edge, {{0, 1}, {-2, -2}, {-2.6f, -6}, {-2, -9}, {-1, -8}, {-1.6f, -11}, {0, -16}, {2, -10}, {1, -7}, {2.5f, -8}, {2, -3}});
    q.poly(fill, {{0, 0}, {.4f, -10}, {0, -15}, {2, -10}, {1, -7}, {2.5f, -8}, {2, -3}});
    q.line({0, 3}, {0, -12}, .47f, cream);
}

inline void wing(Pen p, float phase, bool far)
{
    float bend = std::sin(phase), angle = -.63f + 1.02f * bend;
    P elbow = dir(angle) * 11;
    auto wrist = p.at(elbow, 1, angle + .6f * std::sin(phase - .9f));
    for (int i = 8; i >= 0; --i) {
        auto tip = wrist.at({-i * .83f, 0}, 1, 1.52f + .12f * i);
        feather(tip, 23 - i * 1.5f, far ? wine : vermilion, far ? vermilion : lerp(cream, orange, i * .1f));
    }
    p.oval(elbow * .55f, 9, 4.7f, far ? red : gold, angle);
    if (!far) {
        for (int i = 0; i < 5; ++i) wrist.oval({1 - i * 1.55f, 1.7f + i * .32f}, 4, 1.5f, i % 2 ? gold : cream, .36f + i * .075f);
        p.oval(elbow * .56f + P{0, -1.7f}, 7, 1.2f, paper, angle);
    }
}

// Head and both wings have independent pivots so the canary can keep
// watching the light during the upstroke and when the perch swings.
inline void canary(Pen p, float t, float sing, float tilt, bool flying = false, float fire = 0)
{
    float beat = std::sin(t * 12);
    if (flying) {
        for (int i = 0; i < 5; ++i) {
            P a{-9, 4};
            for (int j = 1; j <= 28; ++j) {
                float f = j / 28.f;
                P b{-9 - (31 + fire * 65) * f, 4 + f * (3 * i + std::sin(8 * f - t * 6 + i * .6f) * (6 + fire * 10))};
                p.line(a, b, 2.4f * (1 - f) + .3f, i % 2 ? red : orange);
                a = b;
            }
        }
        wing(p.at({1, -3}, .94f, .43f, true), t * 11 + .34f, true);
    }
    else {
        for (int i : {-4, 2}) {
            p.path(ink, 1.4f, {{i - 1.f, 7}, {i + 1.f, 14}, {i + 4.f, 14.4f}, {i + 4.5f, 15.7f}});
            p.line({i + 1.f, 14}, {i + 4.f, 14}, .7f, orange);
        }
    }
    for (int i = 0; i < 3; ++i) feather(p.at({-6, 2}, 1, -1.88f - .16f * i + .08f * beat), 25 - i * 3, vermilion, orange);
    p.oval({0, 0}, 14, 10.3f + sing * .6f, vermilion, -.45f);
    p.oval({.7f, -.5f}, 13.6f, 9.8f, gold, -.45f);
    p.oval({6, 1}, 6, 7.7f, cream, .46f);
    auto h = p.at({7, -9}, 1, tilt);
    h.poly(orange, {{-5, 0}, {-13, -8}, {-6, -6}, {-10, -11}, {-2, -8}, {1, -8}});
    h.dot({0, 0}, 8.7f, orange);
    h.dot({.4f, -.55f}, 8.2f, gold);
    h.oval({1, -6}, 4, 1.5f, cream, .1f);
    h.oval({-1, 2.6f}, 3.4f, 2.1f, orange, -.2f);
    h.path(vermilion, .65f, {{-4, 1}, {-2, 2}, {-4, 2.2f}, {-2, 3.3f}});
    h.dot({3, -1}, 3, cream);
    float blink = ease(.993f, .945f, std::sin(2.64f * t));
    h.oval({3, -1}, 2.42f, .35f + 2.2f * blink, ink);
    if (blink > .5f)
        h.dot({3.7f, -1.9f}, .84f, paper);
    h.poly(ink, {{7, -1}, {14, -.2f}, {8, 2 + 4 * sing}});
    h.poly(vermilion, {{7, -1}, {9, -2}, {14, -.2f - sing}, {7, .35f}});
    h.poly(red, {{7, .65f}, {13, .3f + 4 * sing}, {8, 3 + 2 * sing}});
    if (flying)
        wing(p.at({0, -1}, 1, -.15f, true), t * 11, false);
    else {
        p.poly(vermilion, {{1, -6}, {1, 1}, {-6, 6}, {-21, 8}, {-15, 0}, {-7, -6}});
        for (int i = 0; i < 4; i++) p.oval({-8.f + i, -2.f + i * 1.6f}, 10 - i, 1.72f, lerp(orange, gold, i * .28f), -.45f);
        p.oval({-5, -2}, 6.6f, 3.3f, gold, -.4f);
        p.oval({-6, -3.6f}, 4.4f, 1, cream, -.45f);
        for (int i = 0; i < 3; i++) p.oval({-8.f + 2 * i, .8f - i * .6f}, 1, .48f, vermilion, -.48f);
    }
    p.glow({4, -7}, 22, orange * (.11f + .2f * fire));
}

inline void cage(Pen p, float open, bool front)
{
    if (!front) {
        p.line({0, -53}, {0, -190}, 1.6f, ink);
        p.dot({0, -48}, 6, ink);
        p.dot({0, -48}, 4, orange);
        p.dot({0, -48}, 2.4f, deep);
        p.line({-32, 15}, {32, 15}, 2.6f, ink);
        p.line({-32, 14}, {32, 14}, .7f, orange);
        for (int i = -3; i <= 3; i++) {
            float x = i * 8.f;
            p.path(blue, 1, {{x, 31}, {x, -14}, {x * .81f, -27}, {x * .48f, -37}, {0, -43}});
        }
        return;
    }
    for (int i = -4; i <= 4; ++i) {
        float x = i * 8.f;
        float shift = (i < 0 ? -1.f : 1.f) * open * (32 - std::abs(x));
        float bottom = std::abs(i) < 3 ? mix(32, -19, open) : 32;
        p.path(ink, 2.2f, {{x + shift, bottom}, {x, -13}, {x * .95f, -21}, {x * .76f, -31}, {x * .42f, -39}, {0, -43}});
        p.path(orange, .56f, {{x + .7f + shift, bottom}, {x + .7f, -13}, {x * .95f + .7f, -21}, {x * .76f, -31}, {x * .42f, -39}});
    }
    for (float y : {-16.f, 24.f, 31.f}) {
        p.line({-34, y}, {34, y}, y == 31 ? 6 : 2.6f, ink);
        p.line({-34, y - 1}, {34, y - 1}, .74f, orange);
        for (int i = -4; i <= 4; ++i) p.dot({i * 8.f, y}, 1.1f, orange);
    }
    p.poly(ink, {{-32, 32}, {32, 32}, {24, 39}, {-24, 39}});
    p.line({-25, 37}, {25, 37}, .8f, vermilion);
    p.oval({0, -42}, 8, 3, ink);
    p.line({-6, -44}, {6, -44}, .8f, orange);
}

inline void scarf(Pen p, float t)
{
    for (int i = 0; i < 2; ++i) {
        P a{0, 0};
        for (int j = 1; j < 66; ++j) {
            float u = j / 65.f;
            P b{-u * (78 - 22 * i), u * (14 * i - 12 + std::sin(10 * u - 5 * t + i) * 10 + std::sin(5 * u - t * 4) * 6)};
            float width = (6 + 3 * std::sin(8 * u - 3 * t)) * ease(1.05f, .86f, u);
            p.poly(i ? wine : red, {a, a + P{0, width}, b + P{0, width}, b});
            p.line(a, b, .8f, i ? red : vermilion);
            a = b;
        }
    }
}

inline void mask(Pen p, float t, float cracks, float lid)
{
    p.poly(ink, {{-22, 5},
                 {-24, -14},
                 {-14, -26},
                 {-2, -30},
                 {13, -26},
                 {20, -17},
                 {22, -5},
                 {38, 8},
                 {43, 21},
                 {28, 14},
                 {8, 12},
                 {-3, 24},
                 {-16, 15}});
    p.poly(cream,
           {{-18, -3}, {-16, -16}, {-7, -25}, {8, -24}, {18, -17}, {20, -4}, {35, 8}, {40, 17}, {26, 10}, {6, 9}, {-3, 21}, {-15, 13}});
    p.poly(foam, {{-18, -3}, {-16, -16}, {-7, -25}, {-11, -12}, {-7, 1}, {-2, 6}, {0, 16}, {-3, 21}, {-15, 13}});
    p.poly(paper, {{-10, -17}, {-6, -24}, {6, -24}, {17, -17}, {19, -5}, {13, -12}, {4, -15}});
    p.poly(orange, {{14, 0}, {36, 11}, {40, 17}, {26, 10}, {7, 9}});
    p.poly(wine, {{12, 5}, {33, 10}, {38, 15}, {25, 10}, {7, 9}});
    p.line({17, -3}, {34, 8}, 1, paper);
    p.oval({20, 3}, 2.6f, 1.1f, ink, .5f);
    for (int i = 0; i < 4; ++i) p.dot({-9 + i * 2.7f, 7.f + i}, 1.05f, deep);
    p.line({-21, -9}, {0, -7}, 4, ink);
    p.line({-21, -10}, {-4, -9}, .8f, orange);
    p.dot({3, -5}, 12, ink);
    p.dot({3, -5}, 10.8f, orange);
    p.dot({3, -5}, 9.5f, ink);
    p.oval({3, -5}, 8.3f, 8.3f * lid, lerp(teal, vermilion, cracks));
    p.oval({4 + std::sin(t) * 2, -5}, 5.6f, 6 * lid, ink);
    if (lid > .3f) {
        p.dot({7, -8}, 1.75f, paper);
        p.dot({4, -10}, .65f, cream);
    }
    for (int i = 0; i < 9; ++i) {
        auto d = dir(i * tau / 9);
        p.dot(P{3, -5} + d * 10.4f, .65f, cream);
        if (cracks > i * .1f) {
            auto q = p.at({3, -5}, 1, i * tau / 9);
            float h = 8 * ease(i * .1f, i * .1f + .17f, cracks);
            q.path(ink, 1.2f, {{11, 0}, {11 + h * .38f, -1}, {11 + h * .52f, 1.6f}, {11 + h, -.5f}});
        }
    }
}

inline void keeper(Pen p, float t, float bow, float cracks = 0, float lid = 1)
{
    p.poly(ink, {{-49, 110}, {-39, 46}, {-25, 26}, {-10, 15}, {9, 23}, {16, 42}, {25, 95}, {4, 86}, {-1, 98}, {-22, 91}});
    p.poly(blue, {{-48, 103}, {-38, 46}, {-24, 29}, {-14, 32}, {-28, 51}});
    p.poly(deep, {{-32, 84}, {-22, 48}, {-2, 32}, {-13, 68}, {-10, 54}});
    p.poly(plum, {{14, 46}, {21, 84}, {13, 73}, {2, 42}});
    auto h = p.at({-4 + 8 * bow, 3 + bow * 5}, 1, bow * .7f - .16f);
    h.poly(ink, {{-36, 34}, {-29, 2}, {-22, -21}, {-8, -32}, {9, -30}, {20, -17}, {10, 22}});
    h.poly(blue, {{-33, 24}, {-25, -11}, {-20, -23}, {-8, -31}, {5, -29}, {-13, -21}, {-22, 7}, {-18, -7}});
    h.poly(deep, {{-25, 19}, {-14, -15}, {-13, 11}, {-12, 1}, {0, 18}});
    mask(h, t, cracks, lid);
    scarf(p.at({-19, 23}), t);
    p.poly(red, {{-28, 16}, {-9, 24}, {12, 19}, {14, 28}, {5, 36}, {-14, 31}, {-29, 23}});
    p.path(vermilion, 1.25f, {{-27, 19}, {-8, 26}, {11, 21}});
    p.poly(wine, {{-20, 25}, {-6, 30}, {11, 26}, {5, 34}});
}

template <class Curve>
void serpent(Pen p, float t, Curve curve, float size)
{
    for (bool outline : {true, false})
        for (int j = 148; j >= 0; --j) {
            float f = j / 148.f;
            P c = curve(f), d = curve(f - .003f) - c;
            float r = size * (1 - .88f * f * f);
            if (outline) {
                p.dot(c, r + 1, ink);
                continue;
            }
            P n = d.perp() * (r / std::max(.001f, d.len()));
            p.dot(c + n * .05f, r * .87f, j % 10 < 3 ? red : deep);
            p.dot(c - n * .53f, r * .3f, j % 10 < 3 ? orange : teal);
        }
    P head = curve(0), d = head - curve(.01f);
    Pen q = p.at(head, size / 6, std::atan2(d.y, d.x));
    q.poly(ink, {{-6, -4}, {-4, -10}, {5, -9}, {16, -3}, {17, 2}, {7, 8}, {-5, 7}});
    q.poly(teal, {{-4, -9}, {5, -8}, {15, -3}, {10, -2}, {2, -4}});
    q.poly(red, {{-2, 5}, {15, 0}, {15, 2}, {6, 6}});
    q.oval({5, -2}, 4, 2, orange, -.4f);
    q.oval({5, -2}, 1, 2.2f, ink);
    q.dot({13, -2}, .8f, ink);
    float x = 20 + 5 * std::sin(18 * t);
    q.path(red, 1, {{15, 1}, {x, 1}, {x + 4, 3}});
    q.line({x, 1}, {x + 4, -1}, 1, red);
}
}  // namespace SongScenes::Astra
