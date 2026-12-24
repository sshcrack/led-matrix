#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <random>
#include <vector>

#include "shared/matrix/Scene.h"
#include "shared/matrix/plugin/main.h"

namespace GenerativeScenes {

enum class ReactionPattern { CORAL = 0, LABYRINTH = 1, LEOPARD = 2, WAVES = 3 };

/// Gray-Scott reaction-diffusion: two virtual chemicals react and diffuse into
/// organic patterns, drawn as a softly lit relief. The chemistry runs on a grid
/// coarser than the panel, so the shapes are bold and cheap. It never settles:
/// the feed and kill rates vary slowly across the panel, and a wandering spot
/// dissolves the pattern so that it keeps growing back.
class ReactionDiffusionScene final : public Scenes::Scene {
public:
    ReactionDiffusionScene();
    ~ReactionDiffusionScene() override = default;

    void initialize(int width, int height) override;
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void register_properties() override;

    std::string get_name() const override { return "reaction_diffusion"; }
    std::string get_category() const override { return "Generative"; }
    [[nodiscard]] Scenes::SceneDescriptor get_descriptor() const override;
    Scenes::SceneCapabilities get_capabilities() const override
    {
        auto caps = Scenes::Scene::get_capabilities();
        caps.supports_audio = true;
        return caps;
    }
    [[nodiscard]] Previews::SceneSpec get_preview_spec() const override {
        auto spec = Previews::SceneSpec::with_inputs({Previews::Inputs::Audio});
        spec.set_property("audio_reactive", true).set_property("audio_strength", 1.0f);
        return spec;
    }
    [[nodiscard]] bool supports_virtual_time() const override { return true; }
    [[nodiscard]] int remote_contract_version() const override { return 2; }
    void set_random_seed(uint32_t seed) override { seed_ = seed; }
    tmillis_t get_default_duration() override { return 60000; }
    int get_default_weight() override { return 3; }

private:
    using Rgb = std::array<float, 3>;

    // The chemistry, with a one-cell border that wraps around.
    std::vector<float> u_cur_, v_cur_, u_next_, v_next_;
    std::vector<float> feed_x_, kill_x_, feed_y_, kill_y_;  // slow variation of the rates
    std::vector<float> height_, light_;                     // relief per cell
    std::vector<float> gaps_;                               // LEOPARD: where the rings break
    std::vector<uint16_t> column_;                          // panel column -> cell
    std::vector<float> column_mix_;
    std::vector<uint8_t> frame_;
    std::array<Rgb, 256> lut_{};
    std::mt19937 rng_;
    std::optional<uint32_t> seed_;
    Scenes::FixedStepAccumulator simulation_{30.0, 4};

    ReactionPattern pattern_ = ReactionPattern::CORAL;
    int grid_w_ = 0, grid_h_ = 0, stride_ = 0;
    int ticks_ = 0;
    int next_wave_ = 0;
    int warm_up_left_ = 0;
    float evolution_ = 0.0f;  // seconds of simulated time
    float drift_x_ = 0.0f, drift_y_ = 0.0f;
    float color_phase_ = 0.0f;
    bool ready_ = false;

    float audio_bass_ = 0.0f;
    float audio_mids_ = 0.0f;
    float audio_treble_ = 0.0f;
    float audio_balance_ = 0.0f;
    float beat_pulse_ = 0.0f;
    float drop_pulse_ = 0.0f;
    float swell_ = 0.0f;
    std::uint64_t last_beat_counter_ = 0;
    std::uint64_t last_drop_counter_ = 0;

    PropertyPointer<Plugins::EnumProperty<ReactionPattern>> pattern_prop_ =
        MAKE_ENUM_PROPERTY("pattern", ReactionPattern, ReactionPattern::CORAL);
    PropertyPointer<float> simulation_speed_ = MAKE_PROPERTY_MINMAX("simulation_speed", float, 1.0f, 0.35f, 2.0f);
    PropertyPointer<float> color_speed_ = MAKE_PROPERTY_MINMAX("color_speed", float, 1.0f, 0.0f, 3.0f);
    PropertyPointer<float> contrast_ = MAKE_PROPERTY_MINMAX("contrast", float, 1.0f, 0.5f, 2.0f);
    PropertyPointer<bool> audio_reactive_ = MAKE_PROPERTY("audio_reactive", bool, false);
    PropertyPointer<float> audio_strength_ = MAKE_PROPERTY_MINMAX("audio_strength", float, 0.85f, 0.0f, 2.0f);
    PropertyPointer<bool> useSpotifyArtwork_ = MAKE_PROPERTY("use_spotify_artwork", bool, false);

    [[nodiscard]] size_t cell(int x, int y) const { return static_cast<size_t>((y + 1) * stride_ + x + 1); }
    float unit() { return static_cast<float>(rng_() >> 8) * (1.0f / 16777216.0f); }
    void setup();
    void seed_patches(int count);
    void seed_patch(float center_x, float center_y, float radius, float concentration);
    void wrap_border(std::vector<float>& field) const;
    void vary_rates(float feed_shift, float kill_shift);
    void simulation_step();
    void dissolve();
    void build_relief();
    void build_palette();
    void update_audio(float dt);
    void inject_audio_event(bool drop);
};

class ReactionDiffusionSceneWrapper final : public Plugins::SceneWrapper {
public:
    std::unique_ptr<Scenes::Scene> create() override { return std::make_unique<ReactionDiffusionScene>(); }
};

}  // namespace GenerativeScenes
