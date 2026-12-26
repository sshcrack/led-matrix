#pragma once

// Abstract party looks for energetic music, pure light on black:
//
//   audio_laser_rig      - beams whip between fans, lattices and curtains, close
//                          into one white column and burst open on the drop
//   audio_particle_storm - thousands of sparks orbit into a spinning knot; a
//                          build-up sucks them to a point, the drop detonates it

#include <array>
#include <vector>

#include "kit/AmbientMusicScene.h"
#include "kit/DropPulse.h"
#include "kit/LightBuffer.h"

namespace Scenes {

class AudioLaserRigScene final : public AmbientMusicScene {
    struct Beam {
        float x = 64.0f, y = 128.0f, angle = -0.5f * AudioKit::Pi;
    };
    std::array<Beam, 28> beams_{};
    std::array<float, 256> haze_{};  // smoke the beams pass through, one sine period
    AudioKit::LightBuffer light_;
    AudioKit::DropPulse pulse_;
    double sweep_ = 0.0, chase_ = 0.0;
    PropertyPointer<int> beamCount_ = MAKE_PROPERTY_MINMAX("beam_count", int, 20, 8, 28);
    PropertyPointer<float> sweepSpeed_ = MAKE_PROPERTY_MINMAX("sweep_speed", float, 1.0f, 0.3f, 2.0f);

    [[nodiscard]] Beam aim(int pattern, int i, int count) const;

public:
    AudioLaserRigScene();
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void register_properties() override;
    std::string get_name() const override { return "audio_laser_rig"; }
    [[nodiscard]] SceneDescriptor get_descriptor() const override;
};

class AudioParticleStormScene final : public AmbientMusicScene {
    struct Spark {
        float x, y, vx, vy;
        float place;       // along the knot and in the palette, 0..1
        float offX, offY;  // px beside the knot
        float loose;       // 0..1, how far kicks throw it
    };
    struct Point {
        float x, y;
    };
    static constexpr size_t KnotPoints = 1024, Hues = 256;
    std::vector<Spark> sparks_;
    std::array<Point, KnotPoints> knot_{};
    std::array<AudioKit::RGB, Hues> hues_{};
    std::array<float, 129> flowX_{}, flowY_{};  // swirl of the storm per row and column
    AudioKit::LightBuffer light_;
    AudioKit::DropPulse pulse_;
    double spin_ = 0.0;
    PropertyPointer<int> sparkCount_ = MAKE_PROPERTY_MINMAX("spark_count", int, 5200, 1500, 8000);
    PropertyPointer<float> spinSpeed_ = MAKE_PROPERTY_MINMAX("spin_speed", float, 1.0f, 0.3f, 2.0f);

    void scatter();
    void turn_knot();

public:
    AudioParticleStormScene();
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void register_properties() override;
    std::string get_name() const override { return "audio_particle_storm"; }
    [[nodiscard]] SceneDescriptor get_descriptor() const override;
};

using AudioLaserRigSceneWrapper = AmbientSceneWrapper<AudioLaserRigScene>;
using AudioParticleStormSceneWrapper = AmbientSceneWrapper<AudioParticleStormScene>;

}  // namespace Scenes
