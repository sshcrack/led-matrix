#pragma once
// Ball sports, watched like a passer-by rather than a broadcast: no scores,
// no clocks, no text.
//
//   basketball_court - streetball at dusk; a player dribbles, rises for a jump
//                      shot and swishes it (or rattles the rim), then fetches
//                      the rebound. With music the dribble lands on the beat,
//                      floodlights pump with the bass and a drop sets the next
//                      shot on fire.

#include <array>
#include <vector>

#include "FigureDraw.h"
#include "HobbyScene.h"

namespace Hobbies {

class BasketballScene final : public AudioHobbyScene {
    enum class State { Dribble, Gather, Flight, Loose };
    State state_ = State::Dribble;
    std::vector<float> background_;
    float stateT_ = 0.0f;
    float px_ = 0.0f, pTarget_ = 0.0f, facing_ = 1.0f, walk_ = 0.0f;
    float dribble_ = 0.0f;      // bounce clock; integer part counts bounces
    int bouncesLeft_ = 5;
    float bx_ = 0, by_ = 0, bvx_ = 0, bvy_ = 0, spin_ = 0;
    float flightT_ = 0, flightDur_ = 1;
    float shotX0_ = 0, shotY0_ = 0, shotVx0_ = 0, shotVy0_ = 0;  // release state of the shot
    bool make_ = true;
    float swish_ = 0.0f, rattle_ = 0.0f;
    bool onFire_ = false;
    std::array<Point, 10> trail_{};
    int trailHead_ = 0;
    EnvironmentKey backgroundKey_{};
    void build_background();
    void release(float handX, float handY);

public:
    BasketballScene();
    void initialize(int width, int height) override;
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    [[nodiscard]] std::string get_name() const override { return "basketball_court"; }
    [[nodiscard]] int remote_contract_version() const override { return 2; }
    [[nodiscard]] Scenes::SceneDescriptor get_descriptor() const override;
};

}  // namespace Hobbies
