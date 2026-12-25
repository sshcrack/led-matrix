#pragma once
// An outdoor activity that follows the real time of day, weather and season:
//
//   activity_cycling - a cyclist rides a coast road past the sea, dunes and a
//                      far lighthouse. Lights come on after dark, a rain
//                      jacket in the rain, flowers or snow on the verge.

#include <vector>

#include "FigureDraw.h"
#include "HobbyScene.h"

namespace Hobbies {

class CyclingScene final : public AudioHobbyScene {
    struct Gull {
        float x, y, phase, speed;
    };
    std::vector<Gull> gulls_;
    float scroll_ = 0.0f, wheel_ = 0.0f, crank_ = 0.0f, nextGulls_ = 4.0f;

public:
    CyclingScene();
    void initialize(int width, int height) override;
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    [[nodiscard]] std::string get_name() const override { return "activity_cycling"; }
    [[nodiscard]] int remote_contract_version() const override { return 2; }
    [[nodiscard]] Scenes::SceneDescriptor get_descriptor() const override;
};

}  // namespace Hobbies
