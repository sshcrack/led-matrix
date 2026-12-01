#pragma once

#include <vector>

#include "ShaderPort.h"
#include "shared/matrix/Scene.h"
#include "shared/matrix/plugin/main.h"

namespace AmbientScenes {

/// Native version of `shader:scenic_tidal_aquarium`: a planted aquarium seen
/// through the front glass, with light shafts, rocks in a sand bed, cichlids,
/// an angelfish, a school of neon tetras, a large visitor every 73 s and a
/// feeding every 3.5 min. Runs on the Pi without the desktop app; the shader
/// stays available.
///
/// The water gradient, rocks, front sand and vignette are cached per pixel;
/// sand caustics are computed per frame only on the bottom rows (one table
/// sin per pixel through the angle-addition identity), light shafts per row
/// span (reused over several rows at lower render quality), and every fish,
/// leaf, flake and bubble only inside its own bounding box.
class TidalAquariumScene : public Scenes::Scene {
    // Rocks and front sand over the scene: out = below·keep + add +
    // sand_caustic·ws + rock_caustic·wr.
    struct Front {
        std::vector<float> keep, ws, wr;
        std::vector<ShaderPort::V3> add;
        void reset(size_t n);
        void paint(size_t i, float m, const ShaderPort::V3& color, float ws_new, float wr_new);
    };
    struct BackSand {
        int index;
        float cover;
        ShaderPort::V3 base;  // sand colour × brightness × grain
        float grain;
    };
    enum Species { Cichlid, Tetra, Angel };

    ShaderPort::ExpNeg exp_;
    ShaderPort::Sin sin_;
    ShaderPort::Output out_{1.9f};
    int w_ = 0, h_ = 0;
    float aa_ = 0.0f, x_off_ = 0.0f;
    int bottom_row_ = 0;   // first row with sand or rocks
    int surface_row_ = 0;  // last row the surface glow reaches
    std::vector<ShaderPort::V3> px_, water_;
    std::vector<float> vignette_;
    std::vector<float> col_s39_, col_c39_, col_s43_, col_c43_;  // per column, for the caustics
    std::vector<float> caustic_s_, caustic_r_;                  // per bottom pixel, per frame
    std::vector<BackSand> back_sand_;
    Front front_;
    double time_ = 0.0;

    [[nodiscard]] float ux(int x) const;
    [[nodiscard]] float uy(int y) const;
    [[nodiscard]] int to_x(float u) const;
    [[nodiscard]] int to_y(float v) const;
    [[nodiscard]] float cover(float d) const;
    void build_static();
    void draw_shafts(float t, int step);
    void draw_caustics_and_back_sand(float t);
    void draw_plants(float t, bool foreground);
    void draw_leafy_plants(float t);
    void draw_fish(float t, float cx, float cy, float size, float facing, float seed, float depth, Species species);
    void draw_flakes(float t);
    void apply_front();
    void draw_bubbles_and_motes(float t);
    void draw_surface(float t);

public:
    void initialize(int width, int height) override;
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void register_properties() override {}
    void set_random_seed(uint32_t) override {}
    [[nodiscard]] bool supports_virtual_time() const override { return true; }
    tmillis_t get_default_duration() override { return 45000; }
    int get_default_weight() override { return 4; }
    [[nodiscard]] std::string get_name() const override { return "tidal_aquarium"; }
    [[nodiscard]] std::string get_category() const override { return "Ambient"; }
    [[nodiscard]] Scenes::SceneDescriptor get_descriptor() const override;
};

class TidalAquariumSceneWrapper : public Plugins::SceneWrapper {
public:
    std::unique_ptr<Scenes::Scene> create() override;
};

}  // namespace AmbientScenes
