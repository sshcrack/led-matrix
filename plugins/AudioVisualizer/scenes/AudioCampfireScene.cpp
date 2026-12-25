#include "AmbientMusicScenes.h"
#include "shared/matrix/halo/layer.h"

namespace Scenes {
using namespace AudioKit;

namespace {
RGB fire_palette(float h)
{
    h = std::clamp(h, 0.0f, 1.0f);
    if (h < 0.22f)
        return RGB{120, 10, 4} * (h / 0.22f);
    if (h < 0.48f)
        return lerp(RGB{120, 10, 4}, RGB{235, 80, 10}, (h - 0.22f) / 0.26f);
    if (h < 0.75f)
        return lerp(RGB{235, 80, 10}, RGB{255, 190, 40}, (h - 0.48f) / 0.27f);
    return lerp(RGB{255, 190, 40}, RGB{255, 245, 200}, (h - 0.75f) / 0.25f);
}
}  // namespace

AudioCampfireScene::AudioCampfireScene()
{
    art_canvas_ = true;
    Environment::Adapt adapt;
    adapt.time = false;  // a campfire scene is a night scene
    adapt.weather_allowed = {Environment::Weather::Clear,   Environment::Weather::PartlyCloudy,
                             Environment::Weather::Overcast, Environment::Weather::Fog,
                             Environment::Weather::Drizzle,  Environment::Weather::Rain,
                             Environment::Weather::Snow};
    adapt.season_variants = {Environment::Season::Winter};  // spring/autumn barely change a night fire
    env_ = std::make_unique<Environment::SceneEnvironment>(
        Environment::Defaults{Environment::TimeOfDay::Night, Environment::Weather::Clear, Environment::Season::Summer},
        adapt);
}

void AudioCampfireScene::register_properties()
{
    add_property(sensitivity_);
    add_property(fireSize_);
    for (const auto& p : env_->properties()) add_property(p);
}

void AudioCampfireScene::initialize(int width, int height)
{
    AmbientMusicScene::initialize(width, height);
    precip_.reset();
    env_->snap();
    moonlit_.clear();
}

void AudioCampfireScene::paint_camp()
{
    using namespace Painting;
    using Painting::Rgb;
    const auto& L = env_->look();
    Canvas bg;
    bg.resize(128, 128);
    const Environment::Surface s{bg.px.data(), 128, 128, 1.0f};
    // --- under the night sky: mountains, a lake and the woods around it ---
    Environment::paint_sky(s, L, 80);
    for (int y = 0; y < 80; ++y)  // a little more blue than the plain night
        for (int x = 0; x < 128; ++x) {
            const float milky = std::exp(-std::pow((y - 30 + (x - 64) * 0.35f) / 15.0f, 2.0f)) * soft_noise(x * 0.09f, y * 0.12f, 4);
            bg.add(x, y, mix({0.16f, 0.17f, 0.36f}, {0.42f, 0.32f, 0.44f}, y / 80.0f),
                   (0.16f + 0.30f * (y / 80.0f) + 0.42f * milky * (1 - L.clouds)) * (1.0f - 0.6f * L.overcast));
        }
    Environment::paint_moon(s, L, {92, 18}, 5.0f);
    Painter far_off(bg, L);
    far_off.side = 1.0f;
    for (int layer = 0; layer < 2; ++layer) {
        far_off.depth = layer ? 0.55f : 0.85f;
        for (int x = 0; x < 128; ++x) {
            const float peak = layer ? 63 - 15 * hill(x * 1.2f, 2.1f)
                                     : 55 - 26 * std::max(0.0f, 1 - std::fabs(x - 58.0f) / 34.0f) - 9 * hill(x * 2.4f, 0.8f);
            const float next = layer ? 63 - 15 * hill((x + 1) * 1.2f, 2.1f)
                                     : 55 - 26 * std::max(0.0f, 1 - std::fabs(x - 57.0f) / 34.0f) - 9 * hill((x + 1) * 2.4f, 0.8f);
            for (int y = static_cast<int>(peak); y < 80; ++y) {
                const float facet =
                    0.80f + 0.35f * soft_noise(x * 0.22f + y * 0.12f, y * 0.10f, 9) + 0.25f * std::clamp(next - peak, -1.0f, 1.0f);
                const float cap = layer ? 0.0f : std::clamp((peak + 7 + 6 * soft_noise(x * 0.35f, 1, 3) - y) / 2.0f, 0.0f, 1.0f);
                far_off.dot(x, y,
                            scale(mix(layer ? Rgb{0.32f, 0.42f, 0.44f} : Rgb{0.52f, 0.52f, 0.64f}, {1.2f, 1.25f, 1.4f},
                                      std::max(cap, L.snow_cover * 0.6f)),
                                  facet));
            }
        }
    }
    far_off.depth = 0.35f;
    for (int i = 0; i < 34; ++i)
        far_off.conifer(i * 4.0f + 2 * hash01(i + 60u), 80, 7 + 9 * hash01(i + 5u) + 0.10f * std::abs(i * 4 - 64), i + 5u,
                        {0.20f, 0.36f, 0.32f});
    // The lake mirrors what stands behind it.
    for (int y = 80; y < 92; ++y)
        for (int x = 0; x < 128; ++x) {
            const float* m = bg.at(std::clamp(x + static_cast<int>(2 * grain(0, y, 5)) - 1, 0, 127),
                                   std::max(0, 79 - static_cast<int>((y - 80) * 3.4f)));
            const float ripple = soft_noise(x * 0.12f, y * 1.1f, 6) > 0.64f ? 0.10f : 0.0f;
            bg.set(x, y, {m[0] * 0.75f + 0.02f + ripple * 0.6f, m[1] * 0.78f + 0.03f + ripple * 0.7f, m[2] * 0.85f + 0.05f + ripple});
        }
    far_off.mist(72, 86, 0.30f + 0.4f * L.fog, 7);
    const std::vector<float> distant = bg.px;

    // --- the clearing in plain colours; light is added below ---
    const auto day = studio(L);
    Painter p(bg, day);
    auto shore = [](float x) {
        return 90.0f + 1.6f * std::sin(x * 0.10f + 1.0f) - 5.0f * Painting::smoothstep(34, 0, x) - 5.0f * Painting::smoothstep(92, 128, x);
    };
    p.meadow(shore, {0.42f, 0.50f, 0.26f}, {0.34f, 0.38f, 0.20f}, 12, 0.0f);
    for (int y = 92; y < 128; ++y)  // trodden earth round the fire
        for (int x = 0; x < 128; ++x) {
            const float d = std::hypot((x - 64) / 38.0f, (y - 107) / 13.0f) + 0.25f * (soft_noise(x * 0.2f, y * 0.3f, 13) - 0.5f);
            if (d < 1.0f)
                p.dot(x, y, scale(p.snowy({0.52f, 0.38f, 0.26f}, 0.55f), 0.85f + 0.25f * grain(x, y, 14)), std::min(1.0f, (1 - d) * 4));
        }
    struct Pine {
        float x, base, height;
    };
    for (const Pine& t : {Pine{30, 87, 38}, {99, 87, 36}, {113, 88, 58}, {15, 88, 56}, {1, 92, 78}, {126, 93, 82}}) {
        p.side = t.x < 64 ? 1.0f : -1.0f;
        p.conifer(t.x, t.base, t.height, static_cast<uint32_t>(t.x + 9), {0.24f, 0.42f, 0.26f});
    }
    // Tent: the lit front, the side falling back to the left, an open flap.
    p.side = 1.0f;
    for (int y = 66; y < 102; ++y) {
        const float t = (y - 66) / 35.0f;
        const int mid = 30, half = static_cast<int>(17 * t), back = static_cast<int>(mid - 17 * t - 17 + 3 * t);
        if (y > 68)
            for (int x = std::max(0, back); x < mid - half; ++x) {
                const float fold = 0.86f + 0.12f * std::sin(x * 0.9f - y * 0.3f) + 0.08f * grain(x, y, 17);
                p.dot(x, y, mix(scale({0.62f, 0.42f, 0.20f}, 0.66f * fold), {0.93f, 0.95f, 1.0f}, L.snow_cover * (1 - t) * 0.9f));
            }
        for (int x = mid - half; x <= mid + half; ++x) {
            const float u = half > 0 ? static_cast<float>(x - mid) / half : 0.0f;
            const bool open = t > 0.22f && std::fabs(u + 0.06f) < 0.42f - 0.10f * std::sin(t * 3.0f);
            const bool hem = std::fabs(std::fabs(u) - 1.0f) * half < 1.0f;
            Rgb c = scale({0.90f, 0.58f, 0.25f}, 0.88f + 0.10f * u + 0.08f * grain(x, y, 18));
            if (hem)
                c = {1.0f, 0.82f, 0.52f};
            if (open)
                c = {0.16f, 0.09f, 0.06f};
            p.dot(x, y, c);
        }
    }
    bg.capsule(30, 63, 0.5f, 30, 68, 0.5f, {0.55f, 0.38f, 0.24f});
    for (const auto& [x0, y0, x1, y1] : {std::array{47.0f, 101.0f, 53.0f, 104.0f}, {30.0f, 66.0f, 52.0f, 99.0f}})
        bg.capsule(x0, y0, 0.2f, x1, y1, 0.2f, {0.80f, 0.74f, 0.60f}, 0.55f);
    p.box(24, 100, 34, 102, {0.60f, 0.26f, 0.22f});  // a rolled blanket at the entrance
    p.box(24, 100, 34, 100, {0.82f, 0.42f, 0.34f});

    // Two people on a log: one plays the guitar, one listens with a mug.
    p.side = -1.0f;
    for (int x = 86; x < 126; ++x)
        for (int y = 101; y < 107; ++y)
            p.dot(x, y, scale({0.44f, 0.29f, 0.19f}, (y == 101 ? 1.4f : y == 106 ? 0.55f : 0.95f) * (0.82f + 0.3f * grain(x / 3, y, 19))));
    bg.ellipse(86, 103.8f, 2.0f, 3.0f, 0, {0.78f, 0.58f, 0.36f});
    bg.ellipse(86, 103.8f, 1.0f, 1.8f, 0, {0.56f, 0.38f, 0.22f});
    auto sitter = [&](float x, Rgb jumper, Rgb trousers, Rgb hair, bool cap) {
        const Rgb skin{0.92f, 0.68f, 0.52f};
        bg.capsule(x + 1, 100, 2.9f, x - 7, 98.5f, 2.2f, scale(trousers, 0.85f));  // thigh, shin, boot
        bg.capsule(x - 7, 98.5f, 2.1f, x - 8, 107, 1.6f, trousers);
        bg.capsule(x - 8.2f, 108, 1.7f, x - 11, 108.3f, 1.2f, {0.36f, 0.24f, 0.18f});
        bg.capsule(x + 1.6f, 99, 4.3f, x, 88.5f, 3.6f, scale(jumper, 0.72f));
        bg.capsule(x + 0.4f, 98.5f, 3.4f, x - 1, 88.5f, 2.8f, jumper);
        bg.capsule(x - 0.8f, 86, 1.3f, x - 1, 84, 1.3f, skin);
        bg.ellipse(x - 1.4f, 80.5f, 3.6f, 4.0f, 0, skin);
        bg.ellipse(x + 0.2f, 79.0f, 3.7f, 3.8f, 0, hair);
        bg.ellipse(x - 2.6f, 81.4f, 2.4f, 2.7f, 0, skin);
        bg.set(static_cast<int>(x - 4), 81, {0.20f, 0.13f, 0.12f});
        if (cap) {
            bg.ellipse(x - 0.6f, 77.2f, 4.0f, 2.3f, 0, {0.76f, 0.26f, 0.22f});
            p.box(static_cast<int>(x - 5), 78, static_cast<int>(x + 2), 78, {0.94f, 0.82f, 0.66f});
            bg.ellipse(x + 0.4f, 74.6f, 1.2f, 1.2f, 0, {0.94f, 0.82f, 0.66f});
        }
        else {
            bg.ellipse(x + 3.4f, 81.5f, 1.8f, 3.6f, 0.2f, hair);
        }
    };
    sitter(117, {0.86f, 0.66f, 0.30f}, {0.30f, 0.34f, 0.46f}, {0.34f, 0.20f, 0.13f}, false);
    bg.capsule(116, 90, 1.5f, 111, 94, 1.3f, {0.95f, 0.75f, 0.36f});
    bg.capsule(111, 94, 1.2f, 108, 91.5f, 1.1f, {0.95f, 0.75f, 0.36f});
    p.box(105, 88, 108, 91, {0.86f, 0.90f, 0.92f});
    sitter(99, {0.28f, 0.50f, 0.52f}, {0.42f, 0.32f, 0.26f}, {0.24f, 0.15f, 0.11f}, true);
    bg.capsule(92, 93, 0.9f, 80.5f, 87.5f, 0.7f, {0.46f, 0.28f, 0.17f});  // guitar
    bg.capsule(81, 87.8f, 1.2f, 79.5f, 87, 1.0f, {0.30f, 0.18f, 0.12f});
    bg.ellipse(97.5f, 95.6f, 4.8f, 4.0f, 0.4f, {0.55f, 0.30f, 0.14f});
    bg.ellipse(97.3f, 95.4f, 4.2f, 3.4f, 0.4f, {0.90f, 0.58f, 0.26f});
    bg.ellipse(92.8f, 93.2f, 3.2f, 2.8f, 0.4f, {0.90f, 0.58f, 0.26f});
    bg.ellipse(95.0f, 94.3f, 1.3f, 1.3f, 0, {0.20f, 0.10f, 0.07f});
    bg.capsule(97, 90, 1.5f, 90, 94.5f, 1.2f, {0.38f, 0.64f, 0.64f});
    bg.capsule(90, 94.5f, 1.1f, 86.5f, 90.8f, 1.0f, {0.38f, 0.64f, 0.64f});
    bg.ellipse(86, 90.2f, 1.3f, 1.3f, 0, {0.92f, 0.68f, 0.52f});

    // A dog asleep on the other side.
    const Rgb fur{0.80f, 0.50f, 0.26f}, pale{0.96f, 0.86f, 0.70f};
    bg.ellipse(31, 113.2f, 11, 2, 0, {0.12f, 0.09f, 0.06f}, 0.5f);
    bg.ellipse(28, 109.4f, 8.6f, 4.6f, -0.05f, fur);
    bg.ellipse(30, 107.0f, 6.0f, 2.2f, 0, scale(fur, 1.2f));
    bg.capsule(21, 111, 1.7f, 27, 113, 1.4f, scale(fur, 0.85f));
    bg.capsule(27, 113, 1.4f, 32, 112.6f, 0.9f, pale);
    bg.ellipse(37.4f, 109.6f, 3.7f, 3.1f, 0.2f, fur);
    bg.ellipse(40.6f, 111.2f, 2.4f, 1.6f, 0.1f, pale);
    bg.set(42, 110, {0.12f, 0.08f, 0.07f});
    bg.set(38, 109, {0.20f, 0.12f, 0.08f});
    bg.set(39, 109, {0.20f, 0.12f, 0.08f});
    bg.capsule(35.4f, 107.4f, 1.3f, 34.2f, 110.5f, 0.9f, scale(fur, 0.62f));

    // Ring of stones and the crossed logs.
    for (int i = 0; i < 12; ++i) {
        const float a = kTau * i / 12.0f, x = 64 + 17 * std::cos(a), y = 108 + 4.6f * std::sin(a), r = 2.0f + 0.7f * hash01(i * 3u);
        if (std::sin(a) < -0.1f || std::sin(a) >= -0.1f) {
            bg.ellipse(x, y, r * 1.25f, r, 0, scale({0.60f, 0.56f, 0.54f}, 0.75f + 0.3f * hash01(i + 7u)));
            bg.ellipse(x + (x < 64 ? 0.7f : -0.7f), y - 0.8f, r * 0.7f, r * 0.45f, 0, {0.90f, 0.82f, 0.74f}, 0.7f);
        }
    }
    bg.ellipse(64, 107.5f, 13, 3, 0, {0.16f, 0.10f, 0.08f});
    for (const auto& [x0, y0, x1, y1] :
         {std::array{53.0f, 108.5f, 72.0f, 103.0f}, {75.0f, 108.5f, 56.0f, 103.0f}, {58.0f, 110.0f, 70.0f, 109.0f}}) {
        bg.capsule(x0, y0, 1.7f, x1, y1, 1.4f, {0.34f, 0.20f, 0.13f});
        bg.capsule(x0, y0 - 0.8f, 0.5f, x1, y1 - 0.8f, 0.4f, {0.62f, 0.38f, 0.22f}, 0.8f);
    }
    // A kettle on a flat stone, warm on one side.
    bg.ellipse(48, 118, 6, 1.8f, 0, {0.56f, 0.52f, 0.50f});
    bg.ellipse(48, 113.6f, 4.0f, 3.5f, 0, {0.36f, 0.46f, 0.52f});
    bg.ellipse(49.4f, 112.8f, 2.2f, 2.2f, 0, {0.62f, 0.74f, 0.78f}, 0.8f);
    bg.capsule(51, 113, 0.7f, 54, 111, 0.5f, {0.42f, 0.54f, 0.60f});
    bg.capsule(45.5f, 109, 0.4f, 50.5f, 109, 0.4f, {0.24f, 0.22f, 0.24f});
    p.box(47, 109, 49, 109, {0.70f, 0.40f, 0.26f});

    // --- light: a cool moonlit version and what the fire adds ---
    moonlit_.assign(128 * 128, {});
    firelit_.assign(128 * 128, {});
    const float moon = 0.80f + 0.35f * L.moon_light * (1 - L.overcast), damp = 1.0f - 0.25f * L.wetness;
    for (int y = 0; y < 128; ++y)
        for (int x = 0; x < 128; ++x) {
            const size_t i = static_cast<size_t>(y * 128 + x);
            const float* c = bg.at(x, y);
            if (c[0] == distant[i * 3] && c[1] == distant[i * 3 + 1] && c[2] == distant[i * 3 + 2]) {
                moonlit_[i] = RGB{c[0], c[1], c[2]} * 255.0f;
                // The fire lies on the lake as a shimmer.
                if (y >= 82 && std::fabs(x - 64.0f) < 13.0f)
                    firelit_[i] = RGB{255, 130, 40} * (0.42f * (1 - std::fabs(x - 64.0f) / 13.0f) *
                                                       (soft_noise(x * 0.25f, y * 1.3f, 8) > 0.42f ? 1.0f : 0.25f));
                continue;
            }
            moonlit_[i] = RGB{c[0] * 0.15f, c[1] * 0.19f, c[2] * 0.33f} * (255.0f * moon * damp);
            const float d = std::hypot((x - 64.0f) * 0.92f, (y - 98.0f) * (y > 98 ? 1.25f : 0.95f));
            const float reach = 1.0f / (1.0f + d * d / 760.0f) + 0.06f;
            firelit_[i] = RGB{c[0] * 1.18f, c[1] * 0.70f, c[2] * 0.36f} * (255.0f * reach * damp);
        }
    // A lantern burns inside the tent.
    for (int y = 66; y < 103; ++y)
        for (int x = 0; x < 50; ++x) {
            const size_t i = static_cast<size_t>(y * 128 + x);
            const float* c = bg.at(x, y);
            if (c[0] == distant[i * 3] && c[1] == distant[i * 3 + 1])
                continue;
            const float t = (y - 66) / 35.0f, half = 17 * t;
            if (std::fabs(x - 30.0f) > half && (x > 30 || x < 13 - 14 * t))
                continue;
            const float d = std::hypot(x - 28.0f, y - 91.0f);
            const bool inside = c[0] < 0.2f;
            moonlit_[i] = moonlit_[i] + (inside ? RGB{255, 176, 82} * (0.95f * std::exp(-d / 11.0f))
                                                : RGB{c[0] * 1.0f, c[1] * 0.72f, c[2] * 0.4f} * (150.0f * std::exp(-d / 17.0f)));
        }
}

bool AudioCampfireScene::render(rgb_matrix::FrameCanvas* canvas)
{
    AudioState::Snapshot audio;
    float dt = 0;
    canvas->Clear();
    if (!begin_frame(audio, dt))
        return false;
    constexpr int W = 128, H = 128;
    const auto& L = env_->update(dt);
    const Environment::Surface surf{&buf_.px[0].r, W, H, 255.0f};
    if (Painting::look_changed(L, paintedFor_) || moonlit_.empty())
        paint_camp();
    if (heat_.empty())
        heat_.assign(static_cast<size_t>(FireW * FireH), 0.0f);
    spectrum_.update(audio, dt, 0.05f, 0.30f);

    const float kick = feature(audio, AudioProtocol::Feature::Kick);
    const float hihat = feature(audio, AudioProtocol::Feature::Hihat);
    const float bass = spectrum_.band(0.0f, 0.25f);
    const float energy = spectrum_.level;
    if (events_.beatHit)
        beat_.hit(0.4f + 0.6f * kick);
    if (events_.dropHit)
        drop_.hit();
    beat_.decay(dt, 0.20f);
    drop_.decay(dt, 1.3f);

    constexpr int groundY = 106;
    const int fireX0 = W / 2 - FireW / 2;
    const int fireY0 = groundY - FireH + 2;

    auto spawnSpark = [&](float speed) {
        sparks_.push_back({W * 0.5f + (rnd() - 0.5f) * 10.0f, static_cast<float>(groundY - 8 - rnd() * 10), (rnd() - 0.5f) * 14.0f,
                           -(25.0f + rnd() * 25.0f) * speed, 0.0f, 0.8f + rnd() * 1.1f});
    };
    if (events_.onsetHit)
        for (int i = 0; i < 3 + static_cast<int>(hihat * 4); ++i) spawnSpark(1.0f);
    if (events_.dropHit)
        for (int i = 0; i < 40; ++i) spawnSpark(1.6f);
    if (rnd() < dt * (1.5f + hihat * 10.0f))
        spawnSpark(0.8f);
    if (sparks_.size() > 200)
        sparks_.erase(sparks_.begin(), sparks_.begin() + static_cast<std::ptrdiff_t>(sparks_.size() - 200));

    // --- fire simulation (classic heat propagation, two steps per frame) ---
    // Smoothed: each step's base row rises through the flame, so a beat-by-beat
    // drive would show up as horizontal stripes.
    const float target_drive = std::clamp(0.50f + bass * 0.40f + beat_.v * 0.35f + drop_.v * 0.4f, 0.0f, 1.4f);
    drive_ += (target_drive - drive_) * (1.0f - std::exp(-dt / 0.45f));
    const float drive = drive_;
    const float decay = 0.034f / (fireSize_->get() * (0.75f + 0.45f * energy + 0.25f * beat_.v + 0.3f * drop_.v));
    const float wind = std::clamp(audio.feature(AudioProtocol::Feature::StereoBalance), -1.0f, 1.0f) * 0.6f + std::sin(time_ * 0.7f) * 0.3f;
    for (int step = 0; step < 2; ++step) {
        for (int x = 0; x < FireW; ++x) {
            const float u = (x + 0.5f) / FireW * 2.0f - 1.0f;
            const float bell = std::exp(-u * u * 3.0f);
            // Slowly wandering hot spots along the base grow into tongues.
            const float tongues = 0.55f + 0.45f * std::sin(x * 0.62f + time_ * 2.3f) * std::sin(x * 0.24f - time_ * 1.3f);
            heat_[static_cast<size_t>((FireH - 1) * FireW + x)] =
                std::clamp(drive * bell * (0.55f + 0.6f * tongues + 0.25f * rnd()), 0.0f, 1.2f);
        }
        for (int y = 0; y < FireH - 1; ++y)
            for (int x = 0; x < FireW; ++x) {
                const float r = rnd();
                const int sx = std::clamp(x + static_cast<int>(std::round((r - 0.5f) * 1.2f + wind * r)), 1, FireW - 2);
                // Average the three cells below: heat rises as connected
                // tongues instead of per-cell horizontal streaks.
                const float* row = &heat_[static_cast<size_t>((y + 1) * FireW)];
                const float below = (row[sx - 1] + 2.0f * row[sx] + row[sx + 1]) * 0.25f;
                heat_[static_cast<size_t>(y * FireW + x)] = std::max(0.0f, below - decay * (0.55f + 0.9f * rnd()));
            }
    }
    float fireMass = 0.0f;
    for (float h : heat_) fireMass += h;
    fireMass /= static_cast<float>(FireW * FireH);
    glow_ += (fireMass * 3.0f - glow_) * (1.0f - std::exp(-dt / 0.08f));

    // --- the camp in moonlight plus the light of the flames ----------------
    const float grey = std::clamp(L.overcast * 0.9f + L.fog * 0.6f, 0.0f, 1.0f);
    const float light = std::min(1.45f, 0.42f + 0.95f * glow_ + 0.10f * beat_.v + 0.25f * drop_.v) *
                        (1.0f + 0.05f * std::sin(time_ * 9.0f) * std::sin(time_ * 5.3f));
    for (size_t i = 0; i < buf_.px.size(); ++i) buf_.px[i] = moonlit_[i] + firelit_[i] * light;
    const float treble = spectrum_.band(0.65f, 1.0f);
    const float starsVisible = std::clamp(1.0f - L.clouds * 0.7f - grey * 1.2f, 0.0f, 1.0f);
    for (int i = 0; starsVisible > 0.02f && i < 90; ++i) {
        const int sx = static_cast<int>(hash(i * 3 + 7) * W), sy = static_cast<int>(hash(i * 19 + 1) * 46);
        if (firelit_[static_cast<size_t>(sy * W + sx)].r > 0.0f || AudioKit::len(sx - 92.0f, sy - 18.0f) < 8.0f ||
            sy > 26 + std::abs(sx - 58) * 0.7f)
            continue;  // behind a tree, the moon or a peak
        const float tw = 0.35f + 0.65f * std::fabs(std::sin(time_ * (0.5f + hash(i) * 1.8f) + i));
        buf_.add(sx, sy, RGB{170, 170, 205} * (tw * (0.35f + 0.5f * hash(i * 31) + treble * 0.6f) * starsVisible));
    }
    // The player's hand strums along.
    {
        const float strum = std::sin(time_ * 8.0f) * (0.5f + 1.3f * spectrum_.band(0.25f, 0.6f));
        const int hx = 95, hy = static_cast<int>(94.5f + strum);
        const RGB skin = RGB{235, 150, 90} * std::min(1.0f, 0.25f + 0.45f * light);
        buf_.set(hx, hy, skin);
        buf_.set(hx + 1, hy, skin);
        buf_.set(hx, hy + 1, skin * 0.8f);
    }

    // Mist sits in front of the trees and ground; the fire glows through it.
    Environment::paint_fog(surf, L, time_, 62.0f, static_cast<float>(H));
    // --- flames -----------------------------------------------------------
    for (int y = 0; y < FireH; ++y)
        for (int x = 0; x < FireW; ++x) {
            const float h = heat_[static_cast<size_t>(y * FireW + x)];
            if (h < 0.04f)
                continue;
            buf_.add(fireX0 + x, fireY0 + y, fire_palette(h) * std::min(1.0f, h * 3.0f));
        }
    // Embers glowing in the logs.
    for (int e = 0; e < 8; ++e)
        buf_.add(W / 2 - 7 + static_cast<int>(hash(e * 5) * 14), groundY - 1 + static_cast<int>(hash(e * 3) * 2),
                 RGB{255, 80, 10} * (0.4f + 0.6f * std::fabs(std::sin(time_ * 2.0f + e))));

    // --- sparks -----------------------------------------------------------
    for (auto& s : sparks_) {
        s.life += dt;
        s.vx += (std::sin(time_ * 3.0f + s.maxLife * 10.0f) * 12.0f + wind * 10.0f - s.vx) * dt;
        s.vy *= std::exp(-dt * 0.6f);
        s.x += s.vx * dt;
        s.y += s.vy * dt;
        const float f = std::clamp(1.0f - s.life / s.maxLife, 0.0f, 1.0f);
        buf_.splat(s.x, s.y, lerp(RGB{200, 30, 5}, RGB{255, 210, 90}, f) * f);
    }
    std::erase_if(sparks_, [](const Spark& s) { return s.life >= s.maxLife; });

    // --- weather ----------------------------------------------------------
    precip_.set_max(static_cast<int>(260 * render_quality_scale()));
    const float gy = static_cast<float>(groundY);
    precip_.update(dt, L, W, H, [gy](float x) { return gy - 8.0f + 20.0f * hash(static_cast<uint32_t>(x * 7.0f)); });
    precip_.draw(surf, L);
    // Flakes and drops near the flames catch their light.
    if (L.rain + L.snow > 0.05f)
        for (int y = 0; y < groundY + 4; ++y)
            for (int x = W / 2 - 34; x < W / 2 + 34; ++x) {
                if (!buf_.inside(x, y))
                    continue;
                RGB& p = buf_.at(x, y);
                const float d = AudioKit::len((x - W * 0.5f) / 34.0f, (y - groundY) / 60.0f);
                const float k = std::clamp(1.0f - d, 0.0f, 1.0f) * glow_ * 0.25f;
                p = RGB{p.r * (1.0f + k * 0.9f), p.g * (1.0f + k * 0.35f), p.b * (1.0f - k * 0.3f)};
            }

    present_picture(canvas);
    return true;
}

void AudioCampfireScene::paint_halo(Halo::Layer& layer) const
{
    // The fire lights the wall from below and swells with bass and beat; treble glints above.
    layer.light(0.625f, 0.27f, {255, 130, 40}, 0.14f + 0.28f * std::min(1.0f, glow_) + 0.16f * beat_.v);
    layer.light(0.125f, 0.18f, {255, 185, 95}, 0.22f * spectrum_.band(0.65f, 1.0f));
}

SceneDescriptor AudioCampfireScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "campfire";
    d.tags = {"music", "fire", "nature", "night", "fits:dusk", "fits:night", "audio-reactive", "music-showcase", "calm", "organic", "style:acoustic", "style:rock", "style:chill", "drop-reactive"};
    d.intensity = 0.42f;
    d.motion = 0.50f;
    d.music_affinity = 0.9f;
    d.performance_cost = 0.35f;
    env_->add_variants(d);
    return d;
}
}  // namespace Scenes
