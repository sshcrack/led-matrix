#include "RiverVillageScene.h"

#include <chrono>

#include "Backdrop.h"

namespace Hobbies {
RiverVillageScene::RiverVillageScene()
{
    use_environment({Environment::TimeOfDay::Dusk, Environment::Weather::Clear, Environment::Season::Spring});
    use_music_layer();
}

void RiverVillageScene::village(double seconds)
{
    const Artwork a(cv_);
    const auto& l = env();
    const auto timber = lit({0.23f, 0.12f, 0.12f});
    const auto tiles = terrain({0.18f, 0.23f, 0.32f});
    const Rgb amber{1, 0.60f, 0.19f};
    const auto glass = lit({0.43f, 0.53f, 0.61f});
    const auto ridge = lit({0.32f, 0.36f, 0.55f}, 0.58f);
    const auto snow = lit({0.98f, 0.91f, 0.9f}, 0.35f);
    for (int x = 0; x < 128; ++x) {
        const float u = std::abs(x - 79.0f);
        const float y = 26 + 0.68f * std::max(0.f, u - 4) + 2 * hash01(x / 3);
        if (y < 70) {
            a.rect(x, y, 1, 71 - y, x < 79 ? ridge : scale(ridge, 0.78f));
            const float cap = 38 + 4 * l.winter + 4 * hash01(x);
            if (y < cap)
                a.rect(x, y, 1, cap - y, x < 79 ? snow : scale(snow, 0.76f));
        }
    }
    cv_.fill_below([&](float x) { return a.sy * (67 - 16 * hill(x / a.sx, 1.3f)); }, plant({0.22f, 0.39f, 0.34f}, 0.4f));
    for (int x = 0; x < 128; x += 4) a.pine(x, 68, 6 + 12 * hash01(x + 9), plant({0.08f, 0.19f, 0.18f}), plant({0.14f, 0.29f, 0.21f}));
    a.rect(0, 68, 128, 26, meadow({0.32f, 0.50f, 0.25f}));
    a.rect(0, 68, 128, 2, timber);
    // Two cream and vermilion cars pass behind the roofs.
    const float front = static_cast<float>(std::fmod(seconds + 2.0, 180.0)) * 13;
    if (front < 170) {
        for (int car = 0; car < 2; ++car) {
            float x = front - 19 - car * 20;
            a.rect(x, 61, 19, 7, subject({0.94f, 0.83f, 0.61f}));
            a.rect(x, 66, 19, 2, subject({0.87f, 0.18f, 0.09f}));
            for (int j = 0; j < 4; ++j) a.rect(x + 1 + 4 * j, 62, 3, 3, mix(tiles, amber, l.lamp()));
        }
        a.rect(front - 1, 65, 2, 1, {1, 0.94f, 0.65f});
    }
    auto house = [&](int x, int base, int width, int height, int id) {
        const int roof = base - height;
        a.rect(x, roof, width, height, timber);
        a.rect(x + 1, roof + 2, width - 2, height - 3, lit({0.84f, 0.66f, 0.46f}));
        for (int row = 0; row < 6; ++row) {
            const int inset = 5 - row * 2;
            a.rect(x + inset, roof - 5 + row, width - 2 * inset, 1, row == 5 ? timber : tiles);
        }
        a.rect(x - 5, roof - 1, 3, 1, tiles);
        a.rect(x + width + 2, roof - 1, 3, 1, tiles);
        for (int j = 2; j < width - 3; j += 5) {
            const float offset = hash01(id * 117 + j);
            const float cycle = static_cast<float>(std::fmod(seconds, 1200.0) / 1200.0);
            const float occupied = std::clamp(0.7f + 1.6f * std::sin(6.283185f * (cycle + offset)), 0.0f, 1.0f);
            const float light = std::clamp(l.lamp() * 1.8f - offset * 0.65f, 0.f, 1.f) * (0.35f + 0.65f * occupied);
            a.rect(x + j, roof + 3, 4, height - 4, timber);
            a.rect(x + j + 1, roof + 4, 2, height - 6, mix(glass, amber, light));
            cv_.glow((x + j + 2) * a.sx, (roof + 6) * a.sy, 6 * a.sx, amber, 0.19f * light);
        }
    };
    // Tiered temple on the left hillside.
    a.rect(23, 26, 1, 48, timber);
    for (int i = 0; i < 3; ++i) house(18 - 2 * i, 50 + 12 * i, 11 + 4 * i, 9, i);
    house(-4, 88, 21, 14, 4);
    house(27, 90, 25, 15, 5);
    house(62, 85, 16, 10, 6);
    house(90, 89, 20, 13, 7);
    house(115, 86, 17, 14, 8);
    for (int x : {20, 56, 83, 114}) {
        Environment::paint_tree(surface(), l, x * a.sx, 92 * a.sy, (x == 114 ? 35 : 20) * a.sy, x, 0, 0.1f);
    }
    const float wet = l.wetness * (1 - l.snow_cover);
    const auto paving = mix(terrain({0.38f, 0.34f, 0.35f}), from_env(l.sky(0.7f)), wet * 0.45f);
    a.rect(0, 91, 128, 3, paving);
    for (int x = 3; x < 128; x += 17) {
        a.rect(x, 83, 1, 9, timber);
        a.rect(x - 1, 83, 3, 4, mix(subject({0.8f, 0.12f, 0.05f}), amber, l.lamp()));
        a.rect(x - 1, 82, 3, 1, tiles);
        a.rect(x - 2, 92, 5, 1, mix(paving, amber, wet * l.lamp() * 0.6f));
        cv_.glow(x * a.sx, 85 * a.sy, 7 * a.sx, amber, 0.4f * l.lamp());
    }
}

void RiverVillageScene::river(float phase)
{
    const int bank = std::clamp(static_cast<int>(std::lround(94 * cv_.h / 128.f)), 1, cv_.h);
    const auto water = mix(lit({0.06f, 0.26f, 0.34f}), from_env(env().sky(0.82f)), 0.32f);
    for (int y = bank; y < cv_.h; ++y) {
        const float v = float(y - bank) / (cv_.h - bank);
        const int source = std::max(0, bank - 1 - 2 * (y - bank));
        const float wave = std::sin(y * 2.7f + phase) * (1 + 3 * v);
        for (int x = 0; x < cv_.w; ++x) {
            int col = std::clamp(x + int(wave + hash01(y * 217 + x / 5) * 2 - 1), 0, cv_.w - 1);
            const float* p = cv_.at(col, source);
            cv_.set(x, y, mix(water, {p[0], p[1], p[2]}, 0.72f - 0.44f * v));
        }
        if (y % 3 == 0)
            cv_.add(int((0.5f + 0.46f * std::sin(phase + y)) * cv_.w), y, {1, 0.76f, 0.44f}, 0.25f);
    }
}

bool RiverVillageScene::render(rgb_matrix::FrameCanvas* canvas)
{
    float dt = 0;
    begin_frame(dt);
    const auto& frame = frame_context();
    const double now = frame.deterministic ? frame.elapsed_seconds
                                           : std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count();
    const double seconds = now * speed_->get();
    const float phase = static_cast<float>(std::fmod(seconds, 4.0)) * 1.57079633f;
    const Artwork a(cv_);
    paint_sky_layers(69 * a.sy);
    paint_music_layer(nullptr, music_bars(65 * a.sy, 55 * a.sy));
    // A brief meteor on clear nights, once every eleven minutes.
    const float streak = static_cast<float>(std::fmod(seconds + 656.0, 660.0));
    if (streak < 1.f && env().night > 0.1f) {
        const float strength = env().night * (1 - env().overcast) * std::sin(streak * 3.14159265f);
        for (int i = 0; i < 12; ++i) {
            const float x = 108 - 47 * streak + i;
            cv_.add(static_cast<int>(x * a.sx), static_cast<int>((6 + 18 * streak - 0.38f * i) * a.sy), {0.72f, 0.87f, 1.f},
                    strength * (1 - i / 12.f));
        }
    }
    village(seconds);
    river(phase);
    Environment::paint_fog(surface(), env(), t_, 50 * a.sy, cv_.h);
    const float fireflies = env().summer * env().lamp() * (1 - env().rain);
    for (int i = 0; i < 12 && fireflies > 0.02f; ++i) {
        const float x = 128 * hash01(i + 5) + 4 * std::sin(phase + i);
        const float y = 84 + 7 * std::cos(phase + 2 * i);
        cv_.glow(x * a.sx, y * a.sy, 2 * a.sx, {0.8f, 1, 0.2f}, fireflies * std::max(0.f, std::sin(phase + i * 3)));
    }
    paint_weather(std::clamp(float(frame.delta_seconds), 0.f, 0.1f), 69 * a.sy);
    present(canvas);
    wait_until_next_frame();
    return true;
}

Scenes::SceneDescriptor RiverVillageScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "scenery";
    d.tags = {"scenery", "landscape", "calm", "cozy", "home", "fits:dusk", "fits:night", "fits:spring", "fits:snow"};
    d.intensity = 0.16f;
    d.motion = 0.12f;
    d.music_affinity = 0.05f;
    d.performance_cost = 0.35f;
    environment_->add_variants(d);
    music_layer_->describe(d);
    return d;
}
}  // namespace Hobbies
