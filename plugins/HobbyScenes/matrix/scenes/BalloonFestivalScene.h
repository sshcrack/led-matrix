#pragma once

#include "HobbyScene.h"

namespace Hobbies {

// Hot-air balloons drifting over a river valley. The valley follows the real
// time of day, weather and season; after sunset the burners light the
// envelopes from inside.
class BalloonFestivalScene final : public HobbySceneBase {
    std::vector<float> backdrop_;  // sky, valley and launch meadow; rebuilt when the look changes
    std::vector<uint8_t> sky_;     // 1 where open sky shows through the backdrop
    std::vector<uint8_t> water_;   // 1 on the river
    EnvironmentKey backdropKey_{};
    Environment::SeasonalDrift drift_;
    void build_backdrop();
    void draw_balloon(float x, float y, float r, int design, float depth, float turn, float burner);

public:
    BalloonFestivalScene();
    void initialize(int width, int height) override;
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void set_random_seed(uint32_t seed) override
    {
        HobbySceneBase::set_random_seed(seed);
        drift_.set_seed(seed + 4);
    }
    [[nodiscard]] std::string get_name() const override { return "balloon_festival"; }
    [[nodiscard]] std::string get_category() const override { return "Ambient"; }
    [[nodiscard]] Scenes::SceneDescriptor get_descriptor() const override;
    [[nodiscard]] Previews::SceneSpec get_preview_spec() const override
    {
        return Previews::SceneSpec::with_inputs({Previews::Inputs::Audio});
    }
};

}  // namespace Hobbies
