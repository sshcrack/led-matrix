#include "FallingSandScene.h"

#include <shared/matrix/utils/color.h>

#include <algorithm>
#include <cmath>

using namespace GenerativeScenes;
using Mat = FallingSandScene::Mat;

namespace {
constexpr float StepHz = 26.0f;
constexpr float StepSeconds = 1.0f / StepHz;
constexpr float FadeSeconds = 1.8f;

// ------------------------------------------------------------------ materials
enum class Kind : uint8_t { None, Solid, Powder, Liquid, Gas, Flame };

struct MaterialDef {
    Kind kind;
    uint8_t density;             // heavier sinks through lighter liquids and gases
    uint8_t spread;              // liquids: how far they flow sideways per step
    uint8_t life_min, life_max;  // gases and fire burn out (0 = lasts)
    Mat decay_to, decay_alt;
    uint8_t alt_chance;    // of 256: decay into decay_alt instead
    uint16_t cool_chance;  // of 65536 per step: a lasting material turns into decay_to (lava cools)
    uint8_t r, g, b, variation;
    uint8_t glow;  // emitted light
};

// Indexed by Mat. Every behaviour of a material comes from this row and the
// reaction table below; the simulation code only knows the kinds.
constexpr MaterialDef Materials[FallingSandScene::MatCount] = {
    /* Empty */ {Kind::None, 0, 0, 0, 0, Mat::Empty, Mat::Empty, 0, 0, 0, 0, 0, 0, 0},
    /* Stone */ {Kind::Solid, 255, 0, 0, 0, Mat::Empty, Mat::Empty, 0, 0, 82, 80, 92, 14, 0},
    /* Sand  */ {Kind::Powder, 30, 0, 0, 0, Mat::Empty, Mat::Empty, 0, 0, 206, 170, 100, 22, 0},
    /* Soil  */ {Kind::Powder, 29, 0, 0, 0, Mat::Empty, Mat::Empty, 0, 0, 108, 72, 44, 14, 0},
    /* Water */ {Kind::Liquid, 10, 4, 0, 0, Mat::Empty, Mat::Empty, 0, 0, 30, 96, 210, 10, 0},
    /* Oil   */ {Kind::Liquid, 8, 3, 0, 0, Mat::Empty, Mat::Empty, 0, 0, 104, 70, 28, 8, 0},
    /* Lava  */ {Kind::Liquid, 14, 1, 0, 0, Mat::Stone, Mat::Empty, 0, 130, 255, 98, 18, 30, 200},
    /* Ice   */ {Kind::Solid, 255, 0, 0, 0, Mat::Empty, Mat::Empty, 0, 0, 120, 172, 210, 14, 0},
    /* Plant */ {Kind::Solid, 255, 0, 0, 0, Mat::Empty, Mat::Empty, 0, 0, 46, 152, 58, 26, 0},
    /* Seed  */ {Kind::Powder, 6, 0, 0, 0, Mat::Empty, Mat::Empty, 0, 0, 176, 144, 72, 16, 0},
    /* Fire  */ {Kind::Flame, 0, 0, 6, 22, Mat::Smoke, Mat::Empty, 170, 0, 255, 190, 60, 0, 255},
    /* Smoke */ {Kind::Gas, 2, 0, 30, 90, Mat::Empty, Mat::Empty, 0, 0, 74, 72, 80, 8, 0},
    /* Steam */ {Kind::Gas, 1, 0, 40, 110, Mat::Water, Mat::Empty, 150, 0, 196, 206, 220, 8, 0},
    /* Acid  */ {Kind::Liquid, 11, 3, 0, 0, Mat::Empty, Mat::Empty, 0, 0, 150, 232, 52, 18, 40},
};

struct Reaction {
    Mat a, b;
    uint8_t chance;  // of 256, per contact per step
    Mat into_a, into_b;
};

// Symmetric: (b, a) contacts use the same row.
constexpr Reaction Reactions[] = {
    {Mat::Water, Mat::Lava, 200, Mat::Steam, Mat::Lava},  // lava boils water and cools to stone by itself
    {Mat::Water, Mat::Fire, 200, Mat::Steam, Mat::Empty}, {Mat::Ice, Mat::Lava, 40, Mat::Steam, Mat::Lava},  // lava bores up through ice
    {Mat::Ice, Mat::Fire, 30, Mat::Water, Mat::Fire},     {Mat::Steam, Mat::Ice, 30, Mat::Water, Mat::Ice},
    {Mat::Plant, Mat::Fire, 55, Mat::Fire, Mat::Fire},    {Mat::Seed, Mat::Fire, 80, Mat::Fire, Mat::Fire},
    {Mat::Oil, Mat::Fire, 110, Mat::Fire, Mat::Fire},     {Mat::Plant, Mat::Lava, 120, Mat::Fire, Mat::Lava},
    {Mat::Seed, Mat::Lava, 160, Mat::Fire, Mat::Lava},    {Mat::Oil, Mat::Lava, 160, Mat::Fire, Mat::Lava},
    {Mat::Acid, Mat::Stone, 6, Mat::Smoke, Mat::Empty},   {Mat::Acid, Mat::Sand, 10, Mat::Smoke, Mat::Empty},
    {Mat::Acid, Mat::Soil, 10, Mat::Smoke, Mat::Empty},   {Mat::Acid, Mat::Plant, 30, Mat::Acid, Mat::Smoke},
    {Mat::Acid, Mat::Ice, 12, Mat::Acid, Mat::Water},     {Mat::Acid, Mat::Water, 3, Mat::Water, Mat::Water},
};

const MaterialDef& def(uint8_t m)
{
    return Materials[m];
}
Kind kind(uint8_t m)
{
    return Materials[m].kind;
}
bool is_light(uint8_t m)
{
    return kind(m) == Kind::Gas || kind(m) == Kind::Flame || m == Mat::Empty;
}

uint32_t hash3(uint32_t x, uint32_t y, uint32_t z)
{
    uint32_t h = x * 374761393u + y * 668265263u + z * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

uint8_t lerp8(int a, int b, float t)
{
    return static_cast<uint8_t>(std::clamp(static_cast<int>(a + (b - a) * t), 0, 255));
}
}  // namespace

// ------------------------------------------------------------------ setup

void FallingSandScene::register_properties()
{
    scenario_prop_->label("Scenario").description("Which simulation to build; Auto cycles through all of them.").group("Material");
    emitters_->label("Emitters")
        .description("Number of pouring nozzles in the sand art scenario; scales sources elsewhere.")
        .group("Material");
    spawn_rate_->label("Spawn rate").description("How fast sources pour material.").group("Material");
    water_->label("Mix in water").description("Use water in spouts and rain (otherwise sand).").group("Material");
    reset_fill_percent_->label("Fill limit")
        .description("Settle and start the next scenario once this share of the panel is filled.")
        .group("Cycle")
        .unit("%");
    wind_enabled_->label("Wind gusts").description("Occasional gusts push loose material, smoke and steam sideways.").group("Events");
    wind_strength_->label("Wind strength").description("Maximum strength of a gust.").group("Events").visible_if("wind", true).unit("%");
    explosions_enabled_->label("Explosions").description("Occasional blasts throw material and smoke around.").group("Events");
    explosion_frequency_->label("Explosion frequency")
        .description("How many blasts a scenario gets.")
        .group("Events")
        .visible_if("explosions", true)
        .unit("%");

    add_property(scenario_prop_);
    add_property(emitters_);
    add_property(spawn_rate_);
    add_property(water_);
    add_property(reset_fill_percent_);
    add_property(wind_enabled_);
    add_property(wind_strength_);
    add_property(explosions_enabled_);
    add_property(explosion_frequency_);
}

void FallingSandScene::initialize(int width, int height)
{
    Scene::initialize(width, height);
    set_target_fps(30);
    build_reactions();
    cells_.assign(static_cast<size_t>(width * height), {});
    glow_w_ = (width + 3) / 4;
    glow_h_ = (height + 3) / 4;
    glow_.assign(static_cast<size_t>(glow_w_ * glow_h_), 0.0f);
    glow_tmp_ = glow_;
    frame_rgb_.assign(static_cast<size_t>(width * height * 3), 0);
    fade_from_ = frame_rgb_;
    last_scenario_ = -1;
    simulation_.reset();
    start_scenario(true);
}

void FallingSandScene::build_reactions()
{
    reaction_.fill(0);
    for (size_t i = 0; i < std::size(Reactions); ++i) {
        const auto& r = Reactions[i];
        reaction_[static_cast<size_t>(r.a * MatCount + r.b)] = static_cast<int16_t>(i + 1);
        reaction_[static_cast<size_t>(r.b * MatCount + r.a)] = static_cast<int16_t>(-static_cast<int>(i + 1));
    }
}

uint32_t FallingSandScene::rnd()
{
    uint32_t x = rng_state_;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return rng_state_ = x;
}

FallingSandScene::Cell FallingSandScene::make(Mat m, uint8_t hue)
{
    Cell c;
    c.type = m;
    c.shade = static_cast<uint8_t>(rnd());
    const auto& d = def(m);
    if (d.life_max > 0)
        c.life = static_cast<uint8_t>(d.life_min + rnd(d.life_max - d.life_min + 1));
    else if (m == Mat::Sand)
        c.life = hue;
    return c;
}

void FallingSandScene::put(int x, int y, Mat m, uint8_t hue)
{
    if (inside(x, y))
        at(x, y) = make(m, hue);
}

void FallingSandScene::fill_column(int x, int from_y, int to_y, Mat m)
{
    for (int y = std::max(0, from_y); y <= std::min(matrix_height - 1, to_y); ++y) put(x, y, m);
}

FallingSandScene::Mat FallingSandScene::liquid(Mat m) const
{
    return (m == Mat::Water && !water_->get()) ? Mat::Sand : m;
}

void FallingSandScene::set_sky(std::array<uint8_t, 3> top, std::array<uint8_t, 3> bottom)
{
    sky_top_ = top;
    sky_bottom_ = bottom;
}

void FallingSandScene::add_source(Mat m, Pattern p, float x, int y, int width, float rate, float on, float off, float min_x, float max_x)
{
    Source s;
    s.mat = liquid(m);
    s.pattern = p;
    s.x = x;
    s.y = y;
    s.width = width;
    s.min_x = min_x < 0 ? 1.0f : min_x;
    s.max_x = max_x < 0 ? static_cast<float>(matrix_width - 2) : max_x;
    s.vx = (rnd() & 1 ? 1.0f : -1.0f) * (0.08f + 0.12f * rndf());
    s.rate = rate * (0.7f + 0.3f * static_cast<float>(std::clamp(spawn_rate_->get(), 1, 12)));
    s.hue = static_cast<uint8_t>(rnd());
    s.on = on;
    s.off = off;
    sources_.push_back(s);
}

void FallingSandScene::grow_plant(int x, int base_y, int height)
{
    // A stem with alternating leaves, a slight lean and often a flower; the
    // top keeps a little growth so it can still reach up during the run.
    int cx = x;
    for (int i = 0; i < height; ++i) {
        const int y = base_y - i;
        if (!inside(cx, y) || at(cx, y).type != Mat::Empty)
            break;
        put(cx, y, Mat::Plant);
        if (i > 1 && i % 3 == 0)
            put(cx + ((i / 3) % 2 ? 1 : -1), y, Mat::Plant);
        if (i == height - 1) {
            at(cx, y).life = static_cast<uint8_t>(rnd(4));
            if (rnd(2) == 0)
                at(cx, y).flags |= 2;
        }
        if (i > height / 2 && rnd(5) == 0)
            cx += rnd(2) ? 1 : -1;
    }
}

void FallingSandScene::cup(int x0, int x1, int top, int bottom)
{
    for (int y = top; y <= bottom; ++y) {
        for (int t = 0; t < 2; ++t) {
            put(x0 + t, y, Mat::Stone);
            put(x1 - t, y, Mat::Stone);
        }
    }
    for (int x = x0; x <= x1; ++x) {
        put(x, bottom, Mat::Stone);
        put(x, bottom - 1, Mat::Stone);
    }
}

// ------------------------------------------------------------------ scenarios

void FallingSandScene::start_scenario(bool first)
{
    if (!first && !frame_rgb_.empty()) {
        fade_from_ = frame_rgb_;
        fade_ = FadeSeconds;
    }
    std::fill(cells_.begin(), cells_.end(), Cell{});
    sources_.clear();
    events_.clear();
    debris_.clear();
    wind_ = wind_target_ = 0;
    wind_until_ = 0;
    next_gust_ = 18.0f + 20.0f * rndf();
    flash_ = 0;

    int pick = static_cast<int>(scenario_prop_->get().get());
    if (pick == static_cast<int>(SandScenario::AUTO)) {
        // Every scenario once, in random order, before any repeats.
        if ((played_ & 0x3E) == 0x3E)
            played_ = 0;
        do {
            pick = 1 + rnd(5);
        } while ((played_ & (1u << pick)) || pick == last_scenario_);
        played_ |= static_cast<uint8_t>(1u << pick);
    }
    last_scenario_ = pick;
    scenario_ = static_cast<SandScenario>(pick);
    settle_at_ = 72.0f + 8.0f * rndf();
    reset_at_ = settle_at_ + 16.0f;

    switch (scenario_) {
        case SandScenario::VOLCANO:
            gen_volcano();
            break;
        case SandScenario::GARDEN:
            gen_garden();
            break;
        case SandScenario::REFINERY:
            gen_refinery();
            break;
        case SandScenario::GLACIER:
            gen_glacier();
            break;
        default:
            gen_sand_art();
            break;
    }

    if (explosions_enabled_->get()) {
        const int frequency = std::clamp(explosion_frequency_->get(), 0, 100);
        const int blasts = frequency <= 0 ? 0 : 1 + frequency / 30 + (rnd(100) < frequency ? 1 : 0);
        for (int i = 0; i < blasts; ++i) events_.push_back({Event::Blast, 32.0f + (settle_at_ - 36.0f) * rndf()});
    }

    // Start a little into the build-up with the terrain settled, so the
    // scene looks complete from its first frames.
    scenario_time_ = 0;
    const int prewarm = first ? 130 : 60;
    for (int i = 0; i < prewarm; ++i) step();
}

void FallingSandScene::gen_volcano()
{
    set_sky({10, 8, 26}, {52, 18, 24});
    const int W = matrix_width, H = matrix_height;
    const float peak_x = W * (0.48f + 0.12f * rndf());
    const int peak_y = static_cast<int>(H * 0.40f);
    const float p1 = rndf() * 6.0f, p2 = rndf() * 6.0f;
    std::vector<int> top(static_cast<size_t>(W));
    for (int x = 0; x < W; ++x) {
        const float dist = std::abs(x - peak_x);
        float y = peak_y + dist * 1.05f + 2.5f * std::sin(x * 0.21f + p1) + 1.5f * std::sin(x * 0.53f + p2);
        if (dist < 5.0f)
            y = peak_y + 6.0f + dist * 0.3f;  // crater
        top[static_cast<size_t>(x)] = std::clamp(static_cast<int>(y), peak_y, H - 9 + static_cast<int>(2.0f * std::sin(x * 0.17f + p2)));
        fill_column(x, top[static_cast<size_t>(x)], H - 1, Mat::Stone);
    }
    // Crater rim, a pool of lava in the crater.
    for (int x = static_cast<int>(peak_x) - 6; x <= static_cast<int>(peak_x) + 6; ++x)
        if (std::abs(x - peak_x) >= 4.5f)
            fill_column(x, peak_y + 2, peak_y + 7, Mat::Stone);
    for (int x = static_cast<int>(peak_x) - 4; x <= static_cast<int>(peak_x) + 4; ++x)
        for (int y = peak_y + 3; y < top[static_cast<size_t>(std::clamp(x, 0, W - 1))]; ++y) put(x, y, Mat::Lava);
    // A lake on the left, soil and plants on the right slope.
    const int lake = H - 26;
    for (int x = 0; x < static_cast<int>(peak_x) - 20; ++x)
        for (int y = lake; y < top[static_cast<size_t>(x)]; ++y) put(x, y, liquid(Mat::Water));
    for (int x = static_cast<int>(peak_x) + 8; x < W; ++x) {
        const int t = top[static_cast<size_t>(x)];
        put(x, t, Mat::Soil);
        put(x, t + 1, Mat::Soil);
        if ((x - static_cast<int>(peak_x)) % 7 == 0 && rnd(3) > 0)
            grow_plant(x, t - 1, 3 + rnd(7));
    }
    // A lava channel already runs from the crater down toward the lake.
    for (int x = static_cast<int>(peak_x) - 5; x > static_cast<int>(peak_x) - 30 && x > 0; --x) {
        const int t = top[static_cast<size_t>(x)];
        for (int y = t - 2; y < t; ++y) put(x, y, Mat::Lava);
    }
    // The eruption: lava wells up in the crater, a fountain throws it onto
    // the slopes, smoke rises; it flows down, sets the plants alight and
    // meets the lake as steam and new stone.
    add_source(Mat::Lava, Pattern::Vent, peak_x, peak_y + 5, 2, 0.8f, 0, settle_at_ - 6);
    add_source(Mat::Lava, Pattern::Fountain, peak_x, peak_y + 1, 2, 0.4f, 24, settle_at_ - 24);
    // Keeps the lava run on the left flank fed.
    add_source(Mat::Lava, Pattern::Drip, peak_x - 6.0f, peak_y + 4, 1, 0.45f, 0, settle_at_ - 4, peak_x - 7.0f, peak_x - 5.0f);
    add_source(Mat::Smoke, Pattern::Vent, peak_x, peak_y - 1, 2, 0.8f, 22, settle_at_);
    add_source(Mat::Seed, Pattern::Rain, 0, 0, 1, 0.08f, 0, 24, peak_x + 6, W - 2.0f);
    add_source(Mat::Water, Pattern::Rain, 0, 0, 1, 0.35f, settle_at_ + 2, 1e9f);
}

void FallingSandScene::gen_garden()
{
    set_sky({8, 14, 34}, {20, 40, 44});
    const int W = matrix_width, H = matrix_height;
    const float p1 = rndf() * 6.0f, p2 = rndf() * 6.0f;
    const float pond = W * (0.3f + 0.4f * rndf());
    for (int x = 0; x < W; ++x) {
        int t = static_cast<int>(H * 0.72f + 6.0f * std::sin(x * 0.045f + p1) + 3.0f * std::sin(x * 0.13f + p2));
        const float dp = (x - pond) / 12.0f;
        const int rim = t;
        if (std::abs(dp) < 1.0f)
            t += static_cast<int>(9.0f * (1.0f - dp * dp));
        const int rock = t + 9 + static_cast<int>(2.0f * std::sin(x * 0.3f));
        fill_column(x, t, rock - 1, (x / 9) % 4 == 0 ? Mat::Sand : Mat::Soil);
        fill_column(x, rock, H - 1, Mat::Stone);
        if (std::abs(dp) < 1.0f)
            for (int y = rim + 1; y < t; ++y) put(x, y, liquid(Mat::Water));
        else if (x % 9 == 4 && rnd(3) != 0 && std::abs(dp) > 1.3f)
            grow_plant(x, t - 1, 5 + rnd(14));  // spaced clumps with sky between them
    }
    // Two or three established bushes of different heights.
    for (int k = 0; k < 3; ++k) {
        const int bx = static_cast<int>(W * (0.12f + 0.36f * k + 0.08f * rndf()));
        if (std::abs(bx - pond) < 16.0f)
            continue;
        int by = 0;
        while (by < H - 1 && at(bx, by).type == Mat::Empty) ++by;
        const int height = 12 + 5 * ((k + 1) % 3) + rnd(4);
        for (int dx = -2; dx <= 2; dx += 2) grow_plant(bx + dx, by - 1, height - std::abs(dx) * 3);
    }
    add_source(Mat::Seed, Pattern::Rain, 0, 0, 1, 0.04f, 0, 24);
    add_source(Mat::Water, Pattern::Spout, pond, 0, 1, 0.5f, 4, 28, pond - 8.0f, pond + 8.0f);
    events_.push_back({Event::Lightning, 32.0f + 4.0f * rndf()});
    events_.push_back({Event::Lightning, 46.0f + 6.0f * rndf()});
    add_source(Mat::Water, Pattern::Rain, 0, 0, 1, 0.5f, 58, settle_at_ + 4, pond - 22.0f, pond + 22.0f);
}

void FallingSandScene::gen_refinery()
{
    // Terraced pools on a cliff: a spring feeds the top basin, each basin
    // spills through a notch into the next, oil seeps in and floats down
    // the cascade, and later a lava drip sets the oil slick on fire.
    set_sky({12, 12, 28}, {44, 30, 40});
    const int W = matrix_width, H = matrix_height;
    const bool flip = rnd() & 1;
    auto fx = [&](int x) { return flip ? W - 1 - x : x; };
    constexpr int Steps = 4;
    const int step_w = W / Steps;
    for (int i = 0; i < Steps; ++i) {
        const int floor_y = static_cast<int>(H * (0.50f + 0.10f * i));
        const int x0 = i * step_w, x1 = i == Steps - 1 ? W - 1 : (i + 1) * step_w - 1;
        for (int x = x0; x <= x1; ++x) {
            // Basin floor dips in the middle; the lip at the downhill end has a notch.
            const float u = static_cast<float>(x - x0) / static_cast<float>(x1 - x0);
            const int dip = static_cast<int>(10.0f * std::pow(std::sin(u * 3.14159f), 0.6f));
            fill_column(fx(x), floor_y + dip, H - 1, Mat::Stone);
            for (int y = floor_y + dip; y < H; ++y) at(fx(x), y).shade = static_cast<uint8_t>(90 + ((y / 3 + i) % 3) * 40 + rnd(16));
            if (i < Steps - 1 && x >= x1 - 2) {
                const int lip = floor_y - 2 + (x == x1 - 1 ? 1 : 0);
                fill_column(fx(x), lip, floor_y + dip, Mat::Stone);
            }
            // Basins start full.
            for (int y = floor_y - 1; y < floor_y + dip; ++y)
                if (at(fx(x), y).type == Mat::Empty && i < Steps - 1)
                    put(fx(x), y, liquid(Mat::Water));
        }
        if (i == Steps - 1)
            for (int x = x0; x <= x1; ++x)
                for (int y = floor_y; y < H; ++y)
                    if (at(fx(x), y).type == Mat::Empty)
                        put(fx(x), y, liquid(Mat::Water));
        // Moss and small plants on the terrace edges.
        if (i > 0)
            grow_plant(fx(x0 + 1), static_cast<int>(H * (0.50f + 0.10f * i)) - 5 + 1, 3 + rnd(4));
    }
    const float spring = static_cast<float>(fx(3));
    add_source(Mat::Water, Pattern::Spout, spring, static_cast<int>(H * 0.3f), 1, 1.8f, 0, 1e9f, spring - 1.0f, spring + 1.0f);
    add_source(Mat::Oil, Pattern::Drip, static_cast<float>(fx(step_w / 2)), 0, 1, 0.5f, 8, 36, static_cast<float>(fx(step_w / 2)) - 4,
               static_cast<float>(fx(step_w / 2)) + 4);
    add_source(Mat::Lava, Pattern::Drip, static_cast<float>(fx(step_w + step_w / 2)), 0, 1, 0.3f, 42, 46,
               static_cast<float>(fx(step_w + step_w / 2)) - 3, static_cast<float>(fx(step_w + step_w / 2)) + 3);
    // The lowest pool drains off the panel edge so the cascade keeps flowing.
    add_source(Mat::Empty, Pattern::Drain, static_cast<float>(fx(W - 6)), static_cast<int>(H * (0.50f + 0.10f * (Steps - 1))) + 8, 4, 1.5f,
               0, 1e9f);
}
void FallingSandScene::gen_glacier()
{
    set_sky({6, 12, 30}, {26, 44, 62});
    const int W = matrix_width, H = matrix_height;
    const float p1 = rndf() * 6.0f, p2 = rndf() * 6.0f;
    const bool flip = rnd() & 1;
    const int sea = static_cast<int>(H * 0.84f);
    std::vector<int> bed(static_cast<size_t>(W));
    for (int i = 0; i < W; ++i) {
        // A valley falling from the mountain on one side into the sea.
        const int x = flip ? W - 1 - i : i;
        const float u = static_cast<float>(i) / static_cast<float>(W);
        const int b = static_cast<int>(H * (0.40f + 0.52f * std::pow(u, 0.8f)) + 2.5f * std::sin(i * 0.17f + p1));
        bed[static_cast<size_t>(x)] = std::min(b, H - 3);
        fill_column(x, bed[static_cast<size_t>(x)], H - 1, Mat::Stone);
        // The glacier tongue: thick up the valley, ending in a cliff over the sea.
        if (u < 0.68f) {
            const float thick = 12.0f + 10.0f * (1.0f - u) + 3.0f * std::sin(i * 0.09f + p2) + 1.5f * std::sin(i * 0.37f);
            const int top = bed[static_cast<size_t>(x)] - static_cast<int>(thick);
            for (int y = std::max(0, top); y < bed[static_cast<size_t>(x)]; ++y) {
                at(x, y) = make(Mat::Ice);
                // Layers of old snow, darker with depth.
                const int depth = y - top;
                at(x, y).shade = static_cast<uint8_t>(std::clamp(200 - depth * 5 + ((depth / 3) % 2) * 26 + rnd(20), 0, 255));
            }
        }
        else {
            for (int y = sea; y < bed[static_cast<size_t>(x)]; ++y) put(x, y, liquid(Mat::Water));
        }
    }
    // Crevasses cut into the ice.
    for (int k = 0; k < 3; ++k) {
        const int cx = static_cast<int>(W * (0.12f + 0.16f * k + 0.06f * rndf()));
        const int x = flip ? W - 1 - cx : cx;
        int top = 0;
        while (top < H && at(x, top).type != Mat::Ice) ++top;
        const int depth = 5 + rnd(7);
        for (int y = top; y < top + depth && y < H; ++y)
            for (int dx = -1; dx <= (y < top + depth / 2 ? 1 : 0); ++dx)
                if (inside(x + dx, y) && at(x + dx, y).type == Mat::Ice)
                    at(x + dx, y) = Cell{};
    }
    // A magma chamber under the ice melts its way up, boils the meltwater
    // and spills lava toward the sea.
    const int vx = flip ? static_cast<int>(W * 0.62f) : static_cast<int>(W * 0.38f);
    const int vy = bed[static_cast<size_t>(vx)];
    for (int x = vx - 6; x <= vx + 6; ++x)
        for (int y = vy - 7; y <= vy + 3; ++y)
            if (inside(x, y) && (x - vx) * (x - vx) + (y - vy + 2) * (y - vy + 2) * 3 < 40)
                at(x, y) = make(Mat::Lava);
    add_source(Mat::Lava, Pattern::Vent, static_cast<float>(vx), vy - 2, 3, 1.6f, 6, settle_at_ - 10);
    add_source(Mat::Lava, Pattern::Fountain, static_cast<float>(vx), vy - 4, 1, 0.5f, 30, settle_at_ - 22);
    // Snow (white sand) falls over the glacier throughout.
    add_source(Mat::Sand, Pattern::Rain, 0, 0, 1, 0.35f, 0, settle_at_, flip ? W * 0.3f : 1.0f, flip ? W - 2.0f : W * 0.7f);
}
void FallingSandScene::gen_sand_art()
{
    set_sky({10, 8, 24}, {28, 20, 36});
    const int W = matrix_width, H = matrix_height;
    const float base_hue = rndf() * 255.0f;
    // Layered dunes of coloured sand already lie in the glass.
    for (int layer = 0; layer < 6; ++layer) {
        const float p = rndf() * 6.0f;
        // Neighbouring hues, alternating light and deep, rather than a full rainbow.
        const uint8_t hue = static_cast<uint8_t>(static_cast<int>(base_hue + layer * 9.0f + (layer % 2) * 14.0f) % 255 + 1);
        for (int x = 0; x < W; ++x) {
            const int t = static_cast<int>(H * (0.92f - 0.055f * layer) + 4.0f * std::sin(x * 0.04f * (1 + layer % 3) + p));
            for (int y = t; y < H; ++y)
                if (at(x, y).type == Mat::Empty)
                    put(x, y, Mat::Sand, hue);
        }
    }
    // Every pass pours one colour; the streams stop one by one until a single
    // slow one finishes the crest.
    const int spouts = std::clamp(emitters_->get(), 1, 16);
    const uint8_t pass_hue = static_cast<uint8_t>(static_cast<int>(base_hue + 128.0f) % 255 + 1);  // the one accent
    for (int i = 0; i < spouts; ++i) {
        const float lane = (i + 0.5f) * W / spouts;
        const float off = i == 0 ? settle_at_ : settle_at_ * (0.35f + 0.5f * static_cast<float>(spouts - i) / spouts);
        add_source(Mat::Sand, Pattern::Spout, lane, 0, 1, i == 0 ? 0.55f : 0.8f, 0, off, std::max(1.0f, lane - W * 0.3f),
                   std::min(W - 2.0f, lane + W * 0.3f));
        sources_.back().hue = static_cast<uint8_t>(pass_hue + i * 6);
    }
    if (water_->get())
        add_source(Mat::Water, Pattern::Spout, W * rndf(), 0, 1, 0.35f, 18, settle_at_ - 10);
}

// ------------------------------------------------------------------ simulation

void FallingSandScene::step()
{
    scenario_time_ += StepSeconds;
    ++step_;
    for (auto& c : cells_) c.flags &= static_cast<uint8_t>(~1u);

    // Fill limit: stop pouring and settle early.
    if (scenario_time_ < settle_at_ && (step_ % 26) == 0 && occupied_percent() >= std::clamp(reset_fill_percent_->get(), 25, 95)) {
        settle_at_ = scenario_time_;
        reset_at_ = settle_at_ + 14.0f;
        for (auto& s : sources_) s.off = std::min(s.off, scenario_time_);
    }

    update_wind();
    emit_sources();
    run_events();
    react_and_age();
    move_dense();
    move_light();
    update_debris();
}

int FallingSandScene::occupied_percent() const
{
    int n = 0;
    for (const auto& c : cells_)
        if (c.type != Mat::Empty && !is_light(c.type))
            ++n;
    return n * 100 / std::max(1, matrix_width * matrix_height);
}

void FallingSandScene::emit_sources()
{
    for (auto& s : sources_) {
        if (scenario_time_ < s.on || scenario_time_ >= s.off)
            continue;
        if (s.pattern == Pattern::Spout || s.pattern == Pattern::Drip) {
            s.x += s.vx;
            if (s.x < s.min_x || s.x > s.max_x) {
                s.vx = -s.vx;
                s.x = std::clamp(s.x, s.min_x, s.max_x);
            }
            if (rnd(200) == 0)
                s.vx = (rnd() & 1 ? 1.0f : -1.0f) * (0.08f + 0.14f * rndf());
        }
        if (s.mat == Mat::Sand && scenario_ == SandScenario::SAND_ART && rnd(70) == 0)
            ++s.hue;
        s.acc += s.rate;
        while (s.acc >= 1.0f) {
            s.acc -= 1.0f;
            int x = static_cast<int>(s.x) + rnd(2 * s.width + 1) - s.width, y = s.y;
            if (s.pattern == Pattern::Rain)
                x = static_cast<int>(s.min_x + (s.max_x - s.min_x) * rndf());
            if (s.pattern == Pattern::Vent)
                y = s.y - rnd(2);
            if (!inside(x, y))
                continue;
            Cell& c = at(x, y);
            if (s.pattern == Pattern::Drain) {
                for (int dy = 0; dy < 8; ++dy)
                    if (inside(x, y - dy) && kind(at(x, y - dy).type) == Kind::Liquid) {
                        at(x, y - dy) = Cell{};
                        break;
                    }
                continue;
            }
            if (s.pattern == Pattern::Fountain) {
                // Lava thrown up out of a vent, landing on the slopes around it.
                if (debris_.size() < 1400)
                    debris_.push_back({static_cast<float>(x), static_cast<float>(y), (rndf() - 0.5f) * 1.3f, -1.2f - 1.3f * rndf(),
                                       make(s.mat), static_cast<uint16_t>(200)});
                continue;
            }
            if (c.type == Mat::Empty || is_light(c.type) || (s.pattern == Pattern::Vent && kind(c.type) == Kind::Liquid))
                c = make(s.mat, s.mat == Mat::Sand && scenario_ == SandScenario::SAND_ART ? static_cast<uint8_t>(s.hue | 1) : 0);
        }
    }
}

void FallingSandScene::run_events()
{
    for (auto& e : events_) {
        if (e.done || scenario_time_ < e.at)
            continue;
        e.done = true;
        if (e.kind == Event::Lightning)
            lightning();
        else
            blast();
    }
}

void FallingSandScene::lightning()
{
    // Strikes the highest plant (or the ground) and sets it alight.
    int best_x = rnd(matrix_width), best_y = matrix_height;
    for (int tries = 0; tries < 40; ++tries) {
        const int x = rnd(matrix_width);
        for (int y = 0; y < matrix_height; ++y) {
            const uint8_t t = at(x, y).type;
            if (t == Mat::Empty || is_light(t))
                continue;
            if (t == Mat::Plant && y < best_y) {
                best_x = x;
                best_y = y;
            }
            break;
        }
    }
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx) {
            const int x = best_x + dx, y = std::min(best_y, matrix_height - 1) + dy;
            if (inside(x, y) && (at(x, y).type == Mat::Plant || at(x, y).type == Mat::Empty))
                at(x, y) = make(Mat::Fire);
        }
    flash_ = 0.5f;
}

void FallingSandScene::blast()
{
    // Throws the material around a point in the pile and leaves smoke.
    int cx = 0, cy = 0;
    for (int tries = 0; tries < 60; ++tries) {
        cx = 4 + rnd(matrix_width - 8);
        cy = matrix_height / 4 + rnd(matrix_height * 3 / 4 - 4);
        // Near the surface, so the crater opens to the sky.
        if (at(cx, cy).type != Mat::Empty && !is_light(at(cx, cy).type) && is_light(at(cx, std::max(0, cy - 4)).type))
            break;
    }
    const int r = std::clamp(matrix_width / 12, 6, 14);
    for (int y = cy - r; y <= cy + r; ++y)
        for (int x = cx - r; x <= cx + r; ++x) {
            if (!inside(x, y))
                continue;
            const float dx = static_cast<float>(x - cx), dy = static_cast<float>(y - cy);
            const float d = std::sqrt(dx * dx + dy * dy);
            if (d > r)
                continue;
            Cell& c = at(x, y);
            if (c.type != Mat::Empty && !is_light(c.type) && debris_.size() < 1400) {
                const float force = 1.0f + (1.0f - d / r) * 3.2f;
                const float inv = 1.0f / std::max(1.0f, d);
                debris_.push_back({static_cast<float>(x), static_cast<float>(y), dx * inv * force + (rndf() - 0.5f) * 0.6f,
                                   dy * inv * force - 1.8f, c, static_cast<uint16_t>(80 + rnd(120))});
                c = Cell{};
            }
            if (c.type == Mat::Empty && rnd(3) == 0)
                c = make(d < r * 0.4f ? Mat::Fire : Mat::Smoke);
        }
    flash_ = 0.45f;
}

void FallingSandScene::update_debris()
{
    for (auto& p : debris_) {
        if (p.life == 0)
            continue;
        p.vx += wind_ * 0.02f;
        p.vy += 0.11f;
        const float nx = p.x + p.vx, ny = p.y + p.vy;
        const int ix = static_cast<int>(std::lround(nx)), iy = static_cast<int>(std::lround(ny));
        if (!inside(ix, iy)) {
            if (iy >= matrix_height || ix < 0 || ix >= matrix_width)
                p.life = 0;
            else {
                p.vx *= -0.45f;
                p.vy *= -0.3f;
            }
        }
        else if (is_light(at(ix, iy).type)) {
            p.x = nx;
            p.y = ny;
        }
        else {
            const int px = std::clamp(static_cast<int>(std::lround(p.x)), 0, matrix_width - 1);
            const int py = std::clamp(static_cast<int>(std::lround(p.y)), 0, matrix_height - 1);
            if (is_light(at(px, py).type))
                at(px, py) = p.cell;
            p.life = 0;
        }
        if (p.life > 0)
            --p.life;
    }
    debris_.erase(std::remove_if(debris_.begin(), debris_.end(), [](const Debris& p) { return p.life == 0; }), debris_.end());
}

void FallingSandScene::update_wind()
{
    if (!wind_enabled_->get()) {
        wind_target_ = 0;
    }
    else if (wind_until_ > 0 && scenario_time_ >= wind_until_) {
        wind_target_ = 0;
        wind_until_ = 0;
        next_gust_ = scenario_time_ + 15.0f + 25.0f * rndf();
    }
    else if (wind_until_ == 0 && scenario_time_ >= next_gust_) {
        const float strength = std::clamp(wind_strength_->get(), 0, 100) / 100.0f;
        wind_target_ = strength * (0.4f + 0.6f * rndf()) * (rnd() & 1 ? 1.0f : -1.0f);
        wind_until_ = scenario_time_ + 4.0f + 6.0f * rndf();
    }
    wind_ += (wind_target_ - wind_) * 0.04f;
}

bool FallingSandScene::can_enter(const Cell& c, const Cell& target, bool down) const
{
    if (target.type == Mat::Empty)
        return true;
    if (target.flags & 1)
        return false;
    const Kind k = kind(target.type);
    if (k == Kind::Gas || k == Kind::Flame)
        return down;
    if (k == Kind::Liquid && down)
        return def(c.type).density > def(target.type).density;
    return false;
}

void FallingSandScene::swap_cells(int x, int y, int nx, int ny)
{
    Cell& a = at(x, y);
    Cell& b = at(nx, ny);
    std::swap(a, b);
    a.flags |= 1;
    b.flags |= 1;
}

void FallingSandScene::react_and_age()
{
    static constexpr int Dx[4] = {1, -1, 0, 0}, Dy[4] = {0, 0, 1, -1};
    for (int y = 0; y < matrix_height; ++y)
        for (int x = 0; x < matrix_width; ++x) {
            Cell& c = at(x, y);
            const uint8_t t = c.type;
            if (t == Mat::Empty || t == Mat::Stone)
                continue;
            const MaterialDef& d = def(t);

            if (d.life_max > 0) {
                // Smoke thins faster at the top edge; steam condenses there.
                const int wear = y == 0 ? 3 : 1;
                if (c.life <= wear) {
                    const Mat next = (d.alt_chance && (rnd() & 255) < d.alt_chance) ? d.decay_alt : d.decay_to;
                    c = next == Mat::Empty ? Cell{} : make(next);
                    continue;
                }
                c.life = static_cast<uint8_t>(c.life - wear);
            }
            else if (d.cool_chance && (rnd() & 0xFFFF) < d.cool_chance) {
                c = make(d.decay_to);
                continue;
            }

            if (t == Mat::Plant && c.life > 0 && (rnd() & 255) < 24) {
                const int dir = rnd(5);
                const int nx = x + (dir == 0 ? -1 : dir == 1 ? 1 : 0), ny = y - 1;
                if (inside(nx, ny) && at(nx, ny).type == Mat::Empty) {
                    Cell sprout = make(Mat::Plant);
                    sprout.life = static_cast<uint8_t>(c.life - 1);
                    if (sprout.life == 0 && rnd(4) == 0)
                        sprout.flags |= 2;
                    at(nx, ny) = sprout;
                    if (rnd(6) != 0)
                        c.life = 0;
                }
            }

            const int n = static_cast<int>(rnd() & 3);
            const int nx = x + Dx[n], ny = y + Dy[n];
            if (!inside(nx, ny))
                continue;
            Cell& o = at(nx, ny);
            const int16_t r = reaction_[static_cast<size_t>(t * MatCount + o.type)];
            if (r == 0)
                continue;
            const Reaction& rule = Reactions[std::abs(r) - 1];
            if ((rnd() & 255) >= rule.chance)
                continue;
            const Mat mine = r > 0 ? rule.into_a : rule.into_b, theirs = r > 0 ? rule.into_b : rule.into_a;
            const bool quench = (t == Mat::Water && o.type == Mat::Lava) || (t == Mat::Lava && o.type == Mat::Water);
            if (mine != t)
                c = mine == Mat::Empty ? Cell{} : make(mine);
            if (theirs != o.type)
                o = theirs == Mat::Empty ? Cell{} : make(theirs);
            if (quench && rnd(4) == 0)  // boiling water off cools the lava
                (c.type == Mat::Lava ? c : o) = make(Mat::Stone);
        }
}

void FallingSandScene::move_dense()
{
    const int wind_dir = wind_ > 0.05f ? 1 : (wind_ < -0.05f ? -1 : 0);
    const uint32_t wind_chance = static_cast<uint32_t>(std::abs(wind_) * 90.0f);
    for (int y = matrix_height - 1; y >= 0; --y) {
        const bool left_first = ((step_ + static_cast<uint32_t>(y)) & 1u) == 0;
        for (int i = 0; i < matrix_width; ++i) {
            const int x = left_first ? i : matrix_width - 1 - i;
            Cell& c = at(x, y);
            if (c.flags & 1)
                continue;
            const Kind k = kind(c.type);
            if (k != Kind::Powder && k != Kind::Liquid)
                continue;
            if (c.type == Mat::Lava && rnd(2) != 0)
                continue;  // viscous
            const bool has_below = y + 1 < matrix_height;
            if (has_below) {
                const Cell& below = at(x, y + 1);
                if (can_enter(c, below, true) && (kind(below.type) != Kind::Liquid || rnd(2) == 0)) {
                    swap_cells(x, y, x, y + 1);
                    continue;
                }
                const int d0 = rnd(2) ? 1 : -1;
                bool moved = false;
                if (c.type != Mat::Soil || rnd(3) == 0)
                    for (int d : {d0, -d0})
                        if (inside(x + d, y + 1) && can_enter(c, at(x + d, y + 1), true) && is_light(at(x + d, y).type)) {
                            swap_cells(x, y, x + d, y + 1);
                            moved = true;
                            break;
                        }
                if (moved)
                    continue;
            }
            if (wind_dir != 0 && (rnd() % 100) < wind_chance && y < matrix_height * 3 / 4 && inside(x + wind_dir, y) &&
                at(x + wind_dir, y).type == Mat::Empty && (k == Kind::Liquid || rnd(3) == 0)) {
                swap_cells(x, y, x + wind_dir, y);
                continue;
            }
            if (k == Kind::Powder) {
                if (c.type == Mat::Seed && has_below) {
                    const uint8_t b = at(x, y + 1).type;
                    if ((b == Mat::Soil || b == Mat::Sand || b == Mat::Plant) && rnd(40) == 0) {
                        Cell sprout = make(Mat::Plant);
                        sprout.life = static_cast<uint8_t>(5 + rnd(14));
                        c = sprout;
                    }
                }
                continue;
            }
            // Liquid: flow sideways towards the farthest free cell in reach,
            // stopping early where it can drop.
            const int spread = def(c.type).spread;
            const int d0 = wind_dir != 0 && rnd(2) ? wind_dir : (rnd(2) ? 1 : -1);
            for (int d : {d0, -d0}) {
                int last = 0;
                for (int s = 1; s <= spread; ++s) {
                    const int nx = x + d * s;
                    if (!inside(nx, y) || at(nx, y).type != Mat::Empty)
                        break;
                    last = s;
                    if (has_below && at(nx, y + 1).type == Mat::Empty)
                        break;
                }
                if (last > 0) {
                    swap_cells(x, y, x + d * last, y);
                    break;
                }
            }
        }
    }
}

void FallingSandScene::move_light()
{
    const int wind_dir = wind_ > 0.05f ? 1 : (wind_ < -0.05f ? -1 : 0);
    for (int y = 0; y < matrix_height; ++y) {
        const bool left_first = ((step_ + static_cast<uint32_t>(y)) & 1u) != 0;
        for (int i = 0; i < matrix_width; ++i) {
            const int x = left_first ? i : matrix_width - 1 - i;
            Cell& c = at(x, y);
            if (c.flags & 1)
                continue;
            const Kind k = kind(c.type);
            if (k != Kind::Gas && k != Kind::Flame)
                continue;
            if (k == Kind::Flame && rnd(2) == 0)
                continue;  // flames flicker in place half the time
            if (y > 0) {
                const Cell& up = at(x, y - 1);
                if (up.type == Mat::Empty || (kind(up.type) == Kind::Liquid && !(up.flags & 1) && rnd(8) == 0)) {
                    swap_cells(x, y, x, y - 1);
                    continue;
                }
            }
            const int d = wind_dir != 0 && rnd(3) != 0 ? wind_dir : (rnd(2) ? 1 : -1);
            if (y > 0 && inside(x + d, y - 1) && at(x + d, y - 1).type == Mat::Empty) {
                swap_cells(x, y, x + d, y - 1);
                continue;
            }
            if (inside(x + d, y) && at(x + d, y).type == Mat::Empty)
                swap_cells(x, y, x + d, y);
        }
    }
}

// ------------------------------------------------------------------ drawing

void FallingSandScene::update_glow()
{
    std::fill(glow_.begin(), glow_.end(), 0.0f);
    for (int y = 0; y < matrix_height; ++y)
        for (int x = 0; x < matrix_width; ++x) {
            const uint8_t g = def(at(x, y).type).glow;
            if (g)
                glow_[static_cast<size_t>((y / 4) * glow_w_ + x / 4)] += g * (1.0f / (255.0f * 16.0f));
        }
    // Two box blurs spread the light a few cells around the source.
    for (int pass = 0; pass < 2; ++pass) {
        for (int y = 0; y < glow_h_; ++y)
            for (int x = 0; x < glow_w_; ++x) {
                float sum = 0;
                int n = 0;
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dx = -1; dx <= 1; ++dx) {
                        const int gx = x + dx, gy = y + dy;
                        if (gx < 0 || gy < 0 || gx >= glow_w_ || gy >= glow_h_)
                            continue;
                        sum += glow_[static_cast<size_t>(gy * glow_w_ + gx)];
                        ++n;
                    }
                glow_tmp_[static_cast<size_t>(y * glow_w_ + x)] = sum / static_cast<float>(n);
            }
        std::swap(glow_, glow_tmp_);
    }
}

void FallingSandScene::compose(rgb_matrix::FrameCanvas* canvas)
{
    update_glow();
    const int W = matrix_width, H = matrix_height;
    const uint32_t shimmer_t = step_ / 5, flicker_t = step_ / 2;
    for (int y = 0; y < H; ++y) {
        const float v = static_cast<float>(y) / static_cast<float>(std::max(1, H - 1));
        const int sky_r = lerp8(sky_top_[0], sky_bottom_[0], v), sky_g = lerp8(sky_top_[1], sky_bottom_[1], v),
                  sky_b = lerp8(sky_top_[2], sky_bottom_[2], v);
        const float gy = (static_cast<float>(y) + 0.5f) / 4.0f - 0.5f;
        const int gy0 = std::clamp(static_cast<int>(std::floor(gy)), 0, glow_h_ - 1), gy1 = std::min(glow_h_ - 1, gy0 + 1);
        const float fy = std::clamp(gy - static_cast<float>(gy0), 0.0f, 1.0f);
        for (int x = 0; x < W; ++x) {
            const Cell& c = at(x, y);
            const MaterialDef& d = def(c.type);
            const float var = (static_cast<float>(c.shade) - 128.0f) / 128.0f * d.variation;
            float r = d.r + var, g = d.g + var, b = d.b + var;
            float alpha = 1.0f;
            const Kind ck = kind(c.type);
            if ((ck == Kind::Powder || (ck == Kind::Liquid && c.type != Mat::Lava)) && y > 0 && y + 1 < H && is_light(at(x, y + 1).type) &&
                is_light(at(x, y - 1).type))
                alpha = 0.55f;  // a grain or drop in mid-air: keep falling streams quieter than the deposits
            switch (c.type) {
                case Mat::Stone:
                    if (scenario_ == SandScenario::GLACIER && ((y * 2 + x) / 9) % 4 == 0) {
                        r *= 0.86f, g *= 0.87f, b *= 0.9f;  // darker rock strata
                    }
                    break;
                case Mat::Empty:
                    alpha = 0.0f;
                    break;
                case Mat::Water:
                case Mat::Acid: {
                    const float s = static_cast<float>(hash3(static_cast<uint32_t>(x), static_cast<uint32_t>(y), shimmer_t) & 255) / 255.0f;
                    const bool surface = y > 0 && is_light(at(x, y - 1).type);
                    const float k = (surface ? 1.35f : 0.88f) + 0.16f * s;
                    r *= k;
                    g *= k;
                    b *= k;
                    break;
                }
                case Mat::Lava: {
                    const float s = static_cast<float>(hash3(static_cast<uint32_t>(x), static_cast<uint32_t>(y), flicker_t) & 255) / 255.0f;
                    r *= 0.85f + 0.2f * s;
                    g *= 0.7f + 0.6f * s;
                    break;
                }
                case Mat::Fire: {
                    const float life = static_cast<float>(c.life) / 22.0f;
                    r = 255;
                    g = 70 + 170 * life;
                    b = 20 + 60 * life * life;
                    break;
                }
                case Mat::Smoke:
                    alpha = 0.65f * std::min(1.0f, c.life / 60.0f);
                    break;
                case Mat::Steam:
                    alpha = 0.55f * std::min(1.0f, c.life / 70.0f);
                    break;
                case Mat::Sand:
                    if (c.life) {
                        uint8_t rr, gg, bb;
                        color::hsv_to_rgb(c.life * 360.0f / 255.0f, 0.62f, 0.62f + 0.3f * (c.shade / 255.0f), rr, gg, bb);
                        r = rr, g = gg, b = bb;
                    }
                    else if (scenario_ == SandScenario::GLACIER) {
                        const float snow = 190.0f + 50.0f * (c.shade / 255.0f);  // snow
                        r = snow, g = snow + 6, b = std::min(255.0f, snow + 18);
                    }
                    if ((hash3(static_cast<uint32_t>(x), static_cast<uint32_t>(y), step_ / 9) & 1023) == 0)
                        r = std::min(255.0f, r * 1.5f), g = std::min(255.0f, g * 1.5f), b = std::min(255.0f, b * 1.5f);
                    break;
                case Mat::Plant:
                    if (c.flags & 2) {
                        const bool pink = c.shade & 1;
                        r = pink ? 236 : 245, g = pink ? 110 : 206, b = pink ? 170 : 60;
                    }
                    else if (c.life) {
                        r = 96, g = 206, b = 80;
                    }
                    break;
                default:
                    break;
            }
            // Warm light from lava and fire.
            const float gx = (static_cast<float>(x) + 0.5f) / 4.0f - 0.5f;
            const int gx0 = std::clamp(static_cast<int>(std::floor(gx)), 0, glow_w_ - 1), gx1 = std::min(glow_w_ - 1, gx0 + 1);
            const float fx = std::clamp(gx - static_cast<float>(gx0), 0.0f, 1.0f);
            const float g00 = glow_[static_cast<size_t>(gy0 * glow_w_ + gx0)], g10 = glow_[static_cast<size_t>(gy0 * glow_w_ + gx1)];
            const float g01 = glow_[static_cast<size_t>(gy1 * glow_w_ + gx0)], g11 = glow_[static_cast<size_t>(gy1 * glow_w_ + gx1)];
            const float light = (g00 + (g10 - g00) * fx) + ((g01 + (g11 - g01) * fx) - (g00 + (g10 - g00) * fx)) * fy;
            float outr = sky_r + (r - sky_r) * alpha, outg = sky_g + (g - sky_g) * alpha, outb = sky_b + (b - sky_b) * alpha;
            const float lk = std::min(1.0f, light) * (alpha >= 1.0f && kind(c.type) == Kind::Solid ? 90.0f : 150.0f);
            outr += lk;
            outg += lk * 0.42f;
            outb += lk * 0.12f;
            if (flash_ > 0) {
                outr += 140 * flash_;
                outg += 140 * flash_;
                outb += 160 * flash_;
            }
            uint8_t* px = &frame_rgb_[static_cast<size_t>((y * W + x) * 3)];
            px[0] = static_cast<uint8_t>(std::clamp(outr, 0.0f, 255.0f));
            px[1] = static_cast<uint8_t>(std::clamp(outg, 0.0f, 255.0f));
            px[2] = static_cast<uint8_t>(std::clamp(outb, 0.0f, 255.0f));
        }
    }
    for (const auto& p : debris_) {
        const int x = static_cast<int>(std::lround(p.x)), y = static_cast<int>(std::lround(p.y));
        if (!inside(x, y))
            continue;
        const MaterialDef& d = def(p.cell.type);
        uint8_t* px = &frame_rgb_[static_cast<size_t>((y * W + x) * 3)];
        px[0] = d.r, px[1] = d.g, px[2] = d.b;
    }

    if (fade_ > 0 && fade_from_.size() == frame_rgb_.size()) {
        const float k = std::clamp(fade_ / FadeSeconds, 0.0f, 1.0f);
        const float e = k * k * (3.0f - 2.0f * k);
        const float dip = 1.0f - 2.4f * k * (1.0f - k);  // dark midpoint so the two silhouettes don't overlap
        for (size_t i = 0; i < frame_rgb_.size(); ++i)
            frame_rgb_[i] = static_cast<uint8_t>((frame_rgb_[i] + (static_cast<float>(fade_from_[i]) - frame_rgb_[i]) * e) * dip);
    }
    canvas->SetRGB(0, 0, W, H, frame_rgb_.data());
}

bool FallingSandScene::render(rgb_matrix::FrameCanvas* canvas)
{
    if (cells_.size() != static_cast<size_t>(matrix_width * matrix_height))
        initialize(matrix_width, matrix_height);
    const double dt = frame_context().delta_seconds;
    simulation_.advance(dt, [&](double) {
        step();
        if (scenario_time_ >= reset_at_) {
            compose(canvas);  // keep the last frame of this scenario for the cross-fade
            start_scenario(false);
        }
    });
    fade_ = std::max(0.0f, fade_ - static_cast<float>(dt));
    flash_ = std::max(0.0f, flash_ - static_cast<float>(dt) * 2.5f);
    compose(canvas);
    wait_until_next_frame();
    return true;
}

Scenes::SceneDescriptor FallingSandScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "particle-physics";
    d.tags = {"generative", "organic", "particles", "physics", "flow"};
    d.intensity = 0.50f;
    d.motion = 0.48f;
    d.music_affinity = 0.18f;
    d.performance_cost = 0.68f;
    d.variants = {
        {"zen",
         "Zen sand",
         "Layers of coloured sand and a trickle of water settling without sudden effects",
         {{"scenario", "SAND_ART"},
          {"emitters", 2},
          {"spawn_rate", 1},
          {"water", true},
          {"wind", false},
          {"explosions", false},
          {"reset_fill_percent", 68}},
         {"calm", "organic", "minimal"},
         0.28f,
         0.30f,
         0.08f,
         0.55f},
        {"tide",
         "Particle tide",
         "Changing material worlds (volcano, garden, refinery, glacier, sand art) with a restrained wind",
         {{"emitters", 3}, {"spawn_rate", 2}, {"water", true}, {"wind", true}, {"wind_strength", 35}, {"explosions", false}},
         {"flow", "organic"},
         0.48f,
         0.52f,
         0.14f,
         0.66f},
        {"storm",
         "Particle storm",
         "Busy material worlds with stronger wind and occasional blasts",
         {{"emitters", 5},
          {"spawn_rate", 3},
          {"water", true},
          {"wind", true},
          {"wind_strength", 78},
          {"explosions", true},
          {"explosion_frequency", 18}},
         {"energetic", "particles", "dense"},
         0.78f,
         0.80f,
         0.22f,
         0.78f},
    };
    Scenes::set_off_by_default(d, {"storm"});
    return d;
}

std::unique_ptr<Scenes::Scene> FallingSandSceneWrapper::create()
{
    return std::make_unique<FallingSandScene>();
}
