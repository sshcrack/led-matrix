#pragma once

#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "shared/matrix/Scene.h"
#include "shared/matrix/halo/layer.h"
#include "shared/matrix/transition_manager.h"
#include "shared/matrix/wrappers.h"

namespace Scenes {
/// A short launch clip for filming the matrix (scripts/launch_reel.py):
/// two lights race around the halo and meet at the top, a spark falls into the dark panel
/// and ignites it, then other scenes follow in quick cuts while the halo sweeps along, and
/// everything collapses into an afterglow. Repeats after a dark pause.
///
/// The timeline counts beats, so with `bpm` set to a song's tempo every cut lands on its
/// beat. The music scenes only take part while music is playing (or with `music_scenes`).
class LaunchReelScene final : public Scene {
public:
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void paint_halo(Halo::Layer& layer) const override;
    void initialize(int width, int height) override;
    void after_render_stop() override;
    void register_properties() override;
    void set_random_seed(uint32_t seed) override { seed_ = seed; }

    [[nodiscard]] std::string get_name() const override { return "launch_reel"; }
    [[nodiscard]] std::string get_category() const override { return "Showcase"; }
    [[nodiscard]] SceneDescriptor get_descriptor() const override;
    [[nodiscard]] bool supports_virtual_time() const override { return true; }
    [[nodiscard]] Previews::SceneSpec get_preview_spec() const override
    {
        // A preview shows no halo, so it starts at the spark ("launch_reel/full" has it all).
        auto spec = Previews::SceneSpec::with_inputs({Previews::Inputs::Audio});
        spec.set_property("halo_opening", false);
        return spec;
    }
    tmillis_t get_default_duration() override { return 30000; }
    int get_default_weight() override { return 1; }

private:
    /// How the halo follows the cut into a shot.
    enum class Sweep { Pulse, Across, Spin, None };
    struct Shot {
        std::unique_ptr<Scene> scene;
        double start = 0;  // beat
        const char* transition = "";
        Sweep sweep = Sweep::Pulse;
        Halo::Rgb accent{};
        double strike = 0;
    };

    PropertyPointer<float> bpm_ = MAKE_PROPERTY_MINMAX("bpm", float, 145.0f, 60.0f, 200.0f);
    PropertyPointer<bool> halo_opening_ = MAKE_PROPERTY("halo_opening", bool, true);
    PropertyPointer<bool> music_scenes_ = MAKE_PROPERTY("music_scenes", bool, false);
    PropertyPointer<float> lead_in_ = MAKE_PROPERTY_MINMAX("lead_in", float, 0.0f, 0.0f, 15.0f);

    /// Creates the next scene of the reel; false once all are there. One per frame, while the
    /// panel is dark, so no cut has to wait for a scene to set up.
    bool load_next_shot(rgb_matrix::FrameCanvas* canvas);
    void restart();
    void render_ignition(rgb_matrix::FrameCanvas* canvas, float progress);
    void render_spark(rgb_matrix::FrameCanvas* canvas, float progress) const;
    void render_shot(rgb_matrix::FrameCanvas* canvas, std::size_t index);
    void blend(rgb_matrix::FrameCanvas* canvas, const char* transition, float progress);

    TransitionManager effects_;
    std::vector<Shot> shots_;
    std::size_t next_spec_ = 0;
    std::size_t current_ = 0;
    bool loaded_ = false;
    bool music_ = false;
    bool collapsing_ = false;
    std::optional<std::chrono::steady_clock::time_point> waiting_since_;
    double waited_ = 0;  // frame time spent loading and in the lead-in
    double beat_ = 0;
    double reel_end_ = 0;  // beat at which the last shot collapses
    uint32_t seed_ = 1;
    std::vector<std::uint8_t> from_, to_, out_;  // RGB888 frames of the running transition
};

class LaunchReelSceneWrapper final : public Plugins::SceneWrapper {
public:
    std::unique_ptr<Scenes::Scene> create() override { return std::make_unique<LaunchReelScene>(); }
};
}  // namespace Scenes
