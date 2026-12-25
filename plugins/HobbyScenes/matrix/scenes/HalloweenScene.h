#pragma once

#include "HobbyScene.h"

namespace Hobbies {

// Halloween night on a country lane: carved pumpkins light the cobbles up to a
// crooked house whose tower leans into a harvest moon. Bats and now and then a
// witch cross the moon, a black cat watches from the gate pillar, mist drifts
// over the graves and a ghost floats past.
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
    struct Carving {
        uint16_t index;
        uint8_t pumpkin;
        float level;
    };
    std::vector<Carving> carving_;  // pixels cut out of the pumpkins
    std::vector<float> glow_;       // candle light per pixel for three flicker groups
    EnvironmentKey backdropKey_{};
    std::array<Bat, 5> bats_{};
    float batPause_ = 0.0f;  // seconds until the next flight crosses
    Ghost ghost_;
    float ghostWait_ = 0.0f;
    float witch_ = -1.0f, witchWait_ = 0.0f;  // progress of her flight (< 0 = away)

    void build_backdrop();
    void update_bats(float dt);
    void update_ghost(float dt);
    void draw_ghost();
    void draw_mist();
    void draw_pumpkin_light();
    void draw_bats();
    void draw_witch(float dt);
    void draw_cat();
    void draw_smoke();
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
    [[nodiscard]] int remote_contract_version() const override { return 2; }
};

}  // namespace Hobbies
