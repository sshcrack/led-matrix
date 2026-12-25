#pragma once
// Hiking and hills. Both are calm landscapes first; with music playing
// (audio_reactive, on by default) they pick up the beat:
//
//   hike_ridge_trail    - golden-hour side-scroller; a hiker walks a ridge path
//                         through parallax hills. Steps lock to the tempo, the
//                         sun pulses on beats, flowers glow with the treble and
//                         a flock of birds passes on drops.
//   hike_summit_night   - a hiker sits by a lit tent on a summit above a misty
//                         valley. The lantern breathes with the bass, village
//                         lights twinkle with the treble, aurora follows the
//                         mids, drops send shooting stars.

#include <array>
#include <vector>

#include "FigureDraw.h"
#include "HobbyScene.h"

namespace Hobbies {

class RidgeTrailScene final : public AudioHobbyScene {
    struct Bird {
        float x, y, phase, speed;
    };
    std::vector<Bird> birds_;
    float scroll_ = 0.0f, walk_ = 0.0f, nextFlock_ = 20.0f;
    void spawn_flock(float W, float H, float k);

public:
    RidgeTrailScene();
    void initialize(int width, int height) override;
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    [[nodiscard]] std::string get_name() const override { return "hike_ridge_trail"; }
    [[nodiscard]] int remote_contract_version() const override { return 2; }
    [[nodiscard]] Scenes::SceneDescriptor get_descriptor() const override;
};

class SummitNightScene final : public AudioHobbyScene {
    struct Star {
        float x, y, size, phase, rate;
    };
    struct Light {
        float x, y, phase, hue;
    };
    std::vector<Star> stars_;
    std::vector<Light> village_;
    float shootX_ = 0, shootY_ = 0, shootLife_ = 0, nextShoot_ = 7.0f;
    std::vector<Rgb> land_, glow_;  // everything below the sky by moonlight, and what the lantern adds
    std::vector<uint8_t> onLand_;
    EnvironmentKey landKey_{};
    void build_land();

public:
    SummitNightScene();
    void initialize(int width, int height) override;
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    [[nodiscard]] std::string get_name() const override { return "hike_summit_night"; }
    [[nodiscard]] int remote_contract_version() const override { return 2; }
    [[nodiscard]] Scenes::SceneDescriptor get_descriptor() const override;
};

}  // namespace Hobbies
