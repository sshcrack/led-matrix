#include <array>
#include <string_view>

#include "AmbientMusicScenes.h"
#include "kit/FigureKit.h"
#include "kit/GenreVistaKit.h"
#include "kit/StreetKit.h"

// A white sports car on a coast road at nightfall, seen from behind. The road
// bends and rises like in the arcade racers: it is projected slice by slice,
// and everything beside it stands on one of those slices.

namespace Scenes {
using namespace AudioKit;

namespace {
constexpr float Focal = 90.0f, Horizon = 52.0f, Eye = 4.25f;
constexpr float RoadHalf = 5.0f, Slice = 2.5f;
constexpr float CarZ = 5.7f, CarBase = 119.0f;
constexpr float Step = 6.0f;      // roadside things stand on this raster
constexpr float LampGap = 24.0f;  // one lamp passes on every beat
constexpr RGB Haze{236, 112, 132}, Amber{255, 188, 96};

// The course is a loop: everything along it repeats after this distance, so
// the distance can wrap without a jump.
constexpr float Loop = 47520.0f;
constexpr int LoopSteps = static_cast<int>(Loop / Step);
float wave(float s, float turns, float phase = 0.0f)
{
    return std::sin(s * (Tau * turns / Loop) + phase);
}
float bend(float s)
{
    return 0.0145f * wave(s, 69) + 0.0110f * wave(s, 161, 1.0f);
}
float rise(float s)
{
    return 2.6f * wave(s, 129) + 1.5f * wave(s, 295, 2.0f);
}

// Left half of the car from behind. W/w/d paint, g/G glass, k black, R lamp,
// r lamp grille, p plate, e exhaust, t tyre, T tread.
constexpr std::array<std::string_view, 26> CarArt{"...............WWWWWWWWW",  //
                                                  ".............WWwwwwwwwww",  //
                                                  "............WwkkkkkkkkkK",  //
                                                  "...........WwkgGGggggggg",  //
                                                  "..........WwkggGGggggggg",  //
                                                  ".........WwwkgggGGgggggg",  //
                                                  "........WwwwkggggGGggggg",  //
                                                  "..WWWWWWWWWWWWWWWWWWWWWW",  //
                                                  "..wwwwwwwwwwwwwwwwwwwwww",  //
                                                  "..dddkkkddddddddddddkkkk",  //
                                                  "...WWWWWWWWWWWWWWWWWWWWW",  //
                                                  "..WWwwwwwwwwwwwwwwwwwwww",  //
                                                  ".WWwwwwwwwwwwwwwwwwwwwww",  //
                                                  ".Wwkkkkkkkkkkkkkkkkkkkkk",  //
                                                  "WWkRRRRRRRRRRRRRRRkkkkkk",  //
                                                  "WwkrrrrrrrrrrrrrrrkkwwWW",  //
                                                  "WwkRRRRRRRRRRRRRRRkkkkkk",  //
                                                  "Wwkkkkkkkkkkkkkkkkkkkkkk",  //
                                                  "WwwwwwwwwwwwwwwwwWWWWWWW",  //
                                                  "wwwwwwwwwwwwwwwwwWpppppp",  //
                                                  "ddddddddddddddddddpppppp",  //
                                                  ".kkkkkkkkkkkkkkkkkkkkkkk",  //
                                                  ".tTtTtTtkkkeekkkkkkkkkkk",  //
                                                  ".tTtTtTtk..ee...........",  //
                                                  ".tTtTtTt................",  //
                                                  "..tttttt................"};
}  // namespace

void AudioNightDriveScene::register_properties()
{
    add_property(sensitivity_);
    add_property(baseSpeed_);
    add_property(bounceAmount_);
}

void AudioNightDriveScene::paint_panorama()
{
    using Painting::mix;
    using Painting::Rgb;
    Painting::Canvas cv;
    cv.resize(PanoramaW, PanoramaH);
    windows_.assign(static_cast<size_t>(PanoramaW * PanoramaH), 0);
    for (int y = 0; y < PanoramaH; ++y)
        for (int x = 0; x < PanoramaW; ++x) {
            const float v = y / Horizon + 0.05f * (Painting::grain(x, y, 1) - 0.5f);
            cv.set(x, y,
                   v < 0.40f   ? mix({0.09f, 0.08f, 0.32f}, {0.30f, 0.15f, 0.52f}, v / 0.40f)
                   : v < 0.75f ? mix({0.30f, 0.15f, 0.52f}, {0.86f, 0.28f, 0.52f}, (v - 0.40f) / 0.35f)
                               : mix({0.86f, 0.28f, 0.52f}, {1.0f, 0.62f, 0.42f}, (v - 0.75f) / 0.25f));
        }
    for (int i = 0; i < 70; ++i)
        cv.set(static_cast<int>(hash(i * 7u + 1u) * PanoramaW), static_cast<int>(hash(i * 11u + 3u) * 26),
               Painting::scale({0.85f, 0.85f, 1.0f}, 0.35f + 0.65f * hash(i * 5u)));
    // Clouds drift over the seam, so the picture repeats without an edge.
    Painting::Canvas clouds = cv;
    Painting::paint_cloud_bank(clouds, 6, 34, 0.53f, {0.94f, 0.40f, 0.58f}, {0.32f, 0.16f, 0.50f}, 61, 0.75f);
    Painting::paint_cloud_bank(clouds, 28, 50, 0.54f, {1.0f, 0.66f, 0.46f}, {0.72f, 0.24f, 0.50f}, 75, 0.75f);
    for (int y = 0; y < PanoramaH; ++y)
        for (int x = 0; x < PanoramaW; ++x) {
            const float* c = clouds.at(x, y);
            cv.blend(x, y, {c[0], c[1], c[2]}, std::min(1.0f, std::min(x, PanoramaW - 1 - x) / 20.0f));
        }
    // A huge low moon.
    cv.glow(74.0f, 26.0f, 34.0f, {1.0f, 0.62f, 0.50f}, 0.34f);
    cv.ellipse(74.0f, 26.0f, 13.0f, 13.0f, 0, {1.0f, 0.90f, 0.70f});
    for (int i = 0; i < 6; ++i)
        cv.ellipse(66.0f + 16.0f * hash(i * 3u + 1u), 18.0f + 15.0f * hash(i * 5u + 2u), 1.2f + 2.0f * hash(i * 7u),
                   1.0f + 1.4f * hash(i * 9u), 0, {0.97f, 0.76f, 0.58f}, 0.7f);
    // Hills on one side, the city across the bay on the other.
    for (int x = 0; x < PanoramaW; ++x) {
        const float t = Tau * static_cast<float>(x) / PanoramaW;
        const float ridge = 5.5f + 4.0f * std::sin(t * 2.0f + 0.6f) + 2.5f * std::sin(t * 5.0f + 2.0f) + 1.2f * std::sin(t * 11.0f);
        for (int y = static_cast<int>(Horizon - std::max(1.0f, ridge)); y < PanoramaH; ++y)
            cv.set(x, y, mix({0.44f, 0.16f, 0.46f}, {0.72f, 0.28f, 0.48f}, (y - Horizon + 9.0f) / 10.0f));
    }
    int x0 = 12;
    for (int i = 0; x0 < 150; ++i) {
        const auto u = static_cast<uint32_t>(i);
        const int w = 5 + static_cast<int>(hash(u * 31u + 7u) * 5.0f);
        const float middle = std::exp(-(x0 - 96.0f) * (x0 - 96.0f) / 900.0f);
        const int h = 6 + static_cast<int>(hash(u * 17u + 3u) * 9.0f + 21.0f * middle * (0.4f + 0.6f * hash(u * 13u)));
        const int top = static_cast<int>(Horizon) - h;
        const Rgb wall = mix({0.20f, 0.12f, 0.40f}, {0.30f, 0.16f, 0.46f}, hash(u * 41u));
        for (int y = top; y < PanoramaH; ++y)
            for (int x = x0; x < x0 + w; ++x) {
                const bool left = x == x0;
                cv.set(x, y, left ? Rgb{0.66f, 0.28f, 0.52f} : wall);
                if (y < static_cast<int>(Horizon) - 1 && !left && (x - x0) % 2 == 1 && (y - top) % 2 == 1 &&
                    hash(static_cast<uint32_t>(y * 977 + x * 13)) > 0.25f)
                    windows_[static_cast<size_t>(y * PanoramaW + x)] = static_cast<uint8_t>(1 + (i * 5) % 26);
            }
        if (h > 24)
            for (int j = 1; j < 5; ++j) cv.set(x0 + w / 2, top - j, {0.40f, 0.20f, 0.50f});
        x0 += w + (hash(u * 7u) > 0.75f ? 1 : 0);
    }
    panorama_.resize(static_cast<size_t>(PanoramaW * PanoramaH));
    for (size_t i = 0; i < panorama_.size(); ++i) panorama_[i] = RGB{cv.px[i * 3], cv.px[i * 3 + 1], cv.px[i * 3 + 2]} * 255.0f;
}

void AudioNightDriveScene::paint_sprites()
{
    const auto make = [](Picture& p, int w, int h, auto&& paint) {
        Buffer b;
        b.resize(w, h);
        b.fill({-1, 0, 0});
        Pen pen(b);
        pen.sx = pen.sy = 1.0f;
        pen.hard = true;
        pen.light = {-0.7f, -0.7f};
        paint(pen);
        p.w = w, p.h = h, p.px = b.px;
    };
    const auto palm = [](Pen& pen, float k) {
        const RGB bark{118, 66, 104}, lit{214, 116, 122}, leaf{24, 116, 122}, tip{70, 206, 178};
        Vec last{30 * k, 72 * k};
        for (int i = 1; i <= 8; ++i) {
            const float t = static_cast<float>(i) / 8.0f;
            const Vec p{(30.0f - 5.0f * t * t) * k, (72.0f - 46.0f * t) * k};
            pen.limb(last, p, (2.6f - 1.2f * t) * k, (2.4f - 1.2f * t) * k, i % 2 ? bark : bark * 1.25f);
            pen.limb({last.x - 1.0f * k, last.y}, {p.x - 0.8f * k, p.y}, 0.6f * k, 0.5f * k, lit);
            last = p;
        }
        for (int i = 0; i < 9; ++i) {
            const float a = -Pi * (-0.12f + 1.24f * static_cast<float>(i) / 8.0f), l = (19.0f + 3.0f * static_cast<float>(i % 2)) * k;
            Vec q = last;
            for (int j = 1; j <= 5; ++j) {
                const float t = static_cast<float>(j) / 5.0f;
                const Vec p{last.x + std::cos(a) * l * t, last.y + std::sin(a) * l * t * 0.75f + 13.0f * k * t * t};
                pen.limb(q, p, (2.5f - 1.6f * t) * k, (2.2f - 1.7f * t) * k, lerp(leaf, tip, (i % 3 == 0 ? 0.6f : 0.0f) + 0.35f * t));
                if (j < 5 && k > 0.6f)
                    pen.limb(p, {p.x, p.y + 4.5f * k}, 0.7f, 0.4f, leaf * 0.72f);
                q = p;
            }
        }
        for (int i = 0; i < 3; ++i) pen.disc({last.x + (i - 1) * 2.2f * k, last.y + 2.0f * k}, 1.4f * k, RGB{176, 84, 70});
    };
    make(palm_, 60, 73, [&](Pen& p) { palm(p, 1.0f); });
    make(palmSmall_, 30, 37, [&](Pen& p) { palm(p, 0.5f); });
    make(bar_, 48, 30, [](Pen& p) {
        p.rect(3, 9, 45, 30, RGB{70, 40, 104});
        p.rect(3, 9, 5, 30, RGB{168, 88, 140});
        p.rect(1, 6, 47, 9, RGB{120, 62, 122});
        p.rect(7, 16, 29, 25, RGB{255, 190, 104});
        for (const float x : {12.0f, 18.0f, 24.0f}) p.rect(x, 16, x + 1.0f, 25, RGB{110, 54, 84});
        for (const float x : {8.0f, 15.0f, 21.0f, 26.0f}) p.rect(x, 20, x + 2.0f, 25, RGB{120, 48, 90});
        p.rect(33, 15, 41, 30, RGB{255, 222, 150});
        p.rect(36, 20, 38, 30, RGB{130, 60, 92});
        for (int i = 0; i < 12; ++i)
            p.rect(5.0f + 2.0f * static_cast<float>(i), 12, 7.0f + 2.0f * static_cast<float>(i), 16,
                   i % 2 ? RGB{255, 240, 232} : RGB{40, 176, 180});
    });
    const auto body = [](Pen& p, const RGB& paint, bool front) {
        p.rect(2, 16, 8, 24, RGB{18, 12, 30});
        p.rect(24, 16, 30, 24, RGB{18, 12, 30});
        p.quad({7, 1}, {25, 1}, {28, 10}, {4, 10}, paint * 0.8f);
        p.quad({8, 2.5f}, {24, 2.5f}, {26, 9}, {6, 9}, front ? RGB{120, 96, 160} : RGB{58, 40, 92});
        p.rect(1, 9, 31, 20, paint);
        p.rect(1, 9, 31, 11, paint * 1.35f);
        p.rect(1, 17, 31, 20, paint * 0.55f);
        const RGB lamp = front ? RGB{255, 250, 214} : RGB{255, 44, 54};
        p.rect(2, 12, 8, 15, lamp);
        p.rect(24, 12, 30, 15, lamp);
        p.rect(12, 13, 20, 16, front ? RGB{40, 26, 50} : RGB{220, 200, 190});
    };
    make(sedan_, 32, 24, [&](Pen& p) { body(p, {214, 128, 40}, false); });
    make(oncoming_, 32, 24, [&](Pen& p) { body(p, {52, 116, 190}, true); });
}

// Walks along the road and notes for every picture line where it is.
void AudioNightDriveScene::project_road()
{
    const auto start = static_cast<float>(travel_);
    const float first = std::floor(start / Slice) * Slice, base = rise(start + CarZ) + Eye;
    float x = 0.0f, dx = 0.0f, last_y = 129.0f, last_s = start + 3.9f, last_x = 0.0f, last_scale = Focal / 3.9f;
    int drawn = 128;
    for (int i = 0; i <= Slices; ++i) {
        const float s = first + (static_cast<float>(i) + 1.0f) * Slice, z = s - start;
        // The first slice counts only as far as we have not driven it yet.
        dx += bend(s) * Slice * (i == 0 ? z / Slice : 1.0f);
        x += dx * Slice * (i == 0 ? z / Slice : 1.0f);
        const float scale = Focal / std::max(z, 0.5f), y = Horizon + (base - rise(s)) * scale;
        spots_[static_cast<size_t>(i)] = {64.0f + x * scale, y, scale, drawn};
        if (z < 4.0f) {
            last_s = s, last_x = x, last_scale = scale, last_y = std::max(y, 129.0f);
            continue;
        }
        const int top = std::max(0, static_cast<int>(std::ceil(y - 0.5f)));
        for (int row = drawn - 1; row >= top; --row) {
            const float t = std::clamp((last_y - row - 0.5f) / std::max(0.01f, last_y - y), 0.0f, 1.0f);
            // Distance runs with 1/z between two slices.
            const float sc = last_scale + (scale - last_scale) * t, at = start + Focal / sc;
            const float k = std::clamp((at - last_s) / std::max(0.01f, s - last_s), 0.0f, 1.0f);
            rows_[static_cast<size_t>(row)] = {at, 64.0f + (last_x + (x - last_x) * k) * sc, sc, 1.0f - std::exp(-(at - start) / 120.0f)};
            drawn = row;
        }
        last_y = y, last_s = s, last_x = x, last_scale = scale;
    }
    roadTop_ = drawn;
}

void AudioNightDriveScene::draw_land()
{
    // --- sky and city -------------------------------------------------------------------
    const int turn = static_cast<int>(std::floor(heading_)) & (PanoramaW - 1);
    const RGB neon = hsv(palette_.value, 0.55f, 1.0f);
    for (int y = 0; y < std::min(roadTop_, PanoramaH); ++y)
        for (int x = 0; x < 128; ++x) {
            const auto i = static_cast<size_t>(y * PanoramaW + ((x + turn) & (PanoramaW - 1)));
            RGB c = panorama_[i];
            if (windows_[i] != 0) {
                const float v = spectrum_.value[windows_[i] - 1u];
                c = lerp(c, lerp(RGB{255, 206, 120}, neon, 0.6f * v), 0.45f + 0.55f * v);
            }
            buf_.at(x, y) = c;
        }
    // --- road, beach and sea ----------------------------------------------------------------
    const RGB accent = hsv(palette_.value, 0.78f, 1.0f);
    const float moon = 74.0f - static_cast<float>(turn > 160 ? turn - PanoramaW : turn);
    for (int y = roadTop_; y < 128; ++y) {
        const auto& r = rows_[static_cast<size_t>(y)];
        if (r.scale <= 0.0f)
            continue;
        const float inv = 1.0f / r.scale, wide = std::max(0.10f, 0.62f * inv);
        const auto cell = static_cast<int>(std::floor(r.at / 5.0f));
        const bool even = (cell & 1) == 0, dash = fract(r.at / 12.0f) < 0.45f;
        const float grit = 0.94f + 0.12f * hash(static_cast<uint32_t>(static_cast<int>(r.at * 1.6f)) * 131u);
        const auto far_off = [&](const RGB& c, float amount = 1.0f) { return lerp(c, Haze, r.haze * amount); };
        const RGB road = far_off((even ? RGB{66, 54, 110} : RGB{52, 41, 90}) * grit, 0.85f);
        const RGB kerb = far_off(even ? RGB{255, 240, 246} : accent, 0.5f), paint = far_off({250, 226, 206}, 0.5f);
        const RGB sand = far_off((even ? RGB{172, 88, 122} : RGB{140, 66, 112}) * grit), wall = far_off({206, 150, 176}, 0.6f);
        const float swell = std::sin(static_cast<float>(y) * 2.3f + time_ * 1.1f);
        const RGB sea = lerp(RGB{34, 52, 128}, RGB{214, 92, 140}, std::min(1.0f, r.haze * 1.25f + 0.05f * swell));
        const float glint = std::max(0.0f, 1.0f - std::fabs(moon - 64.0f) / 90.0f);
        float at = (0.5f - r.x) * inv;
        for (int x = 0; x < 128; ++x, at += inv) {
            const float off = std::fabs(at);
            RGB c;
            if (off < RoadHalf) {
                c = road;
                if (off > RoadHalf - 0.55f)
                    c = kerb;
                else if (off > RoadHalf - 0.95f && off < RoadHalf - 0.95f + wide * 0.8f)
                    c = paint;
                else if (dash && std::fabs(off - 1.62f) < wide * 0.5f)
                    c = paint;
            }
            else if (at > 0.0f)
                c = off < RoadHalf + 0.5f ? road * 0.8f : sand;
            else if (off < RoadHalf + 1.5f)
                c = off > RoadHalf + 1.05f ? wall : sand * 0.9f;
            else {
                c = sea;
                // The moon lies on the water in broken lines.
                const float m = std::fabs(static_cast<float>(x) - moon + 2.0f * swell);
                if (m < 9.0f && hash(static_cast<uint32_t>(y * 57 + static_cast<int>((static_cast<float>(x) + time_ * 3.0f) * 0.34f)) *
                                     77u) > 0.35f + 0.05f * m)
                    c = lerp(c, RGB{255, 206, 150}, 0.75f * glint);
            }
            buf_.at(x, y) = c;
        }
    }
}

void AudioNightDriveScene::stamp(const Picture& p, float x, float base, float width, int clip, float haze, bool mirrored)
{
    const float k = static_cast<float>(p.w) / width, height = static_cast<float>(p.h) / k;
    const int x0 = std::max(0, static_cast<int>(std::floor(x - width * 0.5f))),
              x1 = std::min(128, static_cast<int>(std::ceil(x + width * 0.5f)));
    const int y0 = std::max(0, static_cast<int>(std::floor(base - height))), y1 = std::min(clip, static_cast<int>(std::ceil(base)));
    for (int py = y0; py < y1; ++py) {
        const int v = static_cast<int>((py + 0.5f - base + height) * k);
        if (v < 0 || v >= p.h)
            continue;
        for (int px = x0; px < x1; ++px) {
            int u = static_cast<int>((px + 0.5f - x + width * 0.5f) * k);
            if (u < 0 || u >= p.w)
                continue;
            if (mirrored)
                u = p.w - 1 - u;
            const RGB& c = p.px[static_cast<size_t>(v * p.w + u)];
            if (c.r >= 0.0f)
                buf_.at(px, py) = lerp(c, Haze, haze);
        }
    }
}

void AudioNightDriveScene::draw_roadside()
{
    const auto start = static_cast<float>(travel_);
    const float first = std::floor(start / Slice) * Slice;
    const auto spot = [&](float s, Spot& out) {
        const float t = (s - first) / Slice - 1.0f;
        const int i = static_cast<int>(std::floor(t));
        if (i < 0 || i >= Slices || s - start < 3.0f)
            return false;
        const auto &a = spots_[static_cast<size_t>(i)], &b = spots_[static_cast<size_t>(i) + 1];
        const float f = t - static_cast<float>(i), scale = Focal / (s - start);
        const float ax = (a.x - 64.0f) / a.scale, bx = (b.x - 64.0f) / b.scale;
        const float ah = (a.y - Horizon) / a.scale, bh = (b.y - Horizon) / b.scale;
        out = {64.0f + (ax + (bx - ax) * f) * scale, Horizon + (ah + (bh - ah) * f) * scale, scale, b.clip};
        return true;
    };
    const auto bar = [&](float x0, float y0, float x1, float y1, float wide, int clip, const RGB& c) {
        rect(buf_, static_cast<int>(std::floor(std::min(x0, x1) - wide * 0.5f + 0.5f)), static_cast<int>(std::floor(y0)),
             std::max(static_cast<int>(std::floor(std::min(x0, x1) - wide * 0.5f + 0.5f)) + 1,
                      static_cast<int>(std::floor(std::max(x0, x1) + wide * 0.5f + 0.5f))),
             std::min(clip, std::max(static_cast<int>(std::floor(y0)) + 1, static_cast<int>(std::floor(y1)))), c);
    };
    Pen pen(buf_);
    const int last = static_cast<int>((start + 4.0f) / Step) + 1, count = static_cast<int>(34.0f * std::max(0.7f, render_quality_scale()));
    float sheen = 0.0f;
    // Traffic: two slower cars ahead and somebody coming the other way.
    struct Other {
        float at, lane;
        bool front;
    };
    std::array<Other, 3> others{{{0, 3.2f, false}, {0, 3.2f, false}, {0, -3.3f, true}}};
    for (size_t i = 0; i < others.size(); ++i) {
        const float run = others[i].front ? time_ * 34.0f + start / 3.0f : start * 5.0f / 12.0f, gap = others[i].front ? 240.0f : 220.0f;
        const float shift = static_cast<float>(i) * 137.0f + 60.0f;
        others[i].at = start + gap - (run + shift - gap * std::floor((run + shift) / gap));
    }
    for (int k = last + count; k >= last - 1; --k) {
        const float s = static_cast<float>(k) * Step;
        for (const auto& o : others) {
            Spot p;
            if (o.at < s || o.at >= s + Step || !spot(o.at, p))
                continue;
            const float w = 2.75f * p.scale, x = p.x + o.lane * p.scale;
            pen.ellipse(x, p.y, w * 0.56f, std::max(0.6f, w * 0.07f), RGB{26, 18, 48});
            stamp(o.front ? oncoming_ : sedan_, x, p.y + 0.5f, w, p.clip, std::min(0.6f, (o.at - start) / 260.0f));
            const RGB lamp = o.front ? RGB{190, 180, 140} : RGB{150, 14, 26};
            for (const float side : {-0.36f, 0.36f})
                if (p.y - 0.42f * w < static_cast<float>(p.clip))
                    glow(buf_, x + side * w, p.y - 0.42f * w, std::clamp(w * (o.front ? 0.42f : 0.26f), 1.6f, 14.0f), lamp);
        }
        Spot p;
        if (!spot(s, p))
            continue;
        const float haze = 0.75f * (1.0f - std::exp(-(s - start) / 130.0f));
        const int zone = ((k % 72) + 72) % 72;
        const auto id = static_cast<uint32_t>((k + LoopSteps) % LoopSteps);
        if (zone >= 44 && zone < 60) {
            // A row of neon arches over the road; each one listens to another band.
            if (k % 2 != 0 || s - start < 5.5f)
                continue;
            const auto band = static_cast<size_t>((zone - 44) / 2 * 3);
            const float v = 0.50f + 0.50f * spectrum_.value[band] + 0.25f * beat_.v;
            const RGB tube = lerp(hsv(palette_.value + static_cast<float>(zone - 44) * 9.0f, 0.80f, 1.0f) * v, Haze, haze * 0.5f),
                      post = lerp(RGB{70, 44, 110}, Haze, haze);
            const float left = p.x - (RoadHalf + 1.0f) * p.scale, right = p.x + (RoadHalf + 1.0f) * p.scale, top = p.y - 6.6f * p.scale,
                        cut = 1.6f * p.scale;
            const float wide = std::max(1.0f, 0.42f * p.scale);
            for (const float x : {left, right}) {
                bar(x, top + cut, x, p.y, wide * 1.6f, p.clip, post);
                bar(x, top + cut, x, p.y, wide * 0.6f, p.clip, tube);
            }
            bar(left + cut, top - wide * 0.5f, right - cut, top + wide * 0.5f, 0.0f, p.clip, tube);
            const int n = static_cast<int>(cut) + 1;
            for (int i = 0; i <= n; ++i) {
                const float t = static_cast<float>(i) / static_cast<float>(n);
                bar(left + cut * t, top + cut * (1.0f - t) - wide * 0.5f, left + cut * t, top + cut * (1.0f - t) + wide * 0.5f, wide * 0.6f,
                    p.clip, tube);
                bar(right - cut * t, top + cut * (1.0f - t) - wide * 0.5f, right - cut * t, top + cut * (1.0f - t) + wide * 0.5f,
                    wide * 0.6f, p.clip, tube);
            }
            if (p.y < static_cast<float>(p.clip) + 2.0f)
                pen.pool(p.x, p.y, RoadHalf * p.scale, 0.5f * p.scale, tube * 0.30f);
            const float close = std::max(0.0f, 1.0f - std::fabs(s - start - 9.0f) / 7.0f);
            if (close > sheen)
                sheen = close, sheenColor_ = tube;
            continue;
        }
        if (k % 4 == 0) {
            // Street lamp with its arm over the road and a pool of light below.
            const float side = (k / 4) % 2 == 0 ? 1.0f : -1.0f, x = p.x + side * (RoadHalf + 0.9f) * p.scale, top = p.y - 7.6f * p.scale;
            const float head = x - side * 2.1f * p.scale, lit = 0.75f + 0.25f * beat_.v;
            const RGB post = lerp(RGB{74, 48, 112}, Haze, haze);
            bar(x, top, x, p.y, std::max(1.0f, 0.20f * p.scale), p.clip, post);
            bar(std::min(x, head), top, std::max(x, head), top + std::max(1.0f, 0.16f * p.scale), 0.0f, p.clip, post);
            bar(head - 0.45f * p.scale, top, head + 0.45f * p.scale, top + std::max(1.0f, 0.34f * p.scale), 0.0f, p.clip,
                lerp(RGB{255, 236, 184}, Haze, haze * 0.4f));
            if (top > -6.0f && top < static_cast<float>(p.clip))
                glow(buf_, head, top + 0.3f * p.scale, std::clamp(1.5f * p.scale, 2.0f, 13.0f), Amber * (0.55f * lit * (1.0f - haze)));
            if (p.y < static_cast<float>(p.clip) + 2.0f)
                pen.pool(p.x + side * 2.2f * p.scale, p.y, 3.4f * p.scale, std::max(1.0f, 0.75f * p.scale),
                         Amber * (0.40f * lit * (1.0f - 0.7f * haze)));
            const float close = std::max(0.0f, 1.0f - std::fabs(s - start - 8.0f) / 7.0f);
            if (close > sheen)
                sheen = close, sheenColor_ = Amber;
            continue;
        }
        const float curve = bend(s);
        if (std::fabs(curve) > 0.0160f && k % 2 == 0) {
            // Glowing arrows on the outside of the bend.
            const float dir = curve > 0.0f ? 1.0f : -1.0f, x = p.x - dir * (RoadHalf + 1.9f) * p.scale, w = 1.25f * p.scale,
                        y = p.y - 2.1f * p.scale;
            bar(x, y, x, p.y, std::max(1.0f, 0.15f * p.scale), p.clip, lerp(RGB{74, 48, 112}, Haze, haze));
            bar(x - w, y - w, x + w, y + w, 0.0f, p.clip, lerp(RGB{44, 24, 74}, Haze, haze));
            for (float j = -w * 0.75f; j < w * 0.75f; j += 1.0f)
                for (const float o : {-0.35f, 0.25f}) {
                    const float px = x + dir * ((o + 0.45f) * w - std::fabs(j) * 0.7f);
                    bar(px, y + j, px, y + j + 1.0f, std::max(1.0f, 0.28f * w), p.clip, lerp(RGB{255, 210, 60}, Haze, haze * 0.6f));
                }
            continue;
        }
        const float roll = hash(id * 71u + 5u);
        if (roll > 0.80f && k % 2 != 0) {
            // A beach bar with lit windows and a neon edge on its roof.
            const float w = 11.0f * p.scale, x = p.x + (RoadHalf + 8.5f) * p.scale;
            stamp(bar_, x, p.y + 0.3f, w, p.clip, haze * 0.8f, hash(id * 7u) < 0.5f);
            const float v = 0.55f + 0.45f * spectrum_.value[id % 26u];
            const RGB tube = lerp(hsv(palette_.value + 90.0f + 50.0f * hash(id * 3u), 0.75f, 1.0f) * v, Haze, haze * 0.5f);
            bar(x - w * 0.46f, p.y - w * 0.50f, x + w * 0.46f, p.y - w * 0.50f + std::max(1.0f, 0.025f * w), 0.0f, p.clip, tube);
            if (p.y < static_cast<float>(p.clip) + 2.0f)
                pen.pool(x, p.y, w * 0.6f, std::max(1.0f, w * 0.10f), Amber * (0.45f * (1.0f - haze)));
        }
        else if (roll < 0.74f) {
            const bool sea_side = hash(id * 37u) < 0.22f;
            const float x = p.x + (sea_side ? -1.0f : 1.0f) * (RoadHalf + (sea_side ? 2.2f : 1.9f + 4.2f * hash(id * 13u))) * p.scale;
            const float w = (8.4f + 1.8f * hash(id * 17u)) * p.scale;
            stamp(w < 34.0f ? palmSmall_ : palm_, x + 0.02f * w, p.y + 0.3f, w, p.clip, haze, hash(id * 19u) < 0.5f);
        }
        else {
            // Low bushes between the palms.
            const float x = p.x + (RoadHalf + 2.0f + 5.0f * hash(id * 23u)) * p.scale, w = 1.7f * p.scale;
            const RGB leaf = lerp(RGB{36, 112, 116}, Haze, haze);
            const int cut = std::min(p.clip, static_cast<int>(p.y) + 1);
            for (int y = std::max(0, static_cast<int>(p.y - w)); y < cut; ++y)
                for (int px = std::max(0, static_cast<int>(x - w)); px < std::min(128, static_cast<int>(x + w)); ++px) {
                    const float u = (static_cast<float>(px) + 0.5f - x) / w, v = (p.y - static_cast<float>(y)) / w;
                    if (u * u + v * v < 0.80f + 0.2f * hash(static_cast<uint32_t>(static_cast<int>(u * 6.0f + 9.0f)) * 7u + id))
                        buf_.at(px, y) = v > 0.6f ? leaf * 1.5f : leaf;
                }
        }
    }
    sheen_ = sheen;
}

void AudioNightDriveScene::draw_car(float bass)
{
    Pen pen(buf_);
    const float sway = wave(static_cast<float>(travel_), 83) * 3.0f - steer_ * 7.0f, x = 64.0f + sway;
    const RGB accent = hsv(palette_.value, 0.80f, 1.0f);
    const float lift = std::clamp(bounce_, -1.5f, 4.0f);
    // Neon under the car, its shadow, and the tail lights on the road.
    pen.pool(x, CarBase, 36.0f, 8.0f, accent * (0.55f + 0.45f * kick_.v));
    pen.ellipse(x, CarBase - 0.5f, 25.0f, 2.6f, RGB{16, 10, 34});
    const float lamp = 0.55f + 0.45f * bass + 0.35f * drop_.v;
    for (int j = 0; j < 9; ++j)
        for (int i = -21; i <= 21; ++i)
            if (std::abs(i) > 6)
                buf_.add(static_cast<int>(x) + i, static_cast<int>(CarBase) + j,
                         RGB{190, 16, 44} * (lamp * 0.55f * (1.0f - j / 9.0f) *
                                             (0.7f + 0.3f * hash(static_cast<uint32_t>(j * 7 + static_cast<int>(travel_ * 3.0)) * 31u))));
    // Paint takes the light of the evening sky and of whatever we pass.
    const RGB passing = sheenColor_ * (sheen_ / 255.0f);
    const auto lit = [&](const RGB& c, float k) {
        return RGB{c.r * (1.0f + passing.r * k), c.g * (1.0f + passing.g * k), c.b * (1.0f + passing.b * k)};
    };
    const RGB bright = lit({255, 226, 232}, 0.3f), mid = lit({206, 164, 208}, 0.45f), low = lit({122, 84, 158}, 0.6f);
    const int rows = static_cast<int>(CarArt.size()), base = static_cast<int>(CarBase) - rows + 1;
    for (int j = 0; j < rows; ++j) {
        const bool body = j < 21;
        const int y = base + j - (body ? static_cast<int>(std::lround(lift)) : 0);
        // The upper parts lean into the bend.
        const float lean = steer_ * 5.0f * (1.0f - static_cast<float>(j) / static_cast<float>(rows));
        const int left = static_cast<int>(std::floor(x + lean)) - 24;
        for (int i = 0; i < 48; ++i) {
            const char c = CarArt[static_cast<size_t>(j)][static_cast<size_t>(i < 24 ? i : 47 - i)];
            RGB out;
            switch (c) {
                case '.':
                    continue;
                case 'W':
                    out = bright;
                    break;
                case 'w':
                    out = i < 24 ? mid : mid * 0.88f;
                    break;
                case 'd':
                    out = low;
                    break;
                case 'g':
                    out = lerp(RGB{54, 32, 92}, RGB{150, 66, 128}, static_cast<float>(j - 2) / 6.0f);
                    break;
                case 'G':
                    out = i < 24 ? RGB{255, 170, 170} : RGB{120, 60, 124};
                    break;
                case 'R':
                    out = lerp(RGB{190, 18, 44}, RGB{255, 92, 84}, lamp);
                    break;
                case 'r':
                    out = RGB{150, 12, 38} * (0.7f + 0.5f * lamp);
                    break;
                case 'p':
                    out = lit({232, 196, 120}, 0.2f);
                    break;
                case 'e':
                    out = {196, 190, 214};
                    break;
                case 't':
                    out = {24, 16, 40};
                    break;
                case 'T':
                    out = (j + static_cast<int>(travel_ * 4.0)) % 2 == 0 ? RGB{24, 16, 40} : RGB{58, 42, 78};
                    break;
                default:
                    out = {28, 18, 46};
                    break;
            }
            buf_.set(left + i, y, out);
        }
        if (j == 15)
            for (const float side : {-13.0f, 13.0f})
                glow(buf_, x + lean + side, static_cast<float>(y), 13.0f, RGB{150, 14, 40} * (lamp * 0.62f));
    }
    // Blue flames from the exhausts when the drop pushes the car forward.
    if (drop_.v > 0.25f)
        for (const float side : {-12.0f, 12.0f}) {
            const float l = 5.0f * drop_.v * (0.7f + 0.3f * std::sin(time_ * 40.0f + side));
            pen.limb({x + side, CarBase - 1.5f}, {x + side, CarBase + l}, 1.5f, 0.5f, RGB{90, 170, 255});
            pen.disc({x + side, CarBase - 1.0f}, 1.0f, RGB{240, 250, 255});
        }
}

bool AudioNightDriveScene::render(rgb_matrix::FrameCanvas* canvas)
{
    AudioState::Snapshot audio;
    float dt = 0;
    canvas->Clear();
    if (!begin_frame(audio, dt))
        return false;
    if (panorama_.empty()) {
        paint_panorama();
        paint_sprites();
    }
    spectrum_.update(audio, dt, 0.05f, 0.30f);
    const float kick = feature(audio, AudioProtocol::Feature::Kick), bass = spectrum_.band(0.0f, 0.22f);
    if (events_.onsetHit && kick > 0.3f) {
        kick_.hit(0.5f + 0.5f * kick);
        bounceV_ += (14.0f + 26.0f * kick) * bounceAmount_->get();
    }
    if (events_.beatHit)
        beat_.hit();
    if (events_.dropHit)
        drop_.hit();
    if (events_.dropHit || events_.sectionHit)
        palette_.next();
    kick_.decay(dt, 0.18f);
    beat_.decay(dt, 0.25f);
    drop_.decay(dt, 1.6f);
    palette_.update(dt, 1.2f);
    bounceV_ += (-bounce_ * 170.0f - bounceV_ * 13.0f) * dt;
    bounce_ += bounceV_ * dt;

    // One lamp passes per beat; a drop pushes the car for a moment.
    const float bpm = tempo(audio, 60.0f, 180.0f, 100.0f);
    const float want =
        LampGap * bpm / 60.0f * baseSpeed_->get() * (0.85f + 0.25f * std::min(1.0f, spectrum_.level * 1.6f) + 0.45f * drop_.v);
    speed_ += (want - speed_) * (1.0f - std::exp(-dt / 0.7f));
    travel_ += speed_ * dt;
    if (travel_ >= Loop)
        travel_ -= Loop;
    const float curve = bend(static_cast<float>(travel_) + 14.0f);
    heading_ += curve * speed_ * dt * 20.0f;
    heading_ -= static_cast<float>(PanoramaW) * std::floor(heading_ / static_cast<float>(PanoramaW));
    steer_ += (std::clamp(curve * 46.0f, -1.0f, 1.0f) - steer_) * (1.0f - std::exp(-dt / 0.35f));

    project_road();
    draw_land();
    draw_roadside();
    draw_car(bass);
    present_picture(canvas);
    return true;
}

SceneDescriptor AudioNightDriveScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "night-drive";
    d.tags = {"music", "city", "night", "fits:dusk", "fits:night", "road", "audio-reactive", "beat-driven", "music-showcase", "style:hiphop", "style:party",
              "style:edm", "drop-reactive"};
    d.intensity = 0.55f;
    d.motion = 0.62f;
    d.music_affinity = 1.0f;
    d.performance_cost = 0.42f;
    return d;
}
}  // namespace Scenes
