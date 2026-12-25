#pragma once

#include <shared/matrix/audio_kit.h>

#include <array>
#include <cstdint>
#include <vector>

#include "ReefArt.h"
#include "shared/matrix/Scene.h"
#include "shared/matrix/plugin/main.h"

namespace AmbientScenes {

/// A coral reef behind glass: painted banks of coral, kelp in the swell, reef
/// fish going their rounds, jellyfish, and a turtle passing now and then.
///
/// Calm on its own. With music (it replaced `audio_reef`) the water turns to
/// the blue of a night tank and the reef plays along: every kelp plant stands
/// as tall as its band of the spectrum, the polyps fluoresce with theirs, the
/// jellyfish pulse on the beat, bubbles rise on onsets and a drop sends the
/// fish darting. Everything eases in and out with the music.
///
/// The water, the banks and the fish are painted once (ReefArt); a frame
/// blends those pictures and draws only what moves.
class TidalAquariumScene : public Scenes::Scene {
    struct Kelp {
        float x, height, width, phase, band, level;
    };
    struct Bubble {
        float x, y, r, phase;
    };
    struct Jelly {
        float x, y, vy, size, pulse, rest;
        Painting::Rgb color;
    };

    PropertyPointer<bool> music_ = MAKE_PROPERTY("music_reactive", bool, true);
    // The three names below are those of the former audio_reef scene.
    PropertyPointer<float> sensitivity_ = MAKE_PROPERTY_MINMAX("sensitivity", float, 1.0f, 0.2f, 3.0f);
    PropertyPointer<int> fish_count_ = MAKE_PROPERTY_MINMAX("fish_count", int, 18, 0, 40);
    PropertyPointer<int> jelly_count_ = MAKE_PROPERTY_MINMAX("jelly_count", int, 3, 0, 6);

    Painting::Canvas cv_, water_;  // water_: the painted water under the current light
    Reef::Picture picture_;
    std::array<Reef::Sprite, static_cast<size_t>(Reef::Species::Count)> sprites_;
    std::vector<Kelp> kelp_;
    std::vector<Bubble> bubbles_;
    std::vector<Jelly> jellies_;
    std::vector<uint8_t> rgb_;
    std::array<float, 256> wave_{};  // caustic light by phase

    AudioKit::SpectrumFollower spectrum_{16};
    AudioKit::EventTracker events_;
    float live_ = 0.0f;  // how much the reef follows music, 0..1
    float beat_ = 0.0f, rush_ = 0.0f, bass_ = 0.0f;
    float water_live_ = -1.0f;
    float time_ = 0.0f;
    float swim_ = 0.0f;  // time of the fish; runs faster with lively music
    float bubble_in_ = 0.0f, stream_ = 0.0f;
    uint32_t seed_ = 1;

    float rnd();
    void update_audio(float dt);
    void light_water();
    void draw_shafts();
    void draw_kelp();
    void draw_jellies(float dt);
    void draw_school();
    void draw_turtle();
    void draw_reef_fish();
    void draw_anemone();
    void draw_clownfish();
    void draw_light();
    void draw_bubbles(float dt);

public:
    void initialize(int width, int height) override;
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void register_properties() override;
    void set_random_seed(uint32_t seed) override { seed_ = seed | 1u; }
    [[nodiscard]] bool supports_virtual_time() const override { return true; }
    // 2: painted reef with the music of the former audio_reef.
    [[nodiscard]] int remote_contract_version() const override { return 2; }
    tmillis_t get_default_duration() override { return 45000; }
    int get_default_weight() override { return 4; }
    [[nodiscard]] std::string get_name() const override { return "tidal_aquarium"; }
    [[nodiscard]] std::string get_category() const override { return "Ambient"; }
    [[nodiscard]] Scenes::SceneCapabilities get_capabilities() const override;
    [[nodiscard]] Scenes::SceneDescriptor get_descriptor() const override;
    [[nodiscard]] Previews::SceneSpec get_preview_spec() const override
    {
        return Previews::SceneSpec::with_inputs({Previews::Inputs::Audio});
    }
};

class TidalAquariumSceneWrapper : public Plugins::SceneWrapper {
public:
    std::unique_ptr<Scenes::Scene> create() override;
};

}  // namespace AmbientScenes
