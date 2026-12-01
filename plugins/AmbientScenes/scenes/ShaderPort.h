#pragma once
// Helpers for native (CPU) versions of the Shadertoy scenery shaders. The
// shaders are written per pixel; on the Pi 3B that is too slow, so the ports
// cache everything static per pixel at initialize() and keep only cheap work
// per frame. These helpers cover what all ports need: a small vector type,
// table versions of exp/sin, the shaders' `1 - exp(-c·k)` tone map, and the
// shaders' coordinate conventions.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include "led-matrix.h"

namespace AmbientScenes::ShaderPort {

constexpr float Pi = 3.14159265358979323846f;
constexpr float Tau = 2.0f * Pi;

struct V3 {
    float r = 0, g = 0, b = 0;
    constexpr V3() = default;
    constexpr V3(float x, float y, float z) : r(x), g(y), b(z) {}
    constexpr V3 operator+(const V3& o) const { return {r + o.r, g + o.g, b + o.b}; }
    constexpr V3 operator-(const V3& o) const { return {r - o.r, g - o.g, b - o.b}; }
    constexpr V3 operator*(float s) const { return {r * s, g * s, b * s}; }
    constexpr V3 operator*(const V3& o) const { return {r * o.r, g * o.g, b * o.b}; }
    V3& operator+=(const V3& o)
    {
        r += o.r;
        g += o.g;
        b += o.b;
        return *this;
    }
    V3& operator*=(float s)
    {
        r *= s;
        g *= s;
        b *= s;
        return *this;
    }
};

inline V3 mix(const V3& a, const V3& b, float t)
{
    return a + (b - a) * t;
}
inline float mixf(float a, float b, float t)
{
    return a + (b - a) * t;
}
inline float clamp01(float x)
{
    return std::clamp(x, 0.0f, 1.0f);
}
inline float smoothstep(float a, float b, float x)
{
    const float t = clamp01((x - a) / (b - a));
    return t * t * (3.0f - 2.0f * t);
}
inline float fract(float x)
{
    return x - std::floor(x);
}

// Stable 0..1 hash of integers (cheap stand-in for the shaders' sin hashes).
inline float hash(uint32_t x)
{
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return static_cast<float>(x & 0xFFFFFFU) / static_cast<float>(0xFFFFFF);
}
inline float hash3(int x, int y, int z)
{
    return hash(static_cast<uint32_t>(x) * 73856093u ^ static_cast<uint32_t>(y) * 19349663u ^ static_cast<uint32_t>(z) * 83492791u);
}

// Value noise in 3D with smooth interpolation (as in the shaders).
inline float noise3(float x, float y, float z)
{
    const float fx0 = std::floor(x), fy0 = std::floor(y), fz0 = std::floor(z);
    const int ix = static_cast<int>(fx0), iy = static_cast<int>(fy0), iz = static_cast<int>(fz0);
    float fx = x - fx0, fy = y - fy0, fz = z - fz0;
    fx = fx * fx * (3 - 2 * fx);
    fy = fy * fy * (3 - 2 * fy);
    fz = fz * fz * (3 - 2 * fz);
    const auto h = [&](int a, int b, int c) { return hash3(ix + a, iy + b, iz + c); };
    const float x00 = mixf(h(0, 0, 0), h(1, 0, 0), fx), x10 = mixf(h(0, 1, 0), h(1, 1, 0), fx);
    const float x01 = mixf(h(0, 0, 1), h(1, 0, 1), fx), x11 = mixf(h(0, 1, 1), h(1, 1, 1), fx);
    return mixf(mixf(x00, x10, fy), mixf(x01, x11, fy), fz);
}
inline float cloud3(float x, float y, float z)
{
    return 0.55f * noise3(x, y, z) + 0.28f * noise3(x * 2.03f, y * 2.03f, z * 2.03f) + 0.17f * noise3(x * 4.07f, y * 4.07f, z * 4.07f);
}
inline float noise1(float x)
{
    const float i = std::floor(x);
    float f = x - i;
    f = f * f * (3 - 2 * f);
    const int n = static_cast<int>(i);
    return mixf(hash(static_cast<uint32_t>(n) * 2654435761u), hash(static_cast<uint32_t>(n + 1) * 2654435761u), f);
}

// exp(-x) for x >= 0 by table (0 beyond the table's end).
class ExpNeg {
    static constexpr int N = 2048;
    static constexpr float Max = 16.0f;
    std::array<float, N + 2> t_{};

public:
    ExpNeg()
    {
        for (int i = 0; i < N + 2; ++i) t_[static_cast<size_t>(i)] = std::exp(-Max * static_cast<float>(i) / N);
    }
    [[nodiscard]] float operator()(float x) const
    {
        if (x <= 0.0f)
            return 1.0f;
        const float f = x * (N / Max);
        if (f >= N)
            return 0.0f;
        const int i = static_cast<int>(f);
        const float u = f - static_cast<float>(i);
        return t_[static_cast<size_t>(i)] + (t_[static_cast<size_t>(i) + 1] - t_[static_cast<size_t>(i)]) * u;
    }
};

// sin(x) by table, any x.
class Sin {
    static constexpr int N = 1024;
    std::array<float, N + 1> t_{};

public:
    Sin()
    {
        for (int i = 0; i <= N; ++i) t_[static_cast<size_t>(i)] = std::sin(Tau * static_cast<float>(i) / N);
    }
    [[nodiscard]] float operator()(float x) const
    {
        float f = x * (N / Tau);
        f -= N * std::floor(f * (1.0f / N));
        const int i = std::min(N - 1, static_cast<int>(f));
        const float u = f - static_cast<float>(i);
        return t_[static_cast<size_t>(i)] + (t_[static_cast<size_t>(i) + 1] - t_[static_cast<size_t>(i)]) * u;
    }
    [[nodiscard]] float cos(float x) const { return (*this)(x + 0.25f * Tau); }
};

// The shaders end with `1 - exp(-color * gain)`; this maps linear colour to
// RGB888 the same way and blits a float buffer to the canvas.
class Output {
    static constexpr int N = 1024;
    static constexpr float Max = 4.0f;  // linear input range covered by the table
    std::array<uint8_t, N + 1> t_{};
    std::vector<uint8_t> rgb_;

public:
    explicit Output(float gain)
    {
        for (int i = 0; i <= N; ++i)
            t_[static_cast<size_t>(i)] =
                static_cast<uint8_t>(std::lround(255.0f * (1.0f - std::exp(-gain * Max * static_cast<float>(i) / N))));
    }
    [[nodiscard]] uint8_t map(float c) const
    {
        const int i = std::clamp(static_cast<int>(c * (N / Max) + 0.5f), 0, N);
        return t_[static_cast<size_t>(i)];
    }
    void blit(const std::vector<V3>& px, int w, int h, rgb_matrix::FrameCanvas* canvas)
    {
        rgb_.resize(px.size() * 3);
        for (size_t i = 0; i < px.size(); ++i) {
            rgb_[i * 3] = map(px[i].r);
            rgb_[i * 3 + 1] = map(px[i].g);
            rgb_[i * 3 + 2] = map(px[i].b);
        }
        canvas->SetRGB(0, 0, w, h, rgb_.data());
    }
};

// A layer composited over whatever is below it, folded into one affine step
// per pixel: out = below * keep + add + light * light_weight. Static parts of
// a shader (mountains, rocks, sand) that are drawn over moving content become
// one of these, so the per-frame cost is a few multiplies.
struct Overlay {
    std::vector<float> keep;
    std::vector<V3> add;
    std::vector<float> light_weight;  // coefficient on a per-column light colour (optional)

    void reset(size_t n, bool with_light = false)
    {
        keep.assign(n, 1.0f);
        add.assign(n, V3{});
        light_weight.assign(with_light ? n : 0, 0.0f);
    }
    // Paint colour (constant + light·k) with coverage m over pixel i.
    void paint(size_t i, float m, const V3& color, float light_k = 0.0f)
    {
        if (m <= 0.0f)
            return;
        keep[i] *= 1.0f - m;
        add[i] = add[i] * (1.0f - m) + color * m;
        if (!light_weight.empty())
            light_weight[i] = light_weight[i] * (1.0f - m) + light_k * m;
    }
    // Multiply what is below (a shadow) without covering it.
    void darken(size_t i, float f)
    {
        keep[i] *= f;
        add[i] *= f;
        if (!light_weight.empty())
            light_weight[i] *= f;
    }
    [[nodiscard]] V3 apply(size_t i, const V3& below) const { return below * keep[i] + add[i]; }
    [[nodiscard]] V3 apply(size_t i, const V3& below, const V3& light) const { return below * keep[i] + add[i] + light * light_weight[i]; }
};

}  // namespace AmbientScenes::ShaderPort
