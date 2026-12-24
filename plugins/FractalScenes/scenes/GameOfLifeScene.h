#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <random>
#include <string_view>
#include <vector>

#include "shared/matrix/Scene.h"
#include "shared/matrix/plugin/main.h"

namespace Scenes {
enum class LifeStyle { MOSAIC = 0, EMBERS = 1, DISH = 2, BLOOM = 3 };

class GameOfLifeSceneWrapper final : public Plugins::SceneWrapper {
public:
    std::unique_ptr<Scene> create() override;
};

/// Conway's Game of Life in four settings. MOSAIC shows the famous patterns
/// (glider gun, pulsars, spaceships) as glass tiles, EMBERS lets every cell be
/// a coal in a fire bed, DISH draws the cells as microbes in a petri dish and
/// BLOOM grows mirrored soups into flowers. Cells fade between generations, so
/// nothing blinks.
class GameOfLifeScene final : public Scene {
public:
    void initialize(int w, int h) override;
    bool render(rgb_matrix::FrameCanvas* canvas) override;

    [[nodiscard]] string get_name() const override { return "game_of_life"; }
    [[nodiscard]] std::string get_category() const override { return "Fractals"; }
    [[nodiscard]] bool supports_virtual_time() const override { return true; }
    [[nodiscard]] int remote_contract_version() const override { return 2; }
    [[nodiscard]] SceneDescriptor get_descriptor() const override;
    void set_random_seed(uint32_t seed) override { seed_ = seed; }

    tmillis_t get_default_duration() override { return 30000; }
    int get_default_weight() override { return 1; }

protected:
    void register_properties() override;
    void load_properties(const json& j) override;

private:
    using Rgb = std::array<float, 3>;
    struct Spark {
        float x = 0, y = 0, vx = 0, vy = 0, life = 0;
    };

    // The board has a one-cell border, so neighbour sums need no wrapping.
    std::vector<uint8_t> cur_, next_, sums_, age_;
    std::vector<float> level_;   // displayed brightness of a cell, follows its state smoothly
    std::vector<float> heat_;    // afterglow left behind by living cells
    std::vector<float> soft_;    // blurred brightness (glow, microbe bodies)
    std::vector<float> warmth_;  // EMBERS: temperature of the coals
    std::vector<uint8_t> frame_;
    std::vector<uint8_t> backdrop_;     // cached static picture of the style
    std::vector<uint16_t> pixel_cell_;  // EMBERS: the coal a pixel belongs to
    std::vector<uint8_t> pixel_shade_;  // EMBERS: 0 in the gaps between coals
    std::vector<uint8_t> open_;         // DISH: cells inside the dish
    std::array<Rgb, 64> age_lut_{};
    std::array<Rgb, 64> heat_lut_{};
    std::array<Spark, 14> sparks_{};
    std::array<uint32_t, 12> history_{};

    LifeStyle style_ = LifeStyle::MOSAIC;
    int cell_ = 3;
    int gw_ = 0, gh_ = 0, stride_ = 0;
    int offset_x_ = 0, offset_y_ = 0;
    int generation_ = 0;
    int births_ = 0;
    int age_scale_ = 1;
    int exhibit_ = -1;
    bool wrap_ = true;
    bool ready_ = false;
    float accumulated_ = 0;
    std::mt19937 rng_;
    std::optional<uint32_t> seed_;

    PropertyPointer<Plugins::EnumProperty<LifeStyle>> style_prop_ = MAKE_ENUM_PROPERTY("style", LifeStyle, LifeStyle::MOSAIC);
    PropertyPointer<int> cell_size_ = MAKE_PROPERTY_MINMAX("cell_size", int, 3, 1, 8);
    PropertyPointer<int> update_rate_ = MAKE_PROPERTY_MINMAX("update_rate", int, 5, 1, 20);
    PropertyPointer<float> random_fill_ = MAKE_PROPERTY_MINMAX("random_fill", float, 0.25f, 0.05f, 0.5f);
    PropertyPointer<int> auto_reset_ = MAKE_PROPERTY_MINMAX("auto_reset", int, 200, 0, 1000);
    PropertyPointer<bool> age_coloring_ = MAKE_PROPERTY("age_coloring", bool, true);
    PropertyPointer<bool> afterglow_enabled_ = MAKE_PROPERTY("afterglow", bool, true);
    PropertyPointer<float> afterglow_decay_ = MAKE_PROPERTY_MINMAX("afterglow_decay", float, 0.968f, 0.4f, 0.98f);
    PropertyPointer<bool> inject_patterns_ = MAKE_PROPERTY("inject_patterns", bool, true);
    PropertyPointer<bool> seeded_resets_ = MAKE_PROPERTY("seeded_resets", bool, true);
    PropertyPointer<int> injection_rate_ = MAKE_PROPERTY_MINMAX("pattern_injection_rate", int, 73, 20, 300);

    [[nodiscard]] size_t at(int x, int y) const { return static_cast<size_t>((y + 1) * stride_ + x + 1); }
    float unit() { return static_cast<float>(rng_() >> 8) * (1.0f / 16777216.0f); }
    int below(int n) { return static_cast<int>(rng_() % static_cast<uint32_t>(std::max(1, n))); }

    void setup();
    void build_palettes();
    void build_backdrop();
    void seed();
    void seed_soup(float fill);
    void seed_exhibit();
    void seed_bloom(float radius, float fill);
    void stamp(int x, int y, const std::string_view* rows, int count, bool flip_x, bool flip_y);
    void inject();
    void step();
    void settle(int generations);
    [[nodiscard]] bool stagnant();

    void blur(const std::vector<float>& source);
    void draw_mosaic();
    void draw_embers(float dt);
    void draw_dish();
    void draw_bloom();
    [[nodiscard]] const Rgb& age_color(size_t i) const;
};
}  // namespace Scenes
