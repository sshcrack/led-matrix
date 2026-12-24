#pragma once

// Pixel-art scenery helpers for music scenes set in a place. Scenes compose a
// 128x128 picture: static parts are painted once into cached buffers with the
// noise and tone-ramp helpers here, moving parts are drawn on top per frame and
// present() scales the result when the panel has another size.

#include <shared/matrix/audio_kit.h>

#include <array>
#include <span>

namespace SceneryKit {
using AudioKit::Buffer;
using AudioKit::RGB;

constexpr int Side = 128;
constexpr std::size_t Pixels = static_cast<std::size_t>(Side) * Side;

inline std::size_t index(int x, int y)
{
    return static_cast<std::size_t>(y * Side + x);
}

// Ordered-dither threshold in (0, 1): turns a smooth value into crisp steps.
inline float bayer(int x, int y)
{
    static constexpr std::array<std::uint8_t, 16> M{0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
    return (static_cast<float>(M[static_cast<std::size_t>((y & 3) * 4 + (x & 3))]) + 0.5f) / 16.0f;
}

// Smooth value noise in 0..1. For painting caches, not for per-frame fields.
inline float noise(float x, float y, std::uint32_t seed)
{
    const float fx = std::floor(x), fy = std::floor(y);
    const int ix = static_cast<int>(fx), iy = static_cast<int>(fy);
    const auto at = [seed](int cx, int cy) {
        return AudioKit::hash(static_cast<std::uint32_t>(cx) * 73856093u ^ static_cast<std::uint32_t>(cy) * 19349663u ^
                              (seed * 83492791u + 17u));
    };
    const float u = AudioKit::smoothstep(0.0f, 1.0f, x - fx), v = AudioKit::smoothstep(0.0f, 1.0f, y - fy);
    const float top = at(ix, iy) + (at(ix + 1, iy) - at(ix, iy)) * u;
    const float bottom = at(ix, iy + 1) + (at(ix + 1, iy + 1) - at(ix, iy + 1)) * u;
    return top + (bottom - top) * v;
}

inline float fbm(float x, float y, std::uint32_t seed, int octaves = 4)
{
    float sum = 0.0f, amp = 0.5f, total = 0.0f;
    for (int o = 0; o < octaves; ++o) {
        sum += noise(x, y, seed + static_cast<std::uint32_t>(o)) * amp;
        total += amp;
        amp *= 0.5f;
        x = x * 2.03f + 11.7f;
        y = y * 2.03f + 5.3f;
    }
    return sum / total;
}

// Picks from a dark-to-light tone ramp. `dither` 0 gives flat steps, 1 mixes
// neighbouring tones in an ordered pattern.
inline RGB tone(std::span<const RGB> ramp, float v, int x, int y, float dither = 0.7f)
{
    const float pos = std::clamp(v, 0.0f, 1.0f) * static_cast<float>(ramp.size() - 1);
    const int i = static_cast<int>(pos + 0.5f + (bayer(x, y) - 0.5f) * dither);
    return ramp[static_cast<std::size_t>(std::clamp(i, 0, static_cast<int>(ramp.size()) - 1))];
}

// Smooth multi-stop gradient, stops evenly spaced over 0..1.
inline RGB gradient(std::span<const RGB> stops, float v)
{
    const float pos = std::clamp(v, 0.0f, 1.0f) * static_cast<float>(stops.size() - 1);
    const int i = std::min(static_cast<int>(pos), static_cast<int>(stops.size()) - 2);
    return AudioKit::lerp(stops[static_cast<std::size_t>(i)], stops[static_cast<std::size_t>(i) + 1], pos - static_cast<float>(i));
}

// Opaque one-pixel line; put(x, y) receives every pixel.
template <typename Put>
void trace(float x0, float y0, float x1, float y1, Put&& put)
{
    const float dx = x1 - x0, dy = y1 - y0;
    const int n = std::max(1, static_cast<int>(std::ceil(std::max(std::fabs(dx), std::fabs(dy)))));
    for (int i = 0; i <= n; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(n);
        put(static_cast<int>(std::floor(x0 + dx * t)), static_cast<int>(std::floor(y0 + dy * t)));
    }
}

inline void stroke(Buffer& b, float x0, float y0, float x1, float y1, const RGB& c)
{
    trace(x0, y0, x1, y1, [&](int x, int y) { b.set(x, y, c); });
}

// Repeated box blur of a Side x Side scalar map (a cheap wide glow).
inline void blur(std::vector<float>& map, int radius, int passes)
{
    std::vector<float> line(static_cast<std::size_t>(Side));
    const float inv = 1.0f / static_cast<float>(2 * radius + 1);
    for (int pass = 0; pass < passes * 2; ++pass) {
        const bool rows = pass % 2 == 0;
        for (int a = 0; a < Side; ++a) {
            const auto cell = [&](int k) -> float& { return rows ? map[index(k, a)] : map[index(a, k)]; };
            float sum = 0.0f;
            for (int k = 0; k <= radius; ++k) sum += cell(k);
            for (int k = 0; k < Side; ++k) {
                line[static_cast<std::size_t>(k)] = sum * inv;
                if (k + radius + 1 < Side)
                    sum += cell(k + radius + 1);
                if (k - radius >= 0)
                    sum -= cell(k - radius);
            }
            for (int k = 0; k < Side; ++k) cell(k) = line[static_cast<std::size_t>(k)];
        }
    }
}

// Shows the 128x128 picture, resampled through `scratch` on other panel sizes.
inline void present(const Buffer& art, Buffer& scratch, rgb_matrix::FrameCanvas* canvas)
{
    if (scratch.w == art.w && scratch.h == art.h) {
        art.blit(canvas);
        return;
    }
    for (int y = 0; y < scratch.h; ++y)
        for (int x = 0; x < scratch.w; ++x)
            scratch.at(x, y) = art.px[static_cast<std::size_t>((y * art.h / scratch.h) * art.w + x * art.w / scratch.w)];
    scratch.blit(canvas);
}

}  // namespace SceneryKit
