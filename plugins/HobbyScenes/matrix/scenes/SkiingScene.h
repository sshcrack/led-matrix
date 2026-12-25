#pragma once
// activity_skiing - two skiers carve round the gates of a run high above a
//                   wooded valley while a chairlift climbs behind them. Their
//                   turns leave a track, spray flies off the edges and now and
//                   then the first one takes a kicker. Always winter; follows
//                   the time of day (lamps on the run at night) and the weather.

#include <vector>

#include "HobbyScene.h"
#include "LandscapeKit.h"

namespace Hobbies {

class SkiingScene final : public AudioHobbyScene {
    struct Flake {
        float x, y, vx, vy, life;
    };
    std::vector<Flake> spray_;
    float scroll_ = 0.0f, lift_ = 0.0f, crouch_ = 0.0f;
    float jumpT_ = -1.0f, jumpHigh_ = 0.0f;
    float kicker_ = 0.0f;  // where on the run the next kicker stands
    Point flight_{0, 0};   // from where to where on the run they last flew
    int trick_ = 0;

    // Painted once per look.
    std::vector<float> sky_;
    Sprite peaks_, valley_, run_;
    std::vector<Sprite> firs_, shadows_;
    Sprite near_;
    EnvironmentKey key_{};

    void paint_layers();
    [[nodiscard]] float crest(float x) const;
    [[nodiscard]] static float line(float wx);
    void draw_lift();
    void draw_run();
    void draw_gates(bool front);
    void draw_skier(float x, bool leader);
    void draw_spray(float dt);

public:
    SkiingScene();
    void initialize(int width, int height) override;
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    [[nodiscard]] std::string get_name() const override { return "activity_skiing"; }
    [[nodiscard]] int remote_contract_version() const override { return 2; }
    [[nodiscard]] Scenes::SceneDescriptor get_descriptor() const override;
};

}  // namespace Hobbies
