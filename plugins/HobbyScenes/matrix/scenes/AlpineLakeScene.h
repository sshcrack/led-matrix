#pragma once
// hike_alpine_lake - a hiker and their dog rest by a still mountain lake. Snowy
//                    peaks, dark firs and a cabin mirror in the water, a
//                    waterfall runs, fish leap and now and then the hiker gets
//                    up to skip a stone. Treble shimmers the reflection, beats
//                    bring fish, drops make the hiker throw.

#include <vector>

#include "HobbyScene.h"
#include "LandscapeKit.h"

namespace Hobbies {

class AlpineLakeScene final : public AudioHobbyScene {
    struct Ripple {
        float x, y, r, life;
    };
    std::vector<float> view_;    // sky, peaks and far shore
    std::vector<uint8_t> open_;  // 1 where the sky shows
    std::vector<float> bed_;     // colour of the water itself, with stones in the shallows
    Sprite bank_;                // the near shore
    EnvironmentKey key_{};
    std::vector<Ripple> ripples_;
    std::vector<Point> hops_;  // where the stone touches the water, first is the hand
    float stone_ = -1.0f;      // position along hops_, < 0 none
    float act_ = -1.0f;        // seconds into getting up and throwing, < 0 sitting
    float nextThrow_ = 9.0f, nextFish_ = 3.0f;
    float fish_ = -1.0f;
    Point fishAt_{};
    float fishWay_ = 1.0f;

    void paint_view();
    void paint_bank();
    void draw_water();
    void draw_ripples(float dt);
    void draw_dog(float x, float ground);
    void draw_hiker(float dt);

public:
    AlpineLakeScene();
    void initialize(int width, int height) override;
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    [[nodiscard]] std::string get_name() const override { return "hike_alpine_lake"; }
    [[nodiscard]] int remote_contract_version() const override { return 2; }
    [[nodiscard]] Scenes::SceneDescriptor get_descriptor() const override;
};

}  // namespace Hobbies
