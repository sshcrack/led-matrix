#pragma once
#include <vector>

#include "HobbyScene.h"
#include "LandscapeKit.h"

namespace Hobbies {
// An old mountain village on a river below a snow-capped volcano: a pagoda on
// the hill, lanterns along the water, people strolling over a red bridge, a
// covered boat drifting by and now and then a small train behind the roofs.
class RiverVillageScene final : public HobbySceneBase {
    std::vector<float> view_;    // everything that stands still, down to the river
    std::vector<uint8_t> open_;  // 1 where the sky shows
    Sprite town_;                // what stands in front of the railway
    Sprite bridge_, bough_;
    EnvironmentKey key_{};
    Environment::SeasonalDrift drift_;

    void paint_view();
    void paint_town();
    void draw_train(double seconds);
    void draw_windows(double seconds);
    void draw_river();
    void draw_boat(double seconds);
    void draw_stroller(float x, float ground, float size, float facing, uint32_t id);
    void draw_people(double seconds);

public:
    RiverVillageScene();
    void initialize(int width, int height) override;
    void set_random_seed(uint32_t seed) override
    {
        HobbySceneBase::set_random_seed(seed);
        drift_.set_seed(seed + 9);
    }
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    [[nodiscard]] std::string get_name() const override { return "river_village"; }
    [[nodiscard]] std::string get_category() const override { return "Ambient"; }
    [[nodiscard]] int remote_contract_version() const override { return 2; }
    [[nodiscard]] Scenes::SceneDescriptor get_descriptor() const override;
    [[nodiscard]] Previews::SceneSpec get_preview_spec() const override
    {
        return Previews::SceneSpec::with_inputs({Previews::Inputs::Audio});
    }
};
}  // namespace Hobbies
