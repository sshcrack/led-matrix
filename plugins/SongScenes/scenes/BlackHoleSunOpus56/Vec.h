#pragma once

// Small vector, noise and easing helpers of the film's renderer.

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace SongScenes::Suburb {

inline constexpr float Pi = 3.14159265f;
inline constexpr float Tau = 6.2831853f;

struct V3 {
    float x = 0.0f, y = 0.0f, z = 0.0f;
};
inline V3 operator+(V3 a, V3 b)
{
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}
inline V3 operator-(V3 a, V3 b)
{
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}
inline V3 operator*(V3 a, V3 b)
{
    return {a.x * b.x, a.y * b.y, a.z * b.z};
}
inline V3 operator*(V3 a, float s)
{
    return {a.x * s, a.y * s, a.z * s};
}
inline V3 operator-(V3 a)
{
    return {-a.x, -a.y, -a.z};
}
inline V3& operator+=(V3& a, V3 b)
{
    a = a + b;
    return a;
}
inline float dot(V3 a, V3 b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
inline V3 cross(V3 a, V3 b)
{
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline float len(V3 a)
{
    return std::sqrt(dot(a, a));
}
inline V3 norm(V3 a)
{
    const float l = len(a);
    return l > 1e-8f ? a * (1.0f / l) : V3{0.0f, 1.0f, 0.0f};
}
inline float sat(float x)
{
    return std::clamp(x, 0.0f, 1.0f);
}
inline float mixf(float a, float b, float k)
{
    return a + (b - a) * k;
}
inline V3 mix(V3 a, V3 b, float k)
{
    return a + (b - a) * k;
}
/// Smoothstep between a and b (works for a > b too).
inline float ss(float a, float b, float x)
{
    const float k = sat((x - a) / (b - a));
    return k * k * (3.0f - 2.0f * k);
}
/// 0 before `at`, eases to 1 over `d` seconds with a small overshoot: a landing.
inline float pop(float t, float at, float d = 0.35f)
{
    const float x = sat((t - at) / d) - 1.0f;
    return t <= at ? 0.0f : 1.0f + 2.70158f * x * x * x + 1.70158f * x * x;
}
/// Decaying flash that starts at `at`.
inline float hit(float t, float at, float d = 0.3f)
{
    return t < at ? 0.0f : std::exp(-(t - at) / d);
}
/// Eased 0..1 progress from t0 to t1.
inline float ramp(float t, float t0, float t1)
{
    return ss(t0, t1, t);
}
inline float fract(float x)
{
    return x - std::floor(x);
}

/// Rotation as three rows (world to local: rows are the local axes).
struct M3 {
    V3 x{1.0f, 0.0f, 0.0f}, y{0.0f, 1.0f, 0.0f}, z{0.0f, 0.0f, 1.0f};
    [[nodiscard]] V3 to_local(V3 p) const { return {dot(x, p), dot(y, p), dot(z, p)}; }
    [[nodiscard]] V3 to_world(V3 p) const { return x * p.x + y * p.y + z * p.z; }
};
/// Yaw (about y), then pitch (about the local x), then roll (about the local z).
inline M3 euler(float yaw, float pitch = 0.0f, float roll = 0.0f)
{
    const float cy = std::cos(yaw), sy = std::sin(yaw), cp = std::cos(pitch), sp = std::sin(pitch);
    const V3 right{cy, 0.0f, -sy};
    const V3 fwd{sy * cp, -sp, cy * cp};
    const V3 up = cross(fwd, right);
    const float cr = std::cos(roll), sr = std::sin(roll);
    return {right * cr + up * sr, up * cr - right * sr, fwd};
}

inline float hash1(std::uint32_t n)
{
    n = (n ^ 61u) ^ (n >> 16u);
    n *= 9u;
    n ^= n >> 4u;
    n *= 0x27d4eb2du;
    n ^= n >> 15u;
    return static_cast<float>(n & 0xffffffu) / 16777216.0f;
}
inline float hashi(int a, int b = 0, int c = 0)
{
    return hash1(static_cast<std::uint32_t>(a) * 73856093u ^ static_cast<std::uint32_t>(b) * 19349663u ^
                 static_cast<std::uint32_t>(c) * 83492791u);
}
inline float vnoise(V3 p)
{
    const float fx = std::floor(p.x), fy = std::floor(p.y), fz = std::floor(p.z);
    const int ix = static_cast<int>(fx), iy = static_cast<int>(fy), iz = static_cast<int>(fz);
    float u = p.x - fx, v = p.y - fy, w = p.z - fz;
    u = u * u * (3.0f - 2.0f * u);
    v = v * v * (3.0f - 2.0f * v);
    w = w * w * (3.0f - 2.0f * w);
    const auto plane = [&](int z) {
        return mixf(mixf(hashi(ix, iy, z), hashi(ix + 1, iy, z), u), mixf(hashi(ix, iy + 1, z), hashi(ix + 1, iy + 1, z), u), v);
    };
    return mixf(plane(iz), plane(iz + 1), w);
}
inline float fbm(V3 p, int octaves = 4)
{
    float a = 0.5f, s = 0.0f, n = 0.0f;
    for (int i = 0; i < octaves; ++i) {
        s += a * vnoise(p);
        n += a;
        p = p * 2.03f + V3{17.1f, 9.2f, 5.7f};
        a *= 0.5f;
    }
    return s / n;
}
/// Saturated color wheel, h in turns.
inline V3 hue(float h, float s = 0.85f, float v = 1.0f)
{
    const auto c = [&](float o) {
        const float k = std::fabs(fract(h + o) * 6.0f - 3.0f) - 1.0f;
        return v * mixf(1.0f, sat(k), s);
    };
    return {c(0.0f), c(2.0f / 3.0f), c(1.0f / 3.0f)};
}
/// sRGB byte color to linear light.
inline V3 rgb(int hex)
{
    const auto c = [](int v) { return std::pow(static_cast<float>(v) / 255.0f, 2.2f); };
    return {c((hex >> 16) & 255), c((hex >> 8) & 255), c(hex & 255)};
}

}  // namespace SongScenes::Suburb
