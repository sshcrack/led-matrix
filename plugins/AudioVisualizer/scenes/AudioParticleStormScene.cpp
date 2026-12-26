#include "LaserParticleScenes.h"

namespace Scenes {
using namespace AudioKit;

namespace {
constexpr float Centre = 64.0f, Size = 128.0f;
constexpr float Windings[3][2] = {{2, 3}, {3, 4}, {1, 2}};  // of the knot, one per drop
}  // namespace

AudioParticleStormScene::AudioParticleStormScene()
{
    art_canvas_ = true;
}

void AudioParticleStormScene::register_properties()
{
    sparkCount_->label("Sparks").description("Number of sparks at full quality.");
    spinSpeed_->label("Spin speed").description("How fast the knot turns.");
    add_property(sensitivity_);
    add_property(sparkCount_);
    add_property(spinSpeed_);
}

void AudioParticleStormScene::scatter()
{
    sparks_.resize(static_cast<size_t>(std::clamp(sparkCount_->get(), 1500, 8000)));
    for (Spark& s : sparks_) {
        s = {rnd() * Size, rnd() * Size, 0.0f, 0.0f, rnd(), 0.0f, 0.0f, rnd()};
        s.offX = (rnd() + rnd() - 1.0f) * 9.0f;
        s.offY = (rnd() + rnd() - 1.0f) * 9.0f;
    }
}

// The knot as seen this frame, in panel pixels.
void AudioParticleStormScene::turn_knot()
{
    const float* winding = Windings[pulse_.look % 3];
    const auto cr = static_cast<float>(std::cos(spin_)), sr = static_cast<float>(std::sin(spin_));
    const auto ct = static_cast<float>(std::cos(spin_ * 0.61)), st = static_cast<float>(std::sin(spin_ * 0.61));
    for (size_t i = 0; i < KnotPoints; ++i) {
        const float t = static_cast<float>(i) * (Tau / static_cast<float>(KnotPoints));
        const float c = 2.0f + std::cos(winding[1] * t);
        const float x = c * std::cos(winding[0] * t), y = c * std::sin(winding[0] * t), z = -1.3f * std::sin(winding[1] * t);
        const float x1 = x * cr - z * sr, z1 = x * sr + z * cr;
        const float y1 = y * ct - z1 * st, z2 = y * st + z1 * ct;
        const float scale = 87.0f / (4.6f + z2 * 0.75f);
        knot_[i] = {Centre + x1 * scale, Centre + y1 * scale};
    }
}

bool AudioParticleStormScene::render(rgb_matrix::FrameCanvas* canvas)
{
    AudioState::Snapshot audio;
    float dt = 0.0f;
    const bool keep = begin_or_rest(audio, dt);
    dt = std::clamp(static_cast<float>(frame_context().delta_seconds), 0.0f, 0.1f);
    if (sparks_.empty())
        scatter();
    pulse_.update(audio, events_, dt);
    const float build = pulse_.build, kick = pulse_.kick;
    const bool storm = pulse_.dropped_within(2.5), sucking = !storm && build > 0.04f;
    const float gain = light_.fade(pulse_.dropped_within(4.0) ? 0.86f : 0.76f, dt);
    spin_ += dt * spinSpeed_->get() * (0.7f + pulse_.energy * 0.6f);

    const float base = 0.64f + static_cast<float>(pulse_.look % 100) * 0.27f;
    for (size_t i = 0; i < Hues; ++i) hues_[i] = pure_hue(base + static_cast<float>(i) * (0.47f / static_cast<float>(Hues)));
    if (storm)
        for (size_t i = 0; i < flowX_.size(); ++i) {
            const float at = static_cast<float>(i) * 0.07f;
            flowX_[i] = std::sin(at + time_ * 2.0f) * 70.0f;
            flowY_[i] = std::sin(at - time_ * 1.7f) * 70.0f;
        }
    else if (!sucking)
        turn_knot();

    // Fewer sparks on a busy Pi, each a little brighter.
    const size_t count = std::max<size_t>(1000, static_cast<size_t>(static_cast<float>(sparks_.size()) * render_quality_scale()));
    const size_t used = std::min(count, sparks_.size());
    const float density = (storm ? 0.85f : 1.0f) * (1.0f - 0.55f * build) * gain * 5200.0f / static_cast<float>(used);
    const float white = (0.008f + build * 0.012f) * gain * 5200.0f / static_cast<float>(used);
    const float glow = 0.085f + kick * 0.08f;
    const float drag = std::exp(-dt * (storm ? 0.8f : 4.5f));
    const float radius = 56.0f + (5.0f - 56.0f) * std::pow(build, 1.5f), orbit = 60.0f + 130.0f * build;
    const float grip = std::min(1.0f, dt * 9.0f), pull = 42.0f * dt;
    const float turn = static_cast<float>(std::fmod(spin_ * 0.02, 1.0));
    for (size_t i = 0; i < used; ++i) {
        Spark& s = sparks_[i];
        const float dx = s.x - Centre, dy = s.y - Centre;
        const float d = len(dx, dy) + 0.01f, inv = 1.0f / d;
        if (pulse_.dropHit) {
            const float angle = rnd() * Tau;
            const float speed = rnd() < 0.45f ? 185.0f + 30.0f * rnd() : 10.0f + 180.0f * rnd();
            s.vx = std::cos(angle) * speed;
            s.vy = std::sin(angle) * speed;
        }
        else if (storm) {
            const auto row = static_cast<size_t>(std::clamp(s.y, 0.0f, Size)), column = static_cast<size_t>(std::clamp(s.x, 0.0f, Size));
            s.vx += (flowX_[row] - dy * 0.9f) * dt;
            s.vy += (flowY_[column] + dx * 0.9f) * dt;
            if (pulse_.kickHit) {
                s.vx += dx * inv * 70.0f;
                s.vy += dy * inv * 70.0f;
            }
        }
        else if (sucking) {
            const float speed = std::min(orbit, d * 13.0f);
            const float inward = (radius * (0.25f + 1.1f * s.loose) - d) * 9.0f - speed * speed / (9.0f * std::max(d, 3.0f));
            s.vx += ((dx * inward - dy * speed) * inv - s.vx) * grip;
            s.vy += ((dy * inward + dx * speed) * inv - s.vy) * grip;
            if (pulse_.kickHit) {
                s.vx += dx * inv * 190.0f * s.loose;
                s.vy += dy * inv * 190.0f * s.loose;
            }
        }
        else {
            const Point& p = knot_[static_cast<size_t>((s.place + turn) * static_cast<float>(KnotPoints)) % KnotPoints];
            s.vx += (p.x + s.offX - s.x) * pull;
            s.vy += (p.y + s.offY - s.y) * pull;
            if (pulse_.kickHit) {
                const float push = 300.0f * s.loose * s.loose * s.loose * kick;
                s.vx += dx * inv * push;
                s.vy += dy * inv * push;
            }
        }
        s.vx *= drag;
        s.vy *= drag;
        s.x += s.vx * dt;
        s.y += s.vy * dt;
        if (storm) {
            s.x -= Size * std::floor(s.x * (1.0f / Size));
            s.y -= Size * std::floor(s.y * (1.0f / Size));
        }
        const float speed = len(s.vx, s.vy);
        const float shade = s.place * 0.22f + std::min(0.25f, speed * 0.0016f);
        const RGB& hue = hues_[static_cast<size_t>(shade * (static_cast<float>(Hues - 1) / 0.47f))];
        const float level = (glow + speed * 0.0009f) * density;
        light_.dot(s.x, s.y, {hue.r * level + white, hue.g * level + white, hue.b * level + white});
    }
    light_.show(buf_, 0.75f);
    present_picture(canvas);
    return keep;
}

SceneDescriptor AudioParticleStormScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "particle-storm";
    d.tags = {"music",          "abstract",    "particles",     "energetic",      "vivid",     "dense",
              "audio-reactive", "beat-driven", "drop-reactive", "music-showcase", "style:edm", "style:party"};
    d.intensity = 0.93f;
    d.motion = 0.94f;
    d.music_affinity = 1.0f;
    d.performance_cost = 0.55f;
    return d;
}
}  // namespace Scenes
