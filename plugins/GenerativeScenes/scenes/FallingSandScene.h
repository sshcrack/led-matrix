#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "shared/matrix/Scene.h"
#include "shared/matrix/plugin/main.h"

namespace GenerativeScenes {

enum class SandScenario { AUTO = 0, VOLCANO = 1, GARDEN = 2, REFINERY = 3, GLACIER = 4, SAND_ART = 5, CASCADE = 6, BEACH = 7 };

/// A small falling-sand physics simulator. Materials (sand, soil, stone,
/// water, oil, lava, ice, plants, seeds, fire, smoke, steam, acid) and their
/// reactions are table-driven (see the tables at the top of the .cpp).
/// Three worlds run for ever with their inflow and outflow in balance: CASCADE
/// (a waterfall and a sandfall in a desert canyon), BEACH (sand pours into a
/// castle, the tide takes it back) and VOLCANO (lava rivers in a night storm).
/// The others run through build-up, interaction and settling and then start
/// again. AUTO cross-fades from world to world, so the panel is never empty.
class FallingSandScene final : public Scenes::Scene {
public:
    enum Mat : uint8_t { Empty, Stone, Sand, Soil, Water, Oil, Lava, Ice, Plant, Seed, Fire, Smoke, Steam, Acid, Dune, Castle, MatCount };

private:
    struct Cell {
        uint8_t type = Empty;
        uint8_t shade = 0;  // per-grain colour variation
        uint8_t life = 0;   // remaining life (gases, fire), growth (plants), hue (art sand)
        uint8_t flags = 0;  // see Flag
    };
    enum Flag : uint8_t { Moved = 1, Flower = 2, Falling = 4, Crust = 8 };  // Crust: cooled lava, crumbles in time
    /// Level holds a liquid's surface at y; Wash carries off powder above y.
    enum class Pattern : uint8_t { Spout, Rain, Vent, Drip, Fountain, Drain, Level, Wash };
    struct Source {
        Mat mat = Sand;
        Pattern pattern = Pattern::Spout;
        float x = 0, vx = 0, min_x = 0, max_x = 0;
        int y = 0, width = 1;
        float rate = 1, acc = 0;
        uint8_t hue = 0;
        float on = 0, off = 1e9f;  // active between these scenario seconds
    };
    struct Event {
        enum Kind : uint8_t { Lightning, Blast } kind;
        float at;
        bool done = false;
    };
    struct Debris {
        float x, y, vx, vy;
        Cell cell;
        uint16_t life;
    };

    struct Mote {
        float x = 0, y = 0, vx = 0, vy = 0, life = 0;
    };
    using Rgb = std::array<float, 3>;

    std::vector<Cell> cells_;
    std::vector<Source> sources_;
    std::vector<Event> events_;
    std::vector<Debris> debris_;
    std::vector<float> glow_;  // emissive light, quarter resolution
    std::vector<float> glow_tmp_;
    std::vector<uint8_t> frame_rgb_;                       // last composed frame
    std::vector<uint8_t> fade_from_;                       // previous scenario's last frame
    std::array<int16_t, MatCount * MatCount> reaction_{};  // 1 + reaction index, negated when the pair is swapped, 0 none
    uint32_t rng_state_ = 0x9E3779B9u;
    bool seeded_ = false;
    bool ready_ = false;
    uint32_t step_ = 0;
    float scenario_time_ = 0;  // seconds into the current scenario
    float settle_at_ = 80, reset_at_ = 100;
    SandScenario scenario_ = SandScenario::SAND_ART;
    float fade_ = 0;  // seconds of cross-fade from the previous scenario left
    std::vector<uint8_t> backdrop_;   // static picture behind the cells
    std::vector<uint8_t> rock_tone_;  // strata and cracks, 128 = plain
    std::vector<uint8_t> castle_;     // BEACH: the finished castle's light per pixel, 0 = outside
    std::vector<uint8_t> depth_;      // compose: cells since the surface, per column
    std::vector<float> foam_;         // white water per column, where falls land
    std::vector<int> bed_;            // BEACH: sand surface per column
    std::array<Mote, 36> motes_{};    // VOLCANO: embers on the wind
    std::array<std::array<int16_t, 2>, 24> bolt_{};
    int bolt_points_ = 0;
    float bolt_time_ = 0, next_bolt_ = 0, next_burst_ = 0;
    float pour_x_ = 0;
    Rgb rock_{}, water_top_{}, water_deep_{};
    int last_scenario_ = -1;
    uint16_t played_ = 0;  // bit per scenario shown in this AUTO round
    float wind_ = 0, wind_target_ = 0, wind_until_ = 0, next_gust_ = 20;
    float flash_ = 0;
    int glow_w_ = 0, glow_h_ = 0;
    Scenes::FixedStepAccumulator simulation_{26.0, 3};

    PropertyPointer<Plugins::EnumProperty<SandScenario>> scenario_prop_ = MAKE_ENUM_PROPERTY("scenario", SandScenario, SandScenario::AUTO);
    PropertyPointer<int> emitters_ = MAKE_PROPERTY_MINMAX("emitters", int, 3, 1, 16);
    PropertyPointer<int> spawn_rate_ = MAKE_PROPERTY_MINMAX("spawn_rate", int, 1, 1, 12);
    PropertyPointer<bool> water_ = MAKE_PROPERTY("water", bool, true);
    PropertyPointer<int> reset_fill_percent_ = MAKE_PROPERTY_MINMAX("reset_fill_percent", int, 72, 25, 95);
    PropertyPointer<bool> wind_enabled_ = MAKE_PROPERTY("wind", bool, true);
    PropertyPointer<int> wind_strength_ = MAKE_PROPERTY_MINMAX("wind_strength", int, 55, 0, 100);
    PropertyPointer<bool> explosions_enabled_ = MAKE_PROPERTY("explosions", bool, true);
    PropertyPointer<int> explosion_frequency_ = MAKE_PROPERTY_MINMAX("explosion_frequency", int, 10, 0, 100);

    uint32_t rnd();
    int rnd(int n) { return static_cast<int>(rnd() % static_cast<uint32_t>(std::max(1, n))); }
    float rndf() { return static_cast<float>(rnd() & 0xFFFFFF) / 16777216.0f; }
    [[nodiscard]] int index(int x, int y) const { return y * matrix_width + x; }
    [[nodiscard]] bool inside(int x, int y) const { return x >= 0 && y >= 0 && x < matrix_width && y < matrix_height; }
    Cell& at(int x, int y) { return cells_[static_cast<size_t>(index(x, y))]; }
    Cell make(Mat m, uint8_t hue = 0);
    void put(int x, int y, Mat m, uint8_t hue = 0);

    void build_reactions();
    void start_scenario(bool first);
    void set_look(Rgb rock, Rgb water_top, Rgb water_deep);
    void paint_sky(Rgb top, Rgb middle, Rgb low, float horizon);
    void paint_sun(float x, float y, float radius, Rgb color);
    void paint_ridge(float y, float roughness, float phase, Rgb crest, Rgb foot, bool mesa);
    void paint_palm(float x, float y, float height);
    void tint(int x, int y, Rgb color, float amount);
    /// Design coordinates are for a 128 x 128 panel.
    [[nodiscard]] int sx(float x) const { return static_cast<int>(x * static_cast<float>(matrix_width) / 128.0f); }
    [[nodiscard]] int sy(float y) const { return static_cast<int>(y * static_cast<float>(matrix_height) / 128.0f); }
    void add_source(Mat m, Pattern p, float x, int y, int width, float rate, float on, float off, float min_x = -1, float max_x = -1);
    void gen_volcano();
    void gen_garden();
    void gen_glacier();
    void gen_sand_art();
    void gen_cascade(bool oil);
    void gen_beach();
    void bush(int x, int base_y, int radius);
    void vine(int x, int y, int length);
    void grow_plant(int x, int base_y, int height);
    void fill_column(int x, int from_y, int to_y, Mat m);
    [[nodiscard]] Mat liquid(Mat m) const;

    void step();
    void emit_sources();
    void fill_stream(const Source& s);
    void run_events();
    void react_and_age();
    void move_dense();
    void move_light();
    bool can_enter(const Cell& c, const Cell& target, bool down) const;
    void swap_cells(int x, int y, int nx, int ny);
    void run_beach();
    void run_volcano();
    void lightning();
    void blast();
    void update_debris();
    void update_wind();
    [[nodiscard]] int occupied_percent() const;

    void compose(rgb_matrix::FrameCanvas* canvas);
    void update_glow();
    void draw_volcano_extras();

public:
    void initialize(int width, int height) override;
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void register_properties() override;
    void set_random_seed(uint32_t seed) override
    {
        rng_state_ = seed ? seed : 0x9E3779B9u;
        seeded_ = true;
    }
    [[nodiscard]] std::string get_name() const override { return "falling_sand"; }
    [[nodiscard]] std::string get_category() const override { return "Generative"; }
    [[nodiscard]] Scenes::SceneDescriptor get_descriptor() const override;
    [[nodiscard]] bool supports_virtual_time() const override { return true; }
    [[nodiscard]] int remote_contract_version() const override { return 3; }
    tmillis_t get_default_duration() override { return 90000; }
    int get_default_weight() override { return 6; }
};

class FallingSandSceneWrapper final : public Plugins::SceneWrapper {
public:
    std::unique_ptr<Scenes::Scene> create() override;
};
}  // namespace GenerativeScenes
