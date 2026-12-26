#pragma once

// Abstract party scenes: pure coloured light on black, driven hard by the
// music. A hit on every kick, a build-up that tightens, a drop that changes the
// picture. They are too flashy for calm songs; their style tags and intensity
// make both directors keep them for energetic music (MusicStyle::energetic_look()).
//   audio_spectrum_wall   - hot mirrored bars, on a drop a full wall of racing blocks
//   audio_feedback_vortex - a wireframe solid filmed by its own camera
//   audio_kinetic_tubes   - a grid of light tubes that turn on motors

#include "kit/AmbientMusicScene.h"
#include "kit/GlowCanvas.h"
#include "kit/PartyPulse.h"

namespace Scenes {

class PartyScene : public AmbientMusicScene {
public:
    PartyScene() { art_canvas_ = true; }
    void set_random_seed(uint32_t seed) override { rng_.seed(seed); }
    void register_properties() override { add_property(sensitivity_); }

protected:
    AudioKit::PartyPulse pulse_;
    AudioKit::GlowCanvas light_;

    // Reads the music; returns what render() has to return.
    bool listen(float& dt);
    void present(rgb_matrix::FrameCanvas* canvas, float bloom, float gain = 1.0f);
    [[nodiscard]] SceneDescriptor describe(std::string family, std::vector<std::string> looks) const;
};

// --------------------------------------------------------------------------
class AudioSpectrumWallScene final : public PartyScene {
    static constexpr int Bands = AudioKit::PartyPulse::Bands, History = 32;
    struct Block {  // knocked off a peak, flies to the edge
        int band;
        float y, speed;
        int side;
    };
    struct Moment {
        std::array<float, Bands> bands{};
        float crowd = 0.0f;  // how full the spectrum is
    };
    std::array<Moment, History> history_{};
    int head_ = 0;
    std::array<float, Bands> level_{}, peak_{}, fall_{};
    std::vector<Block> blocks_;
    float scroll_ = 0.0f, wallLeft_ = 0.0f;  // wallLeft_ in beats
    double lastWall_ = 0.0;

    void draw_wall();
    void draw_bars(float dt);

public:
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    std::string get_name() const override { return "audio_spectrum_wall"; }
    [[nodiscard]] SceneDescriptor get_descriptor() const override;
};

// --------------------------------------------------------------------------
class AudioFeedbackVortexScene final : public PartyScene {
    std::vector<AudioKit::RGB> trail_ =
        std::vector<AudioKit::RGB>(static_cast<size_t>(AudioKit::GlowCanvas::Size * AudioKit::GlowCanvas::Size));
    float turn_ = 0.0f, hue_ = 0.0f, twist_ = 0.0f, direction_ = 1.0f;
    bool inward_ = false;

    void feed_back(float dt);
    void draw_solid();

public:
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    std::string get_name() const override { return "audio_feedback_vortex"; }
    [[nodiscard]] SceneDescriptor get_descriptor() const override;
};

// --------------------------------------------------------------------------
class AudioKineticTubesScene final : public PartyScene {
    static constexpr int Grid = 8;
    struct Tube {
        float angle = 0.0f, speed = 0.0f;
        float around = 0.0f, out = 0.0f;  // where it hangs, seen from the middle
    };
    std::array<Tube, Grid * Grid> tubes_{};
    float sway_ = 0.0f, chase_ = 0.0f;
    bool building_ = false;

    [[nodiscard]] int pattern() const;

public:
    AudioKineticTubesScene();
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    std::string get_name() const override { return "audio_kinetic_tubes"; }
    [[nodiscard]] SceneDescriptor get_descriptor() const override;
};

using AudioSpectrumWallSceneWrapper = AmbientSceneWrapper<AudioSpectrumWallScene>;
using AudioFeedbackVortexSceneWrapper = AmbientSceneWrapper<AudioFeedbackVortexScene>;
using AudioKineticTubesSceneWrapper = AmbientSceneWrapper<AudioKineticTubesScene>;

}  // namespace Scenes
