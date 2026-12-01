#pragma once

#include <array>
#include <vector>

#include "ShaderPort.h"
#include "shared/matrix/Scene.h"
#include "shared/matrix/plugin/main.h"

namespace AmbientScenes {

/// Native version of `shader:scenic_aurora`: aurora curtains over a mountain
/// lake, mirrored in the water, with a spruce shore and an occasional
/// substorm. Runs on the Pi without the desktop app; the shader stays
/// available as well.
///
/// Each curtain's vertical profile (crest, halo, hanging curtain, fringe) is
/// one table, so a sky pixel costs a lookup and a few multiply-adds per
/// curtain; curtain heights, folds and tints are computed per column. Only
/// the sky rows are evaluated, on a lattice that coarsens with
/// render_quality_scale(); the lake samples the finished sky rows, and the
/// mountains, spruces and shore are one cached overlay.
class AuroraLakeScene : public Scenes::Scene {
public:
    static constexpr int Layers = 6;
    static constexpr int ProfileSize = 1024;

private:
    struct Profile {
        float a, b, f, h;  // crest+halo, hanging curtain, substorm fringe, haze
    };
    struct Column {  // per frame
        std::array<float, Layers> center;
        std::array<ShaderPort::V3, Layers> a, b, f;
    };
    struct StarPixel {
        int index;
        ShaderPort::V3 color;  // colour × brightness × vignette
        float speed, phase;
    };
    struct WaterRow {
        float py;  // shader y of the row
        int y0;    // reflected sky row
        float fy;  // weight of the row below y0
    };

    ShaderPort::ExpNeg exp_;
    ShaderPort::Sin sin_;
    ShaderPort::Output out_{2.2f};

    int w_ = 0, h_ = 0, sky_rows_ = 0;
    std::vector<std::array<Profile, ProfileSize>> profiles_;
    std::vector<ShaderPort::V3> px_;
    std::vector<ShaderPort::V3> sky_;       // aurora, then the finished sky, rows [0, sky_rows_)
    std::vector<ShaderPort::V3> sky_base_;  // static sky (gradient, horizon glow), vignetted
    std::vector<float> vignette_;
    std::vector<float> sky_y_;                  // per sky row: curtain-space y
    std::vector<float> col_x_;                  // per column: shader x
    std::vector<ShaderPort::V3> light_;         // per column: aurora light on the land
    std::vector<std::array<float, 4>> ripple_;  // per water pixel
    std::vector<WaterRow> water_;
    std::vector<StarPixel> stars_;
    std::vector<Column> columns_;
    ShaderPort::Overlay land_;
    double time_ = 0.0;

    [[nodiscard]] ShaderPort::V3 palette(float t) const;
    void build_static();
    void update_columns(float t, float storm, float storm_phase);
    [[nodiscard]] ShaderPort::V3 aurora_at(int col, int row) const;
    void render_aurora(int step);

public:
    void initialize(int width, int height) override;
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void register_properties() override {}
    void set_random_seed(uint32_t) override {}
    [[nodiscard]] bool supports_virtual_time() const override { return true; }
    tmillis_t get_default_duration() override { return 45000; }
    int get_default_weight() override { return 4; }
    [[nodiscard]] std::string get_name() const override { return "aurora_lake"; }
    [[nodiscard]] std::string get_category() const override { return "Ambient"; }
    [[nodiscard]] Scenes::SceneDescriptor get_descriptor() const override;
};

class AuroraLakeSceneWrapper : public Plugins::SceneWrapper {
public:
    std::unique_ptr<Scenes::Scene> create() override;
};

}  // namespace AmbientScenes
