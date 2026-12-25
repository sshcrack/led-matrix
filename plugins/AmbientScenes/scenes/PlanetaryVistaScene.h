#pragma once

#include <vector>

#include "ShaderPort.h"
#include "shared/matrix/Scene.h"
#include "shared/matrix/plugin/main.h"
#include "shared/matrix/plugin/property.h"

namespace AmbientScenes {

enum class VistaWorld { VIOLET, EMBER, ICE };

/// The shore of an alien sea under a giant, storm-banded planet. It half sinks
/// behind the horizon and mirrors in the water; two moons drift past, one of
/// them throwing its shadow on the clouds, and now and then a meteor falls.
///
/// Everything that does not move is cached per pixel at initialize(): the
/// planet's shading, the sky, the sea stacks and the shore. The cloud tops are
/// baked once into a longitude/latitude texture, so the rotation costs one
/// bilinear lookup per planet pixel, and the sea samples the finished sky.
class PlanetaryVistaScene : public Scenes::Scene {
    struct PlanetPixel {
        int index;
        float lon, lat;      // texture position at rotation 0
        float light;         // sunlight on the cloud tops
        ShaderPort::V3 rim;  // light in the atmosphere at the limb
    };
    struct Star {
        int index;
        ShaderPort::V3 color;
        float speed, phase;
    };
    struct Moon {
        float x, y, r;
        ShaderPort::V3 color;
        uint32_t seed;
    };

    static constexpr int TexW = 256, TexH = 128;

    PropertyPointer<Plugins::EnumProperty<VistaWorld>> world_ = MAKE_ENUM_PROPERTY("world", VistaWorld, VistaWorld::VIOLET);

    ShaderPort::Output out_{1.9f};
    ShaderPort::Sin sin_;
    int w_ = 0, h_ = 0, horizon_ = 0;
    VistaWorld built_ = VistaWorld::VIOLET;
    std::vector<ShaderPort::V3> px_, sky_, clouds_;
    std::vector<uint8_t> is_planet_;
    std::vector<PlanetPixel> planet_;
    std::vector<Star> stars_;
    ShaderPort::Overlay stacks_, shore_;  // rocks on the horizon (mirrored) and the near shore
    std::vector<float> foam_;             // glowing surf along the near shore
    double time_ = 0.0;

    void build();
    void build_clouds();
    void draw_moon(const Moon& moon, bool shadow_on_planet);
    void draw_meteor(float t);
    void draw_sea(float t);

public:
    void initialize(int width, int height) override;
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void register_properties() override;
    void set_random_seed(uint32_t) override {}
    [[nodiscard]] bool supports_virtual_time() const override { return true; }
    tmillis_t get_default_duration() override { return 45000; }
    int get_default_weight() override { return 4; }
    [[nodiscard]] std::string get_name() const override { return "planetary_vista"; }
    [[nodiscard]] std::string get_category() const override { return "Ambient"; }
    // 2: the ringed planet over ridges became a giant over an alien sea.
    [[nodiscard]] int remote_contract_version() const override { return 2; }
    [[nodiscard]] Scenes::SceneDescriptor get_descriptor() const override;
};

class PlanetaryVistaSceneWrapper : public Plugins::SceneWrapper {
public:
    std::unique_ptr<Scenes::Scene> create() override;
};

}  // namespace AmbientScenes
