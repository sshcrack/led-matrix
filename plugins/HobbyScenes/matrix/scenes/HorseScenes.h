#pragma once

#include <vector>

#include "HobbyScene.h"
#include "HorseDraw.h"

namespace Hobbies {

// Two horses gallop along a beach at sunset: surf, reflections in the wet
// sand, spray where the hooves land. Always a sunset, in the real weather.
class SunsetGallopScene final : public HobbySceneBase {
    struct Spray {
        float x, y, vx, vy, life, ground, size;
    };
    std::vector<Spray> spray_;
    std::vector<float> backdrop_, before_;
    std::vector<uint8_t> sky_, water_;
    EnvironmentKey backdropKey_{};
    float gait_phase_ = 0.0f, scroll_ = 0.0f;
    void build_backdrop();

public:
    SunsetGallopScene();
    void initialize(int width, int height) override;
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    [[nodiscard]] int remote_contract_version() const override { return 2; }
    [[nodiscard]] std::string get_name() const override { return "horse_sunset_gallop"; }
    [[nodiscard]] Scenes::SceneDescriptor get_descriptor() const override;
    [[nodiscard]] Previews::SceneSpec get_preview_spec() const override
    {
        return Previews::SceneSpec::with_inputs({Previews::Inputs::Audio});
    }
};

// A small herd on a lakeside pasture in the morning mist: they graze, look up
// and wander on. Follows the real time of day, weather and season.
class MistyHerdScene final : public HobbySceneBase {
    enum class Mood { Graze, Watch, Walk };
    struct Member {
        float x, y, size;
        int dir, look;
        float home = 0.0f, phase = 0.0f, graze = 0.0f, timer = 0.0f;
        Mood state = Mood::Graze;
    };
    std::vector<Member> herd_;  // far to near
    std::vector<float> backdrop_;
    std::vector<uint8_t> sky_, water_;
    EnvironmentKey backdropKey_{};
    Environment::SeasonalDrift drift_;
    void build_backdrop();

public:
    MistyHerdScene();
    void initialize(int width, int height) override;
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void set_random_seed(uint32_t seed) override
    {
        HobbySceneBase::set_random_seed(seed);
        drift_.set_seed(seed + 4);
    }
    [[nodiscard]] int remote_contract_version() const override { return 2; }
    [[nodiscard]] std::string get_name() const override { return "horse_misty_herd"; }
    [[nodiscard]] Scenes::SceneDescriptor get_descriptor() const override;
    [[nodiscard]] Previews::SceneSpec get_preview_spec() const override
    {
        return Previews::SceneSpec::with_inputs({Previews::Inputs::Audio});
    }
};

}  // namespace Hobbies
