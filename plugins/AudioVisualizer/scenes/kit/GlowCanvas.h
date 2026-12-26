#pragma once

// A picture made of light for abstract party scenes: additive float drawing on
// black (1.0 is a fully lit LED), trails, and a cheap bloom. Always 128x128;
// AmbientMusicScene::present_picture() scales it to the panel.

#include <shared/matrix/audio_kit.h>

#include <array>

namespace AudioKit {

class GlowCanvas {
public:
    static constexpr int Size = 128;

private:
    static constexpr int Cells = 32;  // the bloom is blurred at a quarter of the size
    using Row = std::array<RGB, Cells>;
    std::array<Row, Cells> glow_{}, scratch_{};

    static void spread(RGB& out, const RGB& a, const RGB& b, const RGB& c)
    {
        out = {(a.r + 2 * b.r + c.r) * 0.25f, (a.g + 2 * b.g + c.g) * 0.25f, (a.b + 2 * b.b + c.b) * 0.25f};
    }

public:
    std::vector<RGB> px = std::vector<RGB>(static_cast<size_t>(Size * Size));

    void clear() { std::fill(px.begin(), px.end(), RGB{}); }
    // Trails: `keep` is what stays of the light after 1/60 s.
    void fade(float keep, float dt)
    {
        const float k = std::pow(keep, dt * 60.0f), cut = 0.09f * dt;
        for (auto& p : px) p = {std::max(0.0f, p.r * k - cut), std::max(0.0f, p.g * k - cut), std::max(0.0f, p.b * k - cut)};
    }
    void add(int x, int y, const RGB& c)
    {
        if (x < 0 || y < 0 || x >= Size || y >= Size)
            return;
        auto& p = px[static_cast<size_t>(y * Size + x)];
        p.r += c.r;
        p.g += c.g;
        p.b += c.b;
    }
    void rect(int x, int y, int w, int h, const RGB& c)
    {
        for (int j = std::max(0, y); j < std::min(Size, y + h); ++j)
            for (int i = std::max(0, x); i < std::min(Size, x + w); ++i) add(i, j, c);
    }
    // Anti-aliased point.
    void dot(float x, float y, const RGB& c)
    {
        x -= 0.5f;
        y -= 0.5f;
        const float fx = std::floor(x), fy = std::floor(y), u = x - fx, v = y - fy;
        const int X = static_cast<int>(fx), Y = static_cast<int>(fy);
        add(X, Y, c * ((1 - u) * (1 - v)));
        add(X + 1, Y, c * (u * (1 - v)));
        add(X, Y + 1, c * ((1 - u) * v));
        add(X + 1, Y + 1, c * (u * v));
    }
    // Anti-aliased line, `half` is half its width.
    void line(float x0, float y0, float x1, float y1, const RGB& c, float half)
    {
        const float dx = x1 - x0, dy = y1 - y0;
        const bool steep = std::fabs(dy) > std::fabs(dx);
        const float run = steep ? dy : dx, rise = steep ? dx : dy;
        const int n = std::max(1, static_cast<int>(std::ceil(std::fabs(run))));
        const float slope = std::fabs(run) > 1e-4f ? rise / run : 0.0f;
        const float s = std::sqrt(1.0f + slope * slope), reach = std::ceil(half * s + 1.0f);
        for (int i = 0; i <= n; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(n), x = x0 + dx * t, y = y0 + dy * t;
            if (x < -reach || y < -reach || x > Size + reach || y > Size + reach)
                continue;
            const float across = steep ? x : y;
            const int along = static_cast<int>(std::floor(steep ? y : x));
            for (int o = static_cast<int>(std::floor(across - reach)); o <= static_cast<int>(across + reach); ++o) {
                const float a = std::min(1.0f, half + 0.5f - std::fabs(static_cast<float>(o) + 0.5f - across) / s);
                if (a > 0.0f)
                    steep ? add(o, along, c * a) : add(along, o, c * a);
            }
        }
    }

    // Writes the picture with its bloom to a 128x128 buffer. Light beyond full
    // brightness spills into the other colours, so hot cores turn white.
    void develop(Buffer& out, float bloom, float gain = 1.0f)
    {
        for (int cy = 0; cy < Cells; ++cy)
            for (int cx = 0; cx < Cells; ++cx) {
                RGB sum;
                for (int y = cy * 4; y < cy * 4 + 4; ++y)
                    for (int x = cx * 4; x < cx * 4 + 4; ++x) {
                        const auto& p = px[static_cast<size_t>(y * Size + x)];
                        sum = {sum.r + std::min(1.6f, p.r), sum.g + std::min(1.6f, p.g), sum.b + std::min(1.6f, p.b)};
                    }
                glow_[static_cast<size_t>(cy)][static_cast<size_t>(cx)] = sum * (bloom / 16.0f);
            }
        for (int pass = 0; pass < 2; ++pass) {
            for (size_t y = 0; y < Cells; ++y)
                for (size_t x = 0; x < Cells; ++x)
                    spread(scratch_[y][x], glow_[y][x ? x - 1 : 0], glow_[y][x], glow_[y][std::min<size_t>(x + 1, Cells - 1)]);
            for (size_t y = 0; y < Cells; ++y)
                for (size_t x = 0; x < Cells; ++x)
                    spread(glow_[y][x], scratch_[y ? y - 1 : 0][x], scratch_[y][x], scratch_[std::min<size_t>(y + 1, Cells - 1)][x]);
        }
        Row row;
        for (int y = 0; y < Size; ++y) {
            const float v = std::clamp((static_cast<float>(y) - 1.5f) * 0.25f, 0.0f, Cells - 1.01f);
            const auto y0 = static_cast<size_t>(v);
            for (size_t x = 0; x < Cells; ++x)
                row[x] = glow_[y0][x] * (1.0f - v + static_cast<float>(y0)) + glow_[y0 + 1][x] * (v - static_cast<float>(y0));
            for (int x = 0; x < Size; ++x) {
                const float u = std::clamp((static_cast<float>(x) - 1.5f) * 0.25f, 0.0f, Cells - 1.01f);
                const auto x0 = static_cast<size_t>(u);
                const float f = u - static_cast<float>(x0);
                const auto& p = px[static_cast<size_t>(y * Size + x)];
                const float r = (p.r + row[x0].r + (row[x0 + 1].r - row[x0].r) * f) * gain;
                const float g = (p.g + row[x0].g + (row[x0 + 1].g - row[x0].g) * f) * gain;
                const float b = (p.b + row[x0].b + (row[x0 + 1].b - row[x0].b) * f) * gain;
                const float over = (std::max(0.0f, r - 1.0f) + std::max(0.0f, g - 1.0f) + std::max(0.0f, b - 1.0f)) * 0.3f;
                out.at(x, y) = {(r + over) * 255.0f, (g + over) * 255.0f, (b + over) * 255.0f};
            }
        }
    }
};

// Pure colour from a hue in turns (0..1, wraps), full brightness = 1.
inline RGB neon(float turns)
{
    return hsv(turns * 360.0f, 1.0f, 1.0f / 255.0f);
}

}  // namespace AudioKit
