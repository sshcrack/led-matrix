#pragma once

#include "HobbyScene.h"

namespace Hobbies {

// A garden koi pond seen from above at a slant. Large koi drift over a floor
// netted with sunlight and under lily pads, a little waterfall runs between
// mossy stones and a maple leans in. The pond follows the real time of day,
// weather and season: blossom in spring, water lilies, irises and dragonflies
// in summer, red leaves in autumn, ice shelves and snow in winter, and a stone
// lantern that shines over the water at night.
class KoiPondScene final : public HobbySceneBase {
    struct Koi {
        std::array<Point, 9> spine;  // [0] head .. tail
        float heading, speed, turn, wander;
        float size;
        int pattern;
    };
    struct Ripple {
        float x, y, r, life, strength;
    };
    struct Floater {
        float x, y, vx, vy, angle, life;
        Rgb color;
        bool leaf;
    };
    struct Dragonfly {
        float x, y, tx, ty, wait, life;
    };
    // A pixel that lies over the water and the fish.
    struct Cover {
        int index;
        Rgb color;
        float alpha;
    };
    std::vector<float> backdrop_;  // garden, far bank and still water; rebuilt when the look changes
    std::vector<float> depth_;     // 0 outside the water, 0..1 towards the deep middle
    std::vector<uint8_t> depth_mask_;  // 1 on open water
    std::vector<Cover> cover_;         // lily pads, ice, near bank and maple
    EnvironmentKey backdropKey_{};
    std::vector<Koi> koi_;
    std::vector<Ripple> ripples_;
    std::vector<Floater> floaters_;
    Dragonfly fly_{};
    float floatClock_ = 0.0f, splashClock_ = 0.0f;
    bool seeded_ = false;

    [[nodiscard]] float frozen() const;                  // 0..1 how hard the frost bites
    [[nodiscard]] float inside(float x, float y) const;  // >0 inside the pond, distance-like
    void build_backdrop();
    void update_koi(float dt);
    void draw_water(float dt);
    void draw_koi();
    void draw_waterfall();
    void draw_floaters(float dt);
    void draw_dragonfly(float dt);

public:
    KoiPondScene();
    void initialize(int width, int height) override;
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    [[nodiscard]] std::string get_name() const override { return "koi_pond"; }
    [[nodiscard]] std::string get_category() const override { return "Ambient"; }
    [[nodiscard]] Scenes::SceneDescriptor get_descriptor() const override;
    [[nodiscard]] int remote_contract_version() const override { return 2; }
};

}  // namespace Hobbies
