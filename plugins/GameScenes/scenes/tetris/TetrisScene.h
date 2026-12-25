#pragma once

#include <vector>

#include "shared/matrix/Scene.h"
#include "shared/matrix/painter/Draw.h"
#include "shared/matrix/painter/Lettering.h"
#include "shared/matrix/plugin/main.h"
#include "utils/brain.hpp"
#include "utils/grid.hpp"
#include "utils/neuralNetwork.hpp"
#include "utils/piece.hpp"

namespace Scenes {
    class TetrisScene : public Scene {
    private:
        Grid grid;
        Brain brain;
        NeuralNetwork bestParams;
        bool fixed = false;
        bool rotated = false;
        std::string bestMove;
        int bestRotation = 0;
        int high_score = 0;
        bool high_score_dirty = false;
        // Owns the persisted high score (its host config); outlives the scene.
        const Plugins::BasicPlugin* owner;

        void update_high_score();
        void persist_high_score();

        // ---- picture, painted in 128x128 ----
        static constexpr int kSize = 128, kCell = 6, kBoardX = 34, kBoardY = 4;
        void start_game();
        void plan_move();
        void step_game(float dt);
        void draw_block(float x, float y, int kind, float light = 1.0f, float alpha = 1.0f);
        void draw_piece(const std::string& shape, float x, float y, int kind, float light = 1.0f, float alpha = 1.0f);
        void draw_board();
        void draw_panels();
        Painting::Canvas cv_, backdrop_;
        std::vector<uint8_t> rgb_;
        Painting::Numerals numerals_;
        float t_ = 0.0f;
        float over_ = 0.0f;   // seconds since the stack reached the top
        float bump_ = 0.0f;   // 1..0 after a piece has landed
        float cheer_ = 0.0f;  // 1..0 after cleared lines
        int lines_ = 0;

        PropertyPointer<int> fall_speed_ms = MAKE_PROPERTY("fall_speed_ms", int, 100);
        float fall_accumulator_ms = 0.0f;
        float move_accumulator = 0.0f;
        static constexpr float move_interval = 1.0f / 30.0f;

    public:
        explicit TetrisScene(const Plugins::BasicPlugin& owner);

        bool render(rgb_matrix::FrameCanvas *canvas) override;

        void initialize(int width, int height) override;

        void after_render_stop() override;

        // Everything runs on the frame clock.
        [[nodiscard]] bool supports_virtual_time() const override { return true; }
        void set_random_seed(uint32_t seed) override { piece_random().seed(seed); }

        [[nodiscard]] nlohmann::json snapshot_runtime_state() const override;
        void restore_runtime_state(const nlohmann::json &state) override;

        [[nodiscard]] std::string get_name() const override;
        [[nodiscard]] std::string get_category() const override { return "Games"; }

        void register_properties() override {
            add_property(fall_speed_ms);
        }

        tmillis_t get_default_duration() override {
            return 60000;
        }

        int get_default_weight() override {
            return 1;
        }
        using Scene::Scene;
    };

    class TetrisSceneWrapper : public Plugins::SceneWrapper {
        const Plugins::BasicPlugin& owner;

    public:
        explicit TetrisSceneWrapper(const Plugins::BasicPlugin& owner_plugin) : owner(owner_plugin) {}
        std::unique_ptr<Scenes::Scene> create() override;
    };
}
