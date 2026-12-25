#include "TetrisScene.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <string>

#include "shared/matrix/config/MainConfig.h"
#include "shared/matrix/environment/look.h"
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

// Rich colours that stay apart on LEDs: O, I, Z, S, L, J, T, cleared.
constexpr std::array<Rgb, 8> kPieces{{{0.98f, 0.80f, 0.20f},
                                      {0.24f, 0.82f, 0.90f},
                                      {0.92f, 0.24f, 0.22f},
                                      {0.38f, 0.80f, 0.30f},
                                      {0.96f, 0.52f, 0.14f},
                                      {0.26f, 0.44f, 0.96f},
                                      {0.74f, 0.34f, 0.88f},
                                      {1.0f, 0.96f, 0.86f}}};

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

// ---------------------------------------------------------------- backdrop
struct Dome {
    float x, y, r;  // centre and radius of the bulb
    Rgb a, b;       // the two colours of its pattern
    int pattern;    // 0 swirl, 1 chevrons, 2 scales
};

// An onion dome with its drum and gilded cross.
void paint_dome(Painter& p, const Dome& d, int foot)
{
    const int half = static_cast<int>(d.r * 0.62f), drum = static_cast<int>(d.y + d.r * 0.8f);
    p.wall(static_cast<int>(d.x) - half, drum, static_cast<int>(d.x) + half, foot, {0.70f, 0.30f, 0.24f}, Texture::Brick,
           static_cast<uint32_t>(d.x));
    for (int band = drum; band < foot; band += 13) {
        p.box(static_cast<int>(d.x) - half, band, static_cast<int>(d.x) + half, band + 1, {0.92f, 0.86f, 0.74f});
        for (int x = static_cast<int>(d.x) - half + 1; x + 1 < static_cast<int>(d.x) + half; x += 4)
            p.window(x + 1, band + 5, 2, 4, {0.88f, 0.80f, 0.66f}, {1.0f, 0.74f, 0.36f},
                     hash01(static_cast<uint32_t>(x * 7 + band)) > 0.3f ? 1.0f : 0.2f, false);
    }
    const int top = static_cast<int>(d.y - d.r * 1.75f);
    for (int y = top; y <= drum; ++y) {
        const float v = (y + 0.5f - d.y) / d.r;  // -1.75 tip .. 0.8 drum
        // Round below, drawn out into a tip above.
        const float width =
            v > -0.55f ? std::sqrt(std::max(0.0f, 1.0f - v * v * 0.95f)) : 0.845f * std::pow(std::max(0.0f, (v + 1.75f) / 1.2f), 1.7f);
        const float reach = std::max(0.5f, width * d.r);
        for (int x = static_cast<int>(std::floor(d.x - reach)); x < static_cast<int>(std::ceil(d.x + reach)); ++x) {
            const float u = std::clamp((x + 0.5f - d.x) / reach, -1.0f, 1.0f), around = std::asin(u);
            bool second = false;
            if (d.pattern == 0)
                second = fract(around * 0.95f + v * 0.85f) < 0.5f;
            else if (d.pattern == 1)
                second = fract(v * 1.7f + std::fabs(fract(around * 1.1f) - 0.5f) * 1.3f) < 0.5f;
            else
                second = fract(around * 1.6f + (static_cast<int>(std::floor(v * 4.0f)) % 2 ? 0.5f : 0.0f)) < 0.45f;
            const float round =
                0.62f + 0.55f * std::sqrt(std::max(0.0f, 1.0f - (u + 0.35f) * (u + 0.35f) * 0.6f)) - 0.25f * std::max(0.0f, u);
            p.dot(x, y, scale(second ? d.b : d.a, round * (0.92f + 0.14f * grain(x, y, 3))));
        }
    }
    const int cx = static_cast<int>(d.x);
    for (int y = top - 5; y < top; ++y) p.lamp(cx, y, {1.0f, 0.84f, 0.42f}, 1.0f);
    p.lamp(cx - 1, top - 4, {1.0f, 0.84f, 0.42f}, 1.0f);
    p.lamp(cx + 1, top - 4, {1.0f, 0.84f, 0.42f}, 1.0f);
}

// Onion domes at nightfall, the picture that has always belonged to the game.
void paint_backdrop(Canvas& cv)
{
    Environment::Conditions c;
    c.forced_time = Environment::TimeOfDay::Dusk;
    c.forced_season = Environment::Season::Autumn;
    const auto look = Environment::target_look(c, {}, {}, Environment::TimeChoice::AUTO, Environment::WeatherChoice::AUTO,
                                               Environment::SeasonChoice::AUTO);
    for (int y = 0; y < cv.h; ++y) {
        const float v = y / 127.0f;
        const Rgb sky = v < 0.5f ? mix({0.07f, 0.08f, 0.26f}, {0.34f, 0.17f, 0.40f}, v * 2.0f)
                                 : mix({0.34f, 0.17f, 0.40f}, {0.95f, 0.48f, 0.30f}, v * 2.0f - 1.0f);
        for (int x = 0; x < cv.w; ++x) {
            const float cloud = smoothstep(0.52f, 0.80f, soft_noise(x * 0.045f + y * 0.05f, y * 0.13f, 9)) * (0.25f + 0.75f * v);
            cv.set(x, y, mix(scale(sky, 0.92f + 0.16f * soft_noise(x * 0.09f, y * 0.24f, 4)), {0.92f, 0.46f, 0.42f}, 0.45f * cloud));
        }
    }
    for (uint32_t i = 0; i < 46; ++i)
        cv.blend(static_cast<int>(hash01(i * 3U) * 128), static_cast<int>(hash01(i * 5U + 1U) * 50), {0.9f, 0.9f, 1.0f},
                 0.25f + 0.6f * hash01(i * 7U));
    Painter p(cv, look);
    p.side = -1.0f;
    p.depth = 0.05f;
    p.fill = {0.18f, 0.12f, 0.16f};
    static constexpr Rgb gold{0.96f, 0.74f, 0.26f}, red{0.80f, 0.22f, 0.20f}, green{0.18f, 0.56f, 0.40f}, blue{0.20f, 0.42f, 0.78f},
        cream{0.96f, 0.90f, 0.78f};
    // Back row first; the middle ones shimmer through the board.
    for (const Dome& d : {Dome{24, 84, 8, green, gold, 1}, Dome{103, 82, 8, red, cream, 0},
                          Dome{64, 58, 11, gold, {0.86f, 0.56f, 0.18f}, 2}, Dome{46, 88, 8, blue, cream, 0},
                          Dome{83, 90, 8, green, cream, 1}, Dome{9, 96, 9, blue, cream, 0}, Dome{118, 95, 9, green, gold, 0}})
        paint_dome(p, d, 121);
    p.meadow([](float x) { return 120.0f + std::sin(x * 0.09f); }, {0.30f, 0.40f, 0.22f}, {0.20f, 0.32f, 0.16f}, 4);

    // The board: a dark glass pane in a carved wooden frame.
    constexpr int x0 = 34, y0 = 4, x1 = 93, y1 = 123;
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) {
            const bool joint = (x - x0) % 6 == 5 || (y - y0) % 6 == 5;
            cv.blend(x, y, joint ? Rgb{0.075f, 0.070f, 0.150f} : Rgb{0.030f, 0.030f, 0.085f}, joint ? 0.66f : 0.76f);
        }
    for (int i = 1; i <= 3; ++i) {
        const Rgb wood = i == 1 ? Rgb{0.24f, 0.13f, 0.09f} : i == 2 ? Rgb{0.66f, 0.42f, 0.22f} : Rgb{0.40f, 0.23f, 0.13f};
        const auto put = [&](int x, int y) { cv.set(x, y, scale(wood, 0.80f + 0.40f * soft_noise(x * 0.5f, y * 0.5f, 6))); };
        for (int x = x0 - i; x <= x1 + i; ++x) {
            put(x, y0 - i);
            put(x, y1 + i);
        }
        for (int y = y0 - i; y <= y1 + i; ++y) {
            put(x0 - i, y);
            put(x1 + i, y);
        }
    }
}

void plaque(Canvas& cv, int x0, int y0, int x1, int y1)
{
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) {
            if ((x == x0 || x == x1) && (y == y0 || y == y1))
                continue;
            const bool edge = x == x0 || x == x1 || y == y0 || y == y1;
            if (edge)
                cv.set(x, y, scale({0.62f, 0.40f, 0.22f}, (y == y0 || x == x0 ? 1.15f : 0.62f) * (0.85f + 0.3f * grain(x, y, 2))));
            else
                cv.blend(x, y, {0.060f, 0.045f, 0.115f}, 0.86f);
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
        paint_backdrop(backdrop_);
        plaque(backdrop_, 1, 6, 29, 38);     // next piece
        plaque(backdrop_, 1, 44, 29, 73);    // lines
        plaque(backdrop_, 98, 6, 126, 38);   // score
        plaque(backdrop_, 98, 44, 126, 76);  // best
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

    // A new game opens on a few broken rows with pieces on top: the board never
    // starts empty, and there is something to dig out.
    void TetrisScene::start_game()
    {
        grid = Grid();
        auto& rng = piece_random();
        int gap = static_cast<int>(rng() % 10U);
        for (int row = 23; row > 16; --row) {
            gap = std::clamp(gap + static_cast<int>(rng() % 5U) - 2, 0, 9);
            const int second = row < 20 ? static_cast<int>(rng() % 10U) : gap;
            int kind = static_cast<int>(rng() % 7U);
            for (int col = 0; col < 10; ++col) {
                if (rng() % 5U < 2U)
                    kind = static_cast<int>(rng() % 7U);
                grid.matrix[row][col] = col == gap || col == second ? 0 : kind + 2;
            }
        }
        for (int i = 0; i < 6 && !grid.gameOver; ++i) {
            const std::string move = brain.getBestMove(grid, false);
            for (int turn = move.back() - '0'; turn > 0; --turn) grid.rotatePiece();
            for (size_t step = 0; step + 1 < move.size(); ++step) grid.movePiece(move[step] == 'r' ? 1 : -1, 0);
            grid.gravity(3);
            grid.clearLine();
            grid.updateAnimation(1.0f);
            grid.piece.newShape();
            grid.piece.newNext();
        }
        grid.score = 0;
        grid.clearedLines = 0.0f;
        fixed = false;
        fall_accumulator_ms = move_accumulator = 0.0f;
        over_ = bump_ = cheer_ = 0.0f;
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
                bump_ = 1.0f;
                fixed = true;
                grid.clearLine();
                break;
            }
        }
        fall_accumulator_ms = std::min(fall_accumulator_ms, fall_step_ms);
    }

    // One bevelled stone block with grain and a glint; `light` above 1 whitens it.
    void TetrisScene::draw_block(float x, float y, int kind, float light, float alpha)
    {
        const int px = static_cast<int>(std::lround(x)), py = static_cast<int>(std::lround(y));
        const Rgb base = kPieces[static_cast<size_t>(std::clamp(kind, 0, 7))];
        for (int j = 0; j < kCell; ++j)
            for (int i = 0; i < kCell; ++i) {
                if (py + j < kBoardY)
                    continue;
                float f = 0.86f + 0.10f * grain(i, j, static_cast<uint32_t>(kind));
                if (j == 0 || i == 0)
                    f = 1.28f;
                if (j == kCell - 1 || i == kCell - 1)
                    f = 0.46f;
                if (i + j == 0)
                    f = 1.45f;
                Rgb c = scale(base, f);
                if (j == 0 || i == 0 || (i == 1 && j == 1))
                    c = mix(c, {1.0f, 1.0f, 1.0f}, i == 1 && j == 1 ? 0.62f : 0.22f);
                c = light > 1.0f ? mix(c, {1.0f, 0.97f, 0.88f}, light - 1.0f) : scale(c, light);
                cv_.blend(px + i, py + j, {std::min(1.0f, c.r), std::min(1.0f, c.g), std::min(1.0f, c.b)}, alpha);
            }
    }

    void TetrisScene::draw_piece(const std::string& shape, float x, float y, int kind, float light, float alpha)
    {
        for (int index = 0; index < 16; ++index)
            if (shape[static_cast<size_t>(index)] == 'o')
                draw_block(x + static_cast<float>(index % 4 * kCell), y + static_cast<float>(index / 4 * kCell), kind, light, alpha);
    }

    void TetrisScene::draw_board()
    {
        const auto settled = [&](int row, int col) { return row < 24 && col >= 0 && col < 10 && (row < 0 || grid.matrix[row][col] < 2); };
        const auto fits = [&](int row) {
            for (int index = 0; index < 16; ++index)
                if (grid.piece.shape[index] == 'o' && !settled(row + index / 4, grid.piece.position[1] + index % 4))
                    return false;
            return true;
        };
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

        const int left = kBoardX + grid.piece.position[1] * kCell;
        int landing = grid.piece.position[0];
        while (fits(landing + 1)) ++landing;
        for (int index = 0; index < 16; ++index) {  // where it will land
            if (grid.piece.shape[index] != 'o')
                continue;
            const int x = left + index % 4 * kCell, y = kBoardY + (landing - 4 + index / 4) * kCell;
            for (int j = 0; j < kCell; ++j)
                for (int i = 0; i < kCell; ++i)
                    if (y + j >= kBoardY)
                        cv_.blend(x + i, y + j, kPieces[static_cast<size_t>(grid.piece.n)],
                                  i == 0 || j == 0 || i == kCell - 1 || j == kCell - 1 ? 0.42f : 0.12f);
        }
        // Glides between two rows instead of jumping six pixels.
        const float glide =
            landing > grid.piece.position[0] ? fall_accumulator_ms / static_cast<float>(std::max(1, fall_speed_ms->get())) : 0.0f;
        draw_piece(grid.piece.shape, static_cast<float>(left),
                   kBoardY + (grid.piece.position[0] - 4 + std::clamp(glide, 0.0f, 1.0f)) * kCell, grid.piece.n);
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
        t_ += dt;
        bump_ = std::max(0.0f, bump_ - dt * 6.0f);
        cheer_ = std::max(0.0f, cheer_ - dt * 1.4f);
        step_game(dt);
        update_high_score();

        cv_.px = backdrop_.px;
        draw_board();
        draw_panels();
        if (cheer_ > 0.0f)  // the frame lights up with a cleared line
            for (int y = kBoardY - 3; y <= kBoardY + 122; ++y)
                for (const int x : {kBoardX - 3, kBoardX - 2, kBoardX - 1, kBoardX + 60, kBoardX + 61, kBoardX + 62})
                    cv_.add(x, y, {1.0f, 0.72f, 0.32f}, 0.55f * cheer_);
        if (over_ > 0.0f) {
            // Rows of grey stone rise over the lost game.
            const int covered = static_cast<int>(std::clamp((over_ - 0.4f) / 1.4f, 0.0f, 1.0f) * 20.0f);
            for (int row = 20 - covered; row < 20; ++row)
                for (int col = 0; col < 10; ++col)
                    draw_block(static_cast<float>(kBoardX + col * kCell), static_cast<float>(kBoardY + row * kCell), 7,
                               0.34f + 0.10f * grain(col, row, 5));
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
