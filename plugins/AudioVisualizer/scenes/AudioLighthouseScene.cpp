#include "AmbientMusicScenes.h"
#include "shared/matrix/halo/layer.h"

namespace Scenes {
using namespace AudioKit;

namespace {
constexpr float LampX = 97.5f, LampY = 21.5f;
constexpr int Horizon = 68;
// The two lenses project onto the sky and continue onto the wall only
// where their cones actually reach an edge of the picture.
struct Beam {
    float across, towards, power, fog;
    float middle(float d) const { return LampY + d * 0.05f * towards; }
    float width(float d) const
    {
        return 1.6f + d * (0.075f + 0.10f * std::max(0.0f, towards) + 0.10f * fog) / std::max(0.35f, std::fabs(across));
    }
    float brightness(float d) const
    {
        const float length = 175.0f * std::fabs(across);
        return d >= length ? 0.0f : (1.0f - d / length) * power * (0.55f + 0.45f * std::fabs(across));
    }
};

float scattering(const Environment::Look& look)
{
    return 1.0f + 0.6f * look.fog + 0.3f * look.rain;
}

float lantern_flare(float facing)
{
    // Either lens can point at the viewer.
    return std::pow(std::fabs(facing), 8.0f);
}

// Left edge of the cliff in row y.
float cliff_edge(int y)
{
    const float t = std::clamp((y - 63) / 60.0f, 0.0f, 1.0f);
    return 80.0f - 11.0f * t * t - 5.0f * Painting::soft_noise(y * 0.16f, 2.0f, 31) - 2.0f * Painting::grain(0, y / 3, 32) + 4.0f * (1 - t);
}
}  // namespace

AudioLighthouseScene::AudioLighthouseScene()
{
    art_canvas_ = true;
    Environment::Adapt adapt;
    adapt.time = false;                                     // the beam is the scene; it only reads at night
    adapt.season_variants = {Environment::Season::Winter};  // other seasons barely change a night coast
    adapt.weather_variants = {Environment::Weather::Fog, Environment::Weather::Rain, Environment::Weather::Snow,
                              Environment::Weather::Storm};
    env_ = std::make_unique<Environment::SceneEnvironment>(
        Environment::Defaults{Environment::TimeOfDay::Night, Environment::Weather::Clear, Environment::Season::Summer}, adapt);
}

void AudioLighthouseScene::register_properties()
{
    add_property(sensitivity_);
    add_property(beatsPerTurn_);
    add_property(storm_);
    for (const auto& p : env_->properties()) add_property(p);
}

void AudioLighthouseScene::initialize(int width, int height)
{
    AmbientMusicScene::initialize(width, height);
    precip_.reset();
    env_->snap();
    onLand_.clear();
}

void AudioLighthouseScene::paint_coast()
{
    using namespace Painting;
    using Painting::Rgb;
    const auto& L = env_->look();
    const float grey = std::clamp(L.overcast * 0.9f + L.fog * 0.6f, 0.0f, 1.0f);
    // --- sky: deep blue with long clouds the moon lights from behind ---
    sky_.resize(128, Horizon);
    for (int y = 0; y < Horizon; ++y)
        for (int x = 0; x < 128; ++x) {
            const float t = static_cast<float>(y) / Horizon;
            Rgb c =
                mix(mix({0.030f, 0.045f, 0.13f}, {0.19f, 0.24f, 0.40f}, t * t), mix({0.07f, 0.08f, 0.12f}, {0.19f, 0.21f, 0.27f}, t), grey);
            // Cold, clear winter air gives the horizon an icy blue glow.
            c = mix(c, mix({0.018f, 0.054f, 0.16f}, {0.24f, 0.54f, 0.66f}, t * t), L.winter * (1.0f - grey));
            const float n = 0.6f * soft_noise(x * 0.026f, y * 0.13f, 41) + 0.4f * soft_noise(x * 0.09f, y * 0.33f, 42);
            const float below = 0.6f * soft_noise(x * 0.026f, (y - 2) * 0.13f, 41) + 0.4f * soft_noise(x * 0.09f, (y - 2) * 0.33f, 42);
            const float cloud = Painting::smoothstep(0.54f - 0.10f * L.clouds, 0.72f, n), d = std::hypot(x - 28.0f, (y - 20.0f) * 1.3f);
            const float lit = std::exp(-d / 34.0f) * (1 - 0.6f * grey);
            c = mix(c, mix({0.15f, 0.18f, 0.28f}, {0.62f, 0.66f, 0.78f}, lit * (0.55f + 3.0f * std::max(0.0f, n - below))), cloud * 0.75f);
            const float halo = std::exp(-d / 15.0f) * 0.30f * (1 - 0.7f * grey);
            sky_.set(x, y, {c.r + halo * 0.8f, c.g + halo * 0.9f, c.b + halo * 1.1f});
        }

    // --- the headland, painted over a plain ground so it can be laid on the sea ---
    land_.resize(128, 128);
    for (int i = 0; i < 128 * 128; ++i) land_.set(i % 128, i / 128, {0.07f, 0.11f, 0.19f});
    const std::vector<float> empty = land_.px;
    Painter p(land_, L);
    p.side = -1.0f;
    p.fill = {0.05f, 0.06f, 0.09f};
    auto top = [](int x) { return 65.0f - 2.0f * std::sin((x - 78) * 0.07f); };
    for (int y = 60; y < 128; ++y)
        for (int x = 56; x < 128; ++x) {
            if (y < top(x) || x < cliff_edge(y))
                continue;
            // Broken rock: blocks of uneven width whose joints wander, each with
            // a lit left face, a dark cleft and sometimes a ledge.
            const float wander = 9.0f * soft_noise(x * 0.07f, y * 0.09f, 50) + 5.0f * soft_noise(x * 0.18f, y * 0.16f, 49);
            const int lean = static_cast<int>(x + (y - 64) * 0.18f + wander), wide = 7 + static_cast<int>(3.99f * grain(y / 17, 4, 48));
            const int slab = lean / wide, in = lean % wide;
            const int shifted = static_cast<int>(y + 9 * grain(slab, 1, 51) + 6.0f * soft_noise(x * 0.12f, y * 0.05f, 47)),
                      row = shifted / 12, down = shifted % 12;
            float f = 0.50f + 0.52f * grain(slab, row, 52) + 0.34f * soft_noise(x * 0.3f, y * 0.22f, 53) +
                      (in < 2          ? 0.26f
                       : in > wide - 3 ? -0.16f
                                       : 0.0f);
            if (in == wide - 1 && grain(slab, row, 46) > 0.25f)
                f *= 0.45f;
            if (down == 11 && grain(slab, row, 54) > 0.45f)
                f *= 0.50f;
            const bool ledge = down == 0 && grain(slab, row, 54) > 0.45f;
            if (ledge)
                f *= 1.45f;
            f *= 1.05f - 0.45f * Painting::smoothstep(74, 126, static_cast<float>(x)) -
                 0.12f * Painting::smoothstep(80, 120, static_cast<float>(y));
            Rgb rock = scale({0.50f, 0.47f, 0.50f}, f);
            if (y > 112)
                rock = mix(rock, scale({0.24f, 0.30f, 0.26f}, f),
                           Painting::smoothstep(112, 120, static_cast<float>(y)));  // weed and wet stone
            const float lies = std::max(L.snow_cover, 0.85f * L.winter) * (ledge ? 0.9f : in < 3 ? 0.18f : 0.0f);
            p.dot(x, y, mix(rock, {0.92f, 0.94f, 1.0f}, lies));
            if (ledge)
                land_.add(x, y, {0.18f, 0.27f, 0.32f}, L.winter * lies);
        }
    for (int x = 76; x < 128; ++x) {  // turf hanging over the edge
        const int y0 = static_cast<int>(top(x));
        const int depth = 3 + static_cast<int>(4 * soft_noise(x * 0.3f, 0, 55) + 2 * grain(x, 0, 56));
        for (int y = y0; y < y0 + depth; ++y)
            if (x >= cliff_edge(y) - 1)
                p.dot(x, y,
                      scale(p.snowy(p.grass({0.34f, 0.44f, 0.22f}), 1.0f), (y == y0 ? 1.35f : 0.90f) * (0.85f + 0.3f * grain(x, y, 57))));
        if (grain(x, 3, 58) > 0.6f && x > 82)
            p.dot(x, y0 - 1, p.snowy(p.grass({0.42f, 0.52f, 0.26f}), 0.8f));
    }
    // Moonlit snow overhangs the turf. Frozen runoff hangs in uneven
    // clusters below it, leaving the darker rock visible between them.
    const float ice = L.winter * L.snow_cover;
    if (ice > 0.0f)
        for (int x = 81; x < 128; ++x) {
            const int lip = static_cast<int>(top(x) + 2.0f + 2.0f * soft_noise(x * 0.23f, 0, 83));
            const float runoff = soft_noise(x * 0.16f, 0, 84);
            const int length = static_cast<int>(ice * runoff * (4.0f + 18.0f * grain(x, 0, 85)));
            for (int y = static_cast<int>(top(x)); y < lip; ++y)
                land_.add(x, y, {0.64f, 0.75f, 0.86f}, ice * (y == lip - 1 ? 0.55f : 0.9f));
            for (int i = 0; i < length; ++i) land_.add(x, lip + i, {0.46f, 0.72f, 0.92f}, ice * (1.0f - 0.75f * i / length));
        }
    // Rocks standing in the surf.
    for (const auto& [cx, base, w, h] : {std::array{57.0f, 121.0f, 6.0f, 9.0f}, {66.0f, 126.0f, 9.0f, 12.0f}, {47.0f, 126.0f, 4.0f, 5.0f}})
        for (int y = static_cast<int>(base - h); y < static_cast<int>(base); ++y)
            for (int x = static_cast<int>(cx - w); x <= static_cast<int>(cx + w); ++x) {
                const float half = w * std::sqrt((y - base + h + 1) / h) * (0.8f + 0.3f * grain(x / 2, y / 3, 61));
                if (std::fabs(x - cx) > half)
                    continue;
                const float f = 0.75f - 0.45f * (x - cx) / w + 0.35f * grain(x / 2, y / 2, 62) + (y < base - h + 2 ? 0.35f : 0.0f);
                p.dot(x, y, mix(scale({0.40f, 0.40f, 0.44f}, f), {0.92f, 0.94f, 1.0f}, L.snow_cover * (y < base - h + 2 ? 0.9f : 0.1f)));
            }

    // --- the keeper's house: white walls, a tiled roof, two warm windows ---
    p.fill = {0.16f, 0.15f, 0.17f};
    p.wall(108, 53, 125, 64, {0.86f, 0.82f, 0.76f}, Texture::Plaster, 5);
    p.roof(45, 110, 123, 53, 106, 127, {0.66f, 0.30f, 0.22f}, false, 6);
    p.box(119, 41, 121, 47, {0.58f, 0.40f, 0.34f});
    p.box(118, 41, 122, 41, {0.76f, 0.58f, 0.48f});
    for (int x : {110, 121}) p.window(x, 56, 3, 4, {0.60f, 0.52f, 0.44f}, {1.0f, 0.74f, 0.36f}, 2.0f, false);
    p.box(115, 57, 118, 64, {0.24f, 0.36f, 0.42f});
    p.box(115, 57, 115, 64, {0.40f, 0.54f, 0.60f});
    p.shine(116, 64, 14, 7, {1.0f, 0.62f, 0.28f}, 0.7f);

    // --- the tower: red and white, tapering, round in the moonlight ---
    p.fill = {0.26f, 0.26f, 0.30f};
    for (int y = 29; y <= 66; ++y) {
        const float t = (y - 29) / 37.0f, half = 4.6f + 3.0f * t;
        const bool red = (y - 29) / 8 % 2 == 1;
        for (int x = static_cast<int>(std::lround(LampX - half)); x < static_cast<int>(std::lround(LampX + half)); ++x) {
            const float u = (x + 0.5f - LampX) / half;
            const float round = 0.46f + 0.72f * std::sqrt(std::max(0.0f, 1 - (u + 0.38f) * (u + 0.38f) / 1.95f));
            p.dot(x, y,
                  scale(red ? Rgb{0.86f, 0.22f, 0.18f} : Rgb{0.96f, 0.94f, 0.90f}, round * (0.94f + 0.10f * grain(x, y, 71)) *
                                                                                       (y == 29             ? 0.6f
                                                                                        : (y - 29) % 8 == 0 ? 0.86f
                                                                                                            : 1.0f)));
        }
    }
    for (const auto& [x, y] : {std::pair{96, 40}, {98, 54}}) {
        p.box(x - 1, y - 1, x + 2, y + 3, {0.42f, 0.38f, 0.38f});
        for (int j = 0; j < 3; ++j)
            for (int i = 0; i < 2; ++i) land_.set(x + i, y + j, scale({1.0f, 0.78f, 0.40f}, 1.0f - 0.12f * j));
    }
    p.box(95, 60, 98, 66, {0.30f, 0.20f, 0.18f});
    p.box(90, 27, 104, 28, {0.36f, 0.36f, 0.42f});  // gallery with its railing
    p.box(90, 26, 104, 26, {0.70f, 0.70f, 0.76f});
    for (int x = 90; x <= 104; x += 2) p.box(x, 23, x, 25, {0.52f, 0.52f, 0.58f});
    p.box(90, 23, 104, 23, {0.66f, 0.66f, 0.72f});
    for (int y = 17; y < 26; ++y)  // lantern room
        for (int x = 93; x <= 101; ++x)
            land_.set(x, y, x == 93 || x == 101 || x == 97 ? Rgb{0.40f, 0.32f, 0.26f} : Rgb{1.0f, 0.86f, 0.52f});
    for (int y = 11; y < 17; ++y) {
        const int half = static_cast<int>(1.0f + 5.0f * std::sqrt((y - 10) / 7.0f));
        for (int x = 97 - half; x <= 97 + half; ++x)
            p.dot(x, y,
                  mix(scale({0.74f, 0.20f, 0.17f}, 1.15f - 0.09f * (x - 97 + half)), {0.93f, 0.95f, 1.0f}, y < 14 ? L.snow_cover : 0.0f));
    }
    p.box(97, 8, 97, 10, {0.60f, 0.60f, 0.64f});
    p.snow_ledge(90, 104, 26, true);
    // A fence along the edge and a bush bent by the wind.
    p.fill = {0.08f, 0.09f, 0.12f};
    for (int x = 80; x < 92; x += 3) p.box(x, static_cast<int>(top(x)) - 4, x, static_cast<int>(top(x)) - 1, {0.56f, 0.46f, 0.36f});
    for (int x = 80; x < 90; ++x) p.dot(x, static_cast<int>(top(x)) - 3, {0.60f, 0.50f, 0.40f});

    onLand_.assign(128 * 128, 0);
    for (size_t i = 0; i < onLand_.size(); ++i)
        onLand_[i] = land_.px[i * 3] != empty[i * 3] || land_.px[i * 3 + 1] != empty[i * 3 + 1] || land_.px[i * 3 + 2] != empty[i * 3 + 2];
}

bool AudioLighthouseScene::render(rgb_matrix::FrameCanvas* canvas)
{
    AudioState::Snapshot audio;
    float dt = 0;
    canvas->Clear();
    if (!begin_frame(audio, dt))
        return false;
    constexpr int W = 128, H = 128;
    constexpr int Layers = 6;
    if (layerLevel_.empty())
        layerLevel_.assign(Layers, 0.0f);
    spectrum_.update(audio, dt, 0.06f, 0.40f);

    const float kick = feature(audio, AudioProtocol::Feature::Kick);
    if (events_.beatHit)
        beat_.hit(0.4f + 0.6f * kick);
    if (events_.dropHit) {
        drop_.hit();
        if (storm_->get() && lastStorm_ > 0.3f) {
            lightning_.hit();
            bolt_.clear();
            float x = W * (0.15f + 0.45f * rnd()), y = 0.0f;
            while (y < H * 0.52f) {
                bolt_.emplace_back(x, y);
                x += (rnd() - 0.5f) * 9.0f;
                y += 3.0f + rnd() * 5.0f;
            }
        }
    }
    beat_.decay(dt, 0.25f);
    drop_.decay(dt, 1.5f);
    lightning_.decay(dt, 0.18f);

    // Beam rotation locked to the tempo: one turn every N beats.
    float bpm = audio.feature(AudioProtocol::Feature::Bpm);
    if (bpm < 60.0f || bpm > 200.0f || audio.feature(AudioProtocol::Feature::BeatConfidence) < 0.05f)
        bpm = bpm >= 60.0f && bpm <= 200.0f ? bpm : 100.0f;
    beamAngle_ = std::fmod(beamAngle_ + dt * Tau * (bpm / 60.0f) / static_cast<float>(beatsPerTurn_->get()), Tau);

    // Far waves = highs, near waves = bass.
    for (int k = 0; k < Layers; ++k) {
        const float from = 1.0f - (k + 1.0f) / Layers, to = 1.0f - static_cast<float>(k) / Layers;
        const float target = spectrum_.band(from, to);
        auto& l = layerLevel_[static_cast<size_t>(k)];
        l += (target - l) * (1.0f - std::exp(-dt / (target > l ? 0.10f : 0.6f)));
    }

    constexpr int horizon = Horizon;
    const auto& L = env_->update(dt);
    if (Painting::look_changed(L, paintedFor_) || onLand_.empty())
        paint_coast();
    lastStorm_ = L.storm;
    const Environment::Surface surf{&buf_.px[0].r, W, H, 255.0f};
    const float flash = std::max(lightning_.v, L.flash);
    // Overcast and fog lower a grey ceiling over the stars; the sea and the
    // moonlight on it follow.
    const float grey = std::clamp(L.overcast * 0.9f + L.fog * 0.6f, 0.0f, 1.0f);
    const float moonLight = (0.3f + 0.7f * L.moon_light) * (1.0f - 0.85f * L.overcast) * (1.0f - 0.7f * L.fog);
    const RGB moonGlint = lerp(RGB{130, 130, 118}, RGB{148, 193, 212}, L.winter);
    const float rough = 1.0f + 0.9f * L.storm + 0.35f * std::fabs(L.wind) + 0.25f * L.rain;

    // --- sky ---------------------------------------------------------------
    for (int y = 0; y < horizon; ++y)
        for (int x = 0; x < W; ++x) {
            const float* c = sky_.at(x, y);
            buf_.at(x, y) = RGB{c[0] * 255.0f, c[1] * 255.0f, c[2] * 255.0f} + RGB{110, 110, 150} * (flash * 0.6f);
        }
    Environment::paint_clouds(surf, L, time_, 0.0f, horizon * 0.7f);
    const float treble = spectrum_.band(0.65f, 1.0f);
    const float starsVisible = std::clamp(1.0f - L.clouds * 0.7f - grey * 1.2f, 0.0f, 1.0f);
    for (int i = 0; starsVisible > 0.02f && i < 70; ++i) {
        const int sx = static_cast<int>(hash(i * 5 + 3) * W), sy = static_cast<int>(hash(i * 23 + 7) * horizon * 0.8f);
        const float tw = 0.35f + 0.65f * std::fabs(std::sin(time_ * (0.4f + hash(i) * 1.6f) + i));
        buf_.add(sx, sy, RGB{150, 150, 180} * (tw * (0.35f + treble * 0.7f) * starsVisible));
    }
    const float moonX = W * 0.22f, moonY = H * 0.16f;
    Environment::paint_moon(surf, L, {moonX, moonY}, 5.0f);
    // Storm clouds drag across the moon: only a smudge of it shows.
    if (L.storm > 0.02f)
        for (int y = static_cast<int>(moonY - 14); y <= static_cast<int>(moonY + 14); ++y)
            for (int x = static_cast<int>(moonX - 20); x <= static_cast<int>(moonX + 20); ++x) {
                if (!buf_.inside(x, y))
                    continue;
                const float n = 0.5f + 0.5f * std::sin(x * 0.21f + time_ * 0.6f) * std::sin(y * 0.33f - time_ * 0.4f + x * 0.05f);
                const float edge = std::clamp(1.0f - AudioKit::len((x - moonX) / 20.0f, (y - moonY) / 14.0f), 0.0f, 1.0f);
                buf_.mix(x, y, RGB{20, 21, 28}, std::min(0.92f, L.storm * (0.55f + 0.45f * n) * std::min(1.0f, edge * 3.0f)));
            }
    lightningEnv_.update_and_draw(surf, L, dt, static_cast<float>(horizon));
    for (size_t i = 1; i < bolt_.size() && lightning_.v > 0.05f; ++i) {
        const auto [x0, y0] = bolt_[i - 1];
        const auto [x1, y1] = bolt_[i];
        for (int s = 0; s <= 6; ++s) {
            const float t = s / 6.0f;
            buf_.splat(x0 + (x1 - x0) * t, y0 + (y1 - y0) * t, RGB{230, 230, 255} * (lightning_.v * 1.6f));
        }
    }

    // --- sea: far to near layers ---------------------------------------------
    // Wave surfaces of all layers first, so each layer only fills down to
    // where the next (nearer, opaque) layer starts instead of to the bottom.
    std::vector<std::vector<float>> surfaces(Layers, std::vector<float>(static_cast<size_t>(W)));
    for (int k = 0; k < Layers; ++k) {
        const float depth = static_cast<float>(k) / (Layers - 1);  // 0 far .. 1 near
        const float baseY = horizon + 2.0f + std::pow(depth, 1.4f) * (H - horizon - 10.0f);
        const float level = layerLevel_[static_cast<size_t>(k)];
        const float amp = (0.6f + depth * 4.2f) * (0.35f + level * 1.3f + (k == Layers - 1 ? beat_.v * 0.8f : 0.0f)) *
                          (1.0f + (rough - 1.0f) * depth);  // wind raises the near swell, not the horizon
        const float wl = 0.30f - depth * 0.20f;
        const float speed = 0.8f + depth * 1.6f;
        for (int x = 0; x < W; ++x) {
            const float phase = x * wl + time_ * speed + k * 1.7f;
            surfaces[static_cast<size_t>(k)][static_cast<size_t>(x)] =
                baseY - amp * (0.6f * std::sin(phase) + 0.4f * std::sin(phase * 1.9f + 0.6f));
        }
    }
    // Distant water behind the farthest swell (rows above its crests would
    // otherwise keep the previous frame).
    const RGB farWater = lerp(RGB{8, 16, 40}, RGB{14, 18, 28}, grey * 0.8f) + RGB{80, 80, 110} * (flash * 0.2f);
    for (int y = horizon; y < H; ++y)
        for (int x = 0; x < W; ++x) buf_.at(x, y) = farWater;
    auto speedOf = [](int layer) { return 6.0f + 4.0f * static_cast<float>(layer); };  // whitecaps drift towards the shore
    for (int k = 0; k < Layers; ++k) {
        const float depth = static_cast<float>(k) / (Layers - 1);  // 0 far .. 1 near
        const float level = layerLevel_[static_cast<size_t>(k)];
        const RGB water = lerp(lerp(RGB{10, 22, 52}, RGB{16, 48, 86}, depth), lerp(RGB{16, 22, 32}, RGB{28, 38, 50}, depth), grey * 0.8f) +
                          RGB{80, 80, 110} * (flash * 0.25f);
        const auto& surface = surfaces[static_cast<size_t>(k)];
        for (int x = 0; x < W; ++x) {
            const float sy = surface[static_cast<size_t>(x)];
            const float slope = surface[static_cast<size_t>(std::min(x + 1, W - 1))] - surface[static_cast<size_t>(std::max(x - 1, 0))];
            const int fillEnd = k + 1 < Layers
                ? std::clamp(static_cast<int>(std::floor(surfaces[static_cast<size_t>(k + 1)][static_cast<size_t>(x)])), horizon, H)
                : H;
            for (int y = std::max(horizon, static_cast<int>(std::floor(sy))); y < fillEnd; ++y) {
                const float below = y - sy;
                RGB c = water * (below < 16.0f ? 0.8f + 0.2f * std::exp(-below / 4.0f) : 0.8f);
                // Moonlight glitter column (negligible beyond 3 widths).
                const float u = (x - moonX) / (3.0f + (y - horizon) * 0.25f);
                // Moonlight breaks into short horizontal glints near the crests.
                const int dash = (x + static_cast<int>(time_ * 3.0f) + y * 2) / 3;
                if (u * u < 9.0f && below < 7.0f &&
                    hash(static_cast<uint32_t>(dash * 73 + y * 977) + static_cast<uint32_t>(time_ * 2.5f) * 131) > 0.70f)
                    c = c + moonGlint * (std::exp(-u * u) * (1.0f - below / 7.0f) * moonLight);
                buf_.at(x, y) = c;
            }
            // Foam on crests, brighter when the band is loud.
            float crest = std::clamp(0.4f + level * 0.9f - std::fabs(slope) * 0.6f, 0.0f, 1.0f);
            // Storm whitecaps: broken patches of foam, larger and brighter on
            // the near swell, small and dim towards the horizon (aerial
            // perspective), so the sea does not read as equal zigzags.
            const int patch = 2 + static_cast<int>(depth * 4.0f);
            const float capChance = 0.80f - 0.35f * depth;
            const bool cap = L.storm > 0.05f && depth > 0.15f &&
                             hash(static_cast<uint32_t>((x + static_cast<int>(time_ * speedOf(k)) + k * 11) / patch) * 97 +
                                  static_cast<uint32_t>(k) * 13) > capChance;
            const float close = std::pow(depth, 1.5f);
            if (cap) {
                crest = std::min(1.0f, crest + L.storm * 0.8f * (0.3f + 0.7f * close));
                for (int f = 1; f <= 1 + static_cast<int>(depth * 2.0f); ++f)  // the near foam spills down the face
                    if (sy + f >= horizon)
                        buf_.mix(x, static_cast<int>(std::floor(sy)) + f, RGB{170, 190, 215},
                                 L.storm * 0.45f * close / static_cast<float>(f));
            }
            // In a storm the unbroken crest line fades on the far swell; foam
            // patches carry the whitecaps instead.
            // The nearest crest breaks up too, so the tower stays the focus.
            const float broken =
                hash(static_cast<uint32_t>((x + static_cast<int>(time_ * speedOf(k))) / 2) * 61 + static_cast<uint32_t>(k) * 7);
            const float lineFade =
                (1.0f - 0.65f * L.storm * (1.0f - depth)) * (1.0f - 0.55f * L.storm * depth * depth * (broken < 0.45f ? 1.0f : 0.3f));
            if (sy >= horizon)
                buf_.mix(x, static_cast<int>(std::floor(sy)), RGB{150, 180, 210} * (0.4f + 0.6f * depth),
                         std::min(1.0f, crest * (0.35f + 0.5f * depth) * (1.0f + 0.5f * L.storm * close) * lineFade));
        }
        // A small boat riding the third layer, with a lantern.
        if (k == 2) {
            const float bx = std::fmod(W * 0.42f + time_ * 1.2f, W + 20.0f) - 10.0f;
            const float by = surface[static_cast<size_t>(std::clamp(static_cast<int>(bx), 0, W - 1))];
            const float heel = (0.06f + 0.30f * L.storm + 0.12f * std::fabs(L.wind)) * std::sin(time_ * 1.7f) + 0.12f * L.storm;
            const int ix = static_cast<int>(bx), iy = static_cast<int>(by);
            for (int m = 4; m < 19; ++m) buf_.set(static_cast<int>(bx + heel * m), iy - m, RGB{92, 72, 58});
            for (int m = 5; m < 18; ++m) {
                const int at = static_cast<int>(bx + heel * m), main = (18 - m) * 6 / 13 + 1, jib = (17 - m) * 4 / 12;
                for (int q = 1; q <= main; ++q) buf_.set(at + q, iy - m, RGB{206, 198, 180} * (0.62f + 0.05f * q));
                for (int q = 1; q <= jib; ++q) buf_.set(at - q, iy - m, RGB{176, 172, 168} * 0.62f);
            }
            for (int row = 0; row < 4; ++row)
                for (int i = -7 + row; i <= 7 - row / 2; ++i)
                    buf_.set(ix + i, iy - 3 + row, row == 0 ? RGB{196, 150, 104} * 0.7f : RGB{110, 44, 36} * (1.0f - 0.18f * row));
            buf_.add(static_cast<int>(bx) + 5, static_cast<int>(by) - 5, RGB{255, 190, 90});
            buf_.disc(bx + 5.5f, by - 4.5f, 2.6f, RGB{100, 60, 18});
        }
    }

    // --- headland, tower and house ------------------------------------------
    const float dir = std::sin(beamAngle_), facing = std::cos(beamAngle_);
    const float flare = lantern_flare(facing);
    const float beamPower = 0.72f + 0.25f * beat_.v + 0.4f * drop_.v;
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
            if (onLand_[static_cast<size_t>(y * W + x)]) {
                const float* c = land_.at(x, y);
                buf_.at(x, y) = RGB{c[0], c[1], c[2]} * (255.0f * (1.0f + 0.7f * flash));
            }
    // Surf breaking along the foot of the cliff and round the rocks.
    for (int x = 40; x < W; ++x) {
        const float line = x < 74 ? 121.0f + 3.0f * Painting::grain(x / 4, 0, 81) : 120.0f + 2.0f * std::sin(x * 0.3f);
        const float swell = 2.2f * std::sin(time_ * 1.3f + x * 0.13f) + 1.4f * layerLevel_[Layers - 1] * std::sin(time_ * 2.1f - x * 0.21f);
        for (int y = static_cast<int>(line - swell); y < H; ++y) {
            const float d = y - (line - swell);
            const float foam = Painting::soft_noise(x * 0.32f + time_ * 0.7f, y * 0.75f - time_ * 0.5f, 82);
            const RGB water = lerp(RGB{16, 40, 70}, RGB{26, 34, 44}, grey * 0.8f);
            if (onLand_[static_cast<size_t>(y * W + x)])
                buf_.mix(x, y, water, std::min(0.9f, 0.45f + d * 0.12f));
            const float breaking = std::clamp((foam - 0.50f + (d < 1.5f ? 0.30f : 0.0f)) * 3.0f, 0.0f, 1.0f);
            buf_.mix(x, y, RGB{178, 202, 226}, breaking * (0.75f + 0.25f * beat_.v) * std::exp(-d * 0.12f));

            // The cliff hides the distant reflection. Only the moving surf
            // below the lantern catches its light as a lens turns towards us.
            const float offset = (x + 0.5f - LampX) / (5.0f + 0.65f * d);
            if (std::fabs(offset) < 1.0f) {
                const float glint = breaking * (1.0f - offset * offset) * (0.16f + flare * beamPower);
                buf_.add(x, y, RGB{185, 125, 44} * glint);
            }
        }
    }

    // Sea fog drifts in front of the cliff; the beam lights it up below.
    Environment::paint_fog(surf, L, time_, horizon - 26.0f, static_cast<float>(H));
    // A denser bank lies on the horizon and swallows the far sea and the sail.
    if (L.fog > 0.02f)
        for (int y = horizon - 14; y < horizon + 26; ++y)
            for (int x = 0; x < W; ++x) {
                if (!buf_.inside(x, y))
                    continue;
                const float v = std::exp(-std::pow((y - (horizon + 4.0f)) / 11.0f, 2.0f));
                const float drift = 0.75f + 0.25f * std::sin(x * 0.07f + time_ * 0.15f) * std::sin(x * 0.023f - time_ * 0.09f);
                buf_.mix(x, y, RGB{62, 66, 76}, std::min(0.85f, L.fog * v * drift));
            }
    // Heavy rain blurs the horizon line.
    if (L.rain > 0.05f)
        for (int y = horizon - 10; y < horizon + 10; ++y)
            for (int x = 0; x < W; ++x) {
                const float v = 1.0f - std::fabs(static_cast<float>(y - horizon)) / 10.0f;
                buf_.mix(x, y, RGB{34, 37, 48}, L.rain * 0.5f * v * (0.7f + 0.3f * std::sin(x * 0.11f + time_ * 0.8f)));
            }
    // Storm surf bursts white against the foot of the cliff.
    if (L.storm > 0.05f) {
        if (events_.beatHit || rnd() < dt * 1.5f)
            spray_ = 1.0f;
        spray_ = std::max(0.0f, spray_ - dt * 1.4f);
        for (int i = 0; i < 40; ++i) {
            const float a = hash(i * 7 + 3), b = hash(i * 13 + 1);
            const float rise = spray_ * (6.0f + 22.0f * b) * L.storm;
            const float sx = 70.0f + (a - 0.6f) * 16.0f * (1.2f - spray_) + rise * L.wind * 0.6f;  // leans with the wind
            const float sy = H - 8.0f - rise + 3.0f * a;
            buf_.splat(sx, sy, RGB{200, 215, 235} * (spray_ * (0.5f + 0.5f * b)));
        }
    }
    if (L.fog > 0.02f)
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x) {
                const float d = AudioKit::len(x + 0.5f - LampX, (y + 0.5f - LampY) * 1.4f);
                buf_.add(x, y, RGB{120, 100, 70} * (L.fog * 0.35f * std::exp(-d / 26.0f)));
            }

    // --- rotating beam ---------------------------------------------------
    for (int side : {-1, 1}) {
        const Beam beam{dir * side, facing * side, beamPower, L.fog};
        for (int x = 0; x < W; ++x) {
            const float d = (x + 0.5f - LampX) * (beam.across > 0 ? 1.0f : -1.0f);
            if (d < 4.0f)
                continue;
            const float fade = beam.brightness(d);
            if (fade <= 0)
                continue;
            const float halfWidth = beam.width(d), middle = beam.middle(d);
            for (int y = static_cast<int>(middle - halfWidth); y <= static_cast<int>(middle + halfWidth + 1); ++y) {
                const float edge = 1.0f - std::fabs(y - middle) / (halfWidth + 1.0f);
                if (edge > 0)
                    buf_.add(x, y, RGB{255, 226, 160} * (std::sqrt(edge) * edge * fade * 0.62f * scattering(L)));
            }
        }
    }
    buf_.disc(LampX, LampY, 2.0f, RGB{255, 240, 190}, false);
    // A small hot core with a soft halo that swells as the beam faces the
    // viewer (a flat disc read as a second moon).
    {
        // A drop swells the lantern (lightning carries it only in a storm).
        const float swell = drop_.v * (1.0f - std::min(1.0f, lastStorm_ * 2.0f));
        const float reach = 5.0f + flare * 7.0f + L.fog * 5.0f + swell * 6.0f;
        const float gain = 0.30f + flare * 0.85f + L.fog * 0.15f + swell * 0.6f;
        for (int y = static_cast<int>(LampY - reach * 3); y <= static_cast<int>(LampY + reach * 3); ++y)
            for (int x = static_cast<int>(LampX - reach * 3); x <= static_cast<int>(LampX + reach * 3); ++x) {
                if (!buf_.inside(x, y))
                    continue;
                const float d = AudioKit::len(x + 0.5f - LampX, y + 0.5f - LampY);
                buf_.add(x, y, RGB{255, 215, 140} * (gain * std::exp(-d * d / (reach * reach)) * 0.55f));
            }
        buf_.disc(LampX, LampY, 1.2f + flare * 1.3f, RGB{255, 250, 225}, false);
    }

    // --- weather ----------------------------------------------------------
    // Rain streaks over the whole view, slanted by the wind: pale against the
    // dark cliff and sea, so a downpour reads at a glance.
    if (L.rain > 0.05f) {
        const int streaks = static_cast<int>((76.0f + 34.0f * L.storm) * L.rain * render_quality_scale());
        const float slant = 0.25f + 0.45f * L.wind;
        for (int i = 0; i < streaks; ++i) {
            const float speed = 95.0f + 40.0f * hash(i * 17 + 5);
            const float y = std::fmod(hash(i * 7 + 1) * (H + 12.0f) + time_ * speed, H + 12.0f) - 10.0f;
            const float x = std::fmod(hash(i * 13 + 3) * W + y * slant + W * 4.0f, static_cast<float>(W));
            const float len = 5.0f + 3.0f * (1.0f - L.storm) + 5.0f * hash(i * 29 + 7);
            const float a = (0.35f + 0.4f * hash(i * 31)) * L.rain;
            for (int s = 0; s < static_cast<int>(len); ++s)
                buf_.add(static_cast<int>(x - slant * s), static_cast<int>(y - s), RGB{95, 105, 125} * (a * (1.0f - s / len)));
        }
    }
    // Fewer flakes than drops: a dense flurry reads as a star field.
    precip_.set_max(static_cast<int>((260.0f - 130.0f * L.snow) * render_quality_scale()));
    const float seaY = static_cast<float>(horizon);
    // Flakes and drops over the open sea fall out of view; only the cliff top
    // catches them.
    precip_.update(dt, L, W, H, [seaY, W, H](float x) { return x > 78.0f ? seaY - 4.0f : static_cast<float>(H); });
    precip_.draw(surf, L);

    present_picture(canvas);
    return true;
}

void AudioLighthouseScene::paint_halo(Halo::Layer& layer) const
{
    const auto& L = env_->look();
    const float dir = std::sin(beamAngle_), facing = std::cos(beamAngle_);
    constexpr float size = 128.0f;
    constexpr Halo::Rgb warm{255, 226, 160};
    for (int side : {-1, 1}) {
        const Beam beam{dir * side, facing * side, 0.72f + 0.25f * beat_.v + 0.4f * drop_.v, L.fog};
        const bool right = beam.across > 0;
        const float d = right ? size - LampX : LampX;
        const float y = beam.middle(d) / size;
        // Rain diffuses the beam beyond its core on the wall.
        const float reach = 0.045f + beam.width(d) / (4 * size) + 0.055f * L.rain;
        layer.light(right ? 0.25f + y * 0.25f : 1.0f - y * 0.25f, reach, warm, 0.70f * beam.brightness(d) * scattering(L));
    }
    layer.light_near({LampX / size, LampY / size}, 0.34f, warm, 0.38f * lantern_flare(facing));
    // Lightning lights the whole wall for a moment.
    layer.glow({200, 210, 255}, 0.35f * std::max(lightning_.v, L.flash));
}

SceneDescriptor AudioLighthouseScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "coast";
    d.tags = {"music",          "ocean",          "nature",      "night", "fits:dusk",   "fits:night", "fits:fog",       "fits:storm",
              "audio-reactive", "music-showcase", "beat-driven", "calm",  "style:chill", "style:rock", "style:acoustic", "drop-reactive"};
    d.intensity = 0.40f;
    d.motion = 0.45f;
    d.music_affinity = 0.9f;
    d.performance_cost = 0.35f;
    env_->add_variants(d);
    return d;
}
}  // namespace Scenes
