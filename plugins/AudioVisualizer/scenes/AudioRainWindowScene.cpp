#include "MusicVistaScenes.h"

namespace Scenes {
using namespace AudioKit;

void AudioRainWindowScene::register_properties()
{
    add_property(sensitivity_);
    add_property(rain_);
    add_property(showMug_);
}

namespace {
constexpr int Sill = 108;              // top row of the window sill
constexpr int PostX = 57, RailY = 34;  // the bars between the panes
constexpr float MugX = 30.0f;
}  // namespace

// The street outside at the blue hour: three rows of houses, each window a
// light of its own. Everything is seen from a few floors up.
void AudioRainWindowScene::paint_city()
{
    using namespace Painting;
    using Painting::Rgb;
    Environment::Look dusk;
    const auto look = studio(dusk);
    city_.resize(128, 128);
    windows_.clear();
    for (int y = 0; y < 128; ++y)
        for (int x = 0; x < 128; ++x) {
            const float t = std::min(1.0f, y / 84.0f),
                        n = 0.6f * soft_noise(x * 0.03f, y * 0.10f, 3) + 0.4f * soft_noise(x * 0.09f, y * 0.24f, 4);
            Rgb c = mix(mix({0.055f, 0.07f, 0.17f}, {0.16f, 0.15f, 0.30f}, t * 1.6f), {0.42f, 0.25f, 0.30f},
                        Painting::smoothstep(0.45f, 1.0f, t));
            city_.set(x, y, scale(c, 0.78f + 0.48f * n));
        }
    static constexpr Painting::Rgb lights[] = {{1.0f, 0.74f, 0.36f}, {1.0f, 0.84f, 0.56f}, {1.0f, 0.60f, 0.28f}, {0.72f, 0.86f, 1.0f}};
    auto light = [&](int x, int y, int w, int h, uint32_t id, int band, float floor, float gain) {
        const Rgb c = scale(lights[hash01(id) > 0.86f ? 3 : static_cast<int>(hash01(id * 3u) * 3)], gain);
        windows_.push_back({x, y, w, h, RGB{c.r, c.g, c.b} * 255.0f, band, floor});
    };
    Painter p(city_, look);
    p.side = -1.0f;
    // Towers far away in the haze.
    const float haze[3] = {0.21f, 0.18f, 0.32f};
    int x = -3;
    for (int i = 0; x < 128; ++i) {
        const int w = 8 + static_cast<int>(8 * hash01(i * 7u + 2u)), h = 26 + static_cast<int>(34 * hash01(i * 11u + 5u));
        const int y0 = 92 - h;
        for (int y = y0; y < 96; ++y)
            for (int q = x; q < x + w; ++q) {
                const float f = (q == x ? 1.25f : 1.0f) * (1.0f - 0.10f * (q - x) / w);
                city_.set(q, y, {haze[0] * f * 0.62f, haze[1] * f * 0.68f, haze[2] * f * 0.74f});
            }
        if (i % 3 == 1) {
            for (int y = y0 - 7; y < y0; ++y) city_.set(x + w / 2, y, {0.13f, 0.12f, 0.22f});
            windows_.push_back({x + w / 2, y0 - 8, 1, 1, RGB{255, 60, 50}, 15, 0.0f});
        }
        for (int y = y0 + 3; y < 90; y += 3)
            for (int q = x + 2; q < x + w - 1; q += 2)
                if (grain(q, y, 7) > 0.66f)
                    light(q, y, 1, 1, static_cast<uint32_t>(q * 131 + y * 7), 8 + i % 8, (92.0f - y) / 60.0f, 0.62f);
        x += w + (hash01(i + 90u) > 0.6f ? 2 : 0);
    }
    // Town houses across the street: brick and plaster, cornices, tall windows.
    struct House {
        int x, w, top;
        Rgb wall;
        Texture kind;
        bool gable;
    };
    static constexpr House houses[] = {
        {8, 21, 60, {0.42f, 0.25f, 0.24f}, Texture::Brick, false},    {29, 17, 52, {0.42f, 0.38f, 0.42f}, Texture::Plaster, true},
        {46, 24, 64, {0.28f, 0.32f, 0.42f}, Texture::Plaster, false}, {70, 19, 55, {0.44f, 0.29f, 0.25f}, Texture::Brick, true},
        {89, 18, 66, {0.44f, 0.38f, 0.32f}, Texture::Plaster, false}, {107, 21, 57, {0.36f, 0.24f, 0.29f}, Texture::Brick, false}};
    int n = 0;
    for (const House& h : houses) {
        const int x1 = h.x + h.w - 1;
        p.wall(h.x, h.top, x1, 107, scale(h.wall, 0.72f), h.kind, 20u + n);
        if (h.gable)
            p.roof(h.top - 9, h.x + h.w / 2 - 1, h.x + h.w / 2 + 1, h.top, h.x - 1, x1 + 1, {0.26f, 0.19f, 0.26f}, false, 30u + n);
        else {
            p.box(h.x - 1, h.top - 2, x1 + 1, h.top - 1, scale(h.wall, 1.05f));
            p.box(h.x - 1, h.top, x1 + 1, h.top, scale(h.wall, 0.42f));
            p.box(h.x + 3, h.top - 7, h.x + 6, h.top - 3, {0.25f, 0.18f, 0.20f});  // chimney
        }
        const int columns = h.w / 6, pad = (h.w - columns * 6 + 3) / 2;
        for (int row = 0; h.top + 5 + row * 9 < 93; ++row)
            for (int c = 0; c < columns; ++c) {
                const int wx = h.x + pad + c * 6, wy = h.top + 4 + row * 9;
                p.box(wx - 1, wy - 1, wx + 3, wy + 5, scale(h.wall, 0.95f));
                p.box(wx, wy, wx + 2, wy + 4, {0.09f, 0.10f, 0.17f});
                p.box(wx - 1, wy + 5, wx + 3, wy + 5, scale(h.wall, 1.25f));
                if (hash01(static_cast<uint32_t>(wx * 31 + wy * 17)) > 0.24f)
                    light(wx, wy, 3, 5, static_cast<uint32_t>(wx * 31 + wy * 17), n, (93.0f - wy) / 40.0f, 0.95f);
            }
        // Shops at street level under small awnings.
        p.box(h.x + 1, 97, x1 - 1, 98, n % 2 ? Rgb{0.56f, 0.24f, 0.22f} : Rgb{0.20f, 0.40f, 0.40f});
        light(h.x + 2, 99, h.w - 5, 6, static_cast<uint32_t>(n * 7 + 1), n, 0.0f, 0.85f);
        ++n;
    }
    // Two neon tubes without words: a heart and an arrow.
    for (const auto& [px, py] :
         {std::pair{64, 70}, {66, 70}, {63, 71}, {65, 71}, {67, 71}, {63, 72}, {67, 72}, {64, 73}, {66, 73}, {65, 74}})
        windows_.push_back({px, py + 6, 1, 1, RGB{255, 70, 140}, 20, 0.0f});
    for (int i = 0; i < 9; ++i) windows_.push_back({106, 72 + i, 1, 1, RGB{70, 230, 220}, 24, 0.0f});
    for (const auto& [px, py] : {std::pair{104, 79}, {105, 80}, {107, 80}, {108, 79}})
        windows_.push_back({px, py, 1, 1, RGB{70, 230, 220}, 24, 0.0f});
}

// The room side: curtains, window bars, the sill and what stands on it, lit by
// a lamp out of sight on the left.
void AudioRainWindowScene::paint_room()
{
    using namespace Painting;
    using Painting::Rgb;
    Environment::Look day;
    const auto look = studio(day);
    room_.resize(128, 128);
    std::fill(room_.px.begin(), room_.px.end(), 0.004f);
    const std::vector<float> empty = room_.px;
    Painter p(room_, look);
    p.side = -1.0f;
    const Rgb wood{0.62f, 0.42f, 0.27f};
    for (int y = 0; y < Sill; ++y)
        for (int x = 0; x < 128; ++x) {
            const bool post = std::abs(x - PostX) <= 1, rail = std::abs(y - RailY) <= 1, head = y < 4;
            if (!post && !rail && !head)
                continue;
            const float f = (post     ? (x < PostX   ? 1.35f
                                         : x > PostX ? 0.60f
                                                     : 1.0f)
                             : rail   ? (y < RailY   ? 1.25f
                                         : y > RailY ? 0.55f
                                                     : 0.95f)
                             : y == 3 ? 0.55f
                                      : 1.0f);
            p.dot(x, y, scale(wood, f * (0.9f + 0.15f * grain(x / 2, y / 3, 3))));
        }
    // Linen curtains drawn aside.
    for (int y = 0; y < Sill + 1; ++y)
        for (int side = 0; side < 2; ++side) {
            const float t = y / static_cast<float>(Sill), wide = 16.0f - 7.0f * std::sin(std::min(1.0f, t * 1.35f) * kPi * 0.5f) +
                                                                 (t > 0.74f ? 6.0f * (t - 0.74f) / 0.26f : 0.0f);
            for (int i = 0; i < static_cast<int>(wide); ++i) {
                const float fold = std::sin(i * 16.0f / wide * 1.25f + 0.4f);
                p.dot(side ? 127 - i : i, y, scale({0.80f, 0.46f, 0.34f}, 0.74f + 0.30f * fold + 0.06f * grain(i, y, 5)));
            }
            if (y == 79 || y == 80)
                for (int i = 0; i < static_cast<int>(wide) + 1; ++i) p.dot(side ? 127 - i : i, y, {0.94f, 0.78f, 0.48f});
        }
    // The sill.
    for (int y = Sill; y < 128; ++y)
        for (int x = 0; x < 128; ++x) {
            const float ring = soft_noise(x * 0.05f, y * 0.7f, 9) + 0.4f * soft_noise(x * 0.18f, y * 1.4f, 10);
            p.dot(x, y,
                  scale({0.66f, 0.43f, 0.26f}, y == Sill  ? 1.45f
                                               : y == 121 ? 1.25f
                                               : y > 121  ? 0.55f + 0.1f * ring
                                                          : 0.70f + 0.36f * ring));
        }
    // Books, lying, with a pair of glasses' worth of clutter: just two spines.
    for (int i = 0; i < 3; ++i) {
        static constexpr Painting::Rgb spines[] = {{0.26f, 0.44f, 0.46f}, {0.86f, 0.64f, 0.32f}, {0.68f, 0.28f, 0.26f}};
        const int x0 = 60 + (i * 3) % 5, y0 = 114 - 4 * i;
        for (int y = 0; y < 4; ++y)
            for (int x = 0; x < 24 - 2 * i; ++x)
                p.dot(x0 + x, y0 + y,
                      y == 0                        ? scale(spines[i], 1.3f)
                      : y == 3                      ? scale(spines[i], 0.5f)
                      : (x == 3 || x == 19 - 2 * i) ? Rgb{0.95f, 0.85f, 0.62f}
                                                    : spines[i]);
        room_.blend(x0, 117, {0.1f, 0.05f, 0.03f}, 0.3f);
    }
    if (showMug_->get()) {
        const int cx = static_cast<int>(MugX);
        room_.ellipse(MugX + 2, 118.5f, 11, 2.2f, 0, {0.20f, 0.10f, 0.06f}, 0.5f);
        room_.ellipse(MugX, 117.5f, 9.5f, 2.0f, 0, {0.88f, 0.80f, 0.68f});
        for (int y = 101; y < 118; ++y) {
            const int half = y > 115 ? 5 : 6;
            for (int x = -half; x <= half; ++x) {
                const float u = x / 6.5f;
                Rgb c = y > 105 && y < 111 ? Rgb{0.94f, 0.84f, 0.66f} : Rgb{0.24f, 0.50f, 0.52f};
                if (y > 105 && y < 111 && (x + y * 2 + 60) % 5 < 2)
                    c = {0.80f, 0.34f, 0.26f};
                p.dot(cx + x, y, scale(c, 0.62f + 0.55f * std::sqrt(std::max(0.0f, 1 - (u + 0.4f) * (u + 0.4f) / 2.0f))));
            }
        }
        room_.ellipse(MugX + 0.5f, 101.5f, 6.3f, 1.7f, 0, {0.34f, 0.62f, 0.64f});
        room_.ellipse(MugX + 0.5f, 101.7f, 5.0f, 1.1f, 0, {0.30f, 0.16f, 0.10f});
        for (int i = 0; i <= 10; ++i) {
            const float a = -kPi * 0.5f + kPi * i / 10.0f;
            room_.ellipse(MugX + 6.5f + 4.0f * std::cos(a), 109 + 4.2f * std::sin(a), 1.0f, 1.0f, 0, scale({0.24f, 0.50f, 0.52f}, 0.75f));
        }
        // A fern in a clay pot.
        p.box(8, 106, 19, 108, {0.86f, 0.50f, 0.34f});
        for (int y = 109; y < 119; ++y)
            for (int x = 9 + (y - 109) / 4; x <= 18 - (y - 109) / 4; ++x)
                p.dot(x, y, scale({0.76f, 0.40f, 0.26f}, 1.15f - 0.05f * (x - 9)));
        for (int i = 0; i < 11; ++i) {
            const float a = kPi * (0.08f + 0.84f * i / 10.0f), len = 13.0f + 7.0f * hash01(i * 5u + 1u);
            float x = 13.5f, y = 105.0f;
            for (int j = 0; j < static_cast<int>(len); ++j) {
                x += std::cos(a) * 0.95f;
                y += -std::sin(a) * 1.25f + 0.085f * j;
                const Rgb leaf = scale({0.36f, 0.60f, 0.30f}, 0.62f + 0.6f * grain(i, j / 2, 13));
                p.dot(static_cast<int>(x), static_cast<int>(y), leaf);
                if (j > 2 && j % 2)
                    for (int side : {-1, 1})
                        p.dot(static_cast<int>(x + side), static_cast<int>(y + 1), scale(leaf, side < 0 ? 1.1f : 0.8f));
            }
        }
    }
    // A cat on the sill with its back to us, watching the rain.
    const Rgb fur{0.86f, 0.54f, 0.28f}, stripe{0.58f, 0.30f, 0.15f};
    room_.ellipse(103, 119, 14, 2.4f, 0, {0.16f, 0.08f, 0.05f}, 0.55f);
    room_.ellipse(102, 109.5f, 11, 9.5f, 0, scale(fur, 0.86f));
    room_.ellipse(101, 102, 8.6f, 10.5f, 0.06f, fur);
    room_.ellipse(100, 86, 8.0f, 6.0f, 0, fur);
    for (int side : {-1, 1})
        for (int j = 0; j < 8; ++j)
            for (int i = -j / 2; i <= j / 2; ++i)
                p.dot(100 + side * 5 + i, 75 + j, scale(j > 2 && i == 0 ? Rgb{0.60f, 0.32f, 0.24f} : fur, 1.0f - 0.1f * side));
    for (int y = 80; y < 118; ++y)
        for (int x = 88; x < 115; ++x) {
            const size_t i = static_cast<size_t>(y * 128 + x) * 3;
            if (room_.px[i] < 0.5f)
                continue;
            const float curve = 0.05f * (x - 101) * (x - 101);
            const bool dark = y < 92 ? (std::abs(x - 100) < 4 && x % 3 == 0 && y < 87)
                                     : std::fmod(y + curve + 40.0f, 5.0f) < 1.8f && std::abs(x - 101) > 1;
            const float edge = 1.18f - 0.026f * (x - 90);
            float* c = room_.at(x, y);
            const Rgb tone = dark ? stripe : Rgb{c[0], c[1], c[2]};
            const float f = edge * (y == 92 || y == 93 ? 0.62f : 1.0f) * (0.92f + 0.14f * grain(x, y, 15));
            c[0] = tone.r * f, c[1] = tone.g * f, c[2] = tone.b * f;
        }
    for (int x = 95; x < 110; ++x) p.dot(x, 118, {0.96f, 0.80f, 0.60f}, x < 99 || x > 104 ? 0.8f : 0.2f);

    inRoom_.assign(128 * 128, 0);
    for (size_t i = 0; i < inRoom_.size(); ++i) {
        inRoom_[i] = room_.px[i * 3] != empty[i * 3] || room_.px[i * 3 + 1] != empty[i * 3 + 1] || room_.px[i * 3 + 2] != empty[i * 3 + 2];
        const float x = static_cast<float>(i % 128), y = static_cast<float>(i / 128);
        const float lamp = std::exp(-std::hypot(x + 4.0f, (y - 112.0f) * 0.9f) / 62.0f);
        const Rgb c{room_.px[i * 3], room_.px[i * 3 + 1], room_.px[i * 3 + 2]};
        // Warm from the lamp, blue where only the window reaches.
        room_.px[i * 3] = c.r * (0.17f + 0.98f * lamp);
        room_.px[i * 3 + 1] = c.g * (0.18f + 0.76f * lamp);
        room_.px[i * 3 + 2] = c.b * (0.30f + 0.46f * lamp);
    }
}

void AudioRainWindowScene::init_world()
{
    constexpr int W = 128, H = 128;
    paint_city();
    paint_room();
    beads_.assign(static_cast<size_t>(W * H), 0.0f);
    trail_.assign(static_cast<size_t>(W * H), 0.0f);
    for (int i = 0; i < W * H / 45; ++i) {
        const int x = static_cast<int>(rnd() * W), y = static_cast<int>(rnd() * H);
        beads_[static_cast<size_t>(y * W + x)] = 0.35f + rnd() * 0.65f;
    }
    drops_.clear();
    for (int i = 0; i < 9; ++i) {  // the rain has been running for a while
        drops_.push_back({rnd() * W, rnd() * 90.0f, 14.0f, 0.9f + rnd() * 0.8f, rnd() * Tau});
        const Drop& d = drops_.back();
        for (int y = 0; y < static_cast<int>(d.y); ++y)
            trail_[static_cast<size_t>(y * W + std::clamp(static_cast<int>(d.x + 0.13f * std::sin(y * 0.15f + d.wobble)), 0, W - 1))] =
                std::exp((y - d.y) / 26.0f);
    }
}

bool AudioRainWindowScene::render(rgb_matrix::FrameCanvas* canvas)
{
    AudioState::Snapshot audio;
    float dt = 0;
    canvas->Clear();
    if (!begin_frame(audio, dt))
        return false;
    constexpr int W = 128, H = 128;
    if (windows_.empty())
        init_world();
    spectrum_.update(audio, dt, 0.05f, 0.35f);

    const float kick = feature(audio, AudioProtocol::Feature::Kick);
    const float hihat = feature(audio, AudioProtocol::Feature::Hihat);
    const float bass = spectrum_.band(0.0f, 0.2f);
    if (events_.beatHit)
        beat_.hit(0.5f + 0.5f * kick);
    if (events_.dropHit) {
        drop_.hit();
        palette_.next();
    }
    if (events_.sectionHit)
        palette_.next();
    beat_.decay(dt, 0.25f);
    drop_.decay(dt, 2.2f);
    palette_.update(dt, 2.5f);

    const float rain = rain_->get();
    // Running drops: a beat releases one, a drop a whole sheet.
    auto release = [&](float x) { drops_.push_back({x, rnd() * H * 0.45f, 0.0f, 0.9f + rnd() * 0.8f, rnd() * Tau}); };
    if (events_.beatHit && rnd() < 0.85f * rain)
        release(rnd() * W);
    if (events_.dropHit)
        for (int i = 0; i < static_cast<int>(10 * rain); ++i) release(rnd() * W);
    // New beads land on the glass with the hi-hats.
    if (events_.onsetHit)
        for (int i = 0; i < static_cast<int>((4 + hihat * 10) * rain); ++i) {
            const int x = static_cast<int>(rnd() * W), y = static_cast<int>(rnd() * H);
            beads_[static_cast<size_t>(y * W + x)] = 0.5f + rnd() * 0.5f;
        }

    // --- the street: windows light up floor by floor with their band ----------
    const RGB tint = hsv(palette_.value, 0.65f, 1.0f);
    show(city_);
    for (const auto& w : windows_) {
        const float v = spectrum_.value[static_cast<size_t>(w.band * 2 % static_cast<int>(spectrum_.value.size()))];
        const float on = Painting::smoothstep(w.floor * 0.75f - 0.10f, w.floor * 0.75f + 0.12f, v);
        const RGB c = w.color * (0.36f + 0.60f * on + 0.10f * beat_.v + 0.25f * drop_.v);
        for (int y = w.y; y < w.y + w.h; ++y)
            for (int x = w.x; x < w.x + w.w; ++x) buf_.mix(x, y, c * (w.h > 3 && y == w.y + w.h / 3 ? 0.72f : 1.0f), 0.92f);
        if (w.w > 6 || w.band >= 20)  // shop fronts and neon glow in the wet air
            for (int y = w.y - 2; y < w.y + w.h + 2; ++y)
                for (int x = w.x - 2; x < w.x + w.w + 2; ++x) buf_.add(x, y, c * (w.band >= 20 ? 0.05f : 0.09f));
    }
    // Falling rain in the lamplight.
    for (int i = 0; i < static_cast<int>(46 * std::min(2.0f, rain)); ++i) {
        const float y = std::fmod(hash(i * 7 + 1) * 120.0f + time_ * (75.0f + 40.0f * hash(i * 17 + 5)), 120.0f);
        const float x = hash(i * 13 + 3) * 128.0f - y * 0.10f;
        for (int k = 0; k < 4; ++k) buf_.add(static_cast<int>(x + 0.1f * k), static_cast<int>(y) - k, RGB{40, 44, 62} * (1.0f - 0.2f * k));
    }

    // --- running drops and their wet trails --------------------------------------
    for (auto& t : trail_) t *= std::exp(-dt / 2.5f);
    for (auto& d : drops_) {
        const float gravity = 30.0f + 40.0f * bass;
        d.vy = std::min(d.vy + gravity * dt, 26.0f + 30.0f * bass);
        // Drops stick and slip, which reads much more like real glass.
        const float slip = 0.55f + 0.45f * std::sin(time_ * 3.0f + d.wobble * 5.0f);
        d.y += d.vy * dt * slip;
        d.x += std::sin(d.y * 0.15f + d.wobble) * dt * 2.0f;
        const int tx = static_cast<int>(d.x), ty = static_cast<int>(d.y);
        if (buf_.inside(tx, ty)) {
            trail_[static_cast<size_t>(ty * W + tx)] = 1.0f;
            beads_[static_cast<size_t>(ty * W + tx)] = 0.0f;  // the drop collects beads
        }
    }
    std::erase_if(drops_, [&](const Drop& d) { return d.y > H + 3; });

    // Glass: beads and trails refract (brighten) whatever is behind them.
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            const size_t i = static_cast<size_t>(y * W + x);
            const float wet = std::max(beads_[i], trail_[i] * 0.55f);
            if (wet <= 0.01f)
                continue;
            // Sample a pixel from above to fake refraction of the inverted image.
            const int sy = std::clamp(y - 3, 0, H - 1);
            const RGB behind = buf_.at(x, sy);
            buf_.at(x, y) = lerp(buf_.at(x, y), behind * 1.8f + RGB{26, 30, 40}, wet * 0.7f);
        }
    for (const auto& d : drops_) {
        const RGB behind = buf_.inside(static_cast<int>(d.x), static_cast<int>(d.y) - 4)
                               ? buf_.at(static_cast<int>(d.x), static_cast<int>(d.y) - 4)
                               : RGB{};
        buf_.disc(d.x, d.y, d.size, behind * 1.2f + RGB{50, 56, 70});
        buf_.splat(d.x - 0.5f, d.y - 0.7f, RGB{150, 150, 165});  // specular
    }

    // --- the room -------------------------------------------------------------
    const float lamp = 1.0f + 0.07f * beat_.v + 0.12f * drop_.v;
    for (int i = 0; i < W * H; ++i)
        if (inRoom_[static_cast<size_t>(i)])
            buf_.px[static_cast<size_t>(i)] = RGB{room_.px[static_cast<size_t>(i) * 3], room_.px[static_cast<size_t>(i) * 3 + 1],
                                                  room_.px[static_cast<size_t>(i) * 3 + 2]} *
                                              (255.0f * lamp);
    // Fairy lights along the top of the frame, one per band.
    for (int i = 0; i < 12; ++i) {
        const float x = 12.0f + i * 9.4f, y = 6.0f + 2.6f * std::fabs(std::sin(i * 1.05f + 0.6f));
        const float v = spectrum_.value[static_cast<size_t>(i * 2)];
        const RGB c = i % 3 == 1 ? lerp(RGB{255, 150, 90}, tint, 0.45f) : RGB{255, 196, 104};
        for (int k = 0; k < 9; ++k)
            buf_.set(static_cast<int>(x) + k, static_cast<int>(4.6f + 1.8f * std::sin(k * Pi / 9.0f)), RGB{26, 30, 28});
        buf_.disc(x, y, 3.0f, c * (0.08f + 0.22f * v));
        buf_.set(static_cast<int>(x), static_cast<int>(y), c * (0.55f + 0.45f * v));
        buf_.set(static_cast<int>(x), static_cast<int>(y) + 1, c * (0.45f + 0.45f * v));
    }
    // The cat's tail hangs over the sill and sways.
    {
        const float sway = std::sin(time_ * 0.9f) + 0.4f * std::sin(time_ * 2.3f) + 0.5f * beat_.v;
        for (int k = 0; k < 17; ++k) {
            const float t = k / 16.0f, x = 112.0f + 5.0f * std::sin(t * 2.4f) + sway * 2.4f * t * t,
                        y = 115.0f + 11.0f * t - 5.0f * t * t * t;
            buf_.disc(x, y, 1.9f - 0.7f * t, (k / 2) % 3 == 2 ? RGB{54, 30, 24} : RGB{82, 50, 34}, false);
        }
    }
    if (showMug_->get()) {
        const float mids = spectrum_.band(0.25f, 0.6f);
        for (int w = 0; w < 3; ++w)
            for (int k = 0; k < 24; ++k) {
                const float yy = 99.0f - k * 1.1f;
                const float xx = MugX - 3 + w * 3 + std::sin(k * 0.35f - time_ * 1.6f + w * 2.0f) * (1.0f + k * 0.12f) * (0.6f + mids);
                buf_.splat(xx, yy, RGB{200, 180, 165} * ((1.0f - k / 24.0f) * (0.16f + 0.16f * mids)));
            }
    }

    present_picture(canvas);
    return true;
}

SceneDescriptor AudioRainWindowScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "window";
    d.tags = {"music", "rain", "night", "fits:rain", "fits:storm", "fits:cloudy", "city", "cozy", "spectrum", "audio-reactive", "beat-driven", "music-showcase",
              "style:hiphop", "style:chill"};
    d.intensity = 0.32f;
    d.motion = 0.35f;
    d.music_affinity = 1.0f;
    d.performance_cost = 0.35f;
    return d;
}
}  // namespace Scenes
