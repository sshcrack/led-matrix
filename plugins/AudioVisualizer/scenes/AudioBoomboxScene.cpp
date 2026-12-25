#include <array>

#include "MusicVistaScenes.h"

namespace Scenes {
using namespace Painting;
using AudioKit::feature;
using Painting::Point;
using Painting::Rgb;

namespace {
// The box at rest; it stands on the coping of a rooftop wall.
constexpr int BoxL = 9, BoxR = 118, BoxT = 50, BoxB = 101;
constexpr int Coping = 101, Bricks = 110;
constexpr float WooferY = 80.0f, WooferL = 32.5f, WooferR = 95.5f, WooferR0 = 18.0f, ConeR = 14.0f;
constexpr int EqX = 53, EqY = 97, EqBars = 7, EqRows = 6;
constexpr int DialX0 = 38, DialX1 = 89, DialY0 = 54, DialY1 = 58;
constexpr Rgb Sunlight{1.0f, 0.74f, 0.42f};

// The sun stands low on the left: everything is warm there and cooler on the right.
Rgb golden(Rgb c, float x)
{
    const float t = std::clamp(x / 128.0f, 0.0f, 1.0f);
    return tinted(c, mix({1.18f, 1.02f, 0.84f}, {0.90f, 0.84f, 0.92f}, t));
}
}  // namespace

void AudioBoomboxScene::register_properties()
{
    add_property(sensitivity_);
    add_property(timing_.bpm);
    add_property(pump_);
}

void AudioBoomboxScene::paint_rooftop()
{
    Canvas& cv = backdrop_;
    cv.resize(128, 128);
    windows_.clear();
    // --- sky: teal above, apricot towards the roofs, a glow where the sun goes down ---
    for (int y = 0; y < Coping; ++y)
        for (int x = 0; x < 128; ++x) {
            const float v = y / 58.0f + 0.05f * (grain(x, y, 2) - 0.5f);
            Rgb c = v < 0.45f ? mix({0.20f, 0.42f, 0.56f}, {0.62f, 0.62f, 0.60f}, v / 0.45f)
                              : mix({0.62f, 0.62f, 0.60f}, {1.0f, 0.70f, 0.40f}, (v - 0.45f) / 0.55f);
            const float d = std::hypot(x - 2.0f, (y - 40.0f) * 1.15f);
            c = plus(c, scale({0.55f, 0.36f, 0.12f}, std::exp(-d / 26.0f)));
            cv.set(x, y, {std::min(1.0f, c.r), std::min(1.0f, c.g), std::min(1.0f, c.b)});
        }
    paint_cloud_bank(cv, -8, 34, 0.50f, {1.0f, 0.80f, 0.58f}, {0.62f, 0.50f, 0.56f}, 21, 0.85f);
    paint_cloud_bank(cv, 22, 46, 0.55f, {1.0f, 0.76f, 0.46f}, {0.84f, 0.52f, 0.46f}, 33, 0.7f);

    // --- skyline: far blocks in the haze, nearer ones with a sunny left side ---
    for (int x = 0; x < 128; ++x) {
        const int block = x / 7;
        const int top = 35 + static_cast<int>(11 * hash01(block * 71u + 5u));
        for (int y = top; y < Coping; ++y)
            cv.blend(x, y, mix({0.80f, 0.52f, 0.46f}, {0.98f, 0.68f, 0.44f}, (y - 30) / 30.0f), 0.85f);
    }
    struct Block {
        int x0, x1, top;
        Rgb wall;
    };
    static constexpr Block blocks[] = {{-2, 7, 26, {0.60f, 0.34f, 0.28f}},   {27, 39, 30, {0.46f, 0.32f, 0.36f}},
                                       {40, 50, 17, {0.58f, 0.40f, 0.36f}},  {51, 61, 27, {0.42f, 0.30f, 0.38f}},
                                       {64, 78, 9, {0.50f, 0.36f, 0.42f}},   {79, 88, 24, {0.60f, 0.38f, 0.32f}},
                                       {90, 101, 15, {0.42f, 0.32f, 0.42f}}, {104, 114, 31, {0.52f, 0.34f, 0.34f}},
                                       {115, 130, 20, {0.40f, 0.28f, 0.38f}}};
    int index = 0;
    for (const auto& b : blocks) {
        const int face = b.x0 + (b.x1 - b.x0) / 3;  // sunny side | shaded front
        for (int y = b.top; y < Coping; ++y)
            for (int x = b.x0; x <= b.x1; ++x) {
                const float haze = std::clamp((y - 18) / 60.0f, 0.0f, 0.55f);
                float f = 0.92f + 0.14f * soft_noise(x * 0.4f, y * 0.3f, 7);
                Rgb c = x < face ? tinted(scale(b.wall, 1.55f), {1.15f, 0.95f, 0.66f}) : scale(b.wall, 0.92f);
                if (y == b.top)
                    f *= 1.35f;
                cv.set(x, y, mix(scale(c, f), {0.98f, 0.66f, 0.42f}, haze));
            }
        for (int y = b.top + 3; y < 97; y += 3)
            for (int x = face + 1; x < b.x1; x += 2) {
                if (x < 0 || x > 127)
                    continue;
                cv.set(x, y, mix(scale(b.wall, 0.55f), {0.98f, 0.66f, 0.42f}, 0.25f));
                if ((y < 50 || x < BoxL || x > BoxR) && grain(x, y, 44) > 0.34f)
                    windows_.push_back({static_cast<uint8_t>(x), static_cast<uint8_t>(y), static_cast<uint8_t>(index * 3 % 9),
                                    static_cast<uint8_t>(std::max(0, (49 - y) / 3))});
            }
        ++index;
    }
    // A spire and roof clutter.
    fill(cv, 71, 1, 71, 8, {0.48f, 0.32f, 0.38f});
    fill(cv, 94, 11, 97, 14, {0.40f, 0.29f, 0.36f});
    fill(cv, 43, 14, 46, 16, {0.66f, 0.42f, 0.32f});

    // --- the wooden water tower on the left ---
    for (int x : {10, 16, 23}) fill(cv, x, 34, x, 60, {0.24f, 0.15f, 0.15f});
    for (int i = 0; i < 13; ++i) {
        cv.set(10 + i, 36 + i, {0.30f, 0.19f, 0.17f});
        cv.set(23 - i, 36 + i, {0.30f, 0.19f, 0.17f});
    }
    fill(cv, 7, 33, 26, 34, {0.34f, 0.21f, 0.18f});
    for (int y = 14; y <= 32; ++y)
        for (int x = 8; x <= 25; ++x) {
            const float u = (x - 8) / 17.0f;
            float f = 1.30f - 0.95f * u + 0.18f * grain(x / 2, 1, 5) + 0.10f * (grain(x, y, 6) - 0.5f);
            if (x % 2 == 1)
                f *= 0.86f;
            if (y == 18 || y == 24 || y == 30)
                f *= 0.62f;  // iron hoops
            cv.set(x, y, scale({0.66f, 0.36f, 0.22f}, f));
        }
    for (int y = 6; y <= 13; ++y)
        for (int x = 16 - (y - 5) * 10 / 8; x <= 17 + (y - 5) * 10 / 8; ++x)
            cv.set(x, y, scale({0.52f, 0.29f, 0.24f}, 1.45f - 0.05f * (x - 6) + 0.12f * grain(x, y, 8)));

    // --- the wall it stands on: a stone coping over old bricks ---
    for (int y = Coping - 3; y < 128; ++y)
        for (int x = 0; x < 128; ++x) {
            Rgb c;
            if (y < Bricks) {
                const float slab = (x + 9) % 43 == 0 ? 0.62f : 1.0f;
                const float top = y < Bricks - 3 ? 1.0f : y == Bricks - 3 ? 1.14f : 0.66f;
                c = scale({0.80f, 0.68f, 0.54f}, slab * top * (0.84f + 0.22f * fbm(x * 0.12f, y * 0.4f, 11) + 0.10f * (grain(x, y, 12))));
            }
            else {
                const float shade = y == Bricks ? 0.48f : y == Bricks + 1 ? 0.72f : 1.0f;  // under the slab
                const float moss = smoothstep(0.62f, 0.75f, soft_noise(x * 0.09f, y * 0.2f, 14));
                c = scale({0.64f, 0.31f, 0.22f}, shade * Painter::texture(Texture::Brick, x, y, 15));
                c = mix(c, scale({0.40f, 0.36f, 0.20f}, shade), 0.35f * moss);
            }
            cv.set(x, y, golden(c, static_cast<float>(x)));
        }
    // The box throws a long shadow to the right.
    for (int y = Coping - 1; y < Bricks - 2; ++y)
        for (int x = BoxL + 1; x < 128; ++x) {
            const float a = 0.62f * (1.0f - smoothstep(118.0f, 134.0f, x + (y - Coping) * 0.5f));
            cv.blend(x, y, {0.22f, 0.12f, 0.16f}, a);
        }

    motes_.clear();
    for (int i = 0; i < 22; ++i) motes_.push_back({rnd() * 128.0f, rnd() * 96.0f});
    pigeons_ = {{19.0f, static_cast<float>(BoxT), false, true, 0.0f}, {81.0f, 39.0f, true, true, 1.4f}, {123.0f, 101.0f, true, false, 2.6f}};
}

void AudioBoomboxScene::paint_box()
{
    body_ = cut_out([](Canvas& cv) {
        const Rgb teal{0.09f, 0.46f, 0.47f}, cream{0.94f, 0.83f, 0.62f}, dark{0.10f, 0.09f, 0.12f};
        // Handle: chrome posts and a padded grip. Antenna behind it.
        cv.capsule(108.0f, 50.0f, 0.7f, 121.5f, 9.0f, 0.4f, {0.92f, 0.84f, 0.76f});
        cv.ellipse(121.7f, 8.5f, 1.4f, 1.4f, 0, {1.0f, 0.92f, 0.80f});
        for (int side : {0, 1}) {
            const int x = side ? 96 : 28;
            fill(cv, x, 40, x + 3, BoxT, {0.62f, 0.56f, 0.56f});
            fill(cv, x, 40, x, BoxT, {0.98f, 0.88f, 0.74f});
        }
        for (int y = 38; y <= 43; ++y)
            for (int x = 27; x <= 100; ++x) {
                if ((x == 27 || x == 100) && (y == 38 || y == 43))
                    continue;
                const bool grip = x > 40 && x < 87;
                const float f = (y == 38 ? 1.9f : y == 39 ? 1.4f : y == 43 ? 0.55f : 1.0f) * (grip && x % 3 == 0 ? 0.72f : 1.0f);
                cv.set(x, y, golden(scale(grip ? Rgb{0.24f, 0.19f, 0.22f} : Rgb{0.58f, 0.53f, 0.54f}, f), static_cast<float>(x)));
            }
        // Keys on the top edge.
        for (int k = 0; k < 6; ++k) {
            const int x = 44 + k * 7;
            const Rgb key = k == 1 ? Rgb{0.92f, 0.32f, 0.20f} : cream;
            fill(cv, x, BoxT - 3, x + 4, BoxT - 1, golden(scale(key, 0.82f), static_cast<float>(x)));
            fill(cv, x, BoxT - 3, x + 4, BoxT - 3, golden(scale(key, 1.06f), static_cast<float>(x)));
        }
        // Body with rounded corners, a cream top panel and a worn lower edge.
        for (int y = BoxT; y <= BoxB; ++y)
            for (int x = BoxL; x <= BoxR; ++x) {
                const int cx = std::min(x - BoxL, BoxR - x), cy = std::min(y - BoxT, BoxB - y);
                if (cx + cy < 3 && !(cx + cy == 2 && cx == 1))
                    continue;
                const bool panel = y > BoxT + 1 && y < BoxT + 11 && cx > 1;
                float f = 1.05f - 0.26f * (y - BoxT) / (BoxB - BoxT) + 0.07f * (grain(x, y, 3) - 0.5f);
                Rgb c = panel ? cream : teal;
                if (y == BoxT)
                    f = 2.0f;
                else if (x == BoxL)
                    f *= 1.7f;
                else if (x == BoxR || y == BoxB)
                    f *= 0.45f;
                else if (y == BoxT + 11 || y == BoxT + 1)
                    f *= 0.55f;
                if (y == 96 || y == 97) {
                    c = y == 96 ? Rgb{0.96f, 0.52f, 0.18f} : Rgb{0.98f, 0.76f, 0.30f};  // racing stripes
                }
                cv.set(x, y, golden(scale(c, f), static_cast<float>(x)));
            }
        // Tuner glass and two knobs.
        fill(cv, DialX0 - 1, DialY0 - 1, DialX1 + 1, DialY1 + 1, dark);
        for (int k : {0, 1, 2, 3}) {
            const float x = (k < 2 ? 17.5f : 97.5f) + (k % 2) * 10.0f;
            cv.ellipse(x + 0.6f, 57.0f, 3.8f, 3.8f, 0, {0.45f, 0.32f, 0.26f});
            cv.ellipse(x, 56.2f, 3.4f, 3.4f, 0, {0.30f, 0.26f, 0.30f});
            cv.ellipse(x - 0.4f, 55.8f, 2.1f, 2.1f, 0, {0.84f, 0.76f, 0.70f});
            cv.capsule(x, 56.0f, 0.4f, x + (k % 2 ? 1.6f : -1.2f), 53.8f, 0.4f, {0.88f, 0.28f, 0.16f});
        }
        // Cassette bay and the frame of the light bars.
        fill(cv, 52, 63, 76, 81, dark);
        fill(cv, 52, 82, 76, 82, {0.42f, 0.64f, 0.60f});
        fill(cv, 53, 64, 75, 80, {0.20f, 0.16f, 0.18f});
        fill(cv, 55, 66, 73, 78, {0.92f, 0.80f, 0.58f});
        fill(cv, 55, 66, 73, 67, {0.94f, 0.40f, 0.24f});
        fill(cv, 55, 77, 73, 78, {0.30f, 0.52f, 0.52f});
        fill(cv, EqX - 1, 84, EqX + 23, 95, dark);
        // Stickers that say who owns it: a star, a smile.
        static constexpr const char* star[] = {"...#...", "...#...", "#######", ".#####.", "..###..", ".##.##.", ".#...#."};
        for (int j = 0; j < 7; ++j)
            for (int i = 0; i < 7; ++i)
                if (star[j][i] == '#')
                    cv.set(12 + i, 63 + j, {1.0f, 0.80f, 0.26f});
        cv.ellipse(113.5f, 65.5f, 3.3f, 3.3f, 0, {0.98f, 0.52f, 0.46f});
        cv.set(112, 64, dark), cv.set(114, 64, dark);
        cv.set(111, 66, dark), cv.set(112, 67, dark), cv.set(113, 67, dark), cv.set(114, 67, dark), cv.set(115, 66, dark);
    });
    box_.resize(128, 128);
    for (int j = 0; j < body_.h; ++j)
        for (int i = 0; i < body_.w; ++i) {
            const float* c = body_.at(i, j);
            box_.set(body_.x + i, body_.y + j, {c[0], c[1], c[2]});
        }
}

// Cones, tape, light bars, needle: they cover the same pixels every frame.
void AudioBoomboxScene::draw_moving_parts(float push)
{
    Canvas& cv = box_;
    const float out = std::max(0.0f, push);
    for (const float cx : {WooferL, WooferR}) {
        const float rc = ConeR + 1.3f * push, cap = 4.6f + 1.7f * push;
        const float warm = cx < 64 ? 1.08f : 0.86f;
        for (int y = static_cast<int>(WooferY - WooferR0); y <= static_cast<int>(WooferY + WooferR0); ++y)
            for (int x = static_cast<int>(cx - WooferR0); x <= static_cast<int>(cx + WooferR0); ++x) {
                const float ux = x + 0.5f - cx, uy = y + 0.5f - WooferY, d2 = ux * ux + uy * uy;
                if (d2 > WooferR0 * WooferR0)
                    continue;
                const float d = std::sqrt(d2), facing = d > 0.5f ? -(ux + 0.8f * uy) / (d * 1.28f) : 0.0f;  // -1..1, to the sun
                Rgb c;
                if (d > WooferR0 - 1.9f)
                    c = mix({0.34f, 0.27f, 0.32f}, {1.0f, 0.92f, 0.78f}, 0.5f + 0.5f * facing);  // chrome ring
                else if (d > rc + 1.6f)
                    c = {0.09f, 0.08f, 0.10f};
                else if (d > rc)
                    c = scale({0.24f, 0.19f, 0.21f}, 0.9f + 0.7f * facing * (0.4f + out));  // rubber
                else if (d > cap) {
                    // Woven cone, a dish: the far side catches the sun.
                    const float t = (d - cap) / (rc - cap), ridge = static_cast<int>(d - push) % 3 == 0 ? 0.82f : 1.0f;
                    const float weave = (x + y) % 2 ? 0.93f : 1.05f;
                    c = scale({0.93f, 0.50f, 0.17f}, ridge * weave * (0.60f - 0.34f * facing + 0.26f * t + 0.30f * out));
                }
                else {
                    const float hx = ux + cap * 0.35f, hy = uy + cap * 0.35f;
                    const float shine = std::max(0.0f, 1.0f - (hx * hx + hy * hy) / (cap * cap * 0.5f));
                    c = plus(scale({0.36f, 0.24f, 0.26f}, 1.0f + 0.5f * facing), scale({0.75f, 0.66f, 0.54f}, shine));
                }
                cv.set(x, y, scale(c, warm));
            }
        for (int k = 0; k < 4; ++k) {  // bolts on the ring
            const float a = kPi * (0.25f + 0.5f * k);
            cv.set(static_cast<int>(cx + std::cos(a) * 17.0f), static_cast<int>(WooferY + std::sin(a) * 17.0f), {0.24f, 0.18f, 0.22f});
        }
    }
    // Tuner: a warm scale and a red needle.
    const int needle = DialX0 + 4 + static_cast<int>((DialX1 - DialX0 - 8) * (0.5f + 0.5f * std::sin(time_ * 0.16f)));
    const float dial = 0.80f + 0.20f * beat_.v;
    for (int y = DialY0; y <= DialY1; ++y)
        for (int x = DialX0; x <= DialX1; ++x) {
            const bool tick = (x - DialX0) % 4 == 1 && y < DialY0 + ((x - DialX0) % 12 == 1 ? 3 : 2);
            cv.set(x, y,
                   x == needle ? Rgb{1.0f, 0.22f, 0.12f}
                   : tick      ? Rgb{0.44f, 0.20f, 0.08f}
                               : scale({1.0f, 0.78f, 0.40f}, dial * (1.0f - 0.06f * (y - DialY0))));
        }
    // Reels of the tape.
    fill(cv, 57, 69, 71, 75, {0.18f, 0.13f, 0.14f});
    for (int r = 0; r < 2; ++r) {
        const float cx = 60.5f + r * 7.0f, cy = 72.5f;
        cv.ellipse(cx, cy, 3.2f, 3.2f, 0, {0.98f, 0.92f, 0.80f});
        for (int k = 0; k < 3; ++k) {
            const float a = reel_ + k * kTau / 3.0f;
            cv.set(static_cast<int>(cx + std::cos(a) * 1.8f), static_cast<int>(cy + std::sin(a) * 1.8f), {0.20f, 0.14f, 0.16f});
        }
        cv.set(static_cast<int>(cx), static_cast<int>(cy), {0.20f, 0.14f, 0.16f});
    }
    for (int i = 0; i < 7; ++i) cv.blend(56 + i, 79 - i, {1, 1, 1}, 0.22f), cv.blend(57 + i, 79 - i, {1, 1, 1}, 0.22f);
    // Light bars.
    for (int b = 0; b < EqBars; ++b) {
        const int on = static_cast<int>(eq_[static_cast<size_t>(b)] * EqRows + 0.5f);
        for (int s = 0; s < EqRows; ++s) {
            const Rgb c = s >= EqRows - 1 ? Rgb{1.0f, 0.30f, 0.20f} : s >= EqRows - 3 ? Rgb{1.0f, 0.78f, 0.24f} : Rgb{0.36f, 1.0f, 0.62f};
            const int y = EqY - 3 - s * 2, x = EqX + 1 + b * 3;
            fill(cv, x, y, x + 1, y, scale(c, s < on ? 1.0f : 0.14f));
        }
    }
}

void AudioBoomboxScene::draw_pigeon(const Pigeon& p, float x, float y)
{
    Canvas& cv = frame_;
    const float f = p.faces_left ? -1.0f : 1.0f;
    const bool flying = p.flight < 1.0f;
    const Rgb back{0.62f, 0.61f, 0.70f}, belly{0.88f, 0.78f, 0.74f}, deep{0.26f, 0.24f, 0.34f};
    const float nod = flying ? 1.5f : 2.0f * beat_.v * (0.7f + 0.3f * std::sin(p.phase));
    if (!flying)
        for (int k : {-1, 1}) cv.set(static_cast<int>(x + k), static_cast<int>(y) - 1, {0.96f, 0.42f, 0.26f});
    cv.capsule(x - f * 3.0f, y - 4.2f, 1.6f, x - f * 7.5f, y - 2.4f, 0.8f, deep);  // tail
    cv.ellipse(x, y - 4.8f, 4.6f, 3.1f, f * -0.25f, back);
    cv.ellipse(x + f * 1.6f, y - 3.9f, 3.0f, 2.2f, 0, belly);
    if (flying) {
        const float beat = std::sin(p.flight * 95.0f + p.phase);
        cv.capsule(x, y - 6.0f, 2.0f, x - f * 3.0f, y - 6.0f - 7.5f * beat, 1.0f, back);
        cv.capsule(x + f, y - 6.0f, 1.6f, x + f * 3.5f, y - 6.0f - 6.5f * beat, 0.8f, belly);
    }
    else {
        cv.capsule(x + f * 0.5f, y - 5.6f, 1.7f, x - f * 4.0f, y - 4.0f, 0.9f, scale(back, 0.84f));
        cv.set(static_cast<int>(x - f * 2.0f), static_cast<int>(y - 5.0f), deep);
        cv.set(static_cast<int>(x - f * 1.0f), static_cast<int>(y - 4.0f), deep);
    }
    const float hx = x + f * (4.0f + nod), hy = y - 9.4f + 0.7f * nod;
    cv.capsule(x + f * 3.0f, y - 6.0f, 1.7f, hx - f * 0.3f, hy + 0.6f, 1.3f, {0.28f, 0.56f, 0.50f});
    cv.ellipse(x + f * 3.6f, y - 5.6f, 1.5f, 1.1f, 0, {0.62f, 0.36f, 0.62f});
    cv.ellipse(hx, hy, 1.9f, 1.8f, 0, back);
    cv.set(static_cast<int>(hx + f * 0.6f), static_cast<int>(hy - 0.3f), {1.0f, 0.56f, 0.20f});
    cv.set(static_cast<int>(hx + f * 2.3f), static_cast<int>(hy + 0.5f), {0.98f, 0.88f, 0.66f});
}

bool AudioBoomboxScene::render(rgb_matrix::FrameCanvas* canvas)
{
    AudioState::Snapshot audio;
    float dt = 0;
    canvas->Clear();
    if (!begin_frame(audio, dt))
        return false;
    if (backdrop_.w == 0) {
        paint_rooftop();
        paint_box();
        eq_.assign(EqBars, 0.0f);
    }
    spectrum_.update(audio, dt, 0.04f, 0.25f);

    const float kickF = feature(audio, AudioProtocol::Feature::Kick), bass = spectrum_.band(0.0f, 0.2f);
    const bool hit = timing_.hit(frame_context(), events_.beatHit);
    // Recover masked kicks in a dense mix. A quiet bass line alone should not lift the box.
    const float drive =
        AudioKit::smoothstep(0.20f, 0.48f, bass) * AudioKit::smoothstep(0.3f, 0.8f, feature(audio, AudioProtocol::Feature::Rms));
    if (hit) {
        beat_.hit();
        kick_.hit(drive);
        side_ = -side_;  // it shuffles from side to side
        rockV_ += side_ * 30.0f * (0.35f + 0.65f * drive) * std::min(1.4f, pump_->get());
    }
    if (events_.onsetHit && kickF > 0.3f)
        kick_.hit(0.5f + 0.5f * kickF);
    if (events_.dropHit) {
        drop_.hit();
        for (auto& p : pigeons_)
            if (p.flight >= 1.0f)
                p.flight = 0.0f;
    }
    beat_.decay(dt, 0.2f);
    kick_.decay(dt, 0.14f);
    drop_.decay(dt, 2.0f);

    const float pump = pump_->get(), energy = spectrum_.level;
    coneV_ += ((kick_.v * 1.2f + bass * 0.6f) * pump * 60.0f - cone_ * 260.0f - coneV_ * 18.0f) * dt;
    cone_ += coneV_ * dt;
    rockV_ += (-rock_ * 150.0f - rockV_ * 9.0f) * dt;
    rock_ += rockV_ * dt;
    reel_ += dt * (2.0f + 2.0f * energy);
    const float push = std::clamp(cone_ * 6.0f + kick_.v * 0.9f * pump, -0.5f, 1.4f);
    for (int b = 0; b < EqBars; ++b) {
        auto& v = eq_[static_cast<size_t>(b)];
        const float now = std::min(1.0f, 1.25f * spectrum_.band(b / static_cast<float>(EqBars), (b + 1) / static_cast<float>(EqBars)));
        v += (now - v) * (1.0f - std::exp(-dt / 0.06f));
    }

    frame_ = backdrop_;
    // --- the skyline is the spectrum: louder bands light higher floors ---
    for (const auto& w : windows_) {
        const float level = spectrum_.band(w.band / 9.0f, (w.band + 1) / 9.0f) * 13.0f + 1.0f;
        const float on = std::clamp(level - w.floor, 0.0f, 1.0f);
        if (on > 0.02f)
            frame_.blend(w.x, w.y, {1.0f, 0.90f, 0.56f}, on * (0.75f + 0.25f * beat_.v));
    }
    // The low sun flares up on a drop.
    frame_.glow(0.0f, 40.0f, 46.0f, Sunlight, 0.10f + 0.10f * beat_.v + 0.35f * drop_.v);

    // --- the box: shuffles on the beat, hops on a hard kick ---
    draw_moving_parts(push);
    const int hop = static_cast<int>(std::lround(std::min(6.0f, kick_.v * 4.0f * drive * pump)));
    const int slide = static_cast<int>(std::lround(std::clamp(rock_, -2.0f, 2.0f)));
    for (int j = 0; j < body_.h; ++j) {
        // The antenna whips after the box.
        const int up = std::max(0, BoxT - 12 - (body_.y + j));
        for (int i = 0; i < body_.w; ++i) {
            const float a = body_.at(i, j)[3];
            if (a <= 0.0f)
                continue;
            const int x = body_.x + i, y = body_.y + j, to = x + slide - (up > 0 ? static_cast<int>(rock_ * up * 0.05f) : 0);
            if (to < 0 || to > 127 || y < hop)
                continue;
            const float* c = box_.at(x, y);
            float* p = frame_.at(to, y - hop);  // soft edges are premultiplied
            for (int k = 0; k < 3; ++k) p[k] = c[k] + p[k] * (1.0f - a);
        }
    }
    // Light of the bars and the dial on the stone in front.
    frame_.glow(64.0f, 103.0f, 22.0f, {0.60f, 0.80f, 0.42f}, 0.06f + 0.14f * energy);

    // --- pigeons: nod along, take a lap around the roofs on a drop ---
    for (auto& p : pigeons_) {
        p.flight = std::min(1.0f, p.flight + dt / 5.0f);
        float x = p.x + (p.on_box ? slide : 0), y = p.y - (p.on_box ? hop : 0);
        Pigeon now = p;
        if (p.flight < 1.0f) {
            const float t = p.flight, dir = p.on_box && p.faces_left ? -1.0f : 1.0f, turn = kTau * t;
            x += dir * (p.on_box ? 40.0f : 22.0f) * std::sin(turn);
            const float sky = 20.0f + 5.0f * std::sin(p.phase * 3.0f) + 4.0f * std::sin(turn * 2.0f);
            y += (sky - y) * AudioKit::smoothstep(0.0f, 0.55f, std::sin(kPi * t));
            now.faces_left = (std::cos(turn) * dir) < 0.0f;
        }
        draw_pigeon(now, x, y);
    }
    // --- dust in the sunlight, nudged by the bass ---
    for (auto& m : motes_) {
        m.x += dt * (3.0f + 3.0f * soft_noise(m.y * 0.1f, time_ * 0.3f, 4));
        m.y -= dt * (1.0f + 9.0f * kick_.v);
        if (m.x > 128.0f)
            m.x -= 128.0f;
        if (m.y < 0.0f)
            m.y += 100.0f;
        frame_.add(static_cast<int>(m.x), static_cast<int>(m.y), Sunlight, 0.16f + 0.26f * beat_.v);
    }
    show(frame_);
    present_picture(canvas);
    return true;
}

SceneDescriptor AudioBoomboxScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "boombox";
    d.tags = {"music",          "street",      "day",         "urban",          "rooftop",      "spectrum",
              "audio-reactive", "beat-driven", "bass-driven", "music-showcase", "style:hiphop", "style:party"};
    d.intensity = 0.55f;
    d.motion = 0.45f;
    d.music_affinity = 1.0f;
    d.performance_cost = 0.30f;
    return d;
}
}  // namespace Scenes
