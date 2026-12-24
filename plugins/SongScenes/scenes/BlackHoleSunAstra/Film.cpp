#include "Film.h"

#include "Cast.h"
#include "Harbour.h"

namespace SongScenes::Astra {
void Print::finish(AudioKit::Buffer& out, float time, float flash, float exposure)
{
    for (int y = 0; y < out.h; y++)
        for (int x = 0; x < out.w; x++) {
            int i = std::min(side - 2, x * side / out.w), j = std::min(side - 2, y * side / out.h);
            Color c = (image.at(i, j) + image.at(i + 1, j) + image.at(i, j + 1) + image.at(i + 1, j + 1)) * .25f;
            float corner = sq(i / 128.f - 1) + sq(j / 128.f - 1);
            float tooth = rand01(i + side * j + int(time * 9) * 1777) - .5f;
            c = c * (1.07f - .115f * corner + .11f * tooth) + cream * (.022f * tooth);
            out.at(x, y) = lerp(c, paper, flash) * exposure;
        }
}

namespace {
// Downbeats transcribed from the recording. The short measures leading to
// the guitar break and the accelerating return have their own anchors.
constexpr float bars[] = {
    0.07f,   1.80f,   4.77f,   7.05f,   9.36f,   11.65f,  13.94f,  15.50f,  17.80f,  20.09f,  22.39f,  24.69f,  26.96f,  29.27f,  31.56f,
    33.87f,  36.18f,  38.46f,  40.78f,  43.06f,  45.35f,  47.65f,  49.94f,  52.23f,  54.53f,  56.84f,  59.11f,  61.38f,  63.63f,  65.91f,
    68.14f,  70.39f,  72.68f,  74.97f,  77.24f,  79.52f,  81.82f,  84.11f,  86.36f,  88.65f,  90.97f,  93.22f,  95.53f,  97.85f,  100.14f,
    102.42f, 104.72f, 107.01f, 109.32f, 111.58f, 113.83f, 116.12f, 118.41f, 120.69f, 122.99f, 125.26f, 127.51f, 129.80f, 132.01f, 134.31f,
    136.58f, 138.86f, 141.12f, 143.40f, 145.66f, 147.93f, 150.20f, 152.43f, 154.69f, 156.93f, 159.18f, 161.43f, 163.70f, 165.91f, 168.17f,
    170.37f, 172.85f, 175.08f, 176.73f, 178.93f, 180.58f, 182.8f,  184.43f, 186.64f, 188.28f, 190.47f, 192.10f, 194.32f, 195.96f, 198.19f,
    199.83f, 202.03f, 203.70f, 206.97f, 209.09f, 211.42f, 213.68f, 215.95f, 218.13f, 220.43f, 222.70f, 224.98f, 227.22f, 229.51f, 231.75f,
    234.01f, 236.24f, 238.46f, 240.70f, 242.94f, 245.16f, 247.43f, 249.66f, 251.93f, 254.16f, 256.35f, 258.66f, 260.88f, 263.24f, 265.39f,
    267.61f, 269.83f, 271.98f, 274.18f, 276.36f, 278.59f, 280.82f, 283.03f, 285.24f, 287.42f, 289.58f, 291.82f, 294.01f, 296.22f, 298.44f,
    300.66f, 302.85f, 305.07f, 307.04f, 308.73f, 319.f};

float impulse(float t, std::initializer_list<float> hits, float decay = .19f)
{
    float v = 0;
    for (float h : hits)
        if (t >= h)
            v = std::max(v, sq(sat(1 - (t - h) / decay)));
    return v;
}

void flock(Pen p, float t, int count, float scale, bool bright)
{
    for (int i = 0; i < count; ++i) {
        float u = fract(t * (.12f + .12f * rand01(i + 8)) + rand01(i + 52)), z = rand01(i + 31);
        Pen b = p.at({u * 164 - 18, 21 + z * 79 - u * 32 + 4 * std::sin(i + t * 2)}, (.45f + z) * scale, -.25f);
        float h = std::sin(t * 9 + i) * 4;
        Color c = bright ? cream : ink;
        b.poly(c, {{-7, h}, {-3, h * .75f - 1}, {0, 0}, {3, h * .75f - 1}, {7, h}, {3, h * .75f}, {0, 2}, {-3, h * .75f}});
    }
}

void bloom(Pen p, float t, float wilt, float size)
{
    float sway = .14f * std::sin(t * 2) + wilt * .91f;
    auto stalk = p.at({0, 0}, size, sway);
    stalk.path(ink, 4, {{0, 0}, {0, -24}, {-6, -43}, {0, -69}});
    stalk.path(teal, 2, {{1, 0}, {1, -24}, {-5, -43}, {1, -69}});
    for (int i = 0; i < 2; ++i) {
        auto q = stalk.at({-4.f, i * 21.f - 42}, 1, -.28f + wilt, i == 1);
        q.poly(ink, {{0, 0}, {11, -11}, {22, -10}, {31, -2}, {16, 1}, {5, 4}});
        q.poly(teal, {{3, -1}, {11, -10}, {22, -9}, {30, -3}, {17, -5}});
    }
    auto head = stalk.at({0, -68}, 1, t * .11f);
    for (int i = 0; i < 34; i++) {
        float a = i * 2.4f;
        auto petal = head.at(dir(a) * 12, 1, a + 1.57f + wilt * .6f);
        float l = (16 + rand01(i) * 9) * (1 - .32f * wilt);
        petal.oval({0, -l * .5f}, 3.8f, l * .54f, i < 18 ? vermilion : lerp(gold, orange, wilt));
        petal.line({0, 0}, {0, -l * .74f}, .84f, i < 18 ? red : cream);
    }
    head.dot({0, 0}, 15, ink);
    for (int i = 1; i < 110; ++i) head.dot(dir(i * 2.4f + t * .1f) * (1.3f * std::sqrt(float(i))), .87f, i % 4 ? wine : orange);
}

struct Film {
    Pen p;
    float t, beat, hit;
    float flash = 0, light = 1;

    explicit Film(Print& frame, float seconds) : p{frame}, t(seconds)
    {
        auto b = std::upper_bound(std::begin(bars), std::end(bars), t);
        int i = std::clamp(int(b - bars) - 1, 0, int(std::size(bars)) - 2);
        // The solo cycles through four plus three beats.
        auto first = std::lower_bound(std::begin(bars), std::end(bars), 172.85f) - bars;
        int soloBar = std::clamp(i - int(first), 0, 16);
        beat = 4 * i - soloBar / 2 + (4 - soloBar % 2) * unit(bars[i], bars[i + 1], t);
        hit = sq(1 - fract(beat));
    }
    float cue(float a, float b) const { return ease(a, b, t); }
    void skyAt(float heat, float exposure = 1) const { sky(p.page, t, heat, exposure); }
    void water(float level, float rage = 0) const { sea(p.page, t, level, rage); }
    void closeBird(Pen q, float open, float song, float bow) const
    {
        cage(q, open, false);
        canary(q.at({0, .6f * std::sin(5 * t)}, 1 + .025f * hit), t, song, bow + .1f * std::sin(4 * t));
        cage(q, open, true);
    }
    void harbour(bool end)
    {
        float u = end ? cue(302.02f, 308.73f) : cue(0, 4.77f);
        skyAt(end ? .57f : .12f);
        sun(p.at({(end ? 37.f : 56.f) + 9 * u, 52 - 10 * u}), t, 19 + 3 * u, end ? 0 : .14f * u, .18f);
        coast(p, t, .28f + hit * .3f, 0, u * 9);
        flock(p, t, 9, .72f, false);
        water(96);
        spray(p, t, .08f, .22f);
        if (!end) {
            float x = 25 + u * 9;
            auto q = p.at({x, 70}, .68f + u * .36f, .16f * std::sin(2 * t));
            closeBird(q, 0, hit * .27f, -.2f);
            p.line({0, 119}, {128, 119}, 7, ink);
            for (float j : {5, 115}) p.line({j, 114}, {j, 133}, 7, ink);
        }
        flash += impulse(t, {1.80f, 4.77f, 302.02f, 305.34f, 308.17f, 308.73f}, .48f) * .38f;
    }
    void eye()
    {
        float u = cue(15.5f, 15.77f) * (1 - cue(17.79f, 17.94f) + cue(17.95f, 18.19f));
        float zoom = 1 - .57f * cue(19.2f, 20.36f);
        skyAt(.6f);
        Pen q = p.at({64, 65}, zoom);
        mask(q.at({-18, 30}, 6), t, 0, u);
        if (u > .15f) {
            Pen iris = q.at({12 * std::sin(t * 2.5f), 2}, u);
            sun(iris, t, 30, .84f, .47f + hit * .35f, .48f);
            canary(iris.at({0, 1}, .64f), t, .3f, -.2f);
        }
    }
    void portrait(float bow, float scale, float heat, float cracks = 0)
    {
        skyAt(heat);
        sun(p.at({86, 41}), t, 31, 0, .3f);
        keeper(p.at({47 + 3 * std::sin(t), 53 + 2 * std::sin(t * 2)}, scale), t, bow, cracks, 1 - .94f * bow);
        spray(p, t, .32f, .21f, true);
    }
    void garden()
    {
        float w = cue(36.18f, 38.55f);
        skyAt(.94f);
        sun(p.at({94, 26}), t, 28, w * .97f, .42f + .34f * hit);
        for (int i = 0; i < 6; i++) bloom(p.at({i * 28.f, 135}), t + i, w, .4f + .32f * rand01(i + 5));
        bloom(p.at({45, 137}), t, w, 1.26f);
        for (int i = 0; i < int(w * 45); ++i) {
            P a{81 + 38 * std::sin(4 * t + i * 61), 60 + 32 * std::cos(t * 6 + i * 11)};
            p.dot(a, 1.4f, ink);
            p.oval(a + P{1, -2}, 1.6f, .68f, cream, std::sin(50 * t));
        }
    }
    void cry(bool second)
    {
        float rise = second ? cue(106.71f, 110.71f) : cue(42.75f, 51.35f);
        float note = second ? cue(108.26f, 109.6f) : cue(47.35f, 48.5f);
        float fog = second ? 0 : cue(44.74f, 46.79f) * (1 - note);
        skyAt(.16f + .62f * note, .6f);
        Pen q = p.at({64 - 47 * rise, 67 + 26 * rise}, 1.85f + rise * 2.45f);
        cage(q, 0, false);
        float voice = (.42f + .45f * std::sin(t * 10) + note * .85f) * (1 - cue(second ? 110.1f : 50.9f, second ? 110.71f : 51.35f));
        canary(q, t, sat(voice), .36f - .46f * rise - .39f * note);
        if (note < 1)
            cage(q.at({0, -54 * note}), 0, true);
        for (int i = 0; i < 7; ++i) p.glow({i * 25.f - 15, 70 + 38 * std::sin(t * 2 + i)}, 66, cream * (fog * .6f));
        if (note > .1f) {
            for (int i = 0; i < 8; i++) {
                float u = fract(t * 1.6f + i * .125f);
                P d = dir(-1.32f + i * .27f);
                P a = q.map({19, -14}) + d * (4 + 24 * u);
                p.line(a, a + d * (15 - 12 * u), 2 * (1 - u), cream);
            }
        }
        float close = second ? cue(110.71f, 112.43f) : cue(51.35f, 53.09f);
        if (close > 0)
            p.dot({58, 46}, close * 115, ink);
    }
    void fill(float a, float b, float c)
    {
        p.page.image.fill(ink);
        int n = 1 + (t >= b) + (t >= c);
        for (int i = 0; i < n; ++i) {
            auto q = p.at({22.f + i * 42, 64}, 1);
            q.line({0, -65}, {0, 65}, 31, i == 1 ? red : orange);
            q.line({-9, -65}, {-9, 65}, 1, cream);
            q.dot({0, 0}, 14, ink);
            q.dot({0, 0}, 10, vermilion);
            q.dot({0, 0}, 7, ink);
            q.star({-6, -6}, 5, paper);
        }
        flash = impulse(t, {a, b, c}, .17f) * .38f;
    }
    void first()
    {
        if (t < 4.77f)
            harbour(false);
        else if (t < 15.50f) {
            float u = cue(4.77f, 9.36f), v = cue(9.36f, 15.5f);
            skyAt(.17f + .4f * v);
            coast(p, t, hit, 0, 20 * u);
            water(98);
            auto q = p.at({64 - 33 * v, 69 + 29 * v}, 1.25f + .54f * u + 2.7f * v, .11f * std::sin(t * 1.45f) * (1 - v));
            closeBird(q, 0, .24f + .23f * std::sin(t * 6), -.46f * u + .57f * v);
            spray(p, t, .12f, .29f);
            flash = .28f * impulse(t, {4.77f, 9.36f}, .47f);
        }
        else if (t < 20.36f)
            eye();
        else if (t < 26.67f) {
            float u = cue(20.36f, 22.39f);
            portrait(cue(24.4f, 26.4f), 2.52f - u * 1.27f, .3f);
            for (int i = 0; i < 7; i++) {
                float f = fract(.19f * t + i * .141f);
                mask(p.at({i % 2 ? 116.f : 10.f, f * 175 - 24}, .36f * u, std::sin(t + i) * .44f, i % 2), t, 0, 1);
            }
        }
        else if (t < 33.87f) {
            float u = cue(26.67f, 29.27f), v = cue(29.27f, 33.87f);
            skyAt(.5f + .5f * u);
            sun(p.at({64, 57}), t, 24 + 8 * v, v, .35f + hit * .3f);
            serpent(
                p, t,
                [&](float f) {
                    float angle = 1.46f - (u * 3 + v * 5.4f) + f * 7;
                    return mix(P{u * 120 - 12 - 197 * f, 72 + 17 * std::sin(f * 13 - t * 5)},
                               P{64, 57} + dir(angle) * (38 + 12 * f + 4 * std::sin(t * 3 + f * 10)), cue(28.11f, 30.69f));
                },
                8);
        }
        else if (t < 38.74f)
            garden();
        else if (t < 42.75f) {
            float u = cue(38.74f, 42.75f);
            skyAt(.81f - u * .56f, 1 - .55f * u);
            sun(p.at({65, 42}), t, 21, .98f, .15f);
            flock(p, t, 34, 1.5f, false);
            coast(p, t, 0);
            water(94, 1);
            spray(p, t, .46f, .65f, true);
        }
        else if (t < 53.09f)
            cry(false);
        else
            fill(53.09f, 53.41f, 53.68f);
    }

    void watch()
    {
        float u = cue(83.77f, 88.36f), v = cue(88.36f, 93.22f);
        skyAt(.05f, .52f);
        spray(p, t, .33f, .49f, true);
        Pen q = p.at({59 + 8 * std::sin(t * 2), 69}, .87f + .32f * u, .18f * std::sin(t * 2));
        q.line({0, -54}, {0, -152}, 3, ink);
        for (int j = 0; j < 12; ++j) q.dot({0, -54.f - j * 6}, 1.53f, orange);
        q.dot({0, -48}, 7, orange);
        q.dot({0, -48}, 5, ink);
        q.dot({0, 0}, 46, ink);
        q.dot({0, 0}, 44, vermilion);
        q.dot({0, -1}, 42, gold);
        q.dot({0, 0}, 40, ink);
        q.dot({0, 0}, 37, cream);
        q.dot({0, 0}, 32, deep);
        q.dot({0, 0}, 29, blue);
        for (int j = 0; j < 60; ++j) {
            P d = dir(tau * j / 60);
            q.line(d * (j % 5 ? 34 : 30), d * 37, j % 5 ? .7f : 2.f, ink);
        }
        if (t > 86.06f)
            mask(q.at({-3, 3}, .74f * cue(86.06f, 86.64f)), t, v, 1 - v);
        float a = -1.52f - (t - 83.77f) * (1.2f + 3 * u);
        q.line({0, 0}, dir(a * .14f) * 21, 4, ink);
        q.line({0, 0}, dir(a) * 30, 2, red);
        q.dot({0, 0}, 4, orange);
        q.dot({0, 0}, 2, ink);
        q.star({-31, -28}, 5 + 4 * hit, paper);
        if (t > 88.36f)
            serpent(
                q, t,
                [&](float f) {
                    float d = v * 11 - f * 8;
                    return dir(d) * (42 + 8 * std::sin(d * .5f) - 18 * v + 95 * ease(1, -2, d));
                },
                6);
    }
    void walk()
    {
        float phase = beat * tau * .25f;
        bool close = t < 95.24f;
        float zoom = close ? 1.97f : .78f;
        skyAt(.08f);
        if (!close)
            coast(p, t, .4f, 0, 9 * (t - 93.22f));
        Pen q = p.at({48 + 8 * (t - 93.22f), 104}, zoom);
        for (int i : {-1, 1}) {
            float x = 17 * i * std::cos(phase), h = -10 * std::max(0.f, i * std::sin(phase));
            auto leg = q.at({x, h}, 1, h * .032f);
            leg.path(ink, 10, {{0, -5}, {-x * .32f + 3, -29}, {-x, -52}});
            leg.poly(ink, {{-6, -17}, {6, -18}, {6, -8}, {15, -5}, {17, 0}, {-6, 0}});
            leg.path(teal, 1.7f, {{-4, -16}, {-4, -5}, {-1, -3}, {14, -3}});
            leg.line({5, -15}, {6, -8}, 1.6f, blue);
            leg.line({-6, -15}, {6, -15}, 2, red);
            if (h == 0)
                for (int j = 0; j < 8; ++j) {
                    float f = fract(phase * .32f + rand01(j));
                    leg.dot({(j - 3.5f) * 8 * f, -22 * f * (1 - f)}, .8f, foam);
                }
        }
        keeper(q.at({0, -107 + 2 * std::sin(phase * 2)}), t, .42f + .08f * std::cos(phase));
        water(106, .3f);
        spray(p, t, .61f, .54f, true);
    }
    void second()
    {
        if (t < 83.77f) {
            float u = cue(74.64f, 79.23f), v = cue(79.23f, 83.77f);
            skyAt(0, .63f);
            auto q = p.at({62 + 5 * std::sin(3 * t), 66}, 2.63f - u * .94f, .09f * std::cos(t * 3));
            cage(q, 0, false);
            canary(q.at({.72f * std::sin(t * 46) * (1 - v), .3f * std::sin(t * 23)}), t, .53f * hit, .39f - .74f * v);
            for (int j = 0; j < 15; ++j) {
                float f = fract(t * .74f + j * .0667f);
                q.glow({20 + f * 16, -6 - f * 13 + 2 * std::sin(9 * f + t * 4)}, 3 + 6 * f, foam * (.42f * (1 - f)));
            }
            cage(q, 0, true);
            spray(p, t, .65f, .24f + u * .44f, true);
            water(131 - 31 * u, .1f);
            if (t > 79.23f)
                scarf(p.at({-18 + 374 * v, 60}, 3), t);
        }
        else if (t < 93.22f)
            watch();
        else if (t < 97.55f)
            walk();
        else if (t < 106.71f) {
            float u = cue(97.55f, 102.12f), v = cue(104.43f, 106.71f);
            skyAt(.13f + .84f * v);
            sun(p.at({85 - 21 * u, 47}), t, 22 + 10 * u + 15 * v, v, .23f + v * .78f);
            for (int i = 0; i < 8; i++) bloom(p.at({i * 28.f - 60 * u, 146}), t + i, v, .52f + .22f * std::sin(float(i)));
            float swoop = cue(102.12f, 104.43f);
            if (t < 104.43f) {
                canary(p.at({-11 + 92 * u - 15 * swoop, 72 - 21 * u + 7 * std::sin(3 * t) + 17 * swoop}, .89f + u * .51f + swoop * 1.25f,
                            -.15f - .4f * swoop),
                       t, .34f, -.12f, true);
            }
            else {
                for (int i = 0; i < 34; i++) {
                    float k = fract(rand01(i) + .51f * (t - 104.43f));
                    feather(p.at(P{64, 47} + dir(i * 2.4f + k * .52f) * (16 + 97 * k), .45f + .6f * k, i + 4 * t), 17, red, orange);
                }
            }
            spray(p, t, -.2f, .34f);
            flash = .62f * impulse(t, {97.55f, 102.12f, 104.43f}, .43f);
        }
        else if (t < 112.43f)
            cry(true);
        else
            fill(112.43f, 112.72f, 113.01f);
    }

    // Follow the pickup with the full band entry. Rain runs to a stop,
    // reverses and pulls the reflected roofs up with it.
    void chorus(int verse)
    {
        constexpr float start[] = {54.25f, 113.26f, 131.47f, 217.58f, 235.40f};
        constexpr float crash[] = {55.14f, 114.40f, 132.61f, 218.70f, 236.47f};
        constexpr float answer[] = {56.55f, 115.84f, 134.01f, 219.87f, 237.63f};
        constexpr float reverse[] = {59.11f, 118.41f, 136.58f, 222.70f, 240.42f};
        float u = cue(start[verse], crash[verse]), v = cue(answer[verse], reverse[verse]), w = cue(reverse[verse], reverse[verse] + 3.6f);
        float cold = verse == 1 || verse == 3 ? .88f : 0;
        float height = verse == 3 ? 35 * (1 - w) : 0;
        skyAt(1 - cold);
        sun(p.at({53 + 11 * v, 43 + 6 * v}), t, 14 + u * 12 + v * 9 + 1.6f * hit, u * .985f, .28f + u * .64f + .31f * hit, cold);
        coast(p, t, hit, verse == 4 ? w : 0, 11 * v);
        water(95 - 20 * w - height, w);
        float d = t - reverse[verse];
        spray(p, 1 - std::sqrt(.14f + d * d), .78f, .36f + .61f * w, true);
        if (verse == 2) {
            auto q = p.at({43, 86}, .83f + .17f * v, -.12f);
            cage(q, 1, false);
            cage(q, 1, true);
            float lift = cue(136.58f, 140.72f);
            canary(q.at({67 * lift, -72 * lift}, 1 + lift, -.67f * lift), t, .35f, -.18f, lift > 0);
        }
        if (verse == 3)
            scarf(p.at({132 - 161 * v, 86 - 21 * v}, 1.72f), t);
        if (verse == 4)
            flock(p, t, 27, 1, true);
        flash = .6f * impulse(t, {crash[verse], reverse[verse]}, .39f);
    }
    void prison(bool unlock)
    {
        float a = unlock ? 122.54f : 63.31f, b = unlock ? 124.96f : 65.62f, c = unlock ? 127.22f : 67.86f, d = unlock ? 129.50f : 70.10f;
        float u = cue(a, b), v = cue(c, d), w = cue(d, d + 1.5f);
        skyAt(.96f, .86f);
        sun(p.at({69, 55}), t, 29 + 21 * u + 2 * hit, .98f, .54f + hit * .34f);
        if (t < b) {
            coast(p, t, hit);
            water(103 - 12 * u, .7f);
            spray(p, t, -.7f, .63f, true);
        }
        else {
            float k = unlock ? cue(c, d) : 0;
            Pen q = p.at({64 + 9 * std::sin(t * 2), 68 + 4 * std::sin(t * 4)}, 1.12f + .45f * v + .42f * w, .2f * std::sin(t * 2));
            closeBird(q, k, .35f + hit * .48f, -.45f);
            spray(p, t, -.44f, .56f);
            if (unlock) {
                for (int i = 0; i < 66; ++i) {
                    float f = fract(t * 1.6f + i * .41f);
                    P pt = q.map(P{0, -12} + dir(i * 2.4f) * (42 * f));
                    p.star(pt, k * 3 * (1 - f), paper);
                }
            }
            else {
                water(137 - 41 * v - 25 * w, .53f);
                light = 1 - .76f * cue(71.24f, 74.55f);
            }
        }
        flash = .38f * impulse(t, {a, b, c, d}, .33f);
    }
    void glide(float size, float elevation, float fire)
    {
        float bank = std::sin(t * 2.83f);
        canary(p.at({73 + 13 * std::sin(t * 1.86f), elevation + 13 * bank}, size, .29f * std::cos(t * 2.83f) - .15f), t, .32f + .26f * hit,
               -.12f, true, fire);
    }
    void ascent()
    {
        float u = cue(140.72f, 145.38f), v = cue(145.38f, 165.63f), w = cue(165.63f, 172.03f);
        skyAt(.85f - .79f * v);
        sun(p.at({56 + 19 * std::sin(t * .72f), 35 + 15 * v}), t, 25 + 8 * v + hit * 2, .99f, .8f + .34f * hit, v);
        if (t < 145.38f) {
            coast(p, t, hit, 0, u * 24);
            water(98);
            flock(p, t, 15, .64f, false);
            glide(.77f + u * .38f, 68, .22f);
        }
        else {
            float kick = impulse(t, {145.38f, 152.16f, 158.86f, 165.63f}, .74f);
            for (int i = 0; i < 21; ++i) {
                float z = rand01(i + 13), f = fract((t - 145.38f) * (.12f + .17f * z) + rand01(i) * v);
                Pen q = p.at({(-25 + z * 181) * (1 - f) + f * 64, 138 - 111 * f}, (.39f + z) * (1 - f * .68f), f * (z - .5f) * 5);
                house(q, i + 14, hit);
            }
            if (t < 152.16f) {
                coast(p, t, hit, cue(145.38f, 152.16f));
                water(94 + 35 * cue(145.38f, 152.16f));
            }
            if (t >= 158.86f)
                tower(p.at({19 + 34 * w, 142 - 58 * cue(158.86f, 170.37f)}, 1.7f - w * .82f, .35f - .97f * w), t, hit);
            glide((t < 152.16f ? 1.32f : t < 158.86f ? 2.14f : t < 165.63f ? .72f : 1.55f) + .23f * kick, 64, .5f);
            flash = .33f * kick;
        }
        spray(p, t, -.51f, .47f, true);
    }

    // Rear view for the chase. Foreshorten both wings around the shoulder
    // as they pass through the horizontal, and trail the feet behind.
    void dive(Pen q, float bank, bool front = false)
    {
        auto b = q.at({0, 0}, 1, bank);
        float flap = beat * tau;
        float sweep = std::sin(flap);
        for (int i = -1; i <= 1; ++i) {
            P a{0, 6};
            for (int j = 1; j <= 16; ++j) {
                float f = j / 16.f;
                P end{f * (i * 8 + 5 * std::sin(f * 6 + flap * .5f + i)), 6 + f * (31 - 6 * std::abs(i))};
                b.line(a, end, 2.1f * (1 - f) + .34f, i ? orange : vermilion);
                a = end;
            }
        }
        for (int s : {-1, 1}) {
            auto half = b.at({0, 0}, 1, 0, s < 0);
            auto arm = half.at({1, -1}, 1, .86f * sweep);
            for (int i = 0; i < 8; i++) {
                auto tip = arm.at({13.f - i, 0}, 1, 1.34f + .12f * i + .48f * std::sin(flap - .85f));
                feather(tip, 20 - i * 1.1f, vermilion, i % 2 ? gold : cream);
            }
            arm.oval({9, 0}, 10, 4, orange);
            arm.oval({9, -1}, 9, 2.4f, gold);
            arm.line({2, -2}, {16, -3}, 1.3f, paper);
            feather(half.at({0, 5}, 1, 2.91f), 16, vermilion, gold);
        }
        b.oval({0, 1}, 6, 11, vermilion);
        b.oval({0, -1}, 5, 9, orange);
        for (int i = 0; i < 3; i++) {
            float y = 1 + i * 2.f;
            b.path(i % 2 ? gold : vermilion, .72f, {{-3, y}, {0, y + 1.6f}, {3, y}});
        }
        b.poly(orange, {{-5, -8}, {-6, -15}, {-2, -12}, {-1, -17}, {1, -12}, {4, -14}, {4, -8}});
        b.dot({0, -6}, 6.6f, gold);
        b.oval({0, -9}, 4, 2, cream);
        if (front) {
            b.oval({0, 4}, 4.7f, 6.6f, cream);
            b.dot({0, -5}, 6.25f, gold);
            for (int i : {-1, 1}) {
                b.dot({i * 3.4f, -5}, 1.47f, ink);
                b.dot({i * 3.4f + .41f, -5.39f}, .47f, paper);
            }
            b.poly(red, {{-2, -3}, {0, -4}, {2, -3}, {0, .6f}});
            b.poly(orange, {{-2, -3}, {0, -4}, {2, -3}, {0, -1}});
        }
    }
    void solo()
    {
        float run = t - 172.03f, entry = cue(172.03f, 174.26f), exit = cue(198.19f, 203.70f);
        float soloHit =
            impulse(t, {172.03f, 172.85f, 173.43f, 174.26f, 176.73f, 178.93f, 180.31f, 181.66f, 182.07f, 184.16f, 185.f,   187.18f, 188.58f,
                        189.11f, 191.28f, 192.95f, 194.04f, 196.50f, 198.19f, 198.46f, 200.64f, 201.46f, 202.31f, 202.57f, 203.12f},
                    .33f);
        float roll = .54f * std::sin(run * 1.44f) + tau * (cue(176.73f, 181.66f) - cue(188.58f, 192.95f) + cue(196.5f, 203.7f));
        P center = {64 + 21 * std::sin(run * 1.12f) * (1 - exit), 56 + 14 * std::cos(run * 1.73f) * (1 - exit)};
        float cold = cue(181.66f, 184.16f) - cue(192.95f, 196.5f);
        skyAt(1 - cold, .63f);
        sun(p.at(center), t * 1.46f, 32 - 17 * entry + 9 * soloHit + 24 * exit, .97f, 1.03f + soloHit, cold);
        float travel = run * 2.62f + 8 * exit;
        // Each cross section of the street moves out of the same vanishing point.
        for (int j = 8; j >= 0; --j) {
            float z = j + 1.21f - fract(travel), scale = 3.12f / z;
            int n = j + int(travel);
            float turn = roll + .12f * z + 1.14f * std::sin(.56f * n);
            for (int i = 0; i < 4; i++) {
                float a = turn + i * tau / 4;
                Pen q = p.at(center + dir(a) * (scale * (52 + 9 * std::sin(n * 2.f))), scale, a - 1.57f);
                if (t < 184.16f)
                    house(q, i + n, hit);
                else if (t < 192.95f)
                    mask(q.at({0, -5}, .38f, 0, i % 2), t, 0, .4f + .6f * hit);
                else {
                    q.path(i % 2 ? orange : cream, 1, {{-18, -4}, {0, -10}, {18, -4}});
                    q.path(i % 2 ? red : teal, 3, {{-14, 0}, {0, -5}, {14, 0}});
                    q.star({0, -5}, 4, cream);
                }
            }
        }
        for (int i = 0; i < 106; i++) {
            float z = fract(rand01(i + 19) + run * (.32f + rand01(i)));
            P d = dir(i * 2.4f + roll * .55f);
            P a = center + d * (19 + 84 * z * z);
            p.line(a, a + d * (15 * z * z), z * .95f, lerp(orange, foam, rand01(i)));
        }
        if (t > 181.66f && t < 198.19f) {
            float r = cue(181.66f, 184.16f) - cue(195.13f, 198.19f);
            serpent(
                p, t,
                [&](float f) {
                    float a = run * 2.48f - f * 6.46f;
                    return center + dir(a) * (48 + 38 * f + 11 * std::sin(f * 13 + run * 4) + 93 * (1 - r));
                },
                8.2f);
        }
        P pos = mix(P{64 + 24 * std::sin(run * 1.12f - 1), 77 + 19 * std::cos(run * 1.73f - .72f)}, center, exit);
        dive(p.at(pos, (1.7f - .78f * entry + .17f * soloHit) * (1 - .99f * exit)), roll * .45f);
        flash = .21f * soloHit;
    }
    void sink()
    {
        float plunge = cue(203.70f, 206.32f), bow = cue(206.32f, 208.87f), gone = cue(211.42f, 215.95f);
        skyAt(.02f, .63f);
        for (int i = 0; i < 12; ++i) {
            float x = i * 15.f - 19;
            p.poly(i % 2 ? blue : Color{30, 84, 108}, {{x, -1}, {x + 12, -1}, {x + 22 + 13 * std::sin(t + i), 135}});
        }
        for (int i = 0; i < 12; i++) {
            float f = fract(rand01(i + 18) + t * .092f);
            float k = 1 - ease(i * .046f, .47f + i * .046f, gone);
            mask(p.at({i % 2 ? 109.f + 13 * std::cos(t + i) : 18.f + 14 * std::sin(t + i), 146 - f * 167},
                      k * (.31f + .22f * rand01(i + 3)), .45f * std::sin(i + t), i % 2),
                 t, 0, .4f);
        }
        keeper(p.at({52, 37 + 31 * plunge + 7 * std::sin(2 * t)}, 1.18f + .41f * gone), t, bow);
        water(116 - 62 * cue(208.87f, 211.42f) - 56 * gone, .3f);
        for (int i = 0; i < 55; ++i) {
            float u = fract(t * (.13f + rand01(i) * .19f) + rand01(i + 39));
            P a{rand01(i * 7) * 128 + 5 * std::sin(9 * u + i), 137 - u * 145};
            float r = rand01(i * 13) * 2.1f;
            p.dot(a, r, teal);
            p.dot(a, r * .78f, deep);
            p.dot(a + P{.3f, -.5f} * r, r * .28f, foam);
        }
        flash = .81f * impulse(t, {203.7f}, .7f);
        light = .8f - .42f * gone;
    }

    void emergence()
    {
        float u = cue(226.52f, 228.94f), v = cue(228.94f, 231.20f), w = cue(231.20f, 235.40f);
        skyAt(.33f + v * .63f);
        sun(p.at({64, 52}), t, 28 + 10 * u + 6 * w, .99f, 1 + hit * .3f);
        dive(p.at({64 + 14 * std::sin(t * 2), 97 - 44 * u + 10 * std::sin(t * 3)}, .42f + u * .44f + v * .79f + 1.66f * w),
             .32f * std::sin(t * 3), true);
        water(92 + 40 * v, .7f);
        spray(p, t, -.72f, .55f, true);
        flash = .47f * impulse(t, {226.52f, 228.94f, 231.20f, 233.47f}, .29f);
    }

    void shatter()
    {
        float u = cue(249.12f, 255.55f), v = cue(255.55f, 262.29f), w = cue(262.29f, 265.39f);
        float crack = .07f * u + .22f * cue(255.55f, 255.81f) + .22f * cue(256.64f, 256.91f) + .22f * cue(258.66f, 258.95f) +
                      .27f * cue(260.88f, 261.18f);
        skyAt(.19f + .79f * v);
        sun(p.at({64, 61}), t, 45 + 6 * hit, .99f, .8f);
        if (t < 262.29f) {
            keeper(p.at({55 + u * 5, 65 + 13 * u}, 1.1f + .89f * u + .75f * v), t, .45f * (1 - u), crack);
            spray(p, t, -.32f, .63f);
        }
        else {
            flock(p, t, 52, 1.5f, true);
            for (int i = 0; i < 64; i++) {
                float a = i * 2.4f, z = rand01(i + 48);
                Pen q = p.at(P{64, 62} + dir(a) * (w * (57 + 99 * z)), (1 - w) * (.45f + z), a + w * 8);
                q.poly(i % 3 ? cream : foam, {{-6, -3}, {12, -5}, {4, 7}});
                q.poly(i % 2 ? orange : ink, {{-6, -3}, {4, 5}, {4, 7}});
            }
            canary(p.at({62, 59}, .55f + w * 1.58f, -.42f + .18f * std::sin(4 * t)), t, .56f, -.23f, true, 1);
        }
        flash = .49f * impulse(t, {249.12f, 252.20f, 255.55f, 258.66f, 260.88f}, .31f) + .91f * impulse(t, {262.29f}, .7f);
    }
    void shed()
    {
        float u = cue(268.90f, 275.25f), v = cue(275.25f, 281.64f);
        skyAt(.92f - v * .63f);
        sun(p.at({64, 64}), t, 32 + 7 * u + 3 * hit, .988f, .87f + .42f * hit);
        auto coil = [&](float f) {
            float a = t * 2.12f - 9.8f * f;
            return P{64, 64} + dir(a) * (41 + 15 * f + 4 * std::sin(t * 5 + 12 * f) + 147 * ease(f * .47f, .6f + f * .4f, v));
        };
        serpent(p, t, coil, 6.8f);
        for (int i = 0; i < 68; ++i) {
            float f = i / 68.f;
            feather(p.at(coil(f), v * (.38f + .5f * rand01(i)), i + t * 3), 17, orange, cream);
        }
        dive(p.at({64 + 5 * std::sin(3 * t), 63 + 6 * std::sin(4 * t)}, .89f + v * .53f), .31f * std::sin(t * 3.1f));
        flash = .61f * impulse(t, {268.90f, 275.25f, 279.44f}, .41f);
    }
    void dawn()
    {
        float u = cue(281.64f, 288.23f), v = cue(288.23f, 294.85f), w = cue(294.85f, 302.02f);
        skyAt(.87f - .79f * v);
        Pen flower = p.at({64, 56 + 11 * w}, 1, t * .29f);
        for (int i = 0; i < 42; ++i) {
            auto petal = flower.at(dir(i * 2.4f) * (24 - 5 * w), 1, 1.57f + i * 2.4f);
            float h = (16 + rand01(i) * 23 + 4 * hit) * ease(.008f * i, .58f + .01f * i, u) * (1 - w);
            petal.oval({0, -h * .45f}, 6, h * .57f, i < 21 ? vermilion : orange);
            petal.oval({0, -h * .4f}, 3, h * .5f, i < 21 ? orange : gold);
        }
        sun(flower, t, 31 - 12 * w, 1 - v, .65f - .48f * v);
        for (int i = 0; i < 94; ++i) {
            float a = i * 2.4f + .29f * t;
            float radius = std::sqrt(float(i)) * 2.78f + v * (65 + 58 * rand01(i));
            p.dot(flower.origin + dir(a) * radius, u * (1 - v) * (i % 3 ? .77f : 1.13f), i % 3 ? wine : orange);
        }
        if (t >= 288.23f)
            flock(p, t, 20, 1, false);
        if (t >= 294.85f) {
            for (int i = 0; i < 7; ++i) bloom(p.at({i * 22.f, 176 - 37 * w}), t + i, 0, .58f + .24f * rand01(i));
            canary(p.at({-33 + 202 * w, 82 - 37 * w + 6 * std::sin(t * 4)}, 1.53f - w * .82f, -.27f), t, .5f, -.12f, true, .4f);
        }
        spray(p, t, .17f, .26f);
        flash = .47f * impulse(t, {281.64f, 282.62f, 288.23f, 294.85f, 295.96f}, .47f);
    }
    void ending()
    {
        float u = cue(308.73f, 318.58f);
        skyAt(.41f, .84f);
        coast(p, t, .11f, 0, 2 * u);
        water(96);
        auto q = p.at({52, 62}, 1.31f - .3f * u, .24f * std::sin(1.7f * t) * (1 - u * .77f));
        cage(q, 1, false);
        cage(q, 1, true);
        Pen tip = p.at({70 + 18 * std::sin(2.35f * t), 8 + 91 * unit(308.73f, 317.21f, t)}, 1.25f, std::sin(2 * t) * .7f + .46f);
        feather(tip, 18, orange, gold);
        tip.glow({0, -8}, 17, orange * .53f);
        spray(p, t, .09f, .24f);
        light = 1 - cue(314, 318.57f);
        flash = .51f * impulse(t, {308.73f}, .44f);
    }
    void play()
    {
        if (t < 54.25f)
            first();
        else if (t < 63.31f)
            chorus(0);
        else if (t < 74.64f)
            prison(false);
        else if (t < 113.26f)
            second();
        else if (t < 122.54f)
            chorus(1);
        else if (t < 131.47f)
            prison(true);
        else if (t < 140.72f)
            chorus(2);
        else if (t < 172.03f)
            ascent();
        else if (t < 203.70f)
            solo();
        else if (t < 216.77f)
            sink();
        else if (t < 217.58f)
            fill(216.77f, 217.14f, 217.29f);
        else if (t < 226.52f)
            chorus(3);
        else if (t < 235.40f)
            emergence();
        else if (t < 244.34f)
            chorus(4);
        else if (t < 249.12f) {
            skyAt(.93f);
            sun(p.at({34, 47}), t, 34, .97f, .92f);
            flock(p, t, 24, .82f, true);
            glide(1.4f + cue(246.63f, 249.12f), 64, 1);
        }
        else if (t < 268.90f)
            shatter();
        else if (t < 281.64f)
            shed();
        else if (t < 302.02f)
            dawn();
        else if (t < 308.73f)
            harbour(true);
        else
            ending();
    }
};
}  // namespace

void expose(Print& frame, AudioKit::Buffer& output, float seconds)
{
    Film film(frame, seconds);
    film.play();
    frame.finish(output, seconds, film.flash, film.light);
}
}  // namespace SongScenes::Astra
