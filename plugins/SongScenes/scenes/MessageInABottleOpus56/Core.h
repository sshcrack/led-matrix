#pragma once

// Maths for the "Message in a Bottle" film: vectors, easing, noise, colour.
// No dependencies on the matrix libraries, so the film also runs standalone.

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace SongScenes::Miab56 {

constexpr float Pi = 3.14159265f;
constexpr float Tau = 6.2831853f;

struct V3 {
    float x = 0.0f, y = 0.0f, z = 0.0f;
    constexpr V3 operator+(const V3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    constexpr V3 operator-(const V3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    constexpr V3 operator*(const V3& o) const { return {x * o.x, y * o.y, z * o.z}; }
    constexpr V3 operator*(float s) const { return {x * s, y * s, z * s}; }
    constexpr V3 operator/(float s) const { return *this * (1.0f / s); }
    constexpr V3 operator-() const { return {-x, -y, -z}; }
    constexpr V3& operator+=(const V3& o)
    {
        x += o.x;
        y += o.y;
        z += o.z;
        return *this;
    }
    constexpr V3& operator*=(float s)
    {
        x *= s;
        y *= s;
        z *= s;
        return *this;
    }
};

constexpr float dot(const V3& a, const V3& b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
constexpr V3 cross(const V3& a, const V3& b)
{
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline float length(const V3& a)
{
    return std::sqrt(dot(a, a));
}
inline float len2(float x, float y)
{
    return std::sqrt(x * x + y * y);
}
inline V3 norm(const V3& a)
{
    return a * (1.0f / std::sqrt(std::max(1e-12f, dot(a, a))));
}
constexpr float mix(float a, float b, float t)
{
    return a + (b - a) * t;
}
constexpr V3 mix(const V3& a, const V3& b, float t)
{
    return a + (b - a) * t;
}
constexpr float clamp01(float x)
{
    return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x);
}
constexpr float smooth(float x)
{
    x = clamp01(x);
    return x * x * (3.0f - 2.0f * x);
}
constexpr float smoothstep(float a, float b, float x)
{
    return smooth((x - a) / (b - a));
}
constexpr float rad(float deg)
{
    return deg * (Pi / 180.0f);
}
constexpr float pow2(float x)
{
    return x * x;
}
constexpr float pow4(float x)
{
    return x * x * x * x;
}

/// Sine to about 0.1 %, cheap enough for wave sums.
inline float fsin(float x)
{
    x *= 1.0f / Tau;
    x -= static_cast<float>(static_cast<int>(x));
    if (x > 0.5f)
        x -= 1.0f;
    else if (x < -0.5f)
        x += 1.0f;
    const float y = x * (8.0f - 16.0f * std::fabs(x));
    return y * (0.775f + 0.225f * std::fabs(y));
}
inline float fcos(float x)
{
    return fsin(x + Pi * 0.5f);
}

// ---- colour: authored in sRGB, computed in linear light --------------------------

inline float to_linear(float c)
{
    return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
}
inline V3 rgb(std::uint32_t hex)
{
    return {to_linear(static_cast<float>((hex >> 16) & 255u) / 255.0f), to_linear(static_cast<float>((hex >> 8) & 255u) / 255.0f),
            to_linear(static_cast<float>(hex & 255u) / 255.0f)};
}
constexpr float luma(const V3& c)
{
    return c.x * 0.2126f + c.y * 0.7152f + c.z * 0.0722f;
}

// ---- easing ------------------------------------------------------------------------

inline float ease_in(float x)
{
    x = clamp01(x);
    return x * x;
}
inline float ease_out(float x)
{
    x = 1.0f - clamp01(x);
    return 1.0f - x * x * x;
}
inline float ease_io(float x)
{
    x = clamp01(x);
    return x < 0.5f ? 4 * x * x * x : 1.0f - 4 * (1 - x) * (1 - x) * (1 - x);
}
inline float ease_back(float x)
{
    x = clamp01(x);
    const float k = x - 1.0f;
    return 1.0f + 2.70158f * k * k * k + 1.70158f * k * k;
}
/// 0..1 progress of [start, start + length] at t.
constexpr float prog(float t, float start, float length)
{
    return clamp01((t - start) / length);
}
/// Decaying pulse: 0 before `start`, 1 at it, falling with time constant `tau`.
inline float pulse(float t, float start, float tau)
{
    return t < start ? 0.0f : std::exp(-(t - start) / tau);
}

// ---- hashes and noise --------------------------------------------------------------

constexpr std::uint32_t hash_u(std::uint32_t v)
{
    v ^= v >> 16;
    v *= 0x7feb352du;
    v ^= v >> 15;
    v *= 0x846ca68bu;
    v ^= v >> 16;
    return v;
}
constexpr float hash1(std::uint32_t v)
{
    return static_cast<float>(hash_u(v) & 0xffffffu) / 16777216.0f;
}
constexpr std::uint32_t cell_id(int x, int y, std::uint32_t seed = 0)
{
    return hash_u(static_cast<std::uint32_t>(x) * 73856093u ^ static_cast<std::uint32_t>(y) * 19349663u ^ (seed * 83492791u + 0x9e37u));
}
constexpr float hash2(int x, int y, std::uint32_t seed = 0)
{
    return static_cast<float>(cell_id(x, y, seed) & 0xffffffu) / 16777216.0f;
}
constexpr int ifloor(float x)
{
    const int i = static_cast<int>(x);
    return x < static_cast<float>(i) ? i - 1 : i;
}
/// Value noise 0..1.
inline float noise2(float x, float y, std::uint32_t seed = 0)
{
    const int ix = ifloor(x), iy = ifloor(y);
    float fx = x - static_cast<float>(ix), fy = y - static_cast<float>(iy);
    fx = fx * fx * (3 - 2 * fx);
    fy = fy * fy * (3 - 2 * fy);
    const float a = hash2(ix, iy, seed), b = hash2(ix + 1, iy, seed), c = hash2(ix, iy + 1, seed), d = hash2(ix + 1, iy + 1, seed);
    return mix(mix(a, b, fx), mix(c, d, fx), fy);
}
inline float fbm2(float x, float y, int octaves, std::uint32_t seed = 0)
{
    float sum = 0.0f, amp = 0.5f, total = 0.0f;
    for (int i = 0; i < octaves; ++i) {
        sum += noise2(x, y, seed + static_cast<std::uint32_t>(i) * 17u) * amp;
        total += amp;
        amp *= 0.5f;
        const float nx = x * 1.6f + y * 1.2f, ny = y * 1.6f - x * 1.2f;
        x = nx;
        y = ny;
    }
    return sum / total;
}

// ---- rotation ------------------------------------------------------------------------

/// Orthonormal frame: columns are the local x, y, z axes in world space.
struct M3 {
    V3 x{1, 0, 0}, y{0, 1, 0}, z{0, 0, 1};
    constexpr V3 to_world(const V3& p) const { return x * p.x + y * p.y + z * p.z; }
    constexpr V3 to_local(const V3& p) const { return {dot(p, x), dot(p, y), dot(p, z)}; }
    constexpr M3 operator*(const M3& o) const { return {to_world(o.x), to_world(o.y), to_world(o.z)}; }
};
inline M3 rot_x(float a)
{
    const float c = std::cos(a), s = std::sin(a);
    return {{1, 0, 0}, {0, c, s}, {0, -s, c}};
}
inline M3 rot_y(float a)
{
    const float c = std::cos(a), s = std::sin(a);
    return {{c, 0, -s}, {0, 1, 0}, {s, 0, c}};
}
inline M3 rot_z(float a)
{
    const float c = std::cos(a), s = std::sin(a);
    return {{c, s, 0}, {-s, c, 0}, {0, 0, 1}};
}

// ---- distance fields -------------------------------------------------------------------

inline float smin(float a, float b, float k)
{
    const float h = std::max(k - std::fabs(a - b), 0.0f) / k;
    return std::min(a, b) - h * h * k * 0.25f;
}
/// Capsule whose radius runs from ra at a to rb at b.
inline float sd_bone(const V3& p, const V3& a, const V3& b, float ra, float rb)
{
    const V3 pa = p - a, ba = b - a;
    const float h = clamp01(dot(pa, ba) / std::max(1e-6f, dot(ba, ba)));
    return length(pa - ba * h) - mix(ra, rb, h);
}
inline float sd_box(const V3& p, const V3& half, float round = 0.0f)
{
    const V3 q{std::fabs(p.x) - half.x + round, std::fabs(p.y) - half.y + round, std::fabs(p.z) - half.z + round};
    const V3 o{std::max(q.x, 0.0f), std::max(q.y, 0.0f), std::max(q.z, 0.0f)};
    return length(o) + std::min(std::max(q.x, std::max(q.y, q.z)), 0.0f) - round;
}
inline float sd_ellipsoid(const V3& p, const V3& r)
{
    const V3 a{p.x / r.x, p.y / r.y, p.z / r.z};
    const V3 b{a.x / r.x, a.y / r.y, a.z / r.z};
    const float k0 = length(a), k1 = length(b);
    return k1 > 1e-6f ? k0 * (k0 - 1.0f) / k1 : -std::min(r.x, std::min(r.y, r.z));
}

/// Entry and exit of a ray through a sphere; false when it misses.
inline bool ray_sphere(const V3& ro, const V3& rd, const V3& c, float r, float& t0, float& t1)
{
    const V3 oc = ro - c;
    const float b = dot(oc, rd), q = dot(oc, oc) - r * r;
    const float d = b * b - q;
    if (d < 0.0f)
        return false;
    const float s = std::sqrt(d);
    t0 = -b - s;
    t1 = -b + s;
    return t1 > 0.0f;
}
/// First hit of a ray with a capsule, or a negative value.
inline float ray_capsule(const V3& ro, const V3& rd, const V3& a, const V3& b, float r)
{
    const V3 ba = b - a, oa = ro - a;
    const float baba = dot(ba, ba), bard = dot(ba, rd), baoa = dot(ba, oa), rdoa = dot(rd, oa), oaoa = dot(oa, oa);
    const float qa = baba - bard * bard;
    float qb = baba * rdoa - baoa * bard;
    float qc = baba * oaoa - baoa * baoa - r * r * baba;
    float h = qb * qb - qa * qc;
    if (h < 0.0f)
        return -1.0f;
    const float t = (-qb - std::sqrt(h)) / std::max(1e-6f, qa);
    const float y = baoa + t * bard;
    if (y > 0.0f && y < baba)
        return t;
    const V3 oc = y <= 0.0f ? oa : ro - b;
    qb = dot(rd, oc);
    qc = dot(oc, oc) - r * r;
    h = qb * qb - qc;
    return h > 0.0f ? -qb - std::sqrt(h) : -1.0f;
}

}  // namespace SongScenes::Miab56
