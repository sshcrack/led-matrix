#pragma once

#include <shared/matrix/audio_kit.h>
#include <shared/matrix/painter/Draw.h>

#include <array>
#include <cstdint>
#include <vector>

#include "shared/matrix/Scene.h"
#include "shared/matrix/plugin/main.h"

namespace AmbientScenes {

/// A night drive through a road tunnel lit by neon hoops: tiled walls take the
/// colour of the hoops passing overhead, light tubes run along the sides, the
/// wet road mirrors everything and a car with red tail lights leads the way
/// through gentle bends.
///
/// Where each pixel's ray meets the tunnel (and, on the road, where the mirrored
/// ray does) is looked up from a table made once; the light along the tunnel is
/// worked out per frame for a few hundred depths. A pixel is then two or three
/// lookups and a handful of multiplies.
class NeonTunnelScene : public Scenes::Scene {
public:
    static constexpr int Size = 128;
    static constexpr int Map = 384;     // table of rays around the vanishing point
    static constexpr int Depths = 512;  // logarithmic depth steps
    static constexpr int TexRound = 128, TexLong = 256;

private:
    struct Ray {
        uint16_t depth;         // depth step of the hit
        uint16_t mirror_depth;  // on the road: where the mirrored ray ends
        uint8_t round;          // texture column: around the wall, or across the road
        uint8_t mirror_round;
        uint8_t road;   // 1 on the road
        uint8_t shade;  // corner darkening
    };
    struct Depth {            // what the tunnel looks like at one distance, per frame
        Painting::Rgb light;  // on the walls
        Painting::Rgb tube;   // the neon itself
        Painting::Rgb air;    // haze
        int along;            // texture row
        float detail;         // how much texture is still visible
        float rail;           // brightness of the light tubes at the sides
        int bend_x, bend_y;
    };

    // Keys of the former abstract tunnel, so saved presets keep their settings.
    PropertyPointer<float> speed = MAKE_PROPERTY_MINMAX("speed", float, 2.0f, 0.1f, 6.0f);
    PropertyPointer<float> distance_factor = MAKE_PROPERTY_MINMAX("distance_factor", float, 100.0f, 20.0f, 240.0f);
    PropertyPointer<float> angle_factor = MAKE_PROPERTY_MINMAX("angle_factor", float, 8.0f, 2.0f, 18.0f);
    PropertyPointer<bool> audio_reactive = MAKE_PROPERTY("audio_reactive", bool, false);
    PropertyPointer<float> audio_strength = MAKE_PROPERTY_MINMAX("audio_strength", float, 0.8f, 0.0f, 2.0f);
    PropertyPointer<float> hue_shift_speed = MAKE_PROPERTY_MINMAX("hue_shift_speed", float, 1.0f, 0.0f, 4.0f);

    std::vector<Ray> rays_;
    std::vector<Painting::Rgb> wall_, road_;  // painted surfaces
    std::vector<float> puddle_;               // how wet the road is
    std::array<float, Depths> distance_{};
    std::array<Depth, Depths> depths_{};
    std::array<float, TexRound> rail_{};  // light tubes around the wall
    int rails_ = 0;
    Painting::Canvas cv_;
    std::vector<uint8_t> rgb_;

    float time_ = 0.0f;
    double travel_ = 0.0;
    float colour_ = 0.0f;
    float bass_ = 0.0f, mids_ = 0.0f, treble_ = 0.0f, balance_ = 0.0f;
    float beat_ = 0.0f, drop_ = 0.0f;
    AudioKit::EventTracker events_;

    void build_rays();
    void paint_surfaces();
    void update_audio(float dt);
    [[nodiscard]] Painting::Rgb neon(long hoop) const;
    void light_tunnel();
    void draw_tunnel();
    void draw_car();

public:
    using Scene::Scene;
    NeonTunnelScene() = default;
    ~NeonTunnelScene() override = default;

    Scenes::SceneCapabilities get_capabilities() const override
    {
        auto caps = Scenes::Scene::get_capabilities();
        caps.supports_audio = true;
        return caps;
    }
    [[nodiscard]] Previews::SceneSpec get_preview_spec() const override
    {
        auto spec = Previews::SceneSpec::with_inputs({Previews::Inputs::Audio});
        spec.set_property("audio_reactive", true).set_property("audio_strength", 1.0f);
        return spec;
    }
    void register_properties() override;
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void initialize(int width, int height) override;

    [[nodiscard]] bool supports_virtual_time() const override { return true; }
    // 2: the road tunnel; the same properties mean a new picture.
    [[nodiscard]] int remote_contract_version() const override { return 2; }
    tmillis_t get_default_duration() override { return 30000; }
    int get_default_weight() override { return 1; }
    [[nodiscard]] std::string get_name() const override { return "neontunnel"; }
    [[nodiscard]] std::string get_category() const override { return "Ambient"; }
    [[nodiscard]] Scenes::SceneDescriptor get_descriptor() const override;
};

class NeonTunnelSceneWrapper : public Plugins::SceneWrapper {
public:
    std::unique_ptr<Scenes::Scene> create() override;
};

}  // namespace AmbientScenes
