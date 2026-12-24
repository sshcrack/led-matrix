#include "GameOfLifeScene.h"

#include <algorithm>
#include <cmath>
#include <cstring>

using namespace Scenes;

namespace {
using Color = std::array<float, 3>;

struct Stop {
    float at;
    Color color;
};

template <size_t N, size_t M>
void fill_lut(std::array<Color, N>& lut, const std::array<Stop, M>& stops)
{
    size_t s = 0;
    for (size_t i = 0; i < N; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(N - 1);
        while (s + 2 < M && t > stops[s + 1].at) ++s;
        const auto &a = stops[s], &b = stops[s + 1];
        const float k = std::clamp((t - a.at) / (b.at - a.at), 0.0f, 1.0f);
        for (size_t c = 0; c < 3; ++c) lut[i][c] = a.color[c] + (b.color[c] - a.color[c]) * k;
    }
}

float smooth(float lo, float hi, float v)
{
    const float t = std::clamp((v - lo) / (hi - lo), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

uint8_t to_byte(float v)
{
    return static_cast<uint8_t>(std::clamp(v, 0.0f, 255.0f));
}

void write(uint8_t* p, float r, float g, float b)
{
    p[0] = to_byte(r);
    p[1] = to_byte(g);
    p[2] = to_byte(b);
}

constexpr std::string_view GliderGun[] = {
    "........................O...........", "......................O.O...........", "............OO......OO............OO",
    "...........O...O....OO............OO", "OO........O.....O...OO..............", "OO........O...O.OO....O.O...........",
    "..........O.....O.......O...........", "...........O...O....................", "............OO......................",
};
constexpr std::string_view Pulsar[] = {
    "..OOO...OOO..", ".............", "O....O.O....O", "O....O.O....O", "O....O.O....O", "..OOO...OOO..", ".............",
    "..OOO...OOO..", "O....O.O....O", "O....O.O....O", "O....O.O....O", ".............", "..OOO...OOO..",
};
constexpr std::string_view LightShip[] = {".O..O", "O....", "O...O", "OOOO."};
constexpr std::string_view HeavyShip[] = {"...OO..", ".O....O", "O......", "O.....O", "OOOOOO."};
constexpr std::string_view Glider[] = {".O.", "..O", "OOO"};
constexpr std::string_view Pentomino[] = {".OO", "OO.", ".O."};
constexpr std::string_view Acorn[] = {".O.....", "...O...", "OO..OOO"};
constexpr std::string_view Toad[] = {".OOO", "OOO."};
constexpr std::string_view Beacon[] = {"OO..", "OO..", "..OO", "..OO"};
}  // namespace

// ------------------------------------------------------------------ setup

void GameOfLifeScene::initialize(int w, int h)
{
    Scene::initialize(w, h);
    ready_ = false;
}

void GameOfLifeScene::load_properties(const json& j)
{
    Scene::load_properties(j);
    ready_ = false;  // rebuilt with the new look on the next frame
}

void GameOfLifeScene::setup()
{
    // Previews are reproducible; on the panel every start looks different.
    rng_.seed(seed_ ? *seed_ : frame_context().deterministic ? 11u : std::random_device{}());
    style_ = style_prop_->get().get();
    const int min_dimension = std::min(matrix_width, matrix_height);
    cell_ = std::clamp(static_cast<int>(std::lround(static_cast<float>(cell_size_->get() * min_dimension) / 128.0f)), 1, 16);
    // Coals and microbes run past the edges; tiles are centred on the panel.
    const bool cover = style_ == LifeStyle::EMBERS || style_ == LifeStyle::DISH;
    gw_ = std::max(4, cover ? (matrix_width + cell_ - 1) / cell_ : matrix_width / cell_);
    gh_ = std::max(4, cover ? (matrix_height + cell_ - 1) / cell_ : matrix_height / cell_);
    stride_ = gw_ + 2;
    offset_x_ = cover ? 0 : (matrix_width - gw_ * cell_) / 2;
    offset_y_ = cover ? 0 : (matrix_height - gh_ * cell_) / 2;

    const auto size = static_cast<size_t>(stride_ * (gh_ + 2));
    for (auto* v : {&cur_, &next_, &sums_, &age_}) v->assign(size, 0);
    for (auto* v : {&level_, &heat_, &soft_, &warmth_}) v->assign(size, 0.0f);
    frame_.assign(static_cast<size_t>(matrix_width * matrix_height * 3), 0);
    open_.assign(size, 1);
    sparks_.fill({});
    exhibit_ = -1;
    accumulated_ = 0;
    // Cells of the famous patterns live for a few generations, microbes for long.
    age_scale_ = style_ == LifeStyle::MOSAIC ? 4 : (style_ == LifeStyle::BLOOM ? 6 : 3);
    build_palettes();
    build_backdrop();
    seed();
    ready_ = true;
}

void GameOfLifeScene::build_palettes()
{
    switch (style_) {
        case LifeStyle::EMBERS:
            fill_lut(age_lut_, std::array<Stop, 3>{{{0.0f, {255, 214, 120}}, {0.35f, {255, 140, 40}}, {1.0f, {226, 66, 16}}}});
            // Temperature of a coal, from ash to yellow heat.
            fill_lut(heat_lut_, std::array<Stop, 6>{{{0.0f, {30, 25, 30}},
                                                     {0.18f, {62, 22, 20}},
                                                     {0.42f, {168, 34, 12}},
                                                     {0.68f, {246, 96, 18}},
                                                     {0.88f, {255, 176, 52}},
                                                     {1.0f, {255, 232, 150}}}});
            break;
        case LifeStyle::DISH:
            fill_lut(age_lut_, std::array<Stop, 4>{
                                   {{0.0f, {206, 246, 120}}, {0.22f, {96, 222, 118}}, {0.6f, {34, 176, 150}}, {1.0f, {222, 120, 170}}}});
            fill_lut(heat_lut_, std::array<Stop, 2>{{{0.0f, {0, 0, 0}}, {1.0f, {26, 74, 62}}}});
            break;
        case LifeStyle::BLOOM:
            fill_lut(age_lut_, std::array<Stop, 4>{
                                   {{0.0f, {255, 238, 176}}, {0.12f, {255, 178, 84}}, {0.4f, {255, 92, 120}}, {1.0f, {214, 70, 214}}}});
            fill_lut(heat_lut_, std::array<Stop, 5>{{{0.0f, {16, 8, 40}},
                                                     {0.25f, {56, 18, 108}},
                                                     {0.5f, {122, 24, 138}},
                                                     {0.75f, {206, 40, 124}},
                                                     {1.0f, {250, 104, 96}}}});
            break;
        default:
            fill_lut(age_lut_, std::array<Stop, 5>{{{0.0f, {255, 226, 140}},
                                                    {0.07f, {255, 170, 60}},
                                                    {0.20f, {250, 96, 84}},
                                                    {0.50f, {186, 84, 214}},
                                                    {1.0f, {54, 168, 244}}}});
            fill_lut(heat_lut_, std::array<Stop, 3>{{{0.0f, {0, 0, 0}}, {0.45f, {20, 40, 122}}, {1.0f, {170, 50, 132}}}});
            break;
    }
}

void GameOfLifeScene::build_backdrop()
{
    const int W = matrix_width, H = matrix_height;
    backdrop_.assign(frame_.size(), 0);
    if (style_ == LifeStyle::EMBERS) {
        // Every cell is an irregular coal: the pixels nearest to its jittered centre.
        pixel_cell_.assign(static_cast<size_t>(W * H), 0);
        pixel_shade_.assign(static_cast<size_t>(W * H), 0);
        std::vector<float> jx(cur_.size()), jy(cur_.size()), tone(cur_.size());
        const auto s = static_cast<float>(cell_);
        for (int y = -1; y <= gh_; ++y)
            for (int x = -1; x <= gw_; ++x) {
                const size_t i = at(x, y);
                jx[i] = (static_cast<float>(x) + 0.18f + 0.64f * unit()) * s;
                jy[i] = (static_cast<float>(y) + 0.18f + 0.64f * unit()) * s;
                tone[i] = 0.84f + 0.16f * unit();
            }
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x) {
                const int cx = x / cell_, cy = y / cell_;
                float best = 1e9f, second = 1e9f, dx = 0, dy = 0;
                size_t owner = at(cx, cy);
                for (int oy = -1; oy <= 1; ++oy)
                    for (int ox = -1; ox <= 1; ++ox) {
                        const size_t i = at(cx + ox, cy + oy);
                        const float ex = static_cast<float>(x) + 0.5f - jx[i], ey = static_cast<float>(y) + 0.5f - jy[i];
                        const float d = std::sqrt(ex * ex + ey * ey);
                        if (d < best) {
                            second = best;
                            best = d;
                            owner = i;
                            dx = ex;
                            dy = ey;
                        }
                        else
                            second = std::min(second, d);
                    }
                const auto p = static_cast<size_t>(y * W + x);
                const float edge = smooth(0.35f, 1.5f, second - best);
                const float facet = std::clamp(0.86f - (dx * 0.5f + dy) * 0.13f, 0.5f, 1.15f);
                pixel_cell_[p] = static_cast<uint16_t>(owner);
                pixel_shade_[p] = to_byte(edge * facet * tone[owner] * 200.0f);
            }
        return;
    }
    if (style_ == LifeStyle::DISH) {
        const float cx = static_cast<float>(W) * 0.5f, cy = static_cast<float>(H) * 0.5f;
        const float radius = static_cast<float>(std::min(W, H)) * 0.485f;
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x) {
                const float dx = static_cast<float>(x) + 0.5f - cx, dy = static_cast<float>(y) + 0.5f - cy;
                const float d = std::sqrt(dx * dx + dy * dy);
                uint8_t* p = &backdrop_[static_cast<size_t>((y * W + x) * 3)];
                if (d > radius) {
                    const float shadow = 0.55f + 0.45f * smooth(radius, radius * 1.25f, d);
                    write(p, 26 * shadow, 22 * shadow, 34 * shadow);
                    continue;
                }
                // Light comes from the upper left: the glass rim catches it there and opposite.
                const float facing = -(dx + dy) / std::max(1.0f, d) * 0.7071f;
                const float rim = smooth(radius - 3.4f, radius - 2.2f, d) * (1.0f - 0.35f * smooth(radius - 1.2f, radius, d));
                const float glint = 0.38f + 0.62f * std::max(facing, 0.0f) + 0.34f * std::max(-facing, 0.0f);
                const float light = 1.0f - 0.55f * d / radius + 0.16f * facing * d / radius;
                const float r = 10 + 16 * light, g = 34 + 34 * light, b = 46 + 36 * light;
                write(p, r + (170 * glint - r) * rim, g + (216 * glint - g) * rim, b + (222 * glint - b) * rim);
            }
        for (int y = 0; y < gh_; ++y)
            for (int x = 0; x < gw_; ++x) {
                const float dx = (static_cast<float>(x) + 0.5f) * static_cast<float>(cell_) - cx;
                const float dy = (static_cast<float>(y) + 0.5f) * static_cast<float>(cell_) - cy;
                const float limit = radius - 4.0f - static_cast<float>(cell_);
                open_[at(x, y)] = dx * dx + dy * dy < limit * limit ? 1 : 0;
            }
        return;
    }
    if (style_ == LifeStyle::MOSAIC) {
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x) {
                const float v = static_cast<float>(y) / static_cast<float>(std::max(1, H - 1));
                const bool gap =
                    cell_ > 2 && ((x - offset_x_ + cell_) % cell_ == cell_ - 1 || (y - offset_y_ + cell_) % cell_ == cell_ - 1);
                const float k = gap ? 0.45f : 1.0f;
                write(&backdrop_[static_cast<size_t>((y * W + x) * 3)], (13 + 14 * v) * k, (20 + 4 * v) * k, (52 + 14 * v) * k);
            }
    }
}

// ------------------------------------------------------------------ seeds

void GameOfLifeScene::stamp(int x, int y, const std::string_view* rows, int count, bool flip_x, bool flip_y)
{
    for (int r = 0; r < count; ++r) {
        const auto& row = rows[flip_y ? count - 1 - r : r];
        const int columns = static_cast<int>(row.size());
        for (int c = 0; c < columns; ++c) {
            if (row[static_cast<size_t>(flip_x ? columns - 1 - c : c)] != 'O')
                continue;
            const int px = ((x + c) % gw_ + gw_) % gw_, py = ((y + r) % gh_ + gh_) % gh_;
            cur_[at(px, py)] = open_[at(px, py)];
            age_[at(px, py)] = 0;
        }
    }
}

void GameOfLifeScene::seed_soup(float fill)
{
    for (int y = 0; y < gh_; ++y)
        for (int x = 0; x < gw_; ++x) cur_[at(x, y)] = unit() < fill ? open_[at(x, y)] : 0;
}

void GameOfLifeScene::seed_bloom(float radius, float fill)
{
    // One wedge of random cells, mirrored eight ways. Life keeps the symmetry.
    const int half = std::min(gw_, gh_) / 2;
    const int cx = gw_ / 2, cy = gh_ / 2;
    for (int y = 0; y < half; ++y)
        for (int x = 0; x <= y; ++x) {
            const auto fx = static_cast<float>(x), fy = static_cast<float>(y);
            if (fx * fx + fy * fy > radius * radius)
                continue;
            const uint8_t alive = unit() < fill ? 1 : 0;
            for (const auto& [a, b] : {std::pair{x, y}, std::pair{y, x}})
                for (const int px : {cx + a, cx - 1 - a})
                    for (const int py : {cy + b, cy - 1 - b}) {
                        cur_[at(px, py)] = alive;
                        age_[at(px, py)] = 0;
                    }
        }
}

void GameOfLifeScene::seed_exhibit()
{
    const bool fx = rng_() & 1u;
    if (exhibit_ == 0) {
        // The glider gun fires its stream past a pulsar.
        wrap_ = false;
        const auto place = [&](int x, int y, const std::string_view* rows, int count) {
            const int w = static_cast<int>(rows[0].size());
            stamp(fx ? gw_ - x - w : x, y, rows, count, fx, false);
        };
        place(2, 3, GliderGun, 9);
        place(5, gh_ - 17, Pulsar, 13);
        place(gw_ - 13, gh_ - 6, Toad, 2);
    }
    else if (exhibit_ == 1) {
        // Spaceships cross in lanes, alternating direction.
        wrap_ = true;
        const int lanes = std::max(1, gh_ / 8);
        for (int lane = 0; lane < lanes; ++lane) {
            const int y = 2 + lane * gh_ / lanes;
            const bool right = ((lane & 1) != 0) != fx;
            const int x = below(gw_);
            stamp(x, y, HeavyShip, 5, !right, false);
            stamp(x + gw_ / 2 + below(4), y, LightShip, 4, !right, false);
        }
    }
    else {
        // Four pulsars, two of them a beat behind, around a beacon.
        wrap_ = false;
        const int left = gw_ / 4 - 6, right = gw_ - left - 13, top = gh_ / 4 - 6, bottom = gh_ - top - 13;
        stamp(left, top, Pulsar, 13, false, false);
        stamp(right, bottom, Pulsar, 13, false, false);
        step();
        stamp(right, top, Pulsar, 13, false, false);
        stamp(left, bottom, Pulsar, 13, false, false);
        stamp(gw_ / 2 - 2, gh_ / 2 - 2, Beacon, 4, false, false);
    }
}

void GameOfLifeScene::seed()
{
    // The old cells keep fading while the new ones light up.
    std::fill(cur_.begin(), cur_.end(), uint8_t{0});
    std::fill(age_.begin(), age_.end(), uint8_t{0});
    history_.fill(0);
    generation_ = 0;
    wrap_ = style_ != LifeStyle::BLOOM && style_ != LifeStyle::DISH;
    const float fill = random_fill_->get();
    int warm_up = 24;
    if (style_ == LifeStyle::BLOOM) {
        seed_bloom(static_cast<float>(gw_) * 0.40f, fill);
        warm_up = 10;
    }
    else if (style_ == LifeStyle::MOSAIC && seeded_resets_->get() && gw_ >= 38 && gh_ >= 34) {
        exhibit_ = (exhibit_ + 1) % 4;
        if (exhibit_ < 3) {
            seed_exhibit();
            warm_up = exhibit_ == 0 ? 66 : 2;  // the gun's stream is already under way
        }
        else
            seed_soup(fill);
    }
    else
        seed_soup(fill);
    settle(warm_up);
    generation_ = 0;
}

void GameOfLifeScene::settle(int generations)
{
    for (int i = 0; i < generations; ++i) {
        step();
        for (size_t c = 0; c < cur_.size(); ++c) {
            heat_[c] = cur_[c] ? 1.0f : heat_[c] * 0.6f;
            level_[c] = cur_[c] ? 1.0f : level_[c] * 0.2f;
        }
    }
}

void GameOfLifeScene::inject()
{
    if (style_ == LifeStyle::BLOOM) {
        seed_bloom(static_cast<float>(gw_) * (0.12f + 0.10f * unit()), 0.45f);
        return;
    }
    const int x = 3 + below(gw_ - 10), y = 3 + below(gh_ - 8);
    const bool fx = rng_() & 1u, fy = rng_() & 1u;
    if (style_ == LifeStyle::MOSAIC) {
        stamp(x, y, Glider, 3, fx, fy);
        return;
    }
    if (rng_() & 1u)
        stamp(x, y, Pentomino, 3, fx, fy);
    else
        stamp(x, y, Acorn, 3, fx, fy);
}

// ------------------------------------------------------------------ simulation

void GameOfLifeScene::step()
{
    const auto stride = static_cast<size_t>(stride_);
    if (wrap_) {
        for (int y = 0; y < gh_; ++y) {
            cur_[at(-1, y)] = cur_[at(gw_ - 1, y)];
            cur_[at(gw_, y)] = cur_[at(0, y)];
        }
        std::memcpy(&cur_[0], &cur_[at(-1, gh_ - 1)], stride);
        std::memcpy(&cur_[at(-1, gh_)], &cur_[at(-1, 0)], stride);
    }
    for (int y = -1; y <= gh_; ++y) {
        const uint8_t* c = &cur_[at(0, y)];
        uint8_t* s = &sums_[at(0, y)];
        for (int x = 0; x < gw_; ++x) s[x] = static_cast<uint8_t>(c[x - 1] + c[x] + c[x + 1]);
    }
    int births = 0;
    uint32_t hash = 2166136261u;
    for (int y = 0; y < gh_; ++y) {
        const size_t row = at(0, y);
        for (size_t i = row; i < row + static_cast<size_t>(gw_); ++i) {
            const int around = sums_[i - stride] + sums_[i] + sums_[i + stride];  // includes the cell itself
            const bool alive = (around == 3 || (around == 4 && cur_[i])) && open_[i];
            if (alive) {
                births += cur_[i] ? 0 : 1;
                age_[i] = cur_[i] ? static_cast<uint8_t>(std::min(255, age_[i] + 1)) : uint8_t{0};
                hash = (hash ^ static_cast<uint32_t>(i)) * 16777619u;
            }
            next_[i] = alive ? 1 : 0;
        }
    }
    cur_.swap(next_);
    // Without wrapping, everything beyond the edge stays dead.
    if (!wrap_ || generation_ == 0) {
        for (int y = 0; y < gh_; ++y) cur_[at(-1, y)] = cur_[at(gw_, y)] = 0;
        std::memset(&cur_[0], 0, stride);
        std::memset(&cur_[at(-1, gh_)], 0, stride);
    }
    births_ = births;
    ++generation_;
    history_[static_cast<size_t>(generation_) % history_.size()] = hash;
}

bool GameOfLifeScene::stagnant()
{
    // Exhibits repeat on purpose; a soup that only blinks is finished.
    if (style_ == LifeStyle::MOSAIC && exhibit_ >= 0 && exhibit_ < 3)
        return births_ == 0;
    // A tile soup that has thinned out makes way for the next pattern.
    if (style_ == LifeStyle::MOSAIC && generation_ > 40 && births_ * 45 < gw_ * gh_)
        return true;
    const auto now = static_cast<size_t>(generation_) % history_.size();
    const auto twice = static_cast<size_t>(generation_ + 6) % history_.size();
    return births_ == 0 || (generation_ > 12 && history_[now] == history_[twice]);
}

// ------------------------------------------------------------------ drawing

const GameOfLifeScene::Rgb& GameOfLifeScene::age_color(size_t i) const
{
    return age_lut_[age_coloring_->get() ? std::min<size_t>(63, age_[i] * age_scale_) : 8];
}

void GameOfLifeScene::blur(const std::vector<float>& source)
{
    const float* v = source.data();
    const auto stride = static_cast<size_t>(stride_);
    for (int y = 0; y < gh_; ++y) {
        const size_t row = at(0, y);
        for (size_t i = row; i < row + static_cast<size_t>(gw_); ++i)
            soft_[i] = v[i] * 0.4f + (v[i - 1] + v[i + 1] + v[i - stride] + v[i + stride]) * 0.1f +
                       (v[i - stride - 1] + v[i - stride + 1] + v[i + stride - 1] + v[i + stride + 1]) * 0.05f;
    }
}

void GameOfLifeScene::draw_mosaic()
{
    std::copy(backdrop_.begin(), backdrop_.end(), frame_.begin());
    blur(level_);
    for (int y = 0; y < gh_; ++y)
        for (int x = 0; x < gw_; ++x) {
            const size_t i = at(x, y);
            const float level = level_[i], heat = heat_[i], glow = soft_[i];
            if (level < 0.01f && heat < 0.01f && glow < 0.01f)
                continue;
            const auto& tint = age_color(i);
            const auto& trail = heat_lut_[static_cast<size_t>(heat * 63.0f)];
            Rgb c{};
            for (size_t k = 0; k < 3; ++k) c[k] = trail[k] * (1.0f - level) + tint[k] * level;
            for (int py = 0; py < cell_; ++py)
                for (int px = 0; px < cell_; ++px) {
                    // A glass tile: lit upper left corner, shaded grout on the far sides.
                    const bool grout = cell_ > 2 && (px == cell_ - 1 || py == cell_ - 1);
                    const float k = grout ? 0.30f : (px == 0 && py == 0 ? 1.12f : 0.94f);
                    uint8_t* p =
                        &frame_[static_cast<size_t>(((offset_y_ + y * cell_ + py) * matrix_width + offset_x_ + x * cell_ + px) * 3)];
                    write(p, p[0] + c[0] * k + glow * 44, p[1] + c[1] * k + glow * 18, p[2] + c[2] * k + glow * 40);
                }
        }
}

void GameOfLifeScene::draw_embers(float dt)
{
    // Coal temperature: living cells burn, dead ones keep their heat for a while.
    for (int y = 0; y < gh_; ++y)
        for (int x = 0; x < gw_; ++x) {
            const size_t i = at(x, y);
            const float young = 1.0f - std::min(1.0f, static_cast<float>(age_[i]) * 0.05f);
            warmth_[i] = std::max(level_[i], heat_[i] * 0.62f) * (0.80f + 0.20f * young);
        }
    blur(warmth_);
    const size_t pixels = pixel_cell_.size();
    for (size_t p = 0; p < pixels; ++p) {
        const size_t i = pixel_cell_[p];
        const float shade = static_cast<float>(pixel_shade_[p]) * (1.0f / 200.0f);
        const auto& body = heat_lut_[static_cast<size_t>(std::clamp(warmth_[i], 0.0f, 1.0f) * 63.0f)];
        // The gaps glow with the heat of the coals around them.
        const float gap = std::max(0.0f, 1.0f - shade * 1.6f) * soft_[i];
        write(&frame_[p * 3], body[0] * shade + 200 * gap, body[1] * shade + 52 * gap, body[2] * shade + 8 * gap);
    }
    for (auto& s : sparks_) {
        s.life -= dt;
        if (s.life <= 0) {
            const int cx = below(gw_), cy = below(gh_);
            if (warmth_[at(cx, cy)] < 0.7f)
                continue;
            s = {static_cast<float>(cx * cell_), static_cast<float>(cy * cell_), (unit() - 0.5f) * 6.0f, -8.0f - 10.0f * unit(),
                 1.5f + 2.0f * unit()};
        }
        s.x += s.vx * dt;
        s.y += s.vy * dt;
        const int x = static_cast<int>(s.x), y = static_cast<int>(s.y);
        if (x < 0 || y < 0 || x >= matrix_width || y >= matrix_height)
            continue;
        const float k = std::min(1.0f, s.life);
        uint8_t* p = &frame_[static_cast<size_t>((y * matrix_width + x) * 3)];
        write(p, p[0] + (255.0f - p[0]) * k, p[1] + (214.0f - p[1]) * k, p[2] + (120.0f - p[2]) * k);
    }
}

void GameOfLifeScene::draw_dish()
{
    blur(level_);
    const auto stride = static_cast<size_t>(stride_);
    for (int y = 0; y < gh_; ++y)  // slope towards the light at the upper left, blended between cells below
        for (size_t i = at(0, y); i < at(gw_, y); ++i)
            warmth_[i] = (soft_[i + 1] - soft_[i - 1] + soft_[i + stride] - soft_[i - stride]) * 0.62f;
    const float inv = 1.0f / static_cast<float>(cell_);
    for (int y = 0; y < matrix_height; ++y) {
        const float gy = (static_cast<float>(y) + 0.5f) * inv - 0.5f;
        const int cy = static_cast<int>(gy + 1.0f) - 1;
        const float fy = gy - static_cast<float>(cy);
        for (int x = 0; x < matrix_width; ++x) {
            const auto p = static_cast<size_t>((y * matrix_width + x) * 3);
            const float gx = (static_cast<float>(x) + 0.5f) * inv - 0.5f;
            const int cx = static_cast<int>(gx + 1.0f) - 1;
            const float fx = gx - static_cast<float>(cx);
            const size_t i = at(cx, cy);
            const float a = soft_[i], b = soft_[i + 1], c = soft_[i + stride], d = soft_[i + stride + 1];
            const size_t nearby = i + (fx > 0.5f ? 1 : 0) + (fy > 0.5f ? stride : 0);
            const float trail = heat_[i] * (1 - fx) * (1 - fy) + heat_[i + 1] * fx * (1 - fy) + heat_[i + stride] * (1 - fx) * fy +
                                heat_[i + stride + 1] * fx * fy;
            float r = backdrop_[p] + trail * 14, g = backdrop_[p + 1] + trail * 46, bl = backdrop_[p + 2] + trail * 34;
            const float top = a + (b - a) * fx, bottom = c + (d - c) * fx;
            const float f = top + (bottom - top) * fy;
            if (f > 0.14f) {
                const float body = smooth(0.14f, 0.26f, f);
                const float wall = body * (1.0f - smooth(0.26f, 0.40f, f));  // bright membrane
                const float core = smooth(0.50f, 0.66f, f);                  // dark nucleus
                const float slope_top = warmth_[i] + (warmth_[i + 1] - warmth_[i]) * fx;
                const float slope_bottom = warmth_[i + stride] + (warmth_[i + stride + 1] - warmth_[i + stride]) * fx;
                const float slope = slope_top + (slope_bottom - slope_top) * fy;
                const float light = std::clamp(0.80f + slope * 0.75f + wall * 0.25f - core * 0.26f, 0.34f, 1.3f);
                const auto& tint = age_color(nearby);
                r += (tint[0] * light - r) * body;
                g += (tint[1] * light - g) * body;
                bl += (tint[2] * light - bl) * body;
            }
            write(&frame_[p], r, g, bl);
        }
    }
}

void GameOfLifeScene::draw_bloom()
{
    for (int y = 0; y < gh_; ++y)
        for (int x = 0; x < gw_; ++x) {
            const size_t i = at(x, y);
            const auto& tint = age_color(i);
            const auto& petal = heat_lut_[static_cast<size_t>(std::clamp(heat_[i], 0.0f, 1.0f) * 63.0f)];
            const float level = level_[i];
            const float r = petal[0] + (tint[0] - petal[0]) * level, g = petal[1] + (tint[1] - petal[1]) * level,
                        b = petal[2] + (tint[2] - petal[2]) * level;
            for (int py = 0; py < cell_; ++py) {
                uint8_t* p = &frame_[static_cast<size_t>(((offset_y_ + y * cell_ + py) * matrix_width + offset_x_ + x * cell_) * 3)];
                for (int px = 0; px < cell_; ++px) write(p + px * 3, r, g, b);
            }
        }
}

bool GameOfLifeScene::render(rgb_matrix::FrameCanvas* canvas)
{
    if (!ready_)
        setup();
    const float dt = std::clamp(static_cast<float>(frame_context().delta_seconds), 0.0f, 0.25f);
    const float interval = 1.0f / static_cast<float>(std::max(1, update_rate_->get()));
    accumulated_ = std::min(accumulated_ + dt, interval * 4.0f);
    while (accumulated_ >= interval) {
        accumulated_ -= interval;
        step();
        const int limit = auto_reset_->get();
        if (stagnant() || (limit > 0 && generation_ >= limit)) {
            seed();
            accumulated_ = 0;
            break;
        }
        // Fresh organisms on schedule, and whenever the board grows quiet.
        const bool gun = style_ == LifeStyle::MOSAIC && exhibit_ == 0;
        const bool quiet = style_ != LifeStyle::MOSAIC && births_ * 36 < gw_ * gh_ && generation_ % 4 == 0;
        if (inject_patterns_->get() && !gun && (quiet || generation_ % std::max(20, injection_rate_->get()) == 0))
            inject();
    }

    // Cells ease in and out over about one generation, so they glow instead of blinking.
    const float ease = 1.0f - std::exp(-dt * std::clamp(2.4f / interval, 5.0f, 10.0f));
    const float decay = afterglow_enabled_->get() ? std::pow(std::clamp(afterglow_decay_->get(), 0.4f, 0.98f), dt * 60.0f) : 0.0f;
    for (int y = 0; y < gh_; ++y) {
        const size_t row = at(0, y);
        for (size_t i = row; i < row + static_cast<size_t>(gw_); ++i) {
            const float target = cur_[i] ? 1.0f : 0.0f;
            level_[i] += (target - level_[i]) * ease;
            heat_[i] = std::max(heat_[i] * decay, cur_[i] ? level_[i] : 0.0f);
        }
    }

    switch (style_) {
        case LifeStyle::EMBERS:
            draw_embers(dt);
            break;
        case LifeStyle::DISH:
            draw_dish();
            break;
        case LifeStyle::BLOOM:
            draw_bloom();
            break;
        default:
            draw_mosaic();
            break;
    }
    canvas->SetRGB(0, 0, matrix_width, matrix_height, frame_.data());
    wait_until_next_frame();
    return true;
}

// ------------------------------------------------------------------ registration

Scenes::SceneDescriptor GameOfLifeScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "cellular";
    d.tags = {"generative", "cellular", "organic", "texture"};
    d.intensity = 0.42f;
    d.motion = 0.38f;
    d.music_affinity = 0.12f;
    d.performance_cost = 0.30f;
    d.variants = {
        {"embers",
         "Ember bed",
         "Every cell is a coal: living ones burn, dead ones cool slowly to ash",
         {{"style", "EMBERS"},
          {"cell_size", 5},
          {"update_rate", 2},
          {"random_fill", 0.30f},
          {"auto_reset", 400},
          {"afterglow", true},
          {"afterglow_decay", 0.978f},
          {"inject_patterns", true},
          {"pattern_injection_rate", 40}},
         {"calm", "texture", "minimal"},
         0.24f,
         0.24f,
         0.06f,
         0.30f},
        {"colony",
         "Living colony",
         "Microbes grow, merge and divide in a glass petri dish",
         {{"style", "DISH"},
          {"cell_size", 3},
          {"update_rate", 3},
          {"random_fill", 0.30f},
          {"auto_reset", 500},
          {"afterglow", true},
          {"afterglow_decay", 0.97f},
          {"inject_patterns", true},
          {"pattern_injection_rate", 60}},
         {"organic", "generative"},
         0.40f,
         0.36f,
         0.10f,
         0.36f},
        {"chaos",
         "Cellular bloom",
         "Mirrored cells unfold into flowers, one opening inside the last",
         {{"style", "BLOOM"},
          {"cell_size", 2},
          {"update_rate", 7},
          {"random_fill", 0.38f},
          {"auto_reset", 300},
          {"afterglow", true},
          {"afterglow_decay", 0.975f},
          {"inject_patterns", true},
          {"pattern_injection_rate", 26}},
         {"dense", "energetic", "texture"},
         0.66f,
         0.58f,
         0.16f,
         0.32f},
    };
    Scenes::set_off_by_default(d, {"chaos"});
    return d;
}

void GameOfLifeScene::register_properties()
{
    style_prop_->label("Setting").description("Glass tiles, a bed of embers, a petri dish or mirrored flowers.").group("Appearance");
    cell_size_->label("Cell size").description("Width of one cell in pixels on a 128 pixel panel.").group("Appearance");
    age_coloring_->label("Colour by age").description("Newborn and old cells get different colours.").group("Appearance");
    afterglow_enabled_->label("Afterglow").description("Dead cells leave a fading trail.").group("Appearance");
    afterglow_decay_->label("Afterglow length").group("Appearance").visible_if("afterglow", true);
    update_rate_->label("Generations per second").group("Motion");
    random_fill_->label("Starting density").description("Share of living cells in a random start.").group("Population");
    auto_reset_->label("New start after")
        .description("Generations until a new start; 0 only restarts a finished world.")
        .group("Population");
    seeded_resets_->label("Famous patterns").description("Glass tiles start from glider guns, spaceships and pulsars.").group("Population");
    inject_patterns_->label("Add organisms").description("Drops small patterns into the running world.").group("Population");
    injection_rate_->label("Generations between additions").group("Population").visible_if("inject_patterns", true);

    add_property(style_prop_);
    add_property(cell_size_);
    add_property(update_rate_);
    add_property(random_fill_);
    add_property(auto_reset_);
    add_property(age_coloring_);
    add_property(afterglow_enabled_);
    add_property(afterglow_decay_);
    add_property(inject_patterns_);
    add_property(seeded_resets_);
    add_property(injection_rate_);
}

std::unique_ptr<Scene> GameOfLifeSceneWrapper::create()
{
    return std::make_unique<GameOfLifeScene>();
}
