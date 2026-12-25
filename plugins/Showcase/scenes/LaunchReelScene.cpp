#include "LaunchReelScene.h"

#include <spdlog/spdlog.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

#include "shared/matrix/audio_state.h"
#include "shared/matrix/plugin_loader/loader.h"
#include "shared/matrix/transition_composer.h"
#include "shared/matrix/utils/rgb_blit.h"

namespace Scenes {
namespace {
// In beats. The halo moves from the first one: a clip needs its hook at once. Everything
// starts on a bar of four, so a song's drop on the ignition puts every cut on a downbeat.
constexpr double kRaceEnd = 6, kIgnition = 8;
constexpr double kIgnitionLength = 1.75;
constexpr double kTransitionLength = 0.5;
constexpr double kSweepLength = 1;
constexpr double kCollapseLength = 1;
constexpr double kAfterglowLength = 3;
constexpr double kLastHitLength = 1;
constexpr double kDarkLength = 3;  // room to cut between two takes

// Loop positions of the halo (0 = top-left corner, clockwise).
constexpr float kTop = 0.125f, kBottom = 0.625f;

struct ShotSpec {
    const char* scene;
    const char* variant;
    const char* properties;
    double beats;
    const char* transition;
    int sweep;
    Halo::Rgb accent;
    bool music;
    double warmup = 0;  // seconds the scene has already run when it appears
    double strike = 0;  // beat of the shot when lightning lights the wall as well
};

const std::array kReel{
    ShotSpec{"planetary_vista", "", "{}", 4, "", 0, {190, 110, 255}, false},
    // Keep the architecture registered. Hard cuts make the weather change on the kick.
    ShotSpec{"river_village", "", R"({"season":"SPRING","time_of_day":"DUSK","weather":"CLEAR"})", 4, "", 0, {255, 140, 60}, false, 2},
    ShotSpec{"river_village", "", R"({"season":"SPRING","time_of_day":"DUSK","weather":"STORM"})", 4, "", 1, {120, 150, 255}, false, 0, 2},
    ShotSpec{"river_village", "", R"({"season":"WINTER","time_of_day":"DAY","weather":"SNOW"})", 4, "", 1, {225, 235, 255}, false, 2},
    // The backbeat comes in on 24. Cut from the speakers to the sound moving across the landscape.
    ShotSpec{"audio_boombox", "", R"({"speaker_pump":1.45})", 4, "", 0, {255, 170, 60}, true},
    ShotSpec{"audio_ridgeline", "", "{}", 4, "", 2, {255, 60, 160}, true},
    ShotSpec{"audio_lowrider", "", R"({"hop_strength":2})", 4, "", 1, {255, 50, 125}, true},
    ShotSpec{"audio_tesla_coil", "", "{}", 4, "", 0, {170, 90, 255}, true},
    ShotSpec{"new_year_rooftop", "finale", R"({"weather":"CLEAR"})", 8, "", 0, {255, 190, 90}, false, 1.85},
    // The tunnel fills the frame right up to the drum break. Its colour continues on the wall.
    ShotSpec{"neontunnel", "music", "{}", 4, "", 2, {60, 255, 200}, false},
};

float smooth(double t)
{
    return TransitionComposer::ease(static_cast<float>(std::clamp(t, 0.0, 1.0)));
}

/// Fully saturated colour at a point of the colour wheel, 0..1.
Halo::Rgb rainbow(float hue)
{
    const auto channel = [hue](float offset) {
        const float h = hue + offset;
        return std::clamp(std::abs((h - std::floor(h)) * 6 - 3) - 1, 0.0f, 1.0f);
    };
    return Halo::unit_rgb(channel(0), channel(2.0f / 3), channel(1.0f / 3));
}
}  // namespace

void LaunchReelScene::register_properties()
{
    bpm_->label("Tempo").description("Beats per minute of the song in the video. Every cut lands on a beat.").group("Reel").step(1);
    halo_opening_->label("Halo opening")
        .description("Start with lights racing around the halo while the panel stays dark. Turn off without a halo strip.")
        .group("Reel");
    music_scenes_->label("Always show the music scenes")
        .description("Otherwise they are left out when no music is playing as the reel loads.")
        .group("Reel");
    lead_in_->label("Lead-in")
        .description("Dark seconds before the first beat, for starting a song in time. The scenes load meanwhile.")
        .group("Reel");
    add_property(bpm_);
    add_property(halo_opening_);
    add_property(music_scenes_);
    add_property(lead_in_);
}

SceneDescriptor LaunchReelScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    SceneVariant full;
    full.id = "full";
    full.label = "With halo opening";
    full.description = "The whole reel";
    full.properties = {{"halo_opening", true}, {"music_scenes", true}};
    d.variants.push_back(std::move(full));
    return d;
}

void LaunchReelScene::initialize(int width, int height)
{
    Scene::initialize(width, height);
    set_target_fps(30);
    effects_.clear();
    for (auto* plugin : Plugins::PluginManager::instance()->get_plugins())
        for (auto& effect : plugin->create_transitions()) effects_.register_transition(std::move(effect));
    restart();
}

void LaunchReelScene::after_render_stop()
{
    restart();
}

void LaunchReelScene::restart()
{
    shots_.clear();
    next_spec_ = 0;
    current_ = 0;
    loaded_ = false;
    collapsing_ = false;
    waiting_since_.reset();
    waited_ = 0;
    beat_ = halo_opening_->get() ? 0 : kRaceEnd;
    reel_end_ = kIgnition;
}

bool LaunchReelScene::load_next_shot(rgb_matrix::FrameCanvas* canvas)
{
    if (next_spec_ == 0) {
        const auto audio = AudioState::snapshot();
        music_ = music_scenes_->get() || (audio.fresh() && !audio.event(AudioProtocol::Silent));
    }
    while (next_spec_ < kReel.size() && kReel[next_spec_].music && !music_) ++next_spec_;
    if (next_spec_ >= kReel.size())
        return false;

    const auto& spec = kReel[next_spec_++];
    const auto wrappers = Plugins::PluginManager::instance()->get_scenes();
    const auto wrapper = std::ranges::find_if(wrappers, [&](const auto& w) { return w && w->get_name() == spec.scene; });
    if (wrapper == wrappers.end()) {
        spdlog::warn("Launch reel: scene '{}' is not installed, skipping it", spec.scene);
        return true;
    }
    try {
        auto scene = (*wrapper)->create();
        scene->update_default_properties();
        scene->register_properties();
        if (*spec.variant)
            scene->apply_variant(spec.variant);
        auto shot_options = nlohmann::json::parse(spec.properties);
        if (std::ranges::any_of(scene->get_properties(), [](const auto& p) { return p->getName() == "fixed_bpm"; }))
            shot_options["fixed_bpm"] = bpm_->get();
        scene->load_properties(shot_options);
        scene->set_random_seed(seed_);
        scene->initialize(matrix_width, matrix_height);
        constexpr double kStep = 1.0 / 20;  // some scenes take no longer steps
        // The village flashes four seconds into a storm. Count back from its musical cue.
        const double warmup = spec.strike > 0 ? std::max(0.0, 4.0 - spec.strike * 60 / bpm_->get()) : spec.warmup;
        for (double t = 0; t < warmup; t += kStep) scene->render_frame(canvas, std::min(kStep, warmup - t), true);
        shots_.push_back({std::move(scene), reel_end_, spec.transition, static_cast<Sweep>(spec.sweep), spec.accent, spec.strike});
        reel_end_ += spec.beats;
    }
    catch (const std::exception& e) {
        spdlog::warn("Launch reel: scene '{}' failed to start, skipping it: {}", spec.scene, e.what());
    }
    return true;
}

bool LaunchReelScene::render(rgb_matrix::FrameCanvas* canvas)
{
    if (!loaded_) {
        // Frame time is capped, so a slow load would push the first beat back: ask the clock.
        const auto now = std::chrono::steady_clock::now();
        if (!waiting_since_)
            waiting_since_ = now;
        waited_ += frame_context().delta_seconds;
        const double waited = frame_context().deterministic ? waited_ : std::chrono::duration<double>(now - *waiting_since_).count();
        const bool ready = !load_next_shot(canvas);
        canvas->Clear();
        if (ready && waited >= lead_in_->get()) {
            loaded_ = true;
            if (lead_in_->get() > 0)
                beat_ += std::min(waited - lead_in_->get(), 0.1) * bpm_->get() / 60.0;
        }
        return true;
    }

    beat_ += frame_context().delta_seconds * bpm_->get() / 60.0;
    if (beat_ >= reel_end_ + kCollapseLength + kAfterglowLength + kLastHitLength + kDarkLength)
        restart();

    if (beat_ < kIgnition || shots_.empty()) {
        canvas->Clear();
        if (beat_ >= kRaceEnd && beat_ < kIgnition)
            render_spark(canvas, static_cast<float>((beat_ - kRaceEnd) / (kIgnition - kRaceEnd)));
        return true;
    }
    if (beat_ < reel_end_) {
        std::size_t index = 0;
        while (index + 1 < shots_.size() && beat_ >= shots_[index + 1].start) ++index;
        render_shot(canvas, index);
        return true;
    }

    const double since_end = beat_ - reel_end_;
    if (since_end >= kCollapseLength) {
        canvas->Clear();
        return true;
    }
    if (!collapsing_) {
        collapsing_ = true;
        shots_.back().scene->render_frame(canvas, frame_context().delta_seconds, true);
        RgbBlit::read(*canvas, matrix_width, matrix_height, from_);
        to_.assign(from_.size(), 0);
    }
    blend(canvas, "crt_collapse", static_cast<float>(since_end / kCollapseLength));
    return true;
}

void LaunchReelScene::render_shot(rgb_matrix::FrameCanvas* canvas, std::size_t index)
{
    const double dt = frame_context().delta_seconds;
    if (index != current_) {
        // The outgoing picture stands still during the blend, as in the daemon's own
        // transitions: two scenes at once are too much for the Pi.
        if (*shots_[index].transition) {
            shots_[index - 1].scene->render_frame(canvas, dt, true);
            RgbBlit::read(*canvas, matrix_width, matrix_height, from_);
        }
        current_ = index;
    }
    const auto& shot = shots_[index];
    const double since_cut = beat_ - shot.start;
    shot.scene->render_frame(canvas, dt, true);
    if (index == 0 && since_cut < kIgnitionLength) {
        RgbBlit::read(*canvas, matrix_width, matrix_height, to_);
        render_ignition(canvas, static_cast<float>(since_cut / kIgnitionLength));
    }
    else if (*shot.transition && since_cut < kTransitionLength) {
        RgbBlit::read(*canvas, matrix_width, matrix_height, to_);
        blend(canvas, shot.transition, smooth(since_cut / kTransitionLength));
    }
}

void LaunchReelScene::blend(rgb_matrix::FrameCanvas* canvas, const char* transition, float progress)
{
    auto* effect = effects_.get_transition(transition);
    if (!effect) {
        canvas->SetRGB(0, 0, matrix_width, matrix_height, progress < 0.5f ? from_.data() : to_.data());
        return;
    }
    out_.resize(from_.size());
    effect->apply(out_.data(), from_.data(), to_.data(), progress, matrix_width, matrix_height);
    canvas->SetRGB(0, 0, matrix_width, matrix_height, out_.data());
}

void LaunchReelScene::render_spark(rgb_matrix::FrameCanvas* canvas, float progress) const
{
    // Falls from the top edge, where the halo's lights met, into the middle.
    constexpr int kTail = 26;
    const float unit = static_cast<float>(matrix_height) / 128.0f;
    const float cx = static_cast<float>(matrix_width - 1) * 0.5f;
    const float head = static_cast<float>(matrix_height) * 0.5f * progress * progress;
    const float length = (3 + kTail * progress) * unit;
    const float radius = 2.6f * unit;
    const int x0 = static_cast<int>(cx - radius - 1), x1 = static_cast<int>(cx + radius + 2);
    for (int y = std::max(0, static_cast<int>(head - length)); y <= static_cast<int>(head + radius) + 1 && y < matrix_height; ++y)
        for (int x = std::max(0, x0); x <= x1 && x < matrix_width; ++x) {
            const float dx = static_cast<float>(x) - cx, dy = static_cast<float>(y) - head;
            const float along = dy > 0 ? 0 : -dy / length;
            const float width = radius * (1 - 0.8f * along);
            const float off = std::sqrt(dx * dx + (dy > 0 ? dy * dy : 0));
            const float light = std::clamp(1 - off / width, 0.0f, 1.0f) * (1 - along);
            if (light <= 0)
                continue;
            const float core = std::sqrt(light);
            canvas->SetPixel(x, y, static_cast<uint8_t>(255 * core), static_cast<uint8_t>(255 * std::pow(light, 0.8f)),
                             static_cast<uint8_t>(255 * std::min(1.0f, core * 1.1f)));
        }
}

void LaunchReelScene::render_ignition(rgb_matrix::FrameCanvas* canvas, float progress)
{
    // A rainbow shockwave leaves the point of impact; the first scene is lit behind it.
    const float cx = static_cast<float>(matrix_width - 1) * 0.5f, cy = static_cast<float>(matrix_height - 1) * 0.5f;
    const float corner = std::sqrt(cx * cx + cy * cy);
    const float band = corner * 0.2f;
    const float front = (1 - (1 - progress) * (1 - progress)) * (corner + band);
    const float flash = std::max(0.0f, 1 - progress * 3.5f);
    out_.resize(to_.size());
    for (int y = 0; y < matrix_height; ++y)
        for (int x = 0; x < matrix_width; ++x) {
            const std::size_t i = static_cast<std::size_t>(y * matrix_width + x) * 3;
            const float dx = static_cast<float>(x) - cx, dy = static_cast<float>(y) - cy;
            const float r = std::sqrt(dx * dx + dy * dy);
            const float behind = (front - r) / band;  // 0 at the front, 1 where the wave has passed
            float shown = std::clamp(behind, 0.0f, 1.0f);
            std::array<float, 3> wave{};
            if (behind > 0 && behind < 1) {
                const float light = (1 - behind) * (1 - behind);
                const float hue = std::atan2(dy, dx) / (2 * std::numbers::pi_v<float>)+progress * 0.4f;
                const auto color = rainbow(hue);
                const float white = std::clamp(1 - behind * 5, 0.0f, 1.0f);
                wave = {light * std::lerp(static_cast<float>(color.r), 255.0f, white),
                        light * std::lerp(static_cast<float>(color.g), 255.0f, white),
                        light * std::lerp(static_cast<float>(color.b), 255.0f, white)};
            }
            const float glare = behind > 0 ? 255 * flash : 0;
            for (std::size_t c = 0; c < 3; ++c)
                out_[i + c] = static_cast<uint8_t>(std::min(255.0f, static_cast<float>(to_[i + c]) * shown + wave[c] + glare));
        }
    canvas->SetRGB(0, 0, matrix_width, matrix_height, out_.data());
}

void LaunchReelScene::paint_halo(Halo::Layer& layer) const
{
    if (!loaded_ || shots_.empty())
        return;
    constexpr Halo::Rgb kLeft{0, 170, 255}, kRight{255, 30, 150}, kMet{170, 110, 255}, kFlash{255, 225, 190}, kLightning{200, 210, 255};

    if (beat_ < kRaceEnd) {
        // From the middle of the bottom edge up both sides.
        const float u = smooth(beat_ / kRaceEnd);
        // Each synth stab pushes the two runners forward in brightness.
        const float pulse = 1 - smooth(std::fmod(beat_, 1.0) / 0.8);
        const float level = 0.35f + 0.25f * pulse;
        layer.light(kBottom + 0.5f * u, 0.09f, kLeft, level);
        layer.light(kBottom - 0.5f * u, 0.09f, kRight, level);
        // The way they came keeps a faint glow.
        for (int i = 1; i <= 6; ++i) {
            const float behind = u * static_cast<float>(i) / 7;
            layer.light(kBottom + 0.5f * behind, 0.08f, kLeft, 0.1f * u);
            layer.light(kBottom - 0.5f * behind, 0.08f, kRight, 0.1f * u);
        }
        return;
    }
    if (beat_ < kIgnition) {
        // They meet: the light gathers at the top and drains away as the spark falls.
        const float u = static_cast<float>((beat_ - kRaceEnd) / (kIgnition - kRaceEnd));
        layer.light(kTop, 0.3f - 0.18f * u, kMet, 0.6f * (1 - u * u));
        layer.glow(kMet, 0.14f * (1 - u));
        return;
    }
    if (beat_ < reel_end_) {
        const auto& shot = shots_[current_];
        shot.scene->paint_halo(layer);
        const double since_cut = beat_ - shot.start;
        if (current_ == 0) {
            const float fade = 1 - smooth(since_cut / 3);
            layer.glow(kFlash, 0.6f * fade);
            return;
        }
        if (shot.strike > 0 && since_cut >= shot.strike)
            layer.glow(kLightning, 0.7f * (1 - smooth((since_cut - shot.strike) / 1.25)));
        // Alternate side lights on the kicks after the opening pulse.
        if (shot.sweep == Sweep::Pulse && since_cut >= 1) {
            const float beat = static_cast<float>(std::fmod(since_cut, 2.0));
            const float level = 0.38f * (1 - smooth(std::fmod(beat, 1.0f) / 0.8));
            layer.light(beat < 1 ? 0.875f : 0.375f, 0.19f, shot.accent, level);
        }
        if (since_cut >= kSweepLength)
            return;
        const float u = static_cast<float>(since_cut / kSweepLength);
        const float level = 0.55f * (1 - smooth(u));
        switch (shot.sweep) {
            case Sweep::None:
                break;
            case Sweep::Pulse:
                layer.glow(shot.accent, level);
                break;
            case Sweep::Across:  // left to right, along the top and bottom edges
                layer.light(0.25f * u, 0.14f, shot.accent, level);
                layer.light(0.75f - 0.25f * u, 0.14f, shot.accent, level);
                break;
            case Sweep::Spin:
                layer.light(kTop + u, 0.18f, shot.accent, level);
                layer.light(kTop + 0.5f + u, 0.18f, shot.accent, level);
                break;
        }
        return;
    }

    // The panel is gone, the wall keeps glowing: a rainbow turns until one last flash.
    const double since_end = beat_ - reel_end_;
    const double since_hit = since_end - kCollapseLength - kAfterglowLength;
    if (since_hit >= 0) {
        const float left = 1 - smooth(since_hit / kLastHitLength);
        layer.glow(kFlash, 0.7f * left * left);
        return;
    }
    const float level = 0.6f * smooth(since_end / 0.5);
    constexpr int kLights = 6;
    for (int i = 0; i < kLights; ++i) {
        const float hue = static_cast<float>(i) / kLights;
        layer.light(hue + static_cast<float>(since_end) * 0.14f, 1.0f / kLights, rainbow(hue), level);
    }
}
}  // namespace Scenes
