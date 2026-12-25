#include "TetrisScene.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <string>

#include "shared/matrix/config/MainConfig.h"
#include "shared/matrix/execution_mode.h"
#include "shared/matrix/painter/Painter.h"
#include "shared/matrix/utils/rgb_blit.h"
#include "spdlog/spdlog.h"
#include "utils/grid.hpp"
#include "utils/neuralNetwork.hpp"
#include "utils/piece.hpp"

namespace {
constexpr const char *game_scenes_config_key = "GameScenes";
std::atomic<int> process_high_score{0};

int load_persisted_high_score(const Config::MainConfig* config)
{
    if (SceneExecution::mode() != SceneExecution::Mode::Matrix || config == nullptr) return 0;
    try {
        const auto plugin_configs = config->get_plugin_configs();
        const auto it = plugin_configs.find(game_scenes_config_key);
        if (it == plugin_configs.end()) return 0;
        const auto state = nlohmann::json::parse(it->second);
        return std::max(0, state.value("tetris_high_score", 0));
    } catch (const std::exception &e) {
        spdlog::warn("Ignoring invalid GameScenes persistent state: {}", e.what());
        return 0;
    }
}

void publish_high_score(int score) {
    int current = process_high_score.load(std::memory_order_relaxed);
    while (score > current &&
           !process_high_score.compare_exchange_weak(current, score,
                                                     std::memory_order_relaxed,
                                                     std::memory_order_relaxed)) {
    }
}

using namespace Painting;

// The game's classic block colours, by piece; the last one is for the curtain.
constexpr std::array<Rgb, 8> kPieces{{{1.0f, 1.0f, 0.0f},
                                      {1.0f, 0.65f, 0.0f},
                                      {0.58f, 0.0f, 0.83f},
                                      {1.0f, 0.0f, 0.0f},
                                      {0.0f, 1.0f, 0.0f},
                                      {1.0f, 0.75f, 0.80f},
                                      {0.0f, 0.0f, 0.55f},
                                      {1.0f, 1.0f, 1.0f}}};

// Capitals 5x7 for the panel captions.
const char* const* letter(char c)
{
    static constexpr const char *S[] = {".####", "#....", "#....", ".###.", "....#", "....#", "####."},
                                *C[] = {".####", "#....", "#....", "#....", "#....", "#....", ".####"},
                                *O[] = {".###.", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."},
                                *R[] = {"####.", "#...#", "#...#", "####.", "#.#..", "#..#.", "#...#"},
                                *E[] = {"#####", "#....", "#....", "####.", "#....", "#....", "#####"},
                                *B[] = {"####.", "#...#", "#...#", "####.", "#...#", "#...#", "####."},
                                *T[] = {"#####", "..#..", "..#..", "..#..", "..#..", "..#..", "..#.."},
                                *N[] = {"#...#", "##..#", "##..#", "#.#.#", "#..##", "#..##", "#...#"},
                                *X[] = {"#...#", "#...#", ".#.#.", "..#..", ".#.#.", "#...#", "#...#"},
                                *W[] = {"#...#", "#...#", "#...#", "#.#.#", "#.#.#", "##.##", "#...#"};
    switch (c) {
        case 'S':
            return S;
        case 'C':
            return C;
        case 'O':
            return O;
        case 'R':
            return R;
        case 'E':
            return E;
        case 'B':
            return B;
        case 'T':
            return T;
        case 'N':
            return N;
        case 'X':
            return X;
        default:
            return W;
    }
}

void caption(Canvas& cv, int centre, int y, const std::string& text)
{
    // Five letters only fit a plaque without their middle column.
    const bool narrow = text.size() > 4;
    const int advance = narrow ? 5 : 6, x0 = centre - (static_cast<int>(text.size()) * advance - 1) / 2;
    for (const int shadow : {1, 0})
        for (size_t n = 0; n < text.size(); ++n)
            for (int j = 0; j < 7; ++j)
                for (int i = 0; i < advance - 1; ++i)
                    if (letter(text[n])[j][narrow && i > 1 ? i + 1 : i] == '#')
                        cv.blend(x0 + static_cast<int>(n) * advance + i + shadow, y + j + shadow,
                                 shadow ? Rgb{0.04f, 0.02f, 0.08f} : mix({1.0f, 0.92f, 0.72f}, {0.95f, 0.70f, 0.42f}, j / 6.0f),
                                 shadow ? 0.8f : 1.0f);
}

// A thin grey line around the board; everything else stays black.
void draw_outline(Canvas& cv, int x0, int y0, int x1, int y1)
{
    constexpr Rgb grey{0.20f, 0.20f, 0.20f};
    for (int x = x0; x <= x1; ++x) {
        cv.set(x, y0, grey);
        cv.set(x, y1, grey);
    }
    for (int y = y0; y <= y1; ++y) {
        cv.set(x0, y, grey);
        cv.set(x1, y, grey);
    }
}
}  // namespace

namespace Scenes {
TetrisScene::TetrisScene(const Plugins::BasicPlugin& owner_plugin) : Scene(), owner(&owner_plugin)
{
    bestParams = NeuralNetwork(BEST_PARAMS);
    brain = Brain(bestParams);
    high_score = std::max(load_persisted_high_score(owner->host_config()), process_high_score.load(std::memory_order_relaxed));
    publish_high_score(high_score);
}

    void TetrisScene::initialize(int width, int height) {
        Scene::initialize(width, height);
        set_target_fps(30);
        cv_.resize(kSize, kSize);
        backdrop_.resize(kSize, kSize);
        std::fill(backdrop_.px.begin(), backdrop_.px.end(), 0.0f);
        draw_outline(backdrop_, kBoardX - 1, kBoardY - 1, kBoardX + 10 * kCell, kBoardY + 20 * kCell);
        caption(backdrop_, 15, 9, "NEXT");
        caption(backdrop_, 15, 47, "ROWS");
        caption(backdrop_, 112, 9, "SCORE");
        caption(backdrop_, 112, 47, "BEST");
        start_game();
    }

    void TetrisScene::plan_move()
    {
        bestMove = brain.getBestMove(grid);
        bestRotation = static_cast<int>(bestMove.back()) - '0';
        bestMove.pop_back();
        rotated = false;
    }

    void TetrisScene::start_game()
    {
        grid = Grid();
        fixed = false;
        fall_accumulator_ms = move_accumulator = 0.0f;
        over_ = cheer_ = 0.0f;
        lines_ = 0;
        plan_move();
    }

    void TetrisScene::update_high_score() {
        const int previous = high_score;
        high_score = std::max(high_score, grid.score);
        if (!SceneExecution::is_preview()) {
            publish_high_score(high_score);
            high_score = std::max(high_score, process_high_score.load(std::memory_order_relaxed));
        }
        if (SceneExecution::mode() == SceneExecution::Mode::Matrix && high_score > previous)
            high_score_dirty = true;
    }

    void TetrisScene::persist_high_score() {
        auto* config = owner->host_config();
        if (!high_score_dirty || SceneExecution::mode() != SceneExecution::Mode::Matrix || config == nullptr)
            return;

        try {
            auto plugin_configs = config->get_plugin_configs();
            nlohmann::json state = nlohmann::json::object();
            if (const auto it = plugin_configs.find(game_scenes_config_key); it != plugin_configs.end()) {
                try { state = nlohmann::json::parse(it->second); } catch (...) {}
                if (!state.is_object()) state = nlohmann::json::object();
            }
            state["tetris_high_score"] = high_score;
            config->set_plugin_config(game_scenes_config_key, state.dump());
            high_score_dirty = false;
        } catch (const std::exception &e) {
            spdlog::warn("Could not persist Tetris high score: {}", e.what());
        }
    }

    void TetrisScene::step_game(float dt)
    {
        if (grid.gameOver) {
            // Curtain down, a short breath, then the next game.
            if (over_ == 0.0f)
                persist_high_score();
            over_ += dt;
            if (over_ > 3.2f)
                start_game();
            return;
        }
        if (grid.isAnimating) {
            grid.updateAnimation(dt);
            if (!grid.isAnimating) {
                lines_ = static_cast<int>(grid.clearedLines);
                cheer_ = 1.0f;
            }
            return;
        }
        if (fixed) {
            grid.piece.newShape();
            grid.piece.newNext();
            grid.update();
            fixed = false;
            fall_accumulator_ms = move_accumulator = 0.0f;
            if (grid.gameOver)
                return;
            plan_move();
        }
        if (!rotated) {
            for (int i = 0; i < bestRotation; i++) grid.rotatePiece();
            rotated = true;
        }

        move_accumulator += dt;
        if (!bestMove.empty() && move_accumulator >= move_interval) {
            move_accumulator = std::fmod(move_accumulator, move_interval);
            grid.movePiece(bestMove[0] == 'r' ? 1 : -1, 0);
            bestMove.pop_back();
        }

        fall_accumulator_ms += dt * 1000.0f;
        const float fall_step_ms = static_cast<float>(std::max(1, fall_speed_ms->get()));
        for (int steps = 0; fall_accumulator_ms >= fall_step_ms && steps < 4; ++steps) {
            grid.gravity(1);
            fall_accumulator_ms -= fall_step_ms;
            if (grid.piece.fixed) {
                fixed = true;
                grid.clearLine();
                break;
            }
        }
        fall_accumulator_ms = std::min(fall_accumulator_ms, fall_step_ms);
    }

    // One flat block; `light` above 1 whitens it.
    void TetrisScene::draw_block(float x, float y, int kind, float light, float alpha)
    {
        const int px = static_cast<int>(std::lround(x)), py = static_cast<int>(std::lround(y));
        const Rgb base = kPieces[static_cast<size_t>(std::clamp(kind, 0, 7))];
        const Rgb c = light > 1.0f ? mix(base, {1.0f, 1.0f, 1.0f}, light - 1.0f) : scale(base, light);
        for (int j = 0; j < kCell; ++j)
            for (int i = 0; i < kCell; ++i)
                if (py + j >= kBoardY)
                    cv_.blend(px + i, py + j, c, alpha);
    }

    void TetrisScene::draw_piece(const std::string& shape, float x, float y, int kind, float light, float alpha)
    {
        for (int index = 0; index < 16; ++index)
            if (shape[static_cast<size_t>(index)] == 'o')
                draw_block(x + static_cast<float>(index % 4 * kCell), y + static_cast<float>(index / 4 * kCell), kind, light, alpha);
    }

    void TetrisScene::draw_board()
    {
        for (int row = 4; row < 24; ++row)
            for (int col = 0; col < 10; ++col) {
                const int cell = grid.matrix[row][col];
                if (cell < 2)
                    continue;
                const float x = static_cast<float>(kBoardX + col * kCell), y = static_cast<float>(kBoardY + (row - 4) * kCell);
                const bool clearing = grid.isAnimating && std::ranges::find(grid.animatingLines, row) != grid.animatingLines.end();
                if (clearing) {
                    // A flash, then the line dissolves from the middle outwards.
                    const float away = std::fabs(col - 4.5f) / 4.5f, at = grid.clearProgress();
                    const float gone = std::clamp((at - 0.30f - 0.45f * away) / 0.25f, 0.0f, 1.0f);
                    draw_block(x, y, cell - 2, 1.0f + std::min(1.0f, at * 5.0f), 1.0f - gone);
                    continue;
                }
                draw_block(x, y, cell - 2);
            }
        if (grid.piece.fixed || grid.gameOver)
            return;

        draw_piece(grid.piece.shape, static_cast<float>(kBoardX + grid.piece.position[1] * kCell),
                   static_cast<float>(kBoardY + (grid.piece.position[0] - 4) * kCell), grid.piece.n);
    }

    void TetrisScene::draw_panels()
    {
        const auto& next = grid.piece.shapeList[grid.piece.next][0];
        int min_x = 4, max_x = 0, min_y = 4, max_y = 0;
        for (int index = 0; index < 16; ++index)
            if (next[index] == 'o') {
                min_x = std::min(min_x, index % 4);
                max_x = std::max(max_x, index % 4);
                min_y = std::min(min_y, index / 4);
                max_y = std::max(max_y, index / 4);
            }
        draw_piece(next, 15.5f - (min_x + max_x + 1) * kCell * 0.5f, 27.5f - (min_y + max_y + 1) * kCell * 0.5f, grid.piece.next);

        const auto number = [&](int value, int centre, int y, Rgb bottom, float flash) {
            // Two digits of nine pixels fit a plaque; larger numbers use small ones.
            LetterStyle style;
            style.top = mix({1.0f, 0.99f, 0.94f}, {1.0f, 1.0f, 1.0f}, flash);
            style.bottom = mix(bottom, {1.0f, 1.0f, 1.0f}, flash);
            const std::string text = std::to_string(value);
            const int width = numerals_.width(text, 1);
            if (width <= 25) {
                numerals_.draw(cv_, centre - width / 2, y, text, 1, style);
                return;
            }
            static constexpr std::array<std::array<uint8_t, 7>, 10> small{{{6, 9, 9, 9, 9, 9, 6},
                                                                           {2, 6, 2, 2, 2, 2, 7},
                                                                           {6, 9, 1, 2, 4, 8, 15},
                                                                           {14, 1, 1, 6, 1, 1, 14},
                                                                           {1, 3, 5, 9, 15, 1, 1},
                                                                           {15, 8, 14, 1, 1, 9, 6},
                                                                           {6, 8, 8, 14, 9, 9, 6},
                                                                           {15, 1, 1, 2, 2, 4, 4},
                                                                           {6, 9, 9, 6, 9, 9, 6},
                                                                           {6, 9, 9, 7, 1, 1, 6}}};
            int x = centre - (static_cast<int>(text.size()) * 5 - 1) / 2;
            for (const char c : text) {
                for (int j = 0; j < 7; ++j)
                    for (int i = 0; i < 4; ++i)
                        if ((small[static_cast<size_t>(c - '0')][static_cast<size_t>(j)] >> (3 - i) & 1) != 0)
                            cv_.set(x + i, y + 4 + j, mix(style.top, style.bottom, j / 6.0f));
                x += 5;
            }
        };
        number(lines_, 15, 57, {0.52f, 0.84f, 1.0f}, cheer_);
        number(grid.score, 112, 20, {1.0f, 0.78f, 0.42f}, cheer_);
        number(high_score, 112, 58, {1.0f, 0.66f, 0.28f}, grid.score >= high_score ? cheer_ : 0.0f);
    }

    bool TetrisScene::render(rgb_matrix::FrameCanvas* canvas)
    {
        const float dt = std::clamp(static_cast<float>(frame_context().delta_seconds), 0.0f, 0.25f);
        cheer_ = std::max(0.0f, cheer_ - dt * 1.4f);
        step_game(dt);
        update_high_score();

        cv_.px = backdrop_.px;
        draw_board();
        draw_panels();
        if (over_ > 0.0f) {
            // Grey rows rise over the lost game.
            const int covered = static_cast<int>(std::clamp((over_ - 0.4f) / 1.4f, 0.0f, 1.0f) * 20.0f);
            for (int row = 20 - covered; row < 20; ++row)
                for (int col = 0; col < 10; ++col)
                    draw_block(static_cast<float>(kBoardX + col * kCell), static_cast<float>(kBoardY + row * kCell), 7,
                               0.34f);
        }

        RgbBlit::present(canvas, matrix_width, matrix_height, rgb_, [this](int x, int y, uint8_t* out) {
            const float* p = cv_.at(x * kSize / matrix_width, y * kSize / matrix_height);
            for (int i = 0; i < 3; ++i) out[i] = RgbBlit::from_unit(p[i]);
        });
        wait_until_next_frame();
        return true;
    }

    nlohmann::json TetrisScene::snapshot_runtime_state() const {
        return {{"high_score", high_score}};
    }

    void TetrisScene::restore_runtime_state(const nlohmann::json &state) {
        const int restored = std::max(0, state.value("high_score", 0));
        high_score = std::max({high_score, restored, grid.score});
        if (!SceneExecution::is_preview()) {
            publish_high_score(high_score);
            high_score = std::max(high_score, process_high_score.load(std::memory_order_relaxed));
        }
    }

    std::string TetrisScene::get_name() const {
        return "tetris";
    }

    void TetrisScene::after_render_stop() {
        persist_high_score();

        if (grid.gameOver)
            start_game();
    }

    std::unique_ptr<Scenes::Scene> TetrisSceneWrapper::create() {
        return std::make_unique<TetrisScene>(owner);
    }
}
