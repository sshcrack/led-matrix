#pragma once
// soccer_pitch - a floodlit night match seen from the main stand, like a
//                passer-by glancing at a screen: no scores, no clocks, no text.
//                Two small teams really play: they run into space, pass, press,
//                tackle and shoot, keepers dive, the net bulges and the far
//                stand jumps up. The camera follows the ball. With music passes
//                go on beats, a wave runs round the stand and drops bring shots.

#include <array>
#include <vector>

#include "HobbyScene.h"

namespace Hobbies {

class SoccerScene final : public AudioHobbyScene {
    struct Player {
        Point pos{}, vel{}, home{};  // on the grass: along the pitch, away from the far touchline
        int team = 0;                // 0 attacks right, 1 attacks left
        bool keeper = false;
        float face = 1.0f, stride = 0.0f, mood = 0.0f;
        float kick = -1.0f;  // seconds into a kick, < 0 none
        float dive = -1.0f;  // seconds into a dive, < 0 none
        float diveTo = 0.0f;
        float dazed = 0.0f;  // cannot win the ball yet (just lost or kicked it)
    };
    struct Flash {
        int x, y;
        float life;
    };
    enum class Phase { Play, Goal, Restart };
    std::array<Player, 12> players_{};
    std::vector<Flash> flashes_;
    std::array<Point, 6> trail_{};  // last ball positions on the panel

    // The match.
    Phase phase_ = Phase::Play;
    float phaseT_ = 0.0f;
    Point ball_{}, ballVel_{};
    float ballZ_ = 0.0f, ballVz_ = 0.0f, spin_ = 0.0f;
    int owner_ = -1, target_ = -1, lastTeam_ = 0, scorer_ = 0;
    bool shot_ = false, wantShot_ = false;
    float hold_ = 0.0f, holdMin_ = 1.0f, touch_ = 0.0f;
    Point heading_{1, 0};
    float camera_ = 0.0f;
    float cheer_ = 0.0f, wave_ = 0.0f, net_ = 0.0f;
    int netSide_ = 1;

    // Painted once per look: sky on the panel, stadium and grass along the pitch.
    std::vector<float> sky_, stadium_;
    std::vector<uint8_t> built_;  // 1 where the stadium hides the sky
    std::vector<float> lines_;    // how much white line covers a grass pixel
    EnvironmentKey key_{};

    void paint_lines();
    void paint_stadium();
    void kickoff(int team);
    void step(float dt);
    void move_players(float dt);
    void move_ball(float dt);
    void decide();
    void kick_ball(Point to, float speed, float rise);
    void shoot();
    void take(int player);
    void draw_crowd();
    void draw_goal(int side, bool front);
    void draw_player(const Player& p, int id);
    void draw_ball();
    [[nodiscard]] float pressure(const Player& p) const;

public:
    SoccerScene();
    void initialize(int width, int height) override;
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    [[nodiscard]] std::string get_name() const override { return "soccer_pitch"; }
    [[nodiscard]] int remote_contract_version() const override { return 2; }
    [[nodiscard]] Scenes::SceneDescriptor get_descriptor() const override;
};

}  // namespace Hobbies
