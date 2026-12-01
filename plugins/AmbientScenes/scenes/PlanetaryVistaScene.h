#pragma once

#include <vector>

#include "ShaderPort.h"
#include "shared/matrix/Scene.h"
#include "shared/matrix/plugin/main.h"

namespace AmbientScenes {

/// Native version of `shader:scenic_planetary_vista`: a ringed gas giant over
/// layered alien ridges, a small moon on a tilted orbit that passes behind
/// and in front of the planet, twinkling stars and now and then a meteor.
/// Runs on the Pi without the desktop app; the shader stays available.
///
/// Everything that does not move is cached per pixel at initialize(): the
/// sphere geometry and lighting of the planet, the rings in front of it, the
/// atmosphere and the terrain with its mist. The planet's cloud bands are
/// baked once into a longitude/latitude texture, so its rotation costs one
/// bilinear lookup per planet pixel; the nebula is refreshed a few rows per
/// frame (fewer at lower render quality).
class PlanetaryVistaScene : public Scenes::Scene {
    struct PlanetPixel {
        int index;
        float lon;   // texture column at rotation 0
        float lat;   // texture row
        float a;     // surface multiplier (diffuse, band shadow, ring shadow)
        ShaderPort::V3 b;  // additive limb light
    };
    struct StarPixel {
        int index;
        ShaderPort::V3 color;  // colour × coverage
        float speed, phase;
    };

    static constexpr int TexW = 256, TexH = 128;

    ShaderPort::Output out_{1.75f};
    ShaderPort::Sin sin_;
    int w_ = 0, h_ = 0;
    std::vector<ShaderPort::V3> px_;
    std::vector<ShaderPort::V3> sky_;     // background + nebula + atmosphere (non-planet pixels)
    std::vector<ShaderPort::V3> atmo_;    // atmosphere part of sky_
    std::vector<float> nebula_band_;      // per pixel: diagonal band weight of the nebula
    std::vector<uint8_t> is_planet_;
    std::vector<uint8_t> hidden_;         // fully covered by terrain: no need to refresh
    std::vector<PlanetPixel> planet_;
    std::vector<StarPixel> stars_;
    std::vector<float> bands_;            // TexW × TexH band mix factor
    ShaderPort::Overlay rings_;           // rings in front of the planet
    ShaderPort::Overlay land_;            // ridges, valley mist and vignette
    int nebula_row_ = 0;
    double time_ = 0.0;

    [[nodiscard]] float px_x(int x) const;
    [[nodiscard]] float px_y(int y) const;
    void build_static();
    void refresh_nebula_row(int y, float t);
    void draw_moon(float t, bool behind);
    void draw_meteor(float t);

public:
    void initialize(int width, int height) override;
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void register_properties() override {}
    void set_random_seed(uint32_t) override {}
    [[nodiscard]] bool supports_virtual_time() const override { return true; }
    tmillis_t get_default_duration() override { return 45000; }
    int get_default_weight() override { return 4; }
    [[nodiscard]] std::string get_name() const override { return "planetary_vista"; }
    [[nodiscard]] std::string get_category() const override { return "Ambient"; }
    [[nodiscard]] Scenes::SceneDescriptor get_descriptor() const override;
};

class PlanetaryVistaSceneWrapper : public Plugins::SceneWrapper {
public:
    std::unique_ptr<Scenes::Scene> create() override;
};

}  // namespace AmbientScenes
