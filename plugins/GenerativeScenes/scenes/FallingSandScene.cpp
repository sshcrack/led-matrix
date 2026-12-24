#include "FallingSandScene.h"

#include <shared/matrix/utils/color.h>

#include <algorithm>
#include <cmath>
#include <random>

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
    /* Water */ {Kind::Liquid, 10, 7, 0, 0, Mat::Empty, Mat::Empty, 0, 0, 30, 96, 210, 10, 0},
    /* Oil   */ {Kind::Liquid, 8, 3, 0, 0, Mat::Empty, Mat::Empty, 0, 0, 104, 70, 28, 8, 0},
    /* Lava  */ {Kind::Liquid, 14, 1, 0, 0, Mat::Stone, Mat::Empty, 0, 130, 255, 98, 18, 30, 200},
    /* Ice   */ {Kind::Solid, 255, 0, 0, 0, Mat::Empty, Mat::Empty, 0, 0, 120, 172, 210, 14, 0},
    /* Plant */ {Kind::Solid, 255, 0, 0, 0, Mat::Empty, Mat::Empty, 0, 0, 46, 152, 58, 26, 0},
    /* Seed  */ {Kind::Powder, 6, 0, 0, 0, Mat::Empty, Mat::Empty, 0, 0, 176, 144, 72, 16, 0},
    /* Fire  */ {Kind::Flame, 0, 0, 6, 22, Mat::Smoke, Mat::Empty, 170, 0, 255, 190, 60, 0, 255},
    /* Smoke */ {Kind::Gas, 2, 0, 30, 90, Mat::Empty, Mat::Empty, 0, 0, 74, 72, 80, 8, 0},
    /* Steam */ {Kind::Gas, 1, 0, 40, 110, Mat::Water, Mat::Empty, 150, 0, 196, 206, 220, 8, 0},
    /* Acid  */ {Kind::Liquid, 11, 3, 0, 0, Mat::Empty, Mat::Empty, 0, 0, 150, 232, 52, 18, 40},
    /* Dune  */ {Kind::Solid, 255, 0, 0, 0, Mat::Empty, Mat::Empty, 0, 0, 214, 168, 104, 12, 0},
    /* Castle*/ {Kind::Solid, 255, 0, 0, 0, Mat::Empty, Mat::Empty, 0, 0, 240, 194, 124, 0, 0},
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
    {Mat::Water, Mat::Castle, 9, Mat::Water, Mat::Sand},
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

float smooth(float lo, float hi, float v)
{
    const float t = std::clamp((v - lo) / (hi - lo), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

bool endless(SandScenario s)
{
    return s == SandScenario::CASCADE || s == SandScenario::REFINERY || s == SandScenario::BEACH || s == SandScenario::VOLCANO;
}
}  // namespace

// ------------------------------------------------------------------ setup

void FallingSandScene::register_properties()
{
    scenario_prop_->label("Scenario")
        .description("Which world to build; Auto moves through all of them. Refinery is the cascade with burning oil.")
        .group("Material");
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
    backdrop_ = frame_rgb_;
    rock_tone_.assign(cells_.size(), 128);
    castle_.assign(cells_.size(), 0);
    depth_.assign(static_cast<size_t>(width), 0);
    foam_.assign(static_cast<size_t>(width), 0.0f);
    bed_.assign(static_cast<size_t>(width), 0);
    last_scenario_ = -1;
    played_ = 0;
    fade_ = 0;
    simulation_.reset();
    ready_ = false;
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

void FallingSandScene::set_look(Rgb rock, Rgb water_top, Rgb water_deep)
{
    rock_ = rock;
    water_top_ = water_top;
    water_deep_ = water_deep;
}

void FallingSandScene::tint(int x, int y, Rgb color, float amount)
{
    if (!inside(x, y))
        return;
    uint8_t* p = &backdrop_[static_cast<size_t>(index(x, y) * 3)];
    const float k = std::clamp(amount, 0.0f, 1.0f);
    for (size_t c = 0; c < 3; ++c)
        p[c] = static_cast<uint8_t>(std::clamp(static_cast<float>(p[c]) + (color[c] - static_cast<float>(p[c])) * k, 0.0f, 255.0f));
}

void FallingSandScene::paint_sky(Rgb top, Rgb middle, Rgb low, float horizon)
{
    for (int y = 0; y < matrix_height; ++y) {
        const float v = std::min(1.0f, static_cast<float>(y) / (static_cast<float>(matrix_height) * horizon));
        const Rgb &a = v < 0.55f ? top : middle, &b = v < 0.55f ? middle : low;
        const float t = v < 0.55f ? v / 0.55f : (v - 0.55f) / 0.45f;
        for (int x = 0; x < matrix_width; ++x) {
            // A little ordered noise keeps the gradient from showing bands.
            const float k = std::clamp(
                t + (static_cast<float>(hash3(static_cast<uint32_t>(x), static_cast<uint32_t>(y), 21) & 15u) - 7.5f) * 0.004f, 0.0f, 1.0f);
            tint(x, y, {a[0] + (b[0] - a[0]) * k, a[1] + (b[1] - a[1]) * k, a[2] + (b[2] - a[2]) * k}, 1.0f);
        }
    }
}

void FallingSandScene::paint_sun(float x, float y, float radius, Rgb color)
{
    for (int py = 0; py < matrix_height; ++py)
        for (int px = 0; px < matrix_width; ++px) {
            const float dx = static_cast<float>(px) + 0.5f - x, dy = static_cast<float>(py) + 0.5f - y;
            const float d = std::sqrt(dx * dx + dy * dy);
            const float disc = 1.0f - smooth(radius - 0.7f, radius + 0.7f, d);
            const float halo = 0.55f * std::exp(-std::max(0.0f, d - radius) / (radius * 1.7f));
            tint(px, py, color, std::max(disc, halo));
        }
}

void FallingSandScene::paint_ridge(float y, float roughness, float phase, Rgb crest, Rgb foot, bool mesa)
{
    for (int x = 0; x < matrix_width; ++x) {
        const float u = static_cast<float>(x) * 128.0f / static_cast<float>(matrix_width);
        float h = std::sin(u * 0.047f + phase) + 0.5f * std::sin(u * 0.113f + phase * 2.1f) + 0.22f * std::sin(u * 0.31f + phase * 3.7f);
        if (mesa)
            h = 1.9f * smooth(-0.05f, 0.22f, h) - 0.7f;  // flat tops, steep sides
        const int top = sy(y - h * roughness);
        for (int py = std::max(0, top); py < matrix_height; ++py) {
            const float t = std::min(1.0f, static_cast<float>(py - top) / static_cast<float>(std::max(1, sy(34))));
            const float tone = mesa ? 0.90f + 0.10f * static_cast<float>((py - top) / 3 % 2) : 1.0f;
            const float rim = py == top ? 1.18f : 1.0f;
            tint(x, py,
                 {(crest[0] + (foot[0] - crest[0]) * t) * tone * rim, (crest[1] + (foot[1] - crest[1]) * t) * tone * rim,
                  (crest[2] + (foot[2] - crest[2]) * t) * tone * rim},
                 1.0f);
        }
    }
}

void FallingSandScene::paint_palm(float x, float y, float height)
{
    float cx = x, cy = y;
    const int segments = static_cast<int>(height);
    for (int i = 0; i < segments; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(segments);
        cx = x - 7.0f * t * t;
        cy = y - static_cast<float>(i);
        const bool ring = i % 4 == 0;
        const int half = t < 0.25f ? 1 : 0;
        for (int dx = -half; dx <= 1; ++dx)
            tint(static_cast<int>(cx) + dx, static_cast<int>(cy),
                 dx <= 0 ? Rgb{ring ? 96.0f : 156.0f, ring ? 60.0f : 104.0f, 58} : Rgb{74, 44, 40}, 1.0f);
    }
    constexpr float Fronds[][2] = {{-1.0f, -0.35f}, {-0.75f, -0.9f}, {-0.1f, -1.15f}, {0.6f, -0.95f},
                                   {1.0f, -0.40f},  {-0.85f, 0.15f}, {0.85f, 0.15f}};
    for (const auto& f : Fronds) {
        const float reach = height * 0.44f;
        for (float t = 0.0f; t < 1.0f; t += 0.035f) {
            const float fx = cx + f[0] * reach * t, fy = cy + f[1] * reach * t + reach * 0.85f * t * t;
            const int leaf = static_cast<int>(1.0f + 3.2f * t * (1.0f - t) * 2.0f);
            for (int k = 0; k <= leaf; ++k) {
                const float light = 1.0f - 0.20f * static_cast<float>(k) - (f[0] > 0 ? 0.18f : 0.0f);
                tint(static_cast<int>(fx), static_cast<int>(fy) + k, {68 * light, 158 * light, 66 * light}, 1.0f);
            }
        }
    }
    for (const int dx : {-1, 1}) tint(static_cast<int>(cx) + dx, static_cast<int>(cy) + 2, {146, 82, 40}, 1.0f);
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
                at(cx, y).flags |= Flower;
        }
        if (i > height / 2 && rnd(5) == 0)
            cx += rnd(2) ? 1 : -1;
    }
}

void FallingSandScene::bush(int x, int base_y, int radius)
{
    // Overlapping leaf balls, lit from the upper left, with a few flowers.
    const int bx[3] = {x, x - radius, x + radius}, by[3] = {base_y - radius, base_y - radius / 2, base_y - radius / 2};
    const int br[3] = {radius, std::max(2, radius * 2 / 3), std::max(2, radius * 2 / 3)};
    for (const int k : {1, 2, 0})
        for (int dy = -br[k]; dy <= br[k]; ++dy)
            for (int dx = -br[k]; dx <= br[k]; ++dx) {
                const int px = bx[k] + dx, py = by[k] + dy;
                const float d = static_cast<float>(dx * dx + dy * dy) / static_cast<float>(br[k] * br[k]);
                if (d > 1.05f || !inside(px, py) || (at(px, py).type != Mat::Empty && at(px, py).type != Mat::Plant) ||
                    (d > 0.7f && rnd(4) == 0))
                    continue;
                put(px, py, Mat::Plant);
                Cell& c = at(px, py);
                c.shade = static_cast<uint8_t>(std::clamp(132 - (dx + 2 * dy) * 46 / br[k] + rnd(50) - 25, 0, 255));
                if (dy < 0 && rnd(17) == 0)
                    c.flags |= Flower;
            }
}

void FallingSandScene::vine(int x, int y, int length)
{
    for (int i = 0; i < length; ++i) {
        for (int dx = 0; dx <= (i % 3 == 1 ? 1 : 0); ++dx)
            if (inside(x + dx, y + i) && at(x + dx, y + i).type != Mat::Water) {
                put(x + dx, y + i, Mat::Plant);
                at(x + dx, y + i).shade = static_cast<uint8_t>(200 - i * 100 / std::max(1, length) - dx * 60);
            }
        if (rnd(4) == 0)
            x += rnd(2) ? 1 : -1;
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
        // Every world once, in random order, before any repeats. REFINERY is a
        // darker cascade and only plays when chosen.
        constexpr uint16_t Worlds = 0xFEu & ~(1u << static_cast<int>(SandScenario::REFINERY));
        if ((played_ & Worlds) == Worlds)
            played_ = 0;
        do {
            pick = 1 + rnd(7);
        } while (!(Worlds & (1u << pick)) || (played_ & (1u << pick)) || pick == last_scenario_);
        if (first && frame_context().deterministic)
            pick = static_cast<int>(SandScenario::CASCADE);  // the preview shows the signature world
        played_ |= static_cast<uint16_t>(1u << pick);
    }
    last_scenario_ = pick;
    scenario_ = static_cast<SandScenario>(pick);
    settle_at_ = 72.0f + 8.0f * rndf();
    reset_at_ = settle_at_ + 16.0f;
    if (endless(scenario_)) {
        settle_at_ = 1e9f;
        reset_at_ = scenario_prop_->get().get() == SandScenario::AUTO ? 150.0f : 1e9f;
    }
    std::fill(foam_.begin(), foam_.end(), 0.0f);
    std::fill(castle_.begin(), castle_.end(), uint8_t{0});
    motes_.fill({});
    bolt_time_ = 0;
    next_bolt_ = 5.0f;
    next_burst_ = 5.5f;
    for (int y = 0; y < matrix_height; ++y)
        for (int x = 0; x < matrix_width; ++x) {
            // Soft, folded strata with patches and the odd slanting crack; the
            // volcano's follow the slope of the cone instead.
            const auto fx = static_cast<float>(x), fy = static_cast<float>(y);
            const float lean = scenario_ == SandScenario::VOLCANO
                                   ? -1.15f * std::sqrt((fx - static_cast<float>(sx(62))) * (fx - static_cast<float>(sx(62))) + 260.0f)
                                   : 0.0f;
            const float warp = fy + lean + 2.4f * std::sin(fx * 0.055f + 1.0f) + 1.1f * std::sin(fx * 0.17f);
            float tone = 122.0f + 15.0f * std::sin(warp * 0.62f) + 10.0f * std::sin(warp * 0.27f + 2.0f) + 6.0f * std::sin(warp * 1.7f);
            tone += 8.0f * std::sin(fx * 0.23f + fy * 0.11f) * std::sin(fx * 0.09f - fy * 0.19f);
            const float crack = std::abs(std::sin(fx * 0.105f + 1.7f * std::sin(fy * 0.075f)));
            if (crack < 0.035f && std::sin(fy * 0.13f + fx * 0.05f) > 0.1f)
                tone -= 30.0f;
            tone += static_cast<float>(hash3(static_cast<uint32_t>(x), static_cast<uint32_t>(y), 3) % 13u) - 6.0f;
            rock_tone_[static_cast<size_t>(index(x, y))] = static_cast<uint8_t>(std::clamp(tone, 40.0f, 200.0f));
        }

    switch (scenario_) {
        case SandScenario::VOLCANO:
            gen_volcano();
            break;
        case SandScenario::GARDEN:
            gen_garden();
            break;
        case SandScenario::REFINERY:
            gen_cascade(true);
            break;
        case SandScenario::CASCADE:
            gen_cascade(false);
            break;
        case SandScenario::BEACH:
            gen_beach();
            break;
        case SandScenario::GLACIER:
            gen_glacier();
            break;
        default:
            gen_sand_art();
            break;
    }

    if (explosions_enabled_->get() && !endless(scenario_)) {
        const int frequency = std::clamp(explosion_frequency_->get(), 0, 100);
        const int blasts = frequency <= 0 ? 0 : 1 + frequency / 30 + (rnd(100) < frequency ? 1 : 0);
        for (int i = 0; i < blasts; ++i) events_.push_back({Event::Blast, 32.0f + (settle_at_ - 36.0f) * rndf()});
    }

    // Start a little into the build-up with the terrain settled, so the
    // scene looks complete from its first frames.
    // Streams are placed in mid-fall instead of being simulated from the top,
    // which would hold up the first frame on the Pi.
    scenario_time_ = 0;
    for (const auto& s : sources_)
        if (s.on <= 0.0f && (s.pattern == Pattern::Spout || s.pattern == Pattern::Drip || s.pattern == Pattern::Rain))
            fill_stream(s);
    if (scenario_ == SandScenario::BEACH) {
        Source pour;
        pour.x = pour_x_;
        pour.width = 2;
        pour.rate = 3.0f;
        fill_stream(pour);
    }
    for (int i = 0; i < 20; ++i) step();
}

void FallingSandScene::gen_volcano()
{
    // A cone in a night storm. The crater lake feeds rivers that wind down the
    // face and over the flanks into a lava lake, which drains at its level.
    const int W = matrix_width, H = matrix_height;
    set_look({92, 66, 78}, {110, 180, 210}, {20, 60, 110});
    paint_sky({20, 14, 48}, {66, 26, 72}, {214, 70, 48}, 0.80f);
    const float cx = static_cast<float>(sx(62));
    // The ash plume leans with the storm, lit from below.
    for (int k = 0; k < 26; ++k) {
        const float t = static_cast<float>(k) / 25.0f;
        const float px = cx + static_cast<float>(sx(1)) * (46.0f * t * t + 8.0f * rndf() - 4.0f);
        const float py = static_cast<float>(sy(36.0f - 30.0f * t + 6.0f * rndf()));
        const float r = static_cast<float>(sy(6.0f + 11.0f * t));
        for (int y = static_cast<int>(py - r); y <= static_cast<int>(py + r); ++y)
            for (int x = static_cast<int>(px - r); x <= static_cast<int>(px + r); ++x) {
                const float dx = (static_cast<float>(x) - px) / r, dy = (static_cast<float>(y) - py) / r;
                const float d = dx * dx + dy * dy;
                if (d > 1.0f)
                    continue;
                const float fire = std::max(0.0f, dy + 0.2f) * (1.0f - t);
                const float cool = std::max(0.0f, -dy - dx) * 26.0f;
                tint(x, y, {52 + 170 * fire + cool, 38 + 56 * fire + cool, 62 + 14 * fire + cool * 1.4f}, 0.85f * (1.0f - d * 0.5f));
            }
    }
    paint_ridge(92, 9, 2.0f + rndf(), {58, 26, 58}, {96, 34, 46}, false);

    const int crater = sy(43);
    const float p1 = rndf() * 6.0f, p2 = rndf() * 6.0f;
    const int lake = sy(112);
    for (int x = 0; x < W; ++x) {
        const float dist = std::abs(static_cast<float>(x) - cx) * 128.0f / static_cast<float>(W);
        float y = 43.0f + 82.0f * (1.0f - std::exp(-std::max(0.0f, dist - 7.0f) / 40.0f)) + 12.0f * smooth(40.0f, 60.0f, dist) +
                  1.2f * std::sin(static_cast<float>(x) * 0.35f + p1) + 0.8f * std::sin(static_cast<float>(x) * 0.83f + p2);
        if (dist < 6.5f)
            y = 53.0f + dist * 0.3f;
        fill_column(x, sy(y), H - 1, Mat::Stone);
    }
    // Hot, dark rock shows wherever a channel runs dry.
    for (int y = crater; y < H; ++y)
        for (int x = 0; x < W; ++x)
            if (at(x, y).type == Mat::Stone)
                tint(x, y, {74, 24, 26}, 1.0f);
    // Rivers down the face: winding channels cut into the cone.
    const auto carve = [&](float x, float drift, float wind, float width) {
        const int from = crater + sy(8);
        for (int y = from; y < H - 2; ++y) {
            const float t = static_cast<float>(y - from) / static_cast<float>(H - from);
            const float px = cx + static_cast<float>(sx(1)) * (x + drift * std::pow(t, 0.8f) + wind * t * std::sin(t * 9.0f + x));
            const float half = width * (0.65f + 0.7f * t) * 0.5f;
            for (int k = static_cast<int>(px - half); k <= static_cast<int>(px + half); ++k)
                if (inside(k, y))
                    at(k, y) = make(Mat::Lava);
        }
    };
    carve(-3.0f, -23.0f, 5.0f, 4.5f);
    carve(2.0f, 9.0f, 9.0f, 5.0f);
    carve(4.0f, 38.0f, 6.0f, 3.5f);
    // A foreground of scorched rock with burnt trees.
    for (int x = 0; x < W; ++x) {
        const int top =
            H - 5 - static_cast<int>(3.0f * std::sin(static_cast<float>(x) * 0.07f + p2) + 1.5f * std::sin(static_cast<float>(x) * 0.29f));
        fill_column(x, top, H - 1, Mat::Stone);
    }
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
            if (at(x, y).type == Mat::Empty &&
                (y >= lake || (y > crater + sy(3) && std::abs(static_cast<float>(x) - cx) < static_cast<float>(sx(6)))))
                put(x, y, Mat::Lava);

    const auto left = static_cast<float>(cx - static_cast<float>(sx(5))), right = static_cast<float>(cx + static_cast<float>(sx(5)));
    add_source(Mat::Lava, Pattern::Level, 0, crater + sy(3), 1, 16.0f, 0, 1e9f, left, right);
    // Each river is also fed at its head, so it never runs dry.
    for (const auto& [x, rate] : {std::pair{-3.0f, 2.4f}, std::pair{2.0f, 3.0f}, std::pair{4.0f, 2.2f}}) {
        const float head = cx + static_cast<float>(sx(1)) * x;
        add_source(Mat::Lava, Pattern::Spout, head, crater + sy(11), 1, rate, 0, 1e9f, head, head);
    }
    // Lava slops over both sides of the rim.
    add_source(Mat::Lava, Pattern::Spout, cx - static_cast<float>(sx(9)), crater + 1, 1, 0.7f, 0, 1e9f, cx - static_cast<float>(sx(9)),
               cx - static_cast<float>(sx(9)));
    add_source(Mat::Lava, Pattern::Spout, cx + static_cast<float>(sx(9)), crater + 1, 1, 0.7f, 0, 1e9f, cx + static_cast<float>(sx(9)),
               cx + static_cast<float>(sx(9)));
    add_source(Mat::Lava, Pattern::Level, 0, lake, 1, 7.0f, 0, 1e9f, 0, static_cast<float>(sx(29)));
    add_source(Mat::Lava, Pattern::Level, 0, lake, 1, 7.0f, 0, 1e9f, static_cast<float>(sx(101)), static_cast<float>(W - 1));
    add_source(Mat::Lava, Pattern::Fountain, cx, crater, sx(2), 0.45f, 0, 1e9f);
}

void FallingSandScene::run_volcano()
{
    const float strength = explosions_enabled_->get() ? static_cast<float>(std::clamp(explosion_frequency_->get(), 0, 100)) / 100.0f : 0.0f;
    const auto cx = static_cast<float>(sx(62)), top = static_cast<float>(sy(42));
    if (scenario_time_ >= next_burst_) {
        // An eruption throws a fan of lava onto the slopes.
        next_burst_ = scenario_time_ + (16.0f - 9.0f * strength) * (0.7f + 0.6f * rndf());
        const int count = 70 + static_cast<int>(120.0f * strength);
        for (int i = 0; i < count && debris_.size() < 1400; ++i)
            debris_.push_back(
                {cx + static_cast<float>(rnd(sx(8)) - sx(4)), top, (rndf() - 0.5f) * 2.6f, -1.2f - 2.0f * rndf(), make(Mat::Lava), 220});
        flash_ = std::max(flash_, 0.12f);
    }
    if (scenario_time_ >= next_bolt_) {
        next_bolt_ = scenario_time_ + 8.0f + 9.0f * rndf();
        bolt_time_ = 0.45f;
        bolt_points_ = 9 + rnd(8);
        float x = static_cast<float>(sx(76.0f + 38.0f * rndf())), y = static_cast<float>(sy(6));
        for (int i = 0; i < bolt_points_; ++i) {
            bolt_[static_cast<size_t>(i)] = {static_cast<int16_t>(x), static_cast<int16_t>(y)};
            x += (rndf() - 0.42f) * 8.0f;
            y += 3.0f + 2.5f * rndf();
        }
        flash_ = std::max(flash_, 0.16f);
    }
    for (auto& m : motes_) {
        if (m.life <= 0.0f) {
            if (rnd(30) != 0)
                continue;
            m = {cx + static_cast<float>(rnd(sx(90)) - sx(45)), static_cast<float>(sy(60.0f + 50.0f * rndf())), 0.1f,
                 -0.25f - 0.3f * rndf(), 3.0f + 3.0f * rndf()};
        }
        m.life -= StepSeconds;
        m.vx += (0.35f + wind_ * 0.6f - m.vx) * 0.02f + (rndf() - 0.5f) * 0.05f;
        m.x += m.vx;
        m.y += m.vy;
    }
}

void FallingSandScene::gen_garden()
{
    set_look({112, 98, 92}, {96, 190, 220}, {20, 74, 132});
    paint_sky({22, 44, 104}, {92, 120, 170}, {236, 164, 130}, 0.62f);
    paint_ridge(66, 7, rndf() * 6.0f, {74, 84, 126}, {112, 112, 140}, false);
    paint_ridge(78, 5, rndf() * 6.0f, {36, 72, 78}, {52, 92, 84}, false);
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

void FallingSandScene::gen_cascade(bool oil)
{
    // A desert canyon: a river drops over the left cliff into a ledge pool and
    // on into the lagoon, while sand pours off the right cliff onto a dune.
    // The lagoon is skimmed at its level and the dune's toe is washed away, so
    // both falls can run for ever.
    const int W = matrix_width, H = matrix_height;
    const float p1 = rndf() * 6.0f, p2 = rndf() * 6.0f;
    if (oil) {
        set_look({122, 84, 92}, {110, 190, 214}, {22, 70, 116});
        paint_sky({24, 18, 58}, {112, 44, 92}, {240, 110, 74}, 0.5f);
        paint_sun(static_cast<float>(sx(78)), static_cast<float>(sy(46)), static_cast<float>(sy(9)), {255, 190, 110});
        paint_ridge(54, 8, 1.0f + p1 * 0.1f, {112, 46, 84}, {74, 32, 66}, true);
        paint_ridge(74, 7, 4.0f + p2 * 0.1f, {74, 32, 62}, {44, 22, 50}, true);
    }
    else {
        set_look({204, 98, 58}, {112, 226, 214}, {8, 92, 134});
        paint_sky({36, 92, 176}, {104, 164, 208}, {255, 214, 160}, 0.5f);
        paint_sun(static_cast<float>(sx(78)), static_cast<float>(sy(26)), static_cast<float>(sy(6)), {255, 240, 196});
        paint_ridge(52, 9, 2.6f + p1 * 0.1f, {214, 138, 122}, {202, 120, 104}, true);
        paint_ridge(66, 9, 5.3f + p2 * 0.1f, {176, 88, 80}, {104, 50, 66}, true);
        paint_palm(static_cast<float>(sx(14)), static_cast<float>(sy(41)), static_cast<float>(sy(27)));
    }

    const int river = sy(42), ledge = sy(75), water = sy(104), bed = sy(117), toe = sx(82), cliff = sx(107), rim = sy(50);
    for (int x = 0; x < W; ++x) {
        const float u = static_cast<float>(x) * 128.0f / static_cast<float>(W);
        const float rough = 1.2f * std::sin(u * 0.5f + p1) + 0.8f * std::sin(u * 1.1f + p2);
        int top = bed + static_cast<int>(rough * 0.7f);
        if (x < sx(37))
            top = river;
        else if (x < sx(59))
            top = ledge + sy(5);  // the ledge pool
        else if (x < sx(62))
            top = ledge;
        fill_column(x, top, H - 1, Mat::Stone);
        if (x >= cliff + static_cast<int>(rough))
            fill_column(x, rim + (x > sx(114) ? -sy(4) : 0) + static_cast<int>(rough * 0.5f), H - 1, Mat::Stone);
    }
    // Broken cliff faces: bosses of rock stick out below the river and the rim.
    for (int y = river; y < bed; ++y) {
        const float n = std::sin(static_cast<float>(y) * 0.33f + p1) + 0.7f * std::sin(static_cast<float>(y) * 0.81f + p2);
        const int out = static_cast<int>(1.6f + n);
        for (int k = 0; k < out; ++k) {
            if (y < ledge - 2)
                put(sx(37) + k, y, Mat::Stone);
            else if (y > ledge + 2)
                put(sx(62) + k, y, Mat::Stone);
            if (y > rim + 6)
                put(cliff - 1 - k, y, Mat::Stone);
        }
    }
    for (int x = cliff - sx(4); x < cliff + 3; ++x) fill_column(x, rim, rim + sy(3) + rnd(2), Mat::Stone);  // the lip the sand runs over

    for (int x = 0; x < sx(37); ++x) fill_column(x, river - sy(3), river - 1, liquid(Mat::Water));
    for (int x = 0; x < W; ++x) {
        if (x < cliff && x >= toe)  // the dune at its angle of repose
            for (int y = water + 2 - (x - toe) * 24 / 25; y < H; ++y)
                if (inside(x, y) && at(x, y).type == Mat::Empty)
                    put(x, y, Mat::Sand);
        const int from = x < sx(62) ? ledge + 1 : water;
        if (x >= sx(37) && x < cliff)
            for (int y = from; y < H; ++y)
                if (at(x, y).type == Mat::Empty)
                    put(x, y, liquid(Mat::Water));
    }

    // Green wherever the water reaches.
    bush(sx(28), river - 1 - sy(2), sy(3));
    bush(sx(4), river - 1 - sy(2), sy(4));
    bush(sx(116), rim - sy(4) - 1, sy(4));
    bush(sx(125), rim - sy(4) - 1, sy(3));
    for (const float x : {52.0f, 57.0f, 60.0f}) grow_plant(sx(x), ledge - (x > 58 ? 1 : 0), sy(4) + rnd(4));
    for (const float x : {5.0f, 13.0f, 24.0f, 32.0f}) vine(sx(x), river + 1, sy(9) + rnd(sy(14)));
    for (const float x : {42.0f, 49.0f, 55.0f}) vine(sx(x), ledge + sy(6), sy(7) + rnd(sy(10)));
    for (const float x : {112.0f, 121.0f}) vine(sx(x), rim + 1, sy(8) + rnd(sy(12)));
    // Boulders with ferns in the foreground.
    for (const auto& [bx, by, r] : {std::array{66.0f, 116.0f, 5.0f}, std::array{76.0f, 119.0f, 4.0f}}) {
        for (int y = sy(by - r); y < H; ++y)
            for (int x = sx(bx - r * 1.4f); x <= sx(bx + r * 1.4f); ++x) {
                const float dx = (static_cast<float>(x) - static_cast<float>(sx(bx))) / (r * 1.4f),
                            dy = (static_cast<float>(y) - static_cast<float>(sy(by))) / r;
                if (dx * dx + std::min(dy, 0.0f) * dy < 1.0f)
                    put(x, y, Mat::Stone);
            }
    }

    const auto fall = static_cast<float>(sx(41));
    add_source(Mat::Water, Pattern::Level, 0, river - sy(3), 1, 9.0f, 0, 1e9f, 0.0f, static_cast<float>(sx(34)));
    add_source(Mat::Water, Pattern::Spout, fall, river - 1, sx(3), 2.6f, 0, 1e9f, fall, fall);
    // The spill over the lower lip is widened into a proper second fall.
    add_source(Mat::Water, Pattern::Spout, static_cast<float>(sx(65)), ledge + 1, sx(2), 2.6f, 0, 1e9f, static_cast<float>(sx(65)),
               static_cast<float>(sx(65)));
    add_source(Mat::Water, Pattern::Level, 0, ledge + 1, 1, 9.0f, 0, 1e9f, static_cast<float>(sx(46)), static_cast<float>(sx(58)));
    add_source(Mat::Water, Pattern::Level, 0, water, 1, 22.0f, 0, 1e9f, static_cast<float>(sx(64)), static_cast<float>(toe + sx(4)));
    const auto pour = static_cast<float>(cliff - sx(5));
    add_source(Mat::Sand, Pattern::Spout, pour, rim, 1, 2.0f, 0, 1e9f, pour, pour);
    add_source(Mat::Sand, Pattern::Wash, 0, water + 6, 1, 7.0f, 0, 1e9f, static_cast<float>(sx(63)), static_cast<float>(toe));
    if (oil) {
        // Oil seeps into the ledge pool and now and then a lava drip lights it.
        const auto seep = static_cast<float>(sx(52));
        for (int k = 0; k < 40; ++k) {
            const float t = 6.0f + 60.0f * static_cast<float>(k);
            add_source(Mat::Oil, Pattern::Drip, seep, 0, 1, 0.5f, t, t + 20.0f, seep - 3, seep + 3);
            add_source(Mat::Lava, Pattern::Drip, seep, 0, 1, 0.25f, t + 26.0f, t + 28.0f, seep - 2, seep + 2);
        }
    }
}

void FallingSandScene::gen_beach()
{
    // Evening at the sea. Sand pours from above into the shape of a castle;
    // the tide comes in, undercuts and dissolves it, and it is built again.
    const int W = matrix_width, H = matrix_height;
    set_look({150, 120, 110}, {126, 214, 214}, {12, 84, 138});
    paint_sky({44, 50, 130}, {204, 94, 126}, {255, 178, 104}, 0.5f);
    const int horizon = sy(62);
    paint_sun(static_cast<float>(sx(34)), static_cast<float>(sy(53)), static_cast<float>(sy(10)), {255, 232, 156});
    for (int cloud = 0; cloud < 4; ++cloud) {
        const float cx = static_cast<float>(sx(12.0f + 34.0f * static_cast<float>(cloud))),
                    cy = static_cast<float>(sy(16.0f + 9.0f * static_cast<float>((cloud * 5) % 4)));
        for (int y = -3; y <= 3; ++y)
            for (int x = -sx(17); x <= sx(17); ++x) {
                const float u = static_cast<float>(x) / static_cast<float>(sx(17));
                const float body = 1.0f - u * u - static_cast<float>(y * y) * (y > 0 ? 0.5f : 0.16f) +
                                   0.3f * std::sin(static_cast<float>(x) * 0.7f + static_cast<float>(cloud));
                if (body > 0.15f)
                    tint(static_cast<int>(cx) + x, static_cast<int>(cy) + y, y > 0 ? Rgb{255, 178, 134} : Rgb{206, 122, 150},
                         std::min(0.75f, body));
            }
    }
    for (int y = horizon; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            const float t = std::min(1.0f, static_cast<float>(y - horizon) / static_cast<float>(sy(34)));
            tint(x, y, {150 - 118 * t, 104 + 8 * t, 142 + 12 * t}, 1.0f);
        }
    // A headland with a lighthouse far out.
    for (int x = sx(92); x < W; ++x) {
        const float u = static_cast<float>(x - sx(92)) / static_cast<float>(W - sx(92));
        const int top =
            horizon - static_cast<int>(static_cast<float>(sy(10)) * std::sqrt(u) + 1.2f * std::sin(static_cast<float>(x) * 0.6f));
        for (int y = top; y < horizon + 1; ++y) tint(x, y, {92, 58, 104}, 1.0f);
    }

    for (int x = 0; x < W; ++x) {
        const float u = static_cast<float>(x) * 128.0f / static_cast<float>(W);
        const float y = 119.0f - 27.0f * smooth(12.0f, 62.0f, u) - 11.0f * smooth(102.0f, 128.0f, u) + 0.5f * std::sin(u * 0.45f);
        bed_[static_cast<size_t>(x)] = std::min(H - 2, sy(y));
        fill_column(x, bed_[static_cast<size_t>(x)], H - 1, Mat::Dune);
    }
    paint_palm(static_cast<float>(sx(121)), static_cast<float>(sy(84)), static_cast<float>(sy(40)));
    for (const float x : {106.0f, 113.0f, 120.0f, 126.0f}) {
        const int px = std::min(W - 1, sx(x));
        for (int blade = -2; blade <= 2; ++blade)
            for (int k = 0; k < sy(5) - std::abs(blade); ++k) {
                const int gx = px + blade * (k + 2) / 3, gy = bed_[static_cast<size_t>(px)] - 1 - k;
                if (inside(gx, gy) && at(gx, gy).type == Mat::Empty) {
                    put(gx, gy, Mat::Plant);
                    at(gx, gy).shade = static_cast<uint8_t>(110 + blade * -30 + k * 14);
                }
            }
    }

    // The castle: a wall with a gate, two round towers and a keep.
    const int ground = sy(93), cx = sx(80);
    const auto block = [&](float from, float to, float height, bool round) {
        const int x0 = cx + sx(from), x1 = cx + sx(to);
        for (int x = x0; x <= x1; ++x) {
            const float u = static_cast<float>(x - x0) / static_cast<float>(std::max(1, x1 - x0));
            const float light = round ? 245.0f - 190.0f * smooth(0.1f, 1.05f, u) : 196.0f - 30.0f * u;
            const bool merlon = ((x - x0) / 2) % 2 == 0;
            const int top = ground - sy(height) - (merlon ? 2 : 0);
            for (int y = top; y < ground + 3; ++y) {
                if (!inside(x, y))
                    continue;
                const int course = y - ground + 200;
                const bool joint = course % 4 == 0 || (x + (course / 4) * 3) % 6 == 0;
                const bool cap = y == ground - sy(height) + 2;
                castle_[static_cast<size_t>(index(x, y))] =
                    static_cast<uint8_t>(std::clamp(light - (joint ? 26.0f : 0.0f) - (cap ? 60.0f : 0.0f), 30.0f, 255.0f));
            }
        }
    };
    block(-7, 7, 25, true);
    block(-18, 18, 13, false);
    block(-21, -12, 20, true);
    block(12, 21, 20, true);
    const auto hole = [&](float x, float y, int half, int height) {
        for (int py = 0; py < height; ++py)
            for (int px = -half; px <= half; ++px)
                if (!(py == 0 && half > 1 && std::abs(px) == half))
                    castle_[static_cast<size_t>(index(cx + sx(x) + px, ground - sy(y) + py))] = 12;
    };
    hole(0, 8, 2, sy(8) + 1);
    hole(0, 21, 1, 3);
    hole(-17, 15, 0, 3);
    hole(17, 15, 0, 3);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            const uint8_t light = castle_[static_cast<size_t>(index(x, y))];
            if (!light || !is_light(at(x, y).type))
                continue;
            // It opens with the right-hand tower still being poured.
            if (x > cx + sx(9) && y < ground - sy(8) - (cx + sx(16) - x > 0 ? 2 : -2))
                continue;
            at(x, y) = make(Mat::Castle);
            at(x, y).shade = light;
        }
    pour_x_ = static_cast<float>(cx + sx(16));
}

void FallingSandScene::run_beach()
{
    constexpr float Cycle = 88.0f;
    const int W = matrix_width, H = matrix_height;
    const float t = std::fmod(scenario_time_, Cycle);
    const float flood = smooth(16.0f, 36.0f, t) * (1.0f - smooth(52.0f, 66.0f, t));
    const float tide = 104.0f - 15.5f * flood;

    // The sea follows a travelling swell; past the waterline it soaks away.
    const float phase = std::fmod(scenario_time_, 4000.0f);
    for (int x = 0; x < W; ++x) {
        const float u = static_cast<float>(x) * 128.0f / static_cast<float>(W);
        const float swell = 1.9f * std::sin(u * 0.15f - phase * 1.5f) + 1.0f * std::sin(u * 0.067f - phase * 0.83f + 1.0f);
        const int level = std::clamp(sy(tide + swell), 1, H - 2);
        const int bed = bed_[static_cast<size_t>(x)];
        const bool dry = level >= bed;
        for (int y = std::max(0, level - 9); y < (dry ? bed : level); ++y) {
            Cell& c = at(x, y);
            if (c.type == Mat::Water && (!dry || rnd(14) == 0))
                c = Cell{};
        }
        if (dry)
            continue;
        for (int y = bed - 1; y >= level; --y) {
            Cell& c = at(x, y);
            if (c.type == Mat::Sand && rnd(9) == 0)
                c = make(Mat::Water);  // loose grains wash out to sea
            else if (is_light(c.type)) {
                c = make(Mat::Water);
                break;
            }
        }
    }

    // Undercut walls crumble; grains that come to rest inside the outline hold.
    const bool building = t < 15.0f || t > 66.0f;
    int missing_x = -1, missing = 0;
    const int left = std::max(0, sx(56)), right = std::min(W - 1, sx(104));
    for (int x = left; x <= right; ++x) {
        int open = 0;
        for (int y = H - 2; y > sy(50); --y) {
            const uint8_t light = castle_[static_cast<size_t>(index(x, y))];
            Cell& c = at(x, y);
            const uint8_t below = at(x, y + 1).type;
            const bool held = kind(below) == Kind::Solid;
            if (c.type == Mat::Castle && !held && below != Mat::Sand && rnd(5) == 0)
                c = make(Mat::Sand);
            else if (light && building && c.type == Mat::Sand && held) {
                c = make(Mat::Castle);
                c.shade = light;
            }
            else if (!light && c.type == Mat::Sand && !(c.flags & Falling) && rnd(110) == 0)
                c = Cell{};
            if (light && c.type != Mat::Castle && kind(c.type) != Kind::Solid)
                ++open;
        }
        if (open > missing) {
            missing = open;
            missing_x = x;
        }
    }
    if (!building || missing_x < 0)
        return;
    pour_x_ += std::clamp(static_cast<float>(missing_x) - pour_x_, -0.35f, 0.35f);
    for (int k = 0; k < 3; ++k) {
        const int x = static_cast<int>(pour_x_) + rnd(5) - 2;
        if (inside(x, 0) && at(x, 0).type == Mat::Empty)
            at(x, 0) = make(Mat::Sand);
    }
}

void FallingSandScene::gen_glacier()
{
    set_look({84, 92, 116}, {90, 180, 220}, {14, 62, 124});
    paint_sky({10, 20, 58}, {40, 74, 126}, {150, 150, 176}, 0.7f);
    paint_ridge(60, 12, rndf() * 6.0f, {116, 140, 184}, {62, 86, 134}, false);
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
    set_look({82, 80, 92}, {96, 180, 230}, {30, 70, 150});
    paint_sky({12, 10, 30}, {26, 18, 46}, {56, 34, 66}, 0.8f);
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
    const uint8_t pass_hue = static_cast<uint8_t>(static_cast<int>(base_hue + 96.0f) % 255 + 1);  // the one accent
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
    for (auto& c : cells_) c.flags &= static_cast<uint8_t>(~static_cast<unsigned>(Moved));

    // Fill limit: stop pouring and settle early.
    if (!endless(scenario_) && scenario_time_ < settle_at_ && (step_ % 26) == 0 &&
        occupied_percent() >= std::clamp(reset_fill_percent_->get(), 25, 95)) {
        settle_at_ = scenario_time_;
        reset_at_ = settle_at_ + 14.0f;
        for (auto& s : sources_) s.off = std::min(s.off, scenario_time_);
    }

    update_wind();
    emit_sources();
    run_events();
    if (scenario_ == SandScenario::BEACH)
        run_beach();
    else if (scenario_ == SandScenario::VOLCANO)
        run_volcano();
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

void FallingSandScene::fill_stream(const Source& s)
{
    const bool rain = s.pattern == Pattern::Rain;
    const int from = rain ? static_cast<int>(s.min_x) : static_cast<int>(s.x) - s.width;
    const int to = rain ? static_cast<int>(s.max_x) : static_cast<int>(s.x) + s.width;
    const float density = s.rate / static_cast<float>(std::max(1, to - from + 1));
    const uint8_t hue = s.mat == Mat::Sand && scenario_ == SandScenario::SAND_ART ? static_cast<uint8_t>(s.hue | 1) : uint8_t{0};
    for (int x = std::max(0, from); x <= std::min(matrix_width - 1, to); ++x)
        for (int y = s.y; y < matrix_height && at(x, y).type == Mat::Empty; ++y)
            if (rndf() < density) {
                put(x, y, s.mat, hue);
                at(x, y).flags |= Falling;
            }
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
            if (s.pattern == Pattern::Level) {
                // Top the liquid up to its level where it rests on something, skim it above.
                x = static_cast<int>(s.min_x + (s.max_x - s.min_x + 1.0f) * rndf());
                if (!inside(x, y) || y < 1 || y + 1 >= matrix_height)
                    continue;
                int rest = y;
                while (rest < std::min(matrix_height - 1, y + 8) && is_light(at(x, rest + 1).type)) ++rest;
                if (at(x, rest).type == Mat::Empty && rest + 1 < matrix_height && !is_light(at(x, rest + 1).type))
                    at(x, rest) = make(s.mat);
                for (int up = std::max(0, y - 10); up < y; ++up)
                    if (at(x, up).type == s.mat && !(at(x, up).flags & Falling)) {
                        at(x, up) = Cell{};
                        break;
                    }
                continue;
            }
            if (s.pattern == Pattern::Wash) {
                x = static_cast<int>(s.min_x + (s.max_x - s.min_x + 1.0f) * rndf());
                for (int down = std::max(0, y - 24); down < y; ++down)
                    if (inside(x, down) && at(x, down).type == s.mat && !(at(x, down).flags & Falling)) {
                        at(x, down) = at(x, std::max(0, down - 1)).type == Mat::Water ? make(Mat::Water) : Cell{};
                        break;
                    }
                continue;
            }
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
    if (target.flags & Moved)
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
    a.flags |= Moved;
    b.flags |= Moved;
}

void FallingSandScene::react_and_age()
{
    static constexpr int Dx[4] = {1, -1, 0, 0}, Dy[4] = {0, 0, 1, -1};
    for (int y = 0; y < matrix_height; ++y)
        for (int x = 0; x < matrix_width; ++x) {
            Cell& c = at(x, y);
            const uint8_t t = c.type;
            if (t == Mat::Empty || t == Mat::Dune)
                continue;
            if (t == Mat::Stone) {
                // Crust from cooled lava breaks up again, so it can never dam a flow for long.
                if ((c.flags & Crust) && (rnd() & 511) == 0)
                    c = y > 0 && at(x, y - 1).type == Mat::Water ? make(Mat::Water) : Cell{};
                continue;
            }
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
            else if (d.cool_chance && y > 0 && is_light(at(x, y - 1).type) && (rnd() & 0x1FFFF) < d.cool_chance) {
                c = make(d.decay_to);
                c.flags |= Crust;
                continue;
            }

            if (t == Mat::Plant && c.life > 0 && (rnd() & 255) < 24) {
                const int dir = rnd(5);
                const int nx = x + (dir == 0 ? -1 : dir == 1 ? 1 : 0), ny = y - 1;
                if (inside(nx, ny) && at(nx, ny).type == Mat::Empty) {
                    Cell sprout = make(Mat::Plant);
                    sprout.life = static_cast<uint8_t>(c.life - 1);
                    if (sprout.life == 0 && rnd(4) == 0)
                        sprout.flags |= Flower;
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
            {
                Cell& crust = c.type == Mat::Lava ? c : o;
                crust = make(Mat::Stone);
                crust.flags |= Crust;
            }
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
            if (c.flags & Moved)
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
                    if (below.type == Mat::Empty)
                        c.flags |= Falling;
                    swap_cells(x, y, x, y + 1);
                    continue;
                }
                if (c.flags & Falling) {
                    c.flags &= static_cast<uint8_t>(~static_cast<unsigned>(Falling));
                    if (c.type == Mat::Water)
                        foam_[static_cast<size_t>(x)] = std::min(1.0f, foam_[static_cast<size_t>(x)] + 0.30f);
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
            if (c.flags & Moved)
                continue;
            const Kind k = kind(c.type);
            if (k != Kind::Gas && k != Kind::Flame)
                continue;
            if (k == Kind::Flame && rnd(2) == 0)
                continue;  // flames flicker in place half the time
            if (y > 0) {
                const Cell& up = at(x, y - 1);
                if (up.type == Mat::Empty || (kind(up.type) == Kind::Liquid && !(up.flags & Moved) && rnd(8) == 0)) {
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
    const uint32_t shimmer_t = step_ / 6, flow_t = step_;
    const float creep = std::fmod(static_cast<float>(step_ % 260000u) * 0.22f, 1.0e5f);
    const bool snow = scenario_ == SandScenario::GLACIER;
    const bool sea = scenario_ == SandScenario::BEACH;
    const int horizon = sy(62);
    for (auto& f : foam_) f *= 0.93f;
    std::fill(depth_.begin(), depth_.end(), uint8_t{0});
    for (int y = 0; y < H; ++y) {
        const float gy = (static_cast<float>(y) + 0.5f) / 4.0f - 0.5f;
        const int gy0 = std::clamp(static_cast<int>(std::floor(gy)), 0, glow_h_ - 1), gy1 = std::min(glow_h_ - 1, gy0 + 1);
        const float fy = std::clamp(gy - static_cast<float>(gy0), 0.0f, 1.0f);
        for (int x = 0; x < W; ++x) {
            const size_t i = static_cast<size_t>(index(x, y));
            const Cell& c = cells_[i];
            const Kind ck = kind(c.type);
            const uint8_t* back = &backdrop_[i * 3];
            // How far below its surface this material lies.
            uint8_t& depth = depth_[static_cast<size_t>(x)];
            const uint8_t above = y > 0 ? cells_[i - static_cast<size_t>(W)].type : c.type;
            depth = above == c.type && !(c.flags & Falling) ? static_cast<uint8_t>(std::min(255, depth + 1)) : uint8_t{0};
            const auto deep = static_cast<float>(depth);
            const float grain = (static_cast<float>(c.shade) - 128.0f) / 128.0f;
            const bool open_left = x > 0 && is_light(cells_[i - 1].type), open_right = x + 1 < W && is_light(cells_[i + 1].type);
            const bool open_top = is_light(above) && y > 0;

            float r = 0, g = 0, b = 0, alpha = 1.0f;
            switch (c.type) {
                case Mat::Empty: {
                    alpha = 0.0f;
                    // Falling streams close up: the gap between two falling cells shows their colour.
                    const Cell* nearby = nullptr;
                    if (y + 1 < H && (cells_[i + static_cast<size_t>(W)].flags & Falling))
                        nearby = &cells_[i + static_cast<size_t>(W)];
                    else if (y > 0 && (cells_[i - static_cast<size_t>(W)].flags & Falling))
                        nearby = &cells_[i - static_cast<size_t>(W)];
                    if (nearby && nearby->type == Mat::Water) {
                        r = 120, g = 204, b = 224;
                        alpha = 0.72f;
                    }
                    else if (nearby && nearby->type == Mat::Sand) {
                        if (nearby->life) {
                            uint8_t rr, gg, bb;
                            color::hsv_to_rgb(nearby->life * 360.0f / 255.0f, 0.52f, 0.8f, rr, gg, bb);
                            r = rr, g = gg, b = bb;
                        }
                        else
                            r = snow ? 190 : 214, g = snow ? 200 : 160, b = snow ? 220 : 74;
                        alpha = snow ? 0.2f : 0.62f;
                    }
                    else if (sea && y > horizon) {
                        // Slow glitter on the far water, brightest under the sun.
                        const float path =
                            1.0f - std::min(1.0f, std::abs(static_cast<float>(x - sx(34))) / static_cast<float>(sx(6) + (y - horizon) / 2));
                        const uint32_t h = hash3(static_cast<uint32_t>((x + y * 5) / 4), static_cast<uint32_t>(y), step_ / 14) & 255u;
                        if (static_cast<float>(h) < 14.0f + 120.0f * path) {
                            r = 255, g = 190, b = 134;
                            alpha = 0.16f + 0.55f * path;
                        }
                    }
                    break;
                }
                case Mat::Stone: {
                    float k = static_cast<float>(rock_tone_[i]) * (1.0f / 128.0f);
                    k *= depth == 0 && open_top ? 1.42f : (deep < 3 ? 1.14f : 1.02f - 0.0062f * std::min(deep, 60.0f));
                    k *= open_left ? 1.16f : (open_right ? 0.70f : 1.0f);
                    if (c.flags & Crust)
                        k *= 0.62f;
                    r = rock_[0] * k, g = rock_[1] * k, b = rock_[2] * k;
                    break;
                }
                case Mat::Water: {
                    if (c.flags & Falling) {
                        // Streaks travel down with the water.
                        const uint32_t h = hash3(static_cast<uint32_t>(x), (static_cast<uint32_t>(y) - flow_t) / 3u, 41) & 255u;
                        const float k = static_cast<float>(h) * (1.0f / 255.0f);
                        r = 116 + 134 * k, g = 200 + 54 * k, b = 220 + 35 * k;
                        break;
                    }
                    const float t = std::min(1.0f, deep * 0.075f);
                    const float s =
                        static_cast<float>(hash3(static_cast<uint32_t>(x / 3), static_cast<uint32_t>(y), shimmer_t) & 255u) / 255.0f;
                    const float k = 0.93f + 0.14f * s;
                    r = (water_top_[0] + (water_deep_[0] - water_top_[0]) * t) * k;
                    g = (water_top_[1] + (water_deep_[1] - water_top_[1]) * t) * k;
                    b = (water_top_[2] + (water_deep_[2] - water_top_[2]) * t) * k;
                    if (deep < 5) {
                        const float foam = foam_[static_cast<size_t>(x)] * (1.0f - deep * 0.2f) * (0.5f + 0.5f * s);
                        const float crest = open_top ? 0.34f + 0.2f * s : 0.0f;
                        const float white = std::min(1.0f, foam + crest);
                        r += (238 - r) * white, g += (252 - g) * white, b += (252 - b) * white;
                    }
                    break;
                }
                case Mat::Lava: {
                    // Bright veins creep downhill between darker rafts.
                    const float down = static_cast<float>(y) - creep;
                    const auto fx = static_cast<float>(x);
                    const float vein = std::sin(fx * 0.62f + 1.9f * std::sin(down * 0.23f)) * std::sin(down * 0.41f + fx * 0.17f);
                    const float hot = std::clamp(0.40f + 0.42f * vein + 0.05f * grain + (open_top ? 0.30f : 0.0f), 0.0f, 1.0f);
                    r = 214 + 41 * hot, g = 34 + 172 * hot * hot, b = 8 + 60 * hot * hot * hot;
                    break;
                }
                case Mat::Sand:
                    if (c.life) {
                        uint8_t rr, gg, bb;
                        color::hsv_to_rgb(c.life * 360.0f / 255.0f, 0.52f, (open_top ? 0.80f : 0.62f) + 0.2f * (c.shade / 255.0f), rr, gg,
                                          bb);
                        r = rr, g = gg, b = bb;
                    }
                    else if (snow) {
                        const float bright = 190.0f + 50.0f * (c.shade / 255.0f);
                        r = bright, g = bright + 6, b = std::min(255.0f, bright + 18);
                    }
                    else {
                        const float k =
                            (c.flags & Falling ? 1.12f : (open_top ? 1.14f : 1.0f - 0.012f * std::min(deep, 26.0f))) + 0.10f * grain;
                        r = 232 * k, g = 172 * k, b = 78 * k;
                    }
                    if (!(c.flags & Falling) && (hash3(static_cast<uint32_t>(x), static_cast<uint32_t>(y), step_ / 9) & 1023) == 0)
                        r *= 1.5f, g *= 1.5f, b *= 1.5f;
                    break;
                case Mat::Dune: {
                    // Beach sand: ripples, and dark where a wave has just been.
                    const bool wet = above == Mat::Water || (depth_[static_cast<size_t>(x)] < 3 && y > sy(94));
                    float k = open_top ? 1.12f : 1.0f - 0.012f * std::min(deep, 30.0f);
                    k += 0.07f * grain +
                         (static_cast<int>(static_cast<float>(y) * 0.5f + 1.5f * std::sin(static_cast<float>(x) * 0.12f)) % 4 == 0 ? -0.08f
                                                                                                                                   : 0.0f);
                    if (wet)
                        k *= 0.78f;
                    r = 226 * k, g = 164 * k, b = 104 * k;
                    if ((hash3(static_cast<uint32_t>(x), static_cast<uint32_t>(y), 7) & 255u) == 0 && deep > 1)
                        r = 250, g = 226, b = 206;  // a shell
                    break;
                }
                case Mat::Castle: {
                    const float k = static_cast<float>(c.shade) * (1.0f / 255.0f);
                    r = 74 + 181 * k, g = 38 + 170 * k, b = 34 + 88 * k;
                    break;
                }
                case Mat::Plant:
                    if (c.flags & Flower) {
                        const bool pink = c.shade & 1;
                        r = pink ? 246 : 250, g = pink ? 104 : 214, b = pink ? 156 : 76;
                    }
                    else {
                        const float k = static_cast<float>(c.shade) * (1.0f / 255.0f) + (c.life ? 0.25f : 0.0f);
                        r = 18 + 112 * k, g = 78 + 134 * k, b = 40 + 38 * k;
                    }
                    break;
                case Mat::Fire: {
                    const float life = static_cast<float>(c.life) / 22.0f;
                    r = 255, g = 70 + 170 * life, b = 20 + 60 * life * life;
                    break;
                }
                default: {
                    const MaterialDef& d = def(c.type);
                    const float var = grain * d.variation;
                    r = d.r + var, g = d.g + var, b = d.b + var;
                    if (c.type == Mat::Smoke)
                        alpha = 0.65f * std::min(1.0f, c.life / 60.0f);
                    else if (c.type == Mat::Steam)
                        alpha = 0.55f * std::min(1.0f, c.life / 70.0f);
                    else if (open_top)
                        r *= 1.2f, g *= 1.2f, b *= 1.2f;
                    break;
                }
            }
            float outr = back[0] + (r - back[0]) * alpha, outg = back[1] + (g - back[1]) * alpha, outb = back[2] + (b - back[2]) * alpha;

            // Warm light from lava and fire.
            const int gx0 = std::clamp((x - 2) >> 2, 0, glow_w_ - 1), gx1 = std::min(glow_w_ - 1, gx0 + 1);
            const float g00 = glow_[static_cast<size_t>(gy0 * glow_w_ + gx0)], g10 = glow_[static_cast<size_t>(gy0 * glow_w_ + gx1)];
            const float g01 = glow_[static_cast<size_t>(gy1 * glow_w_ + gx0)], g11 = glow_[static_cast<size_t>(gy1 * glow_w_ + gx1)];
            if (g00 + g10 + g01 + g11 > 0.0f && c.type != Mat::Lava) {
                const float fx = std::clamp((static_cast<float>(x) + 0.5f) * 0.25f - 0.5f - static_cast<float>(gx0), 0.0f, 1.0f);
                const float upper = g00 + (g10 - g00) * fx, lower = g01 + (g11 - g01) * fx;
                const float lk = std::min(1.0f, upper + (lower - upper) * fy) * (alpha >= 1.0f && ck == Kind::Solid ? 90.0f : 130.0f);
                outr += lk;
                outg += lk * 0.38f;
                outb += lk * 0.12f;
            }
            if (flash_ > 0) {
                outr += 130 * flash_;
                outg += 130 * flash_;
                outb += 170 * flash_;
            }
            uint8_t* px = &frame_rgb_[i * 3];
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
        uint8_t* px = &frame_rgb_[static_cast<size_t>(index(x, y) * 3)];
        px[0] = d.r, px[1] = d.g, px[2] = d.b;
        if (p.cell.type == Mat::Lava && p.vy < 0.4f)
            px[1] = 196, px[2] = 70;  // hottest on the way up
    }
    if (scenario_ == SandScenario::VOLCANO)
        draw_volcano_extras();

    if (fade_ > 0 && fade_from_.size() == frame_rgb_.size()) {
        const float k = std::clamp(fade_ / FadeSeconds, 0.0f, 1.0f);
        const float e = k * k * (3.0f - 2.0f * k);
        const float dip = 1.0f - 2.4f * k * (1.0f - k);  // dark midpoint so the two silhouettes don't overlap
        for (size_t i = 0; i < frame_rgb_.size(); ++i)
            frame_rgb_[i] = static_cast<uint8_t>((frame_rgb_[i] + (static_cast<float>(fade_from_[i]) - frame_rgb_[i]) * e) * dip);
    }
    canvas->SetRGB(0, 0, W, H, frame_rgb_.data());
}

void FallingSandScene::draw_volcano_extras()
{
    const auto add = [&](int x, int y, float r, float g, float b, float k) {
        if (!inside(x, y) || !is_light(at(x, y).type))
            return;
        uint8_t* p = &frame_rgb_[static_cast<size_t>(index(x, y) * 3)];
        p[0] = static_cast<uint8_t>(p[0] + (r - p[0]) * k);
        p[1] = static_cast<uint8_t>(p[1] + (g - p[1]) * k);
        p[2] = static_cast<uint8_t>(p[2] + (b - p[2]) * k);
    };
    for (const auto& m : motes_) {
        if (m.life <= 0)
            continue;
        const float k = std::min(1.0f, m.life);
        const int x = static_cast<int>(m.x), y = static_cast<int>(m.y);
        add(x, y, 255, 150, 50, k);
        add(x - 1, y, 200, 60, 30, k * 0.5f);
    }
    if (bolt_time_ <= 0)
        return;
    const float k = std::min(1.0f, bolt_time_ * 3.0f);
    for (int i = 0; i + 1 < bolt_points_; ++i) {
        const auto &a = bolt_[static_cast<size_t>(i)], &b = bolt_[static_cast<size_t>(i + 1)];
        const int n = std::max(1, std::max(std::abs(b[0] - a[0]), std::abs(b[1] - a[1])));
        for (int s = 0; s < n; ++s) {
            const int x = a[0] + (b[0] - a[0]) * s / n, y = a[1] + (b[1] - a[1]) * s / n;
            add(x, y, 236, 236, 255, k);
            add(x - 1, y, 150, 130, 230, k * 0.45f);
            add(x + 1, y, 150, 130, 230, k * 0.45f);
        }
    }
}

bool FallingSandScene::render(rgb_matrix::FrameCanvas* canvas)
{
    if (!ready_) {
        // Previews are reproducible; on the panel every start is different.
        if (!seeded_ && !frame_context().deterministic)
            rng_state_ = std::random_device{}() | 1u;
        start_scenario(true);
        ready_ = true;
    }
    const double dt = frame_context().delta_seconds;
    simulation_.advance(dt, [&](double) {
        step();
        if (scenario_time_ >= reset_at_) {
            compose(canvas);  // keep the last frame of this scenario for the cross-fade
            start_scenario(false);
        }
    });
    fade_ = std::max(0.0f, fade_ - static_cast<float>(dt));
    bolt_time_ = std::max(0.0f, bolt_time_ - static_cast<float>(dt));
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
         "Sand pours into a castle on the beach until the tide takes it back",
         {{"scenario", "BEACH"},
          {"emitters", 3},
          {"spawn_rate", 2},
          {"water", true},
          {"wind", true},
          {"wind_strength", 35},
          {"explosions", false}},
         {"flow", "organic"},
         0.48f,
         0.52f,
         0.14f,
         0.66f},
        {"storm",
         "Particle storm",
         "A volcano in a night storm: lava rivers, eruptions, embers and distant lightning",
         {{"scenario", "VOLCANO"},
          {"emitters", 5},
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
