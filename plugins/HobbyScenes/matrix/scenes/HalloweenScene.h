#pragma once

#include "HobbyScene.h"

namespace Hobbies {

// Halloween night on a country lane: carved pumpkins flicker along the path
// to a hilltop house, bare trees frame a big moon, bats cross it, low fog
// drifts over the fields and now and then a ghost floats past.
class HalloweenLaneScene final : public HobbySceneBase {
    struct Bat {
        float phase;  // 0..1 along the current crossing
        float speed;  // crossings per second
        float lane;   // vertical offset of its path
        float flap;   // wing-beat phase offset
        int dir;      // +1 left to right, -1 right to left
    };
    struct Ghost {
        float age = 0.0f, life = 0.0f;  // seconds; life 0 = none
        float x0 = 0.0f, x1 = 0.0f, y = 0.0f;
        float size = 1.0f;
    };

    std::vector<float> backdrop_;  // sky, moon, hills, trees, lane, pumpkin bodies
    std::vector<uint8_t> sky_;     // 1 where open sky shows (clouds and music bars only there)
    std::vector<float> mistCols_;  // per column: sin/cos of the mist waves and patch gates
    struct Streak {
        float x, y, speed, len, closeness;  // not "near": a macro on Windows
    };
    std::vector<Streak> rain_;
    std::array<float, 12> backdropKey_{};
    std::array<Bat, 5> bats_{};
    float batPause_ = 0.0f;  // seconds until the next flight crosses
    Ghost ghost_;
    float ghostWait_ = 0.0f;

    void build_backdrop();
    void update_bats(float dt);
    void update_ghost(float dt);
    void draw_ghost();
    void draw_mist();
    void draw_pumpkin_light();
    void draw_bats();
    void draw_house_light();
    void draw_rain(float dt);
    void draw_wet_reflections();

public:
    HalloweenLaneScene();
    void initialize(int width, int height) override;
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    [[nodiscard]] std::string get_name() const override { return "halloween_lane"; }
    [[nodiscard]] std::string get_category() const override { return "Holidays"; }
    [[nodiscard]] Scenes::SceneDescriptor get_descriptor() const override;
};

}  // namespace Hobbies
