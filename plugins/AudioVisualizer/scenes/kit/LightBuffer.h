#pragma once

// Additive light on black for the abstract party scenes: colours in 0..1 float
// RGB that pile up, leave trails and bleed into a soft bloom. Always 128x128;
// AmbientMusicScene::present_picture() scales it to the panel.

#include <shared/matrix/audio_kit.h>

#include <array>
#include <cstddef>
#include <vector>

namespace AudioKit {

// Fully saturated colour, 0..1 per channel; h counts turns.
inline RGB pure_hue(float h)
{
    h = (h - std::floor(h)) * 6.0f;
    return {std::clamp(std::fabs(h - 3.0f) - 1.0f, 0.0f, 1.0f), std::clamp(2.0f - std::fabs(h - 2.0f), 0.0f, 1.0f),
            std::clamp(2.0f - std::fabs(h - 4.0f), 0.0f, 1.0f)};
}

class LightBuffer {
public:
    static constexpr int Size = 128;

private:
    static constexpr int Cells = Size / 4;  // bloom resolution
    static constexpr size_t Row = Size * 3, CellRow = Cells * 3;
    std::vector<float> light_ = std::vector<float>(Row * Size);
    std::array<float, CellRow * Cells> glow_{}, blur_{};

    static void soften(const float* before, const float* here, const float* after, float* out)
    {
        for (size_t i = 0; i < CellRow; ++i) out[i] = (before[i] + 2.0f * here[i] + after[i]) * 0.25f;
    }

    void bloom()
    {
        for (size_t cy = 0; cy < Cells; ++cy) {
            float* cell = &glow_[cy * CellRow];
            std::fill(cell, cell + CellRow, 0.0f);
            for (size_t y = cy * 4; y < cy * 4 + 4; ++y) {
                const float* p = &light_[y * Row];
                for (size_t cx = 0; cx < Cells; ++cx, p += 12)
                    for (size_t c = 0; c < 3; ++c)
                        cell[cx * 3 + c] +=
                            (std::min(1.6f, p[c]) + std::min(1.6f, p[c + 3]) + std::min(1.6f, p[c + 6]) + std::min(1.6f, p[c + 9])) *
                            (1.0f / 16.0f);
            }
        }
        for (int pass = 0; pass < 2; ++pass) {
            for (size_t y = 0; y < Cells; ++y) {
                const float* in = &glow_[y * CellRow];
                float* out = &blur_[y * CellRow];
                for (size_t c = 0; c < 3; ++c) {
                    out[c] = (3.0f * in[c] + in[c + 3]) * 0.25f;
                    const size_t last = CellRow - 3 + c;
                    out[last] = (3.0f * in[last] + in[last - 3]) * 0.25f;
                }
                for (size_t i = 3; i < CellRow - 3; ++i) out[i] = (in[i - 3] + 2.0f * in[i] + in[i + 3]) * 0.25f;
            }
            for (size_t y = 0; y < Cells; ++y)
                soften(&blur_[(y > 0 ? y - 1 : y) * CellRow], &blur_[y * CellRow], &blur_[(y + 1 < Cells ? y + 1 : y) * CellRow],
                       &glow_[y * CellRow]);
        }
    }

public:
    // Trails: keep is what is left of the light after 1/60 s.
    // Returns the factor that new light needs to look equally bright at any frame rate.
    float fade(float keep, float dt)
    {
        const float k = std::pow(keep, dt * 60.0f);
        for (float& v : light_) v = std::max(0.0f, v * k - 0.0015f);
        return (1.0f - k) / (1.0f - keep);
    }

    void add(int x, int y, const RGB& c)
    {
        if (x < 0 || y < 0 || x >= Size || y >= Size)
            return;
        float* p = &light_[static_cast<size_t>(y) * Row + static_cast<size_t>(x) * 3];
        p[0] += c.r;
        p[1] += c.g;
        p[2] += c.b;
    }

    // Point of light, spread over the four pixels it touches.
    void dot(float x, float y, const RGB& c)
    {
        x -= 0.5f;
        y -= 0.5f;
        if (!(x >= 0.0f && y >= 0.0f && x < Size - 1 && y < Size - 1))
            return;
        const int x0 = static_cast<int>(x), y0 = static_cast<int>(y);
        const float fx = x - static_cast<float>(x0), fy = y - static_cast<float>(y0);
        const float a = (1.0f - fx) * (1.0f - fy), b = fx * (1.0f - fy), d = (1.0f - fx) * fy, e = fx * fy;
        float* p = &light_[static_cast<size_t>(y0) * Row + static_cast<size_t>(x0) * 3];
        float* q = p + Row;
        p[0] += c.r * a;
        p[1] += c.g * a;
        p[2] += c.b * a;
        p[3] += c.r * b;
        p[4] += c.g * b;
        p[5] += c.b * b;
        q[0] += c.r * d;
        q[1] += c.g * d;
        q[2] += c.b * d;
        q[3] += c.r * e;
        q[4] += c.g * e;
        q[5] += c.b * e;
    }

    // Beam from (x0, y0): a core of the given half width inside a faint, wide haze.
    // shade(t) dims it along its length, t = 0..1.
    template <typename Shade>
    void beam(float x0, float y0, float x1, float y1, float half_width, float haze, const RGB& c, Shade&& shade)
    {
        constexpr float HazeWidth = 2.6f;
        const float dx = x1 - x0, dy = y1 - y0;
        const bool steep = std::fabs(dy) > std::fabs(dx);
        const float major = steep ? dy : dx, minor = steep ? dx : dy, from = steep ? y0 : x0, side = steep ? x0 : y0;
        const int steps = std::max(1, static_cast<int>(std::ceil(std::fabs(major))));
        const float slope = major != 0.0f ? minor / major : 0.0f;
        const float stretch = std::sqrt(1.0f + slope * slope), across = 1.0f / stretch;
        const float reach = std::ceil(HazeWidth * stretch + 1.0f), inv = 1.0f / static_cast<float>(steps);
        for (int i = 0; i <= steps; ++i) {
            const float t = static_cast<float>(i) * inv;
            const float m = from + major * t, s = side + minor * t;
            if (m < 0.0f || m >= Size || s < -reach || s > Size + reach)
                continue;
            const float level = shade(t);
            const int along = static_cast<int>(m);
            const int last = std::min(Size - 1, static_cast<int>(std::floor(s + reach)));
            for (int o = std::max(0, static_cast<int>(std::floor(s - reach))); o <= last; ++o) {
                const float d = std::fabs(static_cast<float>(o) + 0.5f - s) * across;
                const float a = std::clamp(half_width + 0.5f - d, 0.0f, 1.0f) + haze * std::clamp(HazeWidth + 0.5f - d, 0.0f, 1.0f);
                if (a > 0.0f)
                    add(steep ? o : along, steep ? along : o, c * (a * level));
            }
        }
    }

    // Writes light plus bloom to a 128x128 buffer. Overdriven colours burn towards white.
    void show(Buffer& out, float bloom_amount)
    {
        bloom();
        std::array<float, CellRow + 3> line{};
        for (size_t y = 0; y < Size; ++y) {
            const float v = std::clamp((static_cast<float>(y) - 1.5f) * 0.25f, 0.0f, static_cast<float>(Cells) - 1.01f);
            const auto cy = static_cast<size_t>(v);
            const float fy = v - static_cast<float>(cy);
            const float* top = &glow_[cy * CellRow];
            const float* bottom = top + CellRow;
            for (size_t i = 0; i < CellRow; ++i) line[i] = (top[i] + (bottom[i] - top[i]) * fy) * bloom_amount;
            for (size_t c = 0; c < 3; ++c) line[CellRow + c] = line[CellRow - 3 + c];
            const float* p = &light_[y * Row];
            RGB* to = &out.px[y * Size];
            for (size_t x = 0; x < Size; ++x, p += 3) {
                const float u = std::max(0.0f, (static_cast<float>(x) - 1.5f) * 0.25f);
                const auto cx = static_cast<size_t>(u);
                const float fx = u - static_cast<float>(cx);
                const float* g = &line[cx * 3];
                const float r = p[0] + g[0] + (g[3] - g[0]) * fx;
                const float gr = p[1] + g[1] + (g[4] - g[1]) * fx;
                const float b = p[2] + g[2] + (g[5] - g[2]) * fx;
                const float over = (std::max(0.0f, r - 1.0f) + std::max(0.0f, gr - 1.0f) + std::max(0.0f, b - 1.0f)) * 0.3f;
                to[x] = {(r + over) * 255.0f, (gr + over) * 255.0f, (b + over) * 255.0f};
            }
        }
    }
};

}  // namespace AudioKit
