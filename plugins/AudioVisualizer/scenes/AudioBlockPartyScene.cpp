#include <algorithm>
#include <cmath>

#include "HipHopScenes.h"

namespace Scenes {
using namespace Painting;
using AudioKit::feature;
using Painting::Point;
using Painting::Rgb;

namespace {
// The street runs to a vanishing point. A point at depth d (1 = picture
// plane) stands at x = VanishX +- HalfStreet / d.
constexpr float VanishX = 64.0f, VanishY = 62.0f;
constexpr float HalfStreet = 72.0f;  // house fronts
constexpr float HalfRoad = 46.0f;    // kerbs
constexpr float EyeHeight = 50.0f;   // ground below the horizon at depth 1
constexpr float FarDepth = 3.3f;     // the stage closes the street here
constexpr float HydrantX = 111.0f, HydrantY = 103.0f;

struct House {
    float from, to;  // depth along the street
    float height;
    Rgb wall, trim;
    Texture kind;
};
constexpr House LeftSide[] = {{0.8f, 1.42f, 104.0f, {0.52f, 0.27f, 0.24f}, {0.80f, 0.66f, 0.54f}, Texture::Brick},
                              {1.42f, 2.05f, 84.0f, {0.36f, 0.42f, 0.56f}, {0.84f, 0.82f, 0.80f}, Texture::Plaster},
                              {2.05f, 2.70f, 100.0f, {0.62f, 0.42f, 0.28f}, {0.86f, 0.74f, 0.58f}, Texture::Stone},
                              {2.70f, 3.40f, 80.0f, {0.46f, 0.26f, 0.32f}, {0.76f, 0.62f, 0.56f}, Texture::Brick}};
constexpr House RightSide[] = {{0.8f, 1.30f, 86.0f, {0.34f, 0.44f, 0.44f}, {0.82f, 0.76f, 0.66f}, Texture::Plaster},
                               {1.30f, 1.90f, 108.0f, {0.58f, 0.30f, 0.24f}, {0.82f, 0.68f, 0.56f}, Texture::Brick},
                               {1.90f, 2.60f, 88.0f, {0.56f, 0.46f, 0.36f}, {0.88f, 0.80f, 0.66f}, Texture::Stone},
                               {2.60f, 3.40f, 104.0f, {0.42f, 0.30f, 0.44f}, {0.76f, 0.66f, 0.64f}, Texture::Brick}};

constexpr Rgb Tones[] = {{1.0f, 0.72f, 0.34f}, {1.0f, 0.38f, 0.46f}, {0.40f, 0.86f, 1.0f}, {0.62f, 1.0f, 0.50f}, {0.92f, 0.56f, 1.0f}};

struct Outfit {
    Rgb top, skin, hair;
    int head;  // 0 short hair, 1 cap, 2 afro, 3 bun, 4 beanie, 5 long hair
};
constexpr Outfit Outfits[] = {{{0.88f, 0.28f, 0.26f}, {0.46f, 0.29f, 0.22f}, {0.10f, 0.07f, 0.09f}, 2},
                              {{0.94f, 0.76f, 0.30f}, {0.80f, 0.58f, 0.44f}, {0.36f, 0.20f, 0.14f}, 3},
                              {{0.22f, 0.52f, 0.72f}, {0.58f, 0.38f, 0.28f}, {0.92f, 0.90f, 0.86f}, 1},
                              {{0.32f, 0.62f, 0.42f}, {0.86f, 0.66f, 0.52f}, {0.70f, 0.38f, 0.18f}, 5},
                              {{0.72f, 0.38f, 0.66f}, {0.42f, 0.26f, 0.20f}, {0.16f, 0.10f, 0.12f}, 0},
                              {{0.90f, 0.88f, 0.84f}, {0.66f, 0.44f, 0.32f}, {0.92f, 0.40f, 0.24f}, 4},
                              {{0.96f, 0.52f, 0.24f}, {0.36f, 0.23f, 0.19f}, {0.08f, 0.06f, 0.08f}, 2}};
}  // namespace

void AudioBlockPartyScene::register_properties()
{
    add_property(sensitivity_);
    add_property(hydrant_);
}

void AudioBlockPartyScene::paint_street()
{
    Canvas& cv = street_;
    cv.resize(128, 128);
    // --- blue hour, the last light at the end of the street ---
    for (int y = 0; y < 128; ++y)
        for (int x = 0; x < 128; ++x) {
            const float v = y / VanishY + 0.05f * (grain(x, y, 1) - 0.5f);
            cv.set(x, y,
                   v < 0.55f ? mix({0.10f, 0.13f, 0.36f}, {0.34f, 0.28f, 0.56f}, v / 0.55f)
                             : mix({0.34f, 0.28f, 0.56f}, {1.0f, 0.56f, 0.40f}, (v - 0.55f) / 0.45f));
        }
    paint_cloud_bank(cv, 2, 44, 0.50f, {0.92f, 0.50f, 0.56f}, {0.30f, 0.24f, 0.52f}, 5, 0.75f);
    for (int i = 0; i < 16; ++i)
        cv.set(static_cast<int>(30 + 68 * hash01(i * 7u + 2u)), static_cast<int>(20 * hash01(i * 13u + 4u)), {0.86f, 0.86f, 1.0f});
    // Blocks behind the stage.
    for (int x = 34; x < 94; ++x) {
        const int block = x / 6, top = 36 + static_cast<int>(13 * hash01(block * 37u + 2u));
        for (int y = top; y < 70; ++y) {
            const bool lit = y % 3 == 1 && x % 2 == 0 && grain(x, y, 6) > 0.80f;
            cv.set(x, y, lit ? Rgb{1.0f, 0.76f, 0.44f} : mix({0.36f, 0.24f, 0.46f}, {0.74f, 0.40f, 0.42f}, (y - top) / 34.0f));
        }
    }

    // --- both rows of houses, one pixel at a time through the perspective ---
    for (int y = 0; y < 128; ++y)
        for (int x = 0; x < 128; ++x) {
            const float dx = x + 0.5f - VanishX, dy = y + 0.5f - VanishY;
            const float depth = HalfStreet / std::max(1.0f, std::fabs(dx));
            const float up = -dy * depth;  // height above the horizon, in picture-plane pixels
            const bool left = dx < 0;
            if (depth > 3.4f || up < -EyeHeight)
                continue;
            const auto* side = left ? LeftSide : RightSide;
            const House* h = side;
            for (int k = 0; k < 4; ++k)
                if (depth >= side[k].from && depth < side[k].to)
                    h = &side[k];
            if (up > h->height)
                continue;
            const float seed = h->from * 10.0f + (left ? 0 : 50);
            const float u = (depth - h->from) / (h->to - h->from);  // 0..1 along the front
            const float along = depth * 60.0f, above = up + EyeHeight;
            float f = Painter::texture(h->kind, static_cast<int>(along), 400 - static_cast<int>(up), static_cast<uint32_t>(seed));
            // Light from the street below and from the stage at the end.
            f *= 0.34f + 0.62f * std::exp(-above / 62.0f) + 0.10f * depth;
            Rgb c = tinted(scale(h->wall, f), {1.16f, 0.94f, 0.96f});
            const float down = h->height - up;
            if (down < 3.0f)
                c = scale(h->trim, 0.62f);
            else if (down < 7.0f)
                c = scale(h->trim, static_cast<int>(along) % 5 < 2 ? 0.26f : 0.44f);  // cornice
            if (u < 0.035f || u > 0.97f)
                c = scale(c, 0.55f);
            // Windows: two columns a house, floors every 27 px; doors and shops below.
            const float column = Painting::fract(u * 2.0f), floor_y = std::fmod(above + 2.0f, 29.0f);
            const int floor = static_cast<int>((above + 2.0f) / 29.0f), col = static_cast<int>(u * 2.0f);
            const bool room = grain(static_cast<int>(seed) + col, floor, 8) > 0.34f;
            if (floor >= 1 && down > 9.0f && column > 0.24f && column < 0.78f && floor_y > 6.0f && floor_y < 24.0f) {
                const bool frame = column < 0.29f || column > 0.73f || floor_y < 7.5f || floor_y > 22.6f;
                const bool bar = std::fabs(floor_y - 15.0f) < 0.7f || std::fabs(column - 0.51f) < 0.025f;
                const bool curtain = column < 0.36f || column > 0.66f;
                if (frame)
                    c = scale(h->trim, floor_y < 7.5f ? 0.80f : 0.46f);
                else if (bar)
                    c = scale(h->trim, 0.30f);
                else
                    c = room ? scale(curtain ? Rgb{0.90f, 0.48f, 0.24f} : Rgb{1.0f, 0.76f, 0.42f}, 0.80f + 0.012f * floor_y)
                             : mix({0.12f, 0.14f, 0.32f}, {0.36f, 0.30f, 0.52f}, floor_y / 24.0f);
            }
            else if (floor == 0) {
                if (col == 0 && column > 0.12f && column < 0.92f && above > 2 && above < 21) {
                    const bool frame = column < 0.17f || column > 0.87f || above < 5;
                    c = frame ? scale(h->trim, 0.42f) : scale({1.0f, 0.74f, 0.40f}, 0.96f - 0.016f * above);
                    if (!frame && above < 12 && grain(static_cast<int>(column * 14), static_cast<int>(above / 3), 9) > 0.4f)
                        c = tinted(c, {0.66f, 0.42f, 0.48f});
                }
                else if (col == 1 && column > 0.34f && column < 0.74f && above < 21)
                    c = above > 18.5f ? scale(h->trim, 0.8f) : scale({0.24f, 0.36f, 0.42f}, 0.7f + 0.2f * std::fabs(column - 0.5f));
                if (above > 21 && above < 26 && col == 0)
                    c = scale(static_cast<int>(along / 3.5f) % 2 ? Rgb{0.92f, 0.86f, 0.78f} : Rgb{0.84f, 0.30f, 0.30f}, 0.80f);  // awning
            }
            const float haze = 0.30f * smoothstep(1.2f, 3.4f, depth);
            cv.set(x, y, mix(c, {0.92f, 0.50f, 0.44f}, haze));
        }
    // --- pavement and road, warm towards the stage ---
    for (int y = static_cast<int>(VanishY); y < 128; ++y)
        for (int x = 0; x < 128; ++x) {
            const float dy = y + 0.5f - VanishY, depth = EyeHeight / dy, dx = (x + 0.5f - VanishX) * depth;
            if (depth > 3.4f || std::fabs(dx) > HalfStreet)
                continue;
            const float along = depth * 60.0f;
            const float near_stage = std::exp(-(FarDepth - depth) * 0.95f);
            Rgb c;
            if (std::fabs(dx) > HalfRoad + 2.0f) {
                const bool joint = std::fmod(along, 16.0f) < 1.0f || std::fabs(std::fabs(dx) - 60.0f) < 0.5f * depth;
                c = scale({0.46f, 0.38f, 0.46f}, (joint ? 0.72f : 1.0f) * (0.82f + 0.24f * grain(x, y, 21)));
            }
            else if (std::fabs(dx) > HalfRoad)
                c = {0.62f, 0.52f, 0.54f};
            else {
                c = scale({0.23f, 0.20f, 0.31f}, 0.80f + 0.18f * fbm(dx * 0.1f, along * 0.12f, 22) + 0.20f * grain(x, y, 23));
                if (std::fabs(dx) < 1.4f && std::fmod(along, 34.0f) < 18.0f)
                    c = {0.62f, 0.52f, 0.42f};
            }
            c = plus(c, scale({0.80f, 0.40f, 0.20f}, 0.62f * near_stage));
            cv.set(x, y, {std::min(1.0f, c.r), std::min(1.0f, c.g), std::min(1.0f, c.b)});
        }

    // --- string lights between the houses, the nearest strand hangs lowest ---
    bulbs_.clear();
    int strand = 0;
    for (const float depth : {2.75f, 2.1f, 1.6f, 1.2f, 0.92f}) {
        const float half = HalfStreet / depth, y0 = VanishY - 62.0f / depth, sag = 15.0f / depth;
        const int count = 9 + strand;
        float last = 0;
        for (int x = static_cast<int>(VanishX - half); x <= static_cast<int>(VanishX + half); ++x) {
            const float u = (x - VanishX) / half, y = y0 + sag * (1.0f - u * u);
            const int from = x == static_cast<int>(VanishX - half) ? static_cast<int>(y) : static_cast<int>(last);
            for (int j = std::min(from, static_cast<int>(y)); j <= std::max(from, static_cast<int>(y)); ++j)
                cv.set(x, j, {0.10f, 0.07f, 0.16f});
            last = y;
        }
        for (int i = 0; i < count; ++i) {
            const float u = -1.0f + 2.0f * (i + 0.5f) / count;
            const float x = VanishX + u * half, y = y0 + sag * (1.0f - u * u) + 1.0f;
            if (x > 0 && x < 128 && y > 0)
                bulbs_.push_back({x, y, 2.3f / depth, static_cast<uint8_t>(i * 8 / count), static_cast<uint8_t>((i + strand) % 5)});
        }
        ++strand;
    }
    // Hydrant.
    for (int y = static_cast<int>(HydrantY) - 9; y <= static_cast<int>(HydrantY) + 2; ++y)
        for (int x = static_cast<int>(HydrantX) - 3; x <= static_cast<int>(HydrantX) + 3; ++x) {
            const int j = y - static_cast<int>(HydrantY) + 9, i = std::abs(x - static_cast<int>(HydrantX));
            const bool in = j == 0 ? i < 1 : j < 3 ? i < 3 : j == 3 ? i < 4 : j == 5 || j == 6 ? i < 4 : j > 9 ? i < 4 : i < 3;
            if (in)
                cv.set(x, y, scale({0.94f, 0.24f, 0.20f}, x < HydrantX - 1 ? 1.0f : x > HydrantX + 1 ? 0.52f : 0.80f));
        }
}

void AudioBlockPartyScene::cast_people()
{
    people_.clear();
    bodies_.clear();
    // Rows from the stage to us; everybody looks at the DJ.
    struct Row {
        float y, size;
        int count;
    };
    constexpr Row rows[] = {{82.0f, 0.40f, 8}, {90.0f, 0.56f, 7}, {101.0f, 0.78f, 5}, {117.0f, 1.12f, 4}};
    int id = 0;
    for (const auto& r : rows) {
        const float spread = 17.0f + (r.y - 82.0f) * 1.30f;
        for (int i = 0; i < r.count; ++i) {
            float x = 60.0f + spread * (-1.0f + 2.0f * (i + 0.5f) / r.count) + 5.0f * r.size * (hash01(id * 19u + 3u) - 0.5f);
            if (r.size > 0.7f && x > 96.0f)
                x = 88.0f;  // the water needs room
            people_.push_back(
                {x, r.y + 3.0f * r.size * hash01(id * 23u + 5u), r.size, hash01(id * 29u) * kTau, (id * 3 + id / 4) % 4, id * 5 % 7});
            ++id;
        }
    }
    for (const auto& p : people_)
        bodies_.push_back(cut_out(
            [&](Canvas& cv) {
                const auto& o = Outfits[p.look];
                const float s = p.size * 1.0f, x = 32.0f, y = 24.0f;  // the neck
                const float dim = 0.50f + 0.18f * (1.2f - p.size);
                const Rgb top = scale(o.top, dim), skin = scale(o.skin, dim), hair = scale(o.hair, dim);
                // Legs, back with a lit rim along the shoulders, neck.
                cv.capsule(x - 3.4f * s, y + 24 * s, 3.2f * s, x - 4.0f * s, y + 44 * s, 2.6f * s,
                           scale({0.24f, 0.26f, 0.44f}, dim * 1.3f));
                cv.capsule(x + 3.4f * s, y + 24 * s, 3.2f * s, x + 4.0f * s, y + 44 * s, 2.6f * s,
                           scale({0.20f, 0.22f, 0.38f}, dim * 1.3f));
                cv.capsule(x - 4.6f * s, y + 5 * s, 4.0f * s, x - 3.0f * s, y + 23 * s, 4.4f * s, top);
                cv.capsule(x + 4.6f * s, y + 5 * s, 4.0f * s, x + 3.0f * s, y + 23 * s, 4.4f * s, scale(top, 0.86f));
                cv.capsule(x, y + 5 * s, 4.4f * s, x, y + 23 * s, 5.0f * s, scale(top, 0.94f));
                if (p.size > 0.7f) {
                    cv.capsule(x, y + 9 * s, 0.4f, x + 0.6f, y + 24 * s, 0.4f, scale(top, 0.72f));  // folds
                    cv.capsule(x - 3 * s, y + 18 * s, 0.4f, x - 1.6f * s, y + 24 * s, 0.4f, scale(top, 0.74f));
                }
                cv.capsule(x, y + 1 * s, 2.0f * s, x, y - 2 * s, 2.0f * s, scale(skin, 0.8f));
                const float hy = y - 6.2f * s, r = 4.3f * s;
                cv.ellipse(x, hy, r, r * 1.12f, 0, skin);
                switch (o.head) {
                    case 1:
                        cv.ellipse(x, hy - 1.2f * s, r * 1.06f, r * 0.96f, 0, hair);
                        cv.capsule(x - 2.4f * s, hy + 1.8f * s, 0.8f * s, x + 2.4f * s, hy + 1.8f * s, 0.8f * s, scale(hair, 0.7f));
                        break;
                    case 2:
                        cv.ellipse(x, hy - 1.6f * s, r * 1.50f, r * 1.40f, 0, hair);
                        break;
                    case 3:
                        cv.ellipse(x, hy - 0.4f * s, r * 1.06f, r * 1.12f, 0, hair);
                        cv.ellipse(x, hy - 5.8f * s, 2.3f * s, 2.0f * s, 0, scale(hair, 1.2f));
                        break;
                    case 4:
                        cv.ellipse(x, hy - 1.4f * s, r * 1.10f, r * 1.04f, 0, hair);
                        cv.ellipse(x, hy - 5.8f * s, 1.5f * s, 1.4f * s, 0, scale(hair, 1.3f));
                        break;
                    case 5:
                        cv.capsule(x, hy, r * 1.10f, x, hy + 7.0f * s, r * 0.92f, hair);
                        cv.capsule(x - 1.4f * s, hy - 2 * s, 0.5f, x - 1.6f * s, hy + 8 * s, 0.5f, scale(hair, 1.4f));
                        break;
                    default:
                        cv.ellipse(x, hy - 0.8f * s, r * 1.02f, r * 1.04f, 0, hair);
                        break;
                }
            },
            64, 90));
}

void AudioBlockPartyScene::draw_stage(Rgb light)
{
    Canvas& cv = frame_;
    const float push = std::clamp(cone_ * 5.0f, -0.3f, 1.3f);
    // Backlight fans out behind the DJ.
    cv.glow(64.0f, 58.0f, 34.0f, mix(light, {1.0f, 0.70f, 0.40f}, 0.45f), 0.16f + 0.16f * beat_.v);
    // A dark cloth behind the DJ, lit from below.
    for (int y = 44; y < 73; ++y)
        for (int x = 47; x < 81; ++x) {
            const float fold = 0.80f + 0.20f * std::sin(x * 0.9f), low = smoothstep(46.0f, 74.0f, static_cast<float>(y));
            cv.set(x, y, plus(scale({0.24f, 0.12f, 0.30f}, fold), scale(light, fold * low * (0.22f + 0.20f * beat_.v))));
        }
    fill(cv, 46, 43, 81, 43, {0.70f, 0.54f, 0.56f});
    for (int k = 0; k < 6; ++k) {
        const float a = -kPi * 0.5f + (k - 2.5f) * 0.27f + 0.10f * std::sin(bars_ * 0.8f + k * 1.3f);
        const Rgb c = mix(light, Tones[static_cast<size_t>(k % 5)], 0.5f);
        const float level = 0.05f + 0.10f * spectrum_.band(k / 6.0f, (k + 1) / 6.0f) + 0.05f * drop_.v;
        for (float r = 18.0f; r < 50.0f; r += 0.8f) {
            const float w = 0.6f + r * 0.055f, x = 64.0f + std::cos(a) * r, y = 60.0f + std::sin(a) * r;
            for (int i = static_cast<int>(-w); i <= static_cast<int>(w); ++i)
                cv.add(static_cast<int>(x) + i, static_cast<int>(y), c, level * (1.0f - r / 52.0f));
        }
    }
    // Platform, canopy, stacks.
    fill(cv, 40, 73, 87, 77, {0.16f, 0.10f, 0.18f});
    fill(cv, 40, 73, 87, 73, {0.92f, 0.58f, 0.36f});
    for (int side : {-1, 1})
        for (int cab = 0; cab < 2; ++cab) {
            const int cx = 64 + side * 18, y0 = 49 + cab * 12;
            fill(cv, cx - 6, y0, cx + 5, y0 + 11, {0.17f, 0.13f, 0.20f});
            fill(cv, cx - 6, y0, cx + 5, y0, {0.50f, 0.36f, 0.40f});
            for (int j = 0; j < 10; ++j)
                for (int i = 0; i < 10; ++i) {
                    const float ux = i - 4.5f, uy = j - 4.5f, d = std::sqrt(ux * ux + uy * uy), r = 4.2f + 0.6f * push;
                    if (d > r)
                        continue;
                    const Rgb c = d < 1.6f + 0.5f * push ? mix({0.60f, 0.48f, 0.50f}, {1.0f, 0.88f, 0.66f}, kick_.v)
                                  : d > r - 1.0f         ? mix({0.58f, 0.46f, 0.48f}, light, 0.3f + 0.7f * kick_.v)
                                                         : scale({0.32f, 0.24f, 0.32f}, 1.0f + 0.8f * std::max(0.0f, push));
                    cv.set(cx - 5 + i, y0 + 1 + j, c);
                }
        }
    // The DJ: headphones, one hand up on the beat, straight up after a drop.
    const float nod = beat_.v * 1.6f, hy = 55.5f + nod;
    const Rgb shirt{0.98f, 0.92f, 0.82f}, skin{0.58f, 0.36f, 0.27f};
    cv.capsule(61.5f, 63.0f + nod * 0.4f, 2.4f, 62.0f, 70.0f, 2.4f, shirt);
    cv.capsule(66.5f, 63.0f + nod * 0.4f, 2.4f, 66.0f, 70.0f, 2.4f, scale(shirt, 0.84f));
    cv.ellipse(64.0f, hy, 2.9f, 3.2f, 0, skin);
    cv.capsule(61.8f, hy - 2.0f, 1.1f, 66.2f, hy - 2.0f, 1.1f, {0.92f, 0.30f, 0.30f});
    cv.set(60, static_cast<int>(hy), {0.2f, 0.9f, 1.0f}), cv.set(67, static_cast<int>(hy), {0.2f, 0.9f, 1.0f});
    const float raise = std::max(beat_.v * 0.85f, drop_.v > 0.3f ? 1.0f : 0.0f);
    cv.capsule(68.0f, 62.5f, 1.3f, 70.5f + raise, 66.0f - raise * 12.0f, 1.0f, scale(shirt, 0.9f));
    cv.ellipse(70.8f + raise, 65.0f - raise * 13.0f, 1.3f, 1.3f, 0, skin);
    cv.capsule(60.0f, 63.0f, 1.3f, 57.5f + std::sin(bars_) * 1.0f, 68.0f, 1.0f, scale(shirt, 0.9f));
    // Desk with a strip of level lights.
    fill(cv, 53, 68, 74, 72, {0.24f, 0.14f, 0.24f});
    fill(cv, 53, 68, 74, 68, {0.96f, 0.72f, 0.48f});
    for (int i = 0; i < 10; ++i) cv.set(54 + i * 2, 70, scale(light, 0.25f + 0.75f * spectrum_.band(i / 10.0f, (i + 1) / 10.0f)));
}

void AudioBlockPartyScene::draw_person(const Person& p, size_t index, Rgb light)
{
    const float s = p.size, energy = spectrum_.level;
    const float swing = std::sin(bars_ * 0.5f + p.phase * 0.25f), step = std::fabs(std::sin(bars_ * 0.5f + p.phase * 0.12f));
    float bob = 2.2f * beat_.v, sway = 1.6f * swing;
    if (p.move == 1)
        bob = 2.6f * step, sway = 3.0f * swing;
    else if (p.move == 3)
        sway = 2.4f * swing;
    bob += drop_.v * 3.0f * std::max(0.0f, std::sin(bars_ + p.phase));  // everybody jumps after a drop
    const int x = static_cast<int>(std::lround(p.x + sway * s)), y = static_cast<int>(std::lround(p.y - bob * s));
    const auto& o = Outfits[p.look];
    const float dim = 0.50f + 0.18f * (1.2f - s);
    const Rgb sleeve = scale(o.top, dim * 0.92f), skin = scale(o.skin, dim * 1.1f);
    // Arms go up with the energy; some dancers keep theirs up.
    const bool up = p.move == 2 || drop_.v > 0.35f || (p.move == 3 && energy > 0.25f);
    const float pump = 3.0f * beat_.v;
    auto arm = [&](int side, float wave) {
        const float sx = x + side * 6.6f * s, sy = y + 5.0f * s;
        const float hx = x + side * 8.5f * s + wave * s, hy = y - (14.0f + pump) * s;
        const float ex = (sx + hx) * 0.5f + side * 2.6f * s, ey = (sy + hy) * 0.5f + 1.0f * s;
        frame_.capsule(sx, sy, 2.3f * s, ex, ey, 1.9f * s, sleeve);
        frame_.capsule(ex, ey, 1.7f * s, hx, hy, 1.4f * s, skin);
        frame_.ellipse(hx, hy - 1.0f * s, 1.9f * s, 2.0f * s, 0, scale(skin, 1.15f));
    };
    if (up) {
        const float wave = p.move == 3 ? 4.0f * swing : 0.0f;
        arm(1, wave);
        if (p.move == 2 || drop_.v > 0.35f)
            arm(-1, wave);
    }
    const auto& body = bodies_[index];
    body.stamp(frame_, x - 32, y - 24);
    // The stage light catches heads and shoulders.
    const Rgb rim = scale(mix(light, {1.0f, 0.78f, 0.50f}, 0.4f), 0.46f + 0.34f * beat_.v);
    for (int i = 0; i < body.w; ++i) {
        const int px = body.x + x - 32 + i;
        for (int j = 0; j < body.h * 2 / 3; ++j)
            if (body.at(i, j)[3] > 0.6f) {
                frame_.add(px, body.y + y - 24 + j, rim, 1.0f);
                if (s > 0.7f)
                    frame_.add(px, body.y + y - 23 + j, rim, 0.35f);
                break;
            }
    }
}

void AudioBlockPartyScene::draw_hydrant(float dt, float energy)
{
    const float power = 0.80f + 0.35f * energy + 0.30f * kick_.v;
    if (hydrant_->get()) {
        waterClock_ = std::min(waterClock_ + dt * (110.0f + 130.0f * energy + 160.0f * drop_.v), 12.0f);
        for (; waterClock_ > 1.0f && water_.size() < 180; waterClock_ -= 1.0f)
            water_.push_back({HydrantX - 4.0f, HydrantY - 4.0f, -(25.0f + rnd() * 13.0f) * power, -(32.0f + rnd() * 13.0f) * power, 1.6f});
        // A solid jet before it breaks up.
        for (float t = 0.0f; t < 0.34f; t += 0.012f) {
            const float x = HydrantX - 4.0f - 32.0f * power * t, y = HydrantY - 4.0f - 40.0f * power * t + 31.0f * t * t;
            frame_.blend(static_cast<int>(x), static_cast<int>(y), {0.82f, 0.94f, 1.0f}, 0.9f - 2.0f * t);
            frame_.blend(static_cast<int>(x), static_cast<int>(y) + 1, {0.56f, 0.76f, 0.98f}, 0.8f - 2.0f * t);
        }
    }
    const Rgb spray = mix({0.72f, 0.86f, 1.0f}, hue(palette_.value, 0.4f, 1.0f), 0.3f);
    for (auto& w : water_) {
        w.vy += 62.0f * dt;
        w.x += w.vx * dt;
        w.y += w.vy * dt;
        w.life -= dt;
        if (w.y > 118.0f && w.vy > 0.0f)
            w.vy *= -0.2f, w.vx *= 0.4f, w.life = std::min(w.life, 0.2f);
        frame_.blend(static_cast<int>(w.x), static_cast<int>(w.y), spray, std::min(0.62f, w.life * 1.4f));
    }
    std::erase_if(water_, [](const Drop& w) { return w.life <= 0.0f; });
    if (hydrant_->get())  // a wet patch mirrors the lights
        for (int y = 113; y < 126; ++y)
            for (int x = 70; x < 124; ++x) {
                const float u = (x - 96.0f) / 27.0f, v = (y - 119.0f) / 7.0f, a = 1.0f - u * u - v * v;
                if (a > 0.0f && std::sin(x * 0.9f + 3.0f * std::sin(y * 1.1f + time_ * 2.0f)) > 0.25f)
                    frame_.add(x, y, mix(hue(palette_.value, 0.5f, 1.0f), {0.6f, 0.8f, 1.0f}, 0.4f), 0.26f * a);
            }
}

bool AudioBlockPartyScene::render(rgb_matrix::FrameCanvas* canvas)
{
    AudioState::Snapshot audio;
    float dt = 0;
    canvas->Clear();
    if (!begin_frame(audio, dt))
        return false;
    if (street_.w == 0) {
        paint_street();
        cast_people();
    }
    spectrum_.update(audio, dt, 0.04f, 0.22f);
    const float kick = feature(audio, AudioProtocol::Feature::Kick);
    const float bass = spectrum_.band(0.0f, 0.18f), energy = spectrum_.level;
    if (events_.beatHit) {
        beat_.hit(0.6f + 0.4f * kick);
        ++beats_;
    }
    if (events_.onsetHit && kick > 0.35f)
        kick_.hit(kick);
    if (events_.dropHit) {
        drop_.hit();
        palette_.next();
        for (int i = 0; i < 46 && confetti_.size() < 90; ++i) {
            confetti_.push_back({40.0f + rnd() * 48.0f, 24.0f + rnd() * 26.0f});
            fall_.push_back(8.0f + rnd() * 12.0f);
        }
    }
    if (events_.sectionHit)
        palette_.next();
    beat_.decay(dt, 0.2f);
    kick_.decay(dt, 0.2f);
    drop_.decay(dt, 2.6f);
    palette_.update(dt, 1.5f);
    // The tempo is NaN until the analyser locks on.
    const float bpm = audio.feature(AudioProtocol::Feature::Bpm);
    bars_ =
        std::fmod(bars_ + dt * kTau * (std::isfinite(bpm) && bpm > 1.0f ? std::clamp(bpm, 70.0f, 180.0f) : 90.0f) / 60.0f, kTau * 64.0f);
    coneVel_ += ((kick_.v * 1.4f + bass * 0.5f) * 50.0f - cone_ * 280.0f - coneVel_ * 16.0f) * dt;
    cone_ += coneVel_ * dt;

    const Rgb light = hue(palette_.value, 0.62f, 1.0f);
    frame_ = street_;
    draw_stage(light);
    // Light of the stage runs up the road and over the house fronts.
    frame_.glow(64.0f, 84.0f, 34.0f, light, 0.10f + 0.20f * beat_.v);

    // --- string lights: neighbours share a band, a wave runs on every beat ---
    for (const auto& b : bulbs_) {
        const float band = spectrum_.band(b.band / 8.0f, (b.band + 1) / 8.0f);
        const float wave = beats_ % 8 == b.band ? 0.5f * beat_.v : 0.0f, on = std::min(1.0f, 0.42f + 0.60f * band + wave + 0.3f * drop_.v);
        const Rgb& c = Tones[b.tone];
        frame_.glow(b.x, b.y, 3.0f + 3.2f * b.size, c, 0.55f * on);
        frame_.ellipse(b.x, b.y, std::max(0.8f, b.size * 0.75f), std::max(0.9f, b.size * 0.9f), 0, mix(c, {1.0f, 0.96f, 0.84f}, 0.5f * on),
                       0.35f + 0.65f * on);
    }
    // --- the crowd, back to front; the hydrant sprays between the last rows ---
    for (size_t i = 0; i < people_.size(); ++i) {
        if (i == 15)
            draw_hydrant(dt, energy);
        draw_person(people_[i], i, light);
    }
    for (size_t i = 0; i < confetti_.size(); ++i) {
        auto& c = confetti_[i];
        c.y += fall_[i] * dt;
        c.x += std::sin(time_ * 3.0f + i) * 6.0f * dt;
        frame_.blend(static_cast<int>(c.x), static_cast<int>(c.y), Tones[i % 5], std::sin(time_ * 7.0f + i * 1.7f) > -0.3f ? 0.95f : 0.35f);
    }
    for (size_t i = confetti_.size(); i-- > 0;)
        if (confetti_[i].y > 112.0f) {
            confetti_[i] = confetti_.back(), fall_[i] = fall_.back();
            confetti_.pop_back(), fall_.pop_back();
        }
    show(frame_);
    present_picture(canvas);
    return true;
}

SceneDescriptor AudioBlockPartyScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "block_party";
    d.tags = {"music",          "street",      "dusk",           "urban",        "crowd",      "summer",
              "audio-reactive", "beat-driven", "music-showcase", "style:hiphop", "style:party"};
    d.intensity = 0.55f;
    d.motion = 0.5f;
    d.music_affinity = 1.0f;
    d.performance_cost = 0.4f;
    return d;
}
}  // namespace Scenes
