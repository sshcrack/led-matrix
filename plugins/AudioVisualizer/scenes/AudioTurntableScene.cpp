#include <algorithm>
#include <cmath>

#include "HipHopScenes.h"

namespace Scenes {
using namespace Painting;
using AudioKit::feature;
using Painting::Rgb;

namespace {
constexpr float DiscX = 55.0f, DiscY = 86.5f, DiscRX = 44.0f, DiscRY = 17.5f;
constexpr float LabelR = 0.30f, RecordR = 0.95f;
constexpr int DeckBack = 66, DeckFront = 109, DeckFoot = 119;
constexpr int ShelfY = 37;     // the records stand on this board
constexpr int ShelfEnd = 92;   // beyond it stands the lamp
constexpr float CatX = 41.0f;  // middle of the cat
constexpr float LampX = 109.0f, LampY = 44.0f;
constexpr int MarbleA = 128, MarbleR = 24;
constexpr float ScratchRadius = 31.0f;

float deck_left(float y)
{
    return 13.0f - 9.0f * (y - DeckBack) / (DeckFront - DeckBack);
}
// Lamp light in the room: 1 beside the shade, dusky in the far corner.
Rgb lamplight(float x, float y)
{
    const float dx = x - LampX, dy = (y - LampY - 6.0f) * 1.05f, pool = std::exp(-(dx * dx + dy * dy) / 5200.0f);
    return {0.46f + 0.86f * pool, 0.42f + 0.62f * pool, 0.60f + 0.26f * pool};
}
}  // namespace

void AudioTurntableScene::register_properties()
{
    add_property(sensitivity_);
    add_property(scratching_);
}

void AudioTurntableScene::paint_room()
{
    Canvas& cv = room_;
    cv.resize(128, 128);
    // --- plum wallpaper with a faint pattern of moons ---
    for (int y = 0; y < DeckBack; ++y)
        for (int x = 0; x < 128; ++x) {
            const int u = (x + (y / 11 % 2) * 6) % 12, v = y % 11;
            const float d = std::hypot(u - 5.5f, v - 5.0f), e = std::hypot(u - 7.0f, v - 4.4f);
            const bool moon = d < 2.7f && e > 2.4f;
            const float f = 0.92f + 0.14f * grain(x, y, 3) + 0.10f * soft_noise(x * 0.08f, y * 0.08f, 4);
            cv.set(x, y, tinted(scale(moon ? Rgb{0.56f, 0.34f, 0.48f} : Rgb{0.40f, 0.21f, 0.38f}, f), lamplight(x, y)));
        }
    // The shelf: dark back, side wall, a thick board.
    for (int y = 3; y < ShelfY; ++y)
        for (int x = 0; x < ShelfEnd; ++x) cv.set(x, y, scale({0.16f, 0.08f, 0.15f}, 0.8f + 0.3f * grain(x, y, 5)));
    for (int y = 0; y < ShelfY + 4; ++y)
        for (int x = 0; x < ShelfEnd + 3; ++x) {
            const bool board = y >= ShelfY, top = y < 3, wall = x >= ShelfEnd;
            if (!board && !top && !wall)
                continue;
            const float wood = 0.74f + 0.40f * soft_noise(wall ? x * 0.9f : x * 0.07f, wall ? y * 0.07f : y * 0.9f, 6);
            const float edge = y == ShelfY || (wall && x == ShelfEnd + 2) ? 1.45f : y == ShelfY + 3 || y == 2 ? 0.55f : 1.0f;
            cv.set(x, y, tinted(scale({0.62f, 0.36f, 0.20f}, wood * edge), lamplight(x, y)));
        }
    for (int y = ShelfY + 4; y < ShelfY + 9; ++y)
        for (int x = 0; x < ShelfEnd + 2; ++x) cv.blend(x, y, {0.10f, 0.04f, 0.12f}, 0.55f * (1.0f - (y - ShelfY - 4) / 5.0f));

    // The records, taller and shorter ones, some sleeves with bands.
    static constexpr Rgb sleeves[] = {{0.86f, 0.32f, 0.26f}, {0.95f, 0.70f, 0.30f}, {0.24f, 0.56f, 0.58f},
                                      {0.90f, 0.84f, 0.72f}, {0.42f, 0.36f, 0.66f}, {0.86f, 0.46f, 0.56f},
                                      {0.40f, 0.60f, 0.36f}, {0.94f, 0.52f, 0.24f}, {0.26f, 0.32f, 0.52f}};
    spines_.clear();
    for (int x = 1, i = 0; x < ShelfEnd - 1; ++i) {
        const int width = std::min(ShelfEnd - x, 1 + static_cast<int>(2.5f * hash01(i * 7u + 1u)));
        const size_t tone = static_cast<size_t>(hash01(i * 13u + 5u) * 8.99f);
        spines_.push_back(
            {x, width, 22 + static_cast<int>(1.9f * hash01(i * 3u + 9u)), sleeves[tone], static_cast<uint8_t>(hash01(i * 5u + 2u) * 4)});
        x += width;
    }
    pulled_.assign(spines_.size(), 0.0f);

    // --- sideboard: its top behind the deck, the front edge below ---
    for (int y = 58; y < 128; ++y)
        for (int x = 0; x < 128; ++x) {
            const float g = soft_noise(x * 0.05f, y * 0.7f, 8) + 0.4f * soft_noise(x * 0.15f, y * 1.4f, 9);
            const float edge = y == 58 ? 1.30f : y == 125 ? 1.4f : y > 125 ? 0.55f : 1.0f;
            cv.set(x, y, tinted(scale({0.56f, 0.32f, 0.19f}, edge * (0.62f + 0.36f * g)), lamplight(x, y)));
        }
    // Mug on the left.
    for (int y = 49; y <= 60; ++y)
        for (int x = 3; x <= 12; ++x)
            if (!((x == 3 || x == 12) && y == 60))
                cv.set(x, y,
                       scale(y == 53 || y == 54 ? Rgb{0.94f, 0.90f, 0.80f} : Rgb{0.24f, 0.52f, 0.56f},
                             y == 49 ? 1.3f : 0.60f + 0.055f * (x - 3)));
    for (auto [x, y] : {std::pair{13, 51}, {14, 52}, {14, 53}, {14, 54}, {14, 55}, {13, 56}}) cv.set(x, y, {0.24f, 0.46f, 0.50f});
    fill(cv, 4, 49, 11, 49, {0.26f, 0.13f, 0.12f});

    // A favourite sleeve on the wall, its record half out.
    for (int y = 7; y <= 25; ++y)
        for (int x = 98; x <= 125; ++x) {
            const float d = std::hypot(x + 0.5f - 115.5f, y + 0.5f - 16.5f), sun = std::hypot(x + 0.5f - 107.5f, y + 0.5f - 15.0f);
            Rgb c;
            if (x <= 116) {
                c = y > 18       ? (y % 2 ? Rgb{0.20f, 0.46f, 0.56f} : Rgb{0.90f, 0.62f, 0.42f})
                    : sun < 5.2f ? Rgb{1.0f, 0.82f, 0.44f}
                                 : mix({0.90f, 0.36f, 0.42f}, {0.98f, 0.60f, 0.38f}, (y - 7) / 12.0f);
                if (x == 98 || x == 116 || y == 7 || y == 25)
                    c = {0.96f, 0.88f, 0.76f};
            }
            else if (d < 8.8f)
                c = d < 2.8f ? Rgb{0.96f, 0.50f, 0.34f} : scale({0.20f, 0.16f, 0.24f}, static_cast<int>(d) % 2 ? 1.0f : 1.5f);
            else
                continue;
            cv.set(x, y, tinted(c, lamplight(x, y)));
        }

    // --- mushroom lamp on the right ---
    for (int y = 50; y < 63; ++y)
        for (int x = 107; x <= 111; ++x) cv.set(x, y, scale({0.96f, 0.62f, 0.36f}, 1.05f - 0.10f * std::abs(x - 108)));
    cv.ellipse(109.0f, 63.0f, 8.0f, 2.4f, 0, {0.88f, 0.50f, 0.30f});
    cv.ellipse(108.0f, 62.4f, 5.0f, 1.2f, 0, {1.0f, 0.74f, 0.46f});
    for (int y = 32; y <= 49; ++y)
        for (int x = 92; x <= 126; ++x) {
            const float u = (x + 0.5f - LampX) / 16.0f, v = (y - 49.0f) / 17.0f;
            if (u * u + v * v > 1.0f)
                continue;
            const float glow = 1.0f - 0.26f * (u * u) - 0.30f * v * v;
            cv.set(x, y, {1.0f, std::min(1.0f, 0.82f * glow + 0.06f), 0.50f * glow});
        }

    // --- the deck in perspective: teal plinth, bright rim, wooden front ---
    for (int y = DeckBack; y <= DeckFoot; ++y) {
        const int l = static_cast<int>(deck_left(std::min(y, DeckFront))), r = 127 - l;
        for (int x = l; x <= r; ++x) {
            Rgb c;
            if (y <= DeckFront) {
                c = scale({0.20f, 0.46f, 0.50f}, 0.90f + 0.12f * grain(x / 5, y, 11) + 0.10f * (y - DeckBack) / 44.0f);
                if (y == DeckBack || y == DeckFront || x == l || x == r)
                    c = {0.58f, 0.82f, 0.80f};
            }
            else {
                c = scale({0.70f, 0.40f, 0.22f}, 0.60f + 0.30f * soft_noise(x * 0.06f, y * 0.8f, 12));
                if (y == DeckFoot)
                    c = scale(c, 0.5f);
            }
            cv.set(x, y, tinted(c, lamplight(x, y)));
        }
    }
    for (int x = 3; x < 125; ++x)
        cv.blend(x, DeckFoot + 1, {0.06f, 0.02f, 0.08f}, 0.75f), cv.blend(x, DeckFoot + 2, {0.06f, 0.02f, 0.08f}, 0.4f);
    // Shadow and side of the platter.
    cv.ellipse(DiscX + 1.0f, DiscY + 3.5f, DiscRX + 1.5f, DiscRY + 1.0f, 0, {0.07f, 0.13f, 0.18f}, 0.8f);
    cv.ellipse(DiscX, DiscY + 2.0f, DiscRX, DiscRY, 0, {0.52f, 0.46f, 0.52f});
    // Pitch slider and buttons.
    fill(cv, 113, 86, 115, 103, {0.08f, 0.14f, 0.18f});
    fill(cv, 111, 93, 117, 95, {0.94f, 0.86f, 0.76f});
    cv.ellipse(12.0f, 104.0f, 3.4f, 1.9f, 0, {0.10f, 0.16f, 0.20f});
    cv.ellipse(12.0f, 103.4f, 2.8f, 1.5f, 0, {0.98f, 0.54f, 0.30f});
    for (int k : {0, 1}) cv.ellipse(102.0f + 5.0f * k, 105.0f, 1.8f, 1.1f, 0, {0.90f, 0.82f, 0.72f});

    // --- the platter in polar coordinates ---
    grooves_.clear();
    for (int y = static_cast<int>(DiscY - DiscRY) - 1; y <= static_cast<int>(DiscY + DiscRY) + 1; ++y)
        for (int x = static_cast<int>(DiscX - DiscRX) - 1; x <= static_cast<int>(DiscX + DiscRX) + 1; ++x) {
            const float u = (x + 0.5f - DiscX) / DiscRX, v = (y + 0.5f - DiscY) / DiscRY, r = std::sqrt(u * u + v * v);
            if (r > 1.0f)
                continue;
            const float a = std::atan2(v, u);
            // Two wedges of lamp light lie still on the turning grooves.
            const float sheen = std::pow(std::fabs(std::cos(a + 0.55f)), 14.0f);
            grooves_.push_back({static_cast<uint8_t>(x), static_cast<uint8_t>(y), r, a < 0 ? a + kTau : a, sheen});
        }
    marble_.resize(static_cast<size_t>(MarbleA * MarbleR));
    for (int r = 0; r < MarbleR; ++r)
        for (int a = 0; a < MarbleA; ++a) {
            const float t = kTau * a / MarbleA + r * 0.10f, q = 1.4f + r * 0.13f;
            marble_[static_cast<size_t>(r * MarbleA + a)] =
                smoothstep(0.40f, 0.62f, fbm(8.0f + std::cos(t) * q, 8.0f + std::sin(t) * q, 13));
        }
}

void AudioTurntableScene::paint_cat()
{
    const Rgb fur{0.98f, 0.60f, 0.26f}, dark{0.80f, 0.38f, 0.16f}, cream{1.0f, 0.90f, 0.76f}, ink{0.16f, 0.08f, 0.14f};
    body_ = cut_out([&](Canvas& cv) {
        const float x = CatX;
        cv.capsule(x, 58.0f, 9.0f, x, 76.0f, 14.0f, fur);
        cv.capsule(x + 1.0f, 60.0f, 4.0f, x + 1.0f, 76.0f, 7.0f, cream);
        for (int k = 0; k < 3; ++k) {  // stripes on the flanks
            cv.capsule(x - 12.5f + k * 0.6f, 62.0f + k * 4.0f, 0.8f, x - 7.5f, 63.0f + k * 4.0f, 0.5f, dark);
            cv.capsule(x + 12.5f - k * 0.6f, 62.0f + k * 4.0f, 0.8f, x + 8.5f, 63.0f + k * 4.0f, 0.5f, dark);
        }
    });
    body_.h = std::min(body_.h, DeckBack - body_.y);  // it sits behind the deck
    head_ = cut_out([&](Canvas& cv) {
        const float x = CatX, y = 50.0f;
        // Ears.
        for (int s : {-1, 1}) {
            polygon(cv, {{x + s * 14.0f, y - 17.0f}, {x + s * 3.5f, y - 8.0f}, {x + s * 14.5f, y - 2.0f}}, [&](int, int) { return fur; });
            polygon(cv, {{x + s * 12.6f, y - 13.0f}, {x + s * 6.5f, y - 8.0f}, {x + s * 12.6f, y - 5.0f}},
                    [&](int, int) { return Rgb{0.98f, 0.62f, 0.60f}; });
        }
        cv.ellipse(x, y, 15.0f, 11.5f, 0, fur);
        cv.ellipse(x + 5.0f, y - 4.0f, 8.0f, 5.5f, 0, {1.0f, 0.70f, 0.36f}, 0.6f);  // towards the lamp
        // Forehead and cheek stripes.
        for (int k = -1; k <= 1; ++k) cv.capsule(x + k * 3.6f, y - 11.0f + std::abs(k), 0.8f, x + k * 2.8f, y - 6.6f, 0.4f, dark);
        for (int s : {-1, 1})
            for (int k : {0, 1}) cv.capsule(x + s * 14.0f, y + 1.0f + k * 3.4f, 0.7f, x + s * 10.0f, y + 0.6f + k * 3.0f, 0.4f, dark);
        // Muzzle, nose, mouth.
        cv.ellipse(x - 3.0f, y + 5.0f, 4.4f, 3.4f, 0, cream);
        cv.ellipse(x + 3.0f, y + 5.0f, 4.4f, 3.4f, 0, cream);
        cv.ellipse(x, y + 8.0f, 2.6f, 2.0f, 0, cream);
        fill(cv, static_cast<int>(x) - 1, static_cast<int>(y) + 2, static_cast<int>(x) + 1, static_cast<int>(y) + 2, {0.90f, 0.34f, 0.40f});
        cv.set(static_cast<int>(x), static_cast<int>(y) + 3, {0.90f, 0.34f, 0.40f});
        for (auto [i, j] : {std::pair{0, 4}, {0, 5}, {-1, 6}, {-2, 6}, {-3, 5}, {1, 6}, {2, 6}, {3, 5}})
            cv.set(static_cast<int>(x) + i, static_cast<int>(y) + j, ink);
        // Headphones: a band over the head, big cups.
        for (float a = kPi * 1.08f; a < kPi * 1.92f; a += 0.03f)
            cv.ellipse(x + std::cos(a) * 15.6f, y - 1.0f + std::sin(a) * 14.0f, 1.2f, 1.2f, 0, {0.94f, 0.90f, 0.86f});
        for (int s : {-1, 1}) {
            cv.capsule(x + s * 15.6f, y - 2.6f, 3.4f, x + s * 15.6f, y + 2.6f, 3.4f, {0.90f, 0.28f, 0.36f});
            cv.capsule(x + s * 16.4f, y - 2.0f, 1.6f, x + s * 16.4f, y + 2.0f, 1.6f, {1.0f, 0.58f, 0.56f});
        }
    });
}

void AudioTurntableScene::draw_shelf(float dt)
{
    // The spectrum: records slide up out of the row.
    const float n = static_cast<float>(spines_.size());
    for (size_t i = 0; i < spines_.size(); ++i) {
        const auto& s = spines_[i];
        const float level = std::min(1.0f, spectrum_.band(i / n, (i + 1) / n) * 1.15f);
        pulled_[i] += (level - pulled_[i]) * (1.0f - std::exp(-dt / 0.07f));
        const int top = ShelfY - s.height - static_cast<int>(pulled_[i] * 11.0f + 0.5f) + 2;
        const float glow = 0.72f + 0.50f * pulled_[i];
        for (int x = s.x; x < s.x + s.width; ++x) {
            const Rgb light = lamplight(static_cast<float>(x), 20.0f);
            const float side = x == s.x ? 0.72f : x == s.x + s.width - 1 ? 1.16f : 1.0f;
            for (int y = std::max(3, top); y < ShelfY; ++y) {
                const int j = y - top;
                Rgb c = s.color;
                if ((s.mark == 1 && (j == 4 || j == 5)) || (s.mark == 2 && j > 12 && j < 15) || (s.mark == 3 && (j == 3 || j == 16)))
                    c = {0.96f, 0.90f, 0.78f};
                c = tinted(scale(c, glow * side * (j == 0 ? 1.35f : 1.0f)), light);
                frame_.set(x, y, {std::min(1.0f, c.r), std::min(1.0f, c.g), std::min(1.0f, c.b)});
            }
        }
    }
}

void AudioTurntableScene::draw_record(Rgb tint)
{
    std::array<float, 8> track;
    for (size_t b = 0; b < track.size(); ++b) track[b] = spectrum_.band((7 - b) / 8.0f, (8 - b) / 8.0f);  // bass on the outside
    const Rgb deep = scale(tint, 0.42f), bright = mix(tint, {1, 1, 1}, 0.18f), label{1.0f, 0.80f, 0.42f}, print{0.90f, 0.34f, 0.28f};
    const float shine = 0.30f + 0.12f * beat_.v;
    for (const auto& g : grooves_) {
        float turn = (g.angle - angle_) * (1.0f / kTau);
        turn -= std::floor(turn);
        const Rgb light = lamplight(g.x, g.y);
        Rgb c;
        if (g.r > RecordR)  // platter rim with strobe dots
            c = static_cast<int>(turn * 48.0f) % 2 ? Rgb{0.96f, 0.90f, 0.86f} : Rgb{0.40f, 0.36f, 0.44f};
        else if (g.r > LabelR) {
            const float t = (g.r - LabelR) / (RecordR - LabelR);
            const float m = marble_[static_cast<size_t>(std::min(MarbleR - 1, static_cast<int>(t * MarbleR)) * MarbleA) +
                                    static_cast<size_t>(turn * (MarbleA - 0.01f))];
            const int groove = static_cast<int>(t * 30.0f);
            const float level = track[static_cast<size_t>(std::min(7, static_cast<int>(t * 8.0f)))];
            // Translucent marbled vinyl; every track glows with its band.
            c = scale(mix(deep, bright, 0.12f + 0.72f * m), (groove % 2 ? 0.84f : 1.0f) * (0.70f + 0.85f * level));
            c = plus(c, scale({1.0f, 0.84f, 0.66f}, g.sheen * shine * (groove % 2 ? 0.7f : 1.0f)));
        }
        else if (g.r > 0.045f) {  // label: a sun with rays
            const bool ray = static_cast<int>(turn * 16.0f) % 2 == 0;
            c = g.r > LabelR - 0.035f ? scale(print, 0.7f) : g.r < 0.13f ? Rgb{1.0f, 0.95f, 0.80f} : ray ? print : label;
        }
        else
            c = {0.30f, 0.24f, 0.30f};
        frame_.set(g.x, g.y, {std::min(1.0f, c.r * light.r), std::min(1.0f, c.g * light.g), std::min(1.0f, c.b * light.b)});
    }
    // Tonearm: base, counterweight, a bent tube, its shadow on the record.
    const float drift = 1.2f * std::sin(angle_ * 0.5f) * 0.4f, hx = 83.0f + drift, hy = 92.0f;
    frame_.ellipse(107.0f, 76.5f, 8.0f, 4.2f, 0, {0.10f, 0.18f, 0.22f});
    frame_.ellipse(106.6f, 75.4f, 7.2f, 3.6f, 0, {0.72f, 0.62f, 0.58f});
    frame_.capsule(100.0f, 88.0f, 0.8f, hx + 2, hy + 3.0f, 0.8f, {0.04f, 0.03f, 0.08f}, 0.5f);
    frame_.capsule(107.0f, 71.0f, 1.3f, 104.0f, 86.0f, 1.1f, {1.0f, 0.90f, 0.78f});
    frame_.capsule(104.0f, 86.0f, 1.1f, hx + 1.5f, hy - 1.0f, 1.0f, {0.98f, 0.86f, 0.74f});
    frame_.capsule(hx + 1.0f, hy - 0.8f, 1.8f, hx - 2.4f, hy + 0.6f, 1.6f, {0.92f, 0.30f, 0.34f});
    frame_.capsule(107.6f, 70.4f, 2.6f, 108.4f, 67.6f, 2.6f, {0.66f, 0.56f, 0.56f});
    frame_.ellipse(106.8f, 73.4f, 2.4f, 1.8f, 0, {0.98f, 0.92f, 0.84f});
}

void AudioTurntableScene::draw_cat(float dt)
{
    const Rgb fur{0.94f, 0.55f, 0.24f}, dark{0.76f, 0.35f, 0.16f}, cream{1.0f, 0.90f, 0.78f};
    // The tail keeps time like a metronome behind the back.
    const float swing = std::sin(tail_);
    float x = CatX + 12.0f, y = 66.0f;
    for (int i = 0; i < 11; ++i) {
        const float t = i / 10.0f, a = 0.55f - 1.0f * t + swing * 0.75f * t;
        const float nx = x + std::sin(a + 0.6f) * 3.4f, ny = y - std::cos(a + 0.6f) * 3.2f;
        frame_.capsule(x, y, 2.5f, nx, ny, 2.4f, i > 8 ? cream : i % 3 == 2 ? dark : fur);
        x = nx, y = ny;
    }
    const float nod = 2.6f * beat_.v;
    const int hx = static_cast<int>(std::lround(lean_)), hy = static_cast<int>(std::lround(nod));
    body_.stamp(frame_, hx / 2, 0);
    // Resting paw on the edge of the deck.
    const float shoulder = CatX + 9.0f;
    frame_.capsule(shoulder, 63.0f, 3.6f, CatX + 15.0f, 68.5f, 2.8f, fur);
    frame_.ellipse(CatX + 16.0f, 69.0f - 1.6f * beat_.v, 3.6f, 2.4f, 0, cream);
    head_.stamp(frame_, hx, hy);
    // Eyes: happily shut, open now and then and wide on a drop.
    const Rgb ink{0.16f, 0.08f, 0.14f};
    blink_ -= dt;
    if (blink_ < 0.0f)
        blink_ = 5.0f + 3.0f * rnd();
    const bool open = blink_ < 1.8f || drop_.v > 0.35f;
    for (int s : {-1, 1}) {
        const int ex = static_cast<int>(CatX) + s * 6 + hx, ey = 48 + hy;
        if (open) {
            frame_.ellipse(ex + 0.5f, ey + 0.5f, 2.8f, 2.7f, 0, {0.62f, 0.95f, 0.56f});
            fill(frame_, ex, ey - 1, ex, ey + 2, ink), fill(frame_, ex + 1, ey - 1, ex + 1, ey + 2, ink);
            frame_.set(ex + 1, ey - 1, {1, 1, 1});
        }
        else
            for (auto [i, j] : {std::pair{-2, 1}, {-1, 0}, {0, -1}, {1, -1}, {2, 0}, {3, 1}}) frame_.set(ex + i - (s > 0), ey + j, ink);
    }
    // Whiskers.
    for (int s : {-1, 1})
        for (int k : {0, 1})
            for (int i = 0; i < 6; ++i)
                frame_.blend(static_cast<int>(CatX) + s * (8 + i) + hx, 54 + k * 2 + i * (k ? 1 : 0) / 4 + hy, cream, 0.75f);
    // The working paw: it lies on the record and drags it.
    const float along = handOffset_ / ScratchRadius, a = kPi * 1.22f + along;
    const float px = DiscX + std::cos(a) * DiscRX * 0.70f, py = DiscY + std::sin(a) * DiscRY * 0.70f - 3.0f * (1.0f - press_.v) - 1.0f;
    const float ex = (CatX - 10.0f + px) * 0.5f - 3.5f, ey = 68.5f;
    frame_.ellipse(px + 1.0f, py + 3.6f, 4.4f, 2.0f, 0, {0.03f, 0.02f, 0.06f}, 0.5f);
    frame_.capsule(CatX - 10.0f, 63.0f, 3.8f, ex, ey, 3.2f, fur);
    frame_.capsule(ex, ey, 3.2f, px, py, 2.8f, fur);
    frame_.capsule(ex + 0.6f, ey + 0.6f, 0.6f, ex + 2.6f, ey - 1.6f, 0.5f, dark);
    frame_.ellipse(px + 0.4f, py + 0.4f, 4.0f, 2.9f, 0, cream);
    for (int k : {-1, 1}) frame_.blend(static_cast<int>(px + 0.4f + k * 1.3f), static_cast<int>(py + 2.0f), dark, 0.8f);
}

bool AudioTurntableScene::render(rgb_matrix::FrameCanvas* canvas)
{
    AudioState::Snapshot audio;
    float dt = 0;
    canvas->Clear();
    if (!begin_frame(audio, dt))
        return false;
    if (room_.w == 0) {
        paint_room();
        paint_cat();
    }
    spectrum_.update(audio, dt, 0.03f, 0.2f);
    const float kick = feature(audio, AudioProtocol::Feature::Kick), snare = feature(audio, AudioProtocol::Feature::Snare);
    const float onset = feature(audio, AudioProtocol::Feature::OnsetStrength);
    if (events_.beatHit) {
        beat_.hit(0.6f + 0.4f * kick);
        leanV_ += (++beats_ % 2 ? 1.0f : -1.0f) * 26.0f;
    }
    if (events_.onsetHit && kick > 0.35f)
        kick_.hit(kick);
    if (events_.dropHit)
        drop_.hit();
    if (events_.dropHit || events_.sectionHit)
        palette_.next();
    // A scratch on strong onsets: drag the record back and let it go.
    if (scratching_->get() && events_.onsetHit && scratch_ >= 1.0f && (onset > 0.45f || snare > 0.5f)) {
        scratch_ = 0.0f;
        scratchAmp_ = 10.0f + 8.0f * std::max(onset, snare);
    }
    beat_.decay(dt, 0.2f);
    kick_.decay(dt, 0.12f);
    drop_.decay(dt, 1.8f);
    palette_.update(dt, 1.5f);
    leanV_ += (-lean_ * 90.0f - leanV_ * 9.0f) * dt;
    lean_ += leanV_ * dt;
    tail_ = std::fmod(tail_ + dt * (1.6f + 2.4f * spectrum_.level + 2.0f * beat_.v), kTau);

    // 33 1/3 rpm, except while the paw holds the record.
    if (scratch_ < 1.0f) {
        scratch_ = std::min(1.0f, scratch_ + dt / 0.42f);
        const float before = handOffset_;
        handOffset_ = -scratchAmp_ * std::sin(scratch_ * kTau * 1.5f) * (1.0f - scratch_ * 0.3f);
        angle_ += (handOffset_ - before) / ScratchRadius;
        press_.hit();
    }
    else {
        handOffset_ *= std::exp(-dt / 0.08f);
        angle_ += 33.333f / 60.0f * kTau * dt;
    }
    angle_ = std::fmod(angle_ + kTau, kTau * 2.0f);
    press_.decay(dt, 0.15f);

    frame_ = room_;
    draw_shelf(dt);
    // Steam from the mug.
    for (int i = 0; i < 9; ++i) {
        const float t = Painting::fract(time_ * 0.16f + i / 9.0f);
        frame_.puff(7.5f + 2.6f * std::sin(t * 6.0f + time_ * 0.5f), 48.0f - 22.0f * t, 1.8f + 2.4f * t, {0.94f, 0.80f, 0.82f},
                    0.34f * std::sin(kPi * t));
    }
    const Rgb tint = hue(palette_.value, 0.66f, 1.0f);
    draw_record(tint);
    draw_cat(dt);
    // The lamp breathes with the bass; coloured vinyl throws its light up.
    frame_.glow(LampX, LampY, 34.0f, {1.0f, 0.62f, 0.28f}, 0.26f + 0.22f * beat_.v + 0.16f * drop_.v);
    frame_.glow(DiscX, DiscY - 8.0f, 42.0f, tint, 0.05f + 0.12f * kick_.v + 0.14f * drop_.v);
    show(frame_);
    present_picture(canvas);
    return true;
}

SceneDescriptor AudioTurntableScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "turntable";
    d.tags = {"music",          "dj",           "cat",        "home", "spectrum", "audio-reactive", "beat-driven", "onset-driven",
              "music-showcase", "style:hiphop", "style:party"};
    d.intensity = 0.45f;
    d.motion = 0.45f;
    d.music_affinity = 1.0f;
    d.performance_cost = 0.35f;
    return d;
}
}  // namespace Scenes
