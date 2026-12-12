#pragma once
#include "HobbyScene.h"

namespace Hobbies {
class RiverVillageScene final : public HobbySceneBase {
    void village(double seconds);
    void river(float phase);

public:
    RiverVillageScene();
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    [[nodiscard]] std::string get_name() const override { return "river_village"; }
    [[nodiscard]] std::string get_category() const override { return "Ambient"; }
    [[nodiscard]] Scenes::SceneDescriptor get_descriptor() const override;
    [[nodiscard]] Previews::SceneSpec get_preview_spec() const override
    {
        return Previews::SceneSpec::with_inputs({Previews::Inputs::Audio});
    }
};
}  // namespace Hobbies
