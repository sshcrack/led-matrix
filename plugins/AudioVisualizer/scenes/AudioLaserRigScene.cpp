#include "LaserParticleScenes.h"

namespace Scenes {
using namespace AudioKit;

namespace {
// Two hues per palette, for the odd and the even beams.
constexpr float Palettes[4][2] = {{0.38f, 0.38f}, {0.0f, 0.55f}, {0.83f, 0.5f}, {0.6f, 0.05f}};
constexpr int Lattice = 3, Closing = 5;
constexpr int GroovePatterns[5] = {4, 1, 3, 0, 2};
constexpr float HalfPi = 0.5f * Pi;

float wave(double phase)
{
    return static_cast<float>(std::sin(phase));
}
}  // namespace

AudioLaserRigScene::AudioLaserRigScene()
{
    art_canvas_ = true;
    for (size_t i = 0; i < haze_.size(); ++i)
        haze_[i] = 0.72f + 0.28f * std::sin(static_cast<float>(i) * Tau / static_cast<float>(haze_.size()));
}

void AudioLaserRigScene::register_properties()
{
    beamCount_->label("Beams").description("Number of laser beams.");
    sweepSpeed_->label("Sweep speed").description("How fast the beams swing.");
    add_property(sensitivity_);
    add_property(beamCount_);
    add_property(sweepSpeed_);
}

// Where beam i stands and points in a pattern.
AudioLaserRigScene::Beam AudioLaserRigScene::aim(int pattern, int i, int count) const
{
    const float u = static_cast<float>(i) / static_cast<float>(count - 1), c = u - 0.5f;
    const bool odd = (i & 1) != 0;
    const float side = odd ? 1.0f : -1.0f;
    const float pair = static_cast<float>(i / 2) / static_cast<float>(std::max(1, (count - 1) / 2));
    switch (pattern) {
        case 0:  // one wide fan
            return {64.0f, 127.0f, -HalfPi + c * (2.5f + 0.5f * pulse_.kick) + wave(sweep_ * 1.5) * 0.28f};
        case 1: {  // two fans crossing from the corners
            const float open = pair * 1.45f + 0.05f - wave(sweep_ * 1.3) * 0.16f;
            return {odd ? 127.0f : 0.0f, 127.0f, -HalfPi - side * open};
        }
        case 2:  // curtains from floor and ceiling
            return {4.0f + u * 120.0f, odd ? 0.0f : 127.0f, side * HalfPi + wave(sweep_ * 1.6 + u * 5.0f) * 0.55f};
        case Lattice: {  // all four corners
            const float x = (i % 2) != 0 ? 127.0f : 0.0f, y = (i % 4) > 1 ? 127.0f : 0.0f;
            const float k = static_cast<float>(i / 4) / static_cast<float>(std::max(1, (count - 1) / 4));
            return {x, y, std::atan2(64.0f - y, 64.0f - x) + (k - 0.5f) * (1.3f + 0.3f * pulse_.kick) * wave(sweep_ * 1.2 + HalfPi)};
        }
        case 4:  // two fans side by side, sweeping against each other
            return {odd ? 100.0f : 28.0f, 127.0f, -HalfPi + (pair - 0.5f) * 1.1f + side * wave(sweep_) * 0.5f};
        default: {  // the build-up closes everything into one column
            const float k = 1.0f - std::pow(pulse_.build, 1.8f);
            return {64.0f + c * 124.0f * k, 127.0f, -HalfPi + c * k * 1.6f * wave(sweep_ * 1.1) + wave(sweep_ * 2.0 + i) * 0.05f * k};
        }
    }
}

bool AudioLaserRigScene::render(rgb_matrix::FrameCanvas* canvas)
{
    AudioState::Snapshot audio;
    float dt = 0.0f;
    const bool keep = begin_or_rest(audio, dt);
    dt = std::clamp(static_cast<float>(frame_context().delta_seconds), 0.0f, 0.1f);
    pulse_.update(audio, events_, dt);
    const float build = pulse_.build, kick = pulse_.kick;
    const float gain = light_.fade(0.62f, dt);
    sweep_ += dt * sweepSpeed_->get() * (1.2f + pulse_.energy * 1.6f + build * 6.0f);
    chase_ += pulse_.step * (1.0f + 3.0f * build);
    chase_ -= std::floor(chase_);

    int pattern = Closing;
    if (build < 0.06f && !pulse_.quiet) {
        const int bar = static_cast<int>(pulse_.since_drop() * 0.25);
        pattern = bar < 4 ? bar : GroovePatterns[((bar - 4) / 2) % 5];
    }

    // Fewer beams on a busy Pi, an even number so that the fans stay mirrored.
    const float share = 0.4f + 0.6f * render_quality_scale();
    const int wanted = std::clamp(beamCount_->get(), 8, static_cast<int>(beams_.size()));
    const int count = std::max(8, static_cast<int>(static_cast<float>(wanted) * share + 0.5f) / 2 * 2);
    const float follow = 1.0f - std::exp(-dt * (pulse_.drop > 0.8f ? 26.0f : 15.0f));
    const float smoke = static_cast<float>(std::fmod(static_cast<double>(time_) * 3.0, static_cast<double>(Tau)));
    for (int i = 0; i < count; ++i) {
        Beam& b = beams_[static_cast<size_t>(i)];
        const Beam to = aim(pattern, i, count);
        b.x += (to.x - b.x) * follow;
        b.y += (to.y - b.y) * follow;
        b.angle = std::remainder(b.angle + std::remainder(to.angle - b.angle, Tau) * follow, Tau);
        if (pulse_.quiet)
            continue;

        const float u = static_cast<float>(i) / static_cast<float>(count - 1);
        const float run = 0.5f + 0.5f * std::cos((u * 2.0f - static_cast<float>(chase_)) * Tau);
        const float level =
            (0.42f + 0.85f * kick * pulse_.energy) * (0.35f + 0.65f * run * run) * (pattern == Closing ? 1.0f - 0.45f * build : 1.0f) +
            pulse_.drop * 0.35f;
        const RGB hue = pure_hue(Palettes[pulse_.look % 4][i & 1] + (pattern == Lattice ? 0.12f : 0.0f));
        const float white = build * 0.35f, phase = smoke + static_cast<float>(i) * 1.7f;
        light_.beam(b.x, b.y, b.x + std::cos(b.angle) * 190.0f, b.y + std::sin(b.angle) * 190.0f, 0.55f + 0.5f * kick, 0.11f,
                    (hue + RGB{white, white, white}) * (level * gain), [&](float t) {
                        const auto at = static_cast<size_t>((t * 23.0f + phase) * (256.0f / Tau));
                        return (1.15f - t * 0.6f) * haze_[at & 255U];
                    });
    }
    if (pulse_.quiet)
        light_.beam(64.0f, 127.0f, 64.0f, 0.0f, 0.5f, 0.0f, RGB{0.5f, 0.5f, 0.5f} * gain, [](float) { return 1.0f; });
    light_.show(buf_, 0.6f);
    present_picture(canvas);
    return keep;
}

SceneDescriptor AudioLaserRigScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "laser-rig";
    d.tags = {"music",          "abstract",    "laser",         "geometric",      "energetic", "vivid",
              "audio-reactive", "beat-driven", "drop-reactive", "music-showcase", "style:edm", "style:party"};
    d.intensity = 0.95f;
    d.motion = 0.90f;
    d.music_affinity = 1.0f;
    d.performance_cost = 0.45f;
    return d;
}
}  // namespace Scenes
