#pragma once

#include <array>
#include <vector>

#include "ShaderPort.h"
#include "shared/matrix/Scene.h"
#include "shared/matrix/plugin/main.h"

namespace AmbientScenes {

/// A lava lamp on a sideboard. Blobs of wax rise, sink, merge and split in the
/// glass, and the lamp lights the wall and the things next to it.
///
/// The wall, the furniture and the metal are cached per pixel; per frame only
/// the light colour changes on them, and the wax field runs inside the glass.
class MetaBlobScene : public Scenes::Scene {
    struct Blob {
        float x, y;            // centre in the 128×128 design space
        float r, inv_reach2;   // radius and 1 / (support radius)^2
        float stretch;         // taller than wide while it moves
    };
    struct GlassPixel {
        int index;
        float x, y;
        float edge;  // 0 in the middle of the glass, 1 at its side
        float cover;
    };

    PropertyPointer<int> num_blobs = MAKE_PROPERTY_MINMAX("num_blobs", int, 10, 1, 24);
    PropertyPointer<float> threshold = MAKE_PROPERTY_MINMAX("threshold", float, 0.0003f, 0.00003f, 0.0012f);
    PropertyPointer<float> speed = MAKE_PROPERTY_MINMAX("speed", float, 0.25f, 0.03f, 1.5f);
    PropertyPointer<float> move_range = MAKE_PROPERTY_MINMAX("move_range", float, 0.5f, 0.05f, 1.0f);
    PropertyPointer<bool> audio_reactive = MAKE_PROPERTY("audio_reactive", bool, false);
    PropertyPointer<float> audio_strength = MAKE_PROPERTY_MINMAX("audio_strength", float, 0.75f, 0.0f, 2.0f);
    PropertyPointer<float> color_speed = MAKE_PROPERTY_MINMAX("color_speed", float, 0.015f, 0.0f, 0.25f);

    ShaderPort::Output out_{1.9f};
    ShaderPort::Sin sin_;
    int w_ = 0, h_ = 0;
    std::vector<ShaderPort::V3> room_, metal_, px_;
    std::vector<float> lit_;  // how much lamp light reaches a room pixel
    std::vector<GlassPixel> glass_;
    std::vector<Blob> blobs_;

    double flow_ = 0.0, colour_ = 0.0;  // advance with the speed settings and the music
    float bass_ = 0.0f, energy_ = 0.0f, beat_ = 0.0f, beat_shown_ = 0.0f, drop_ = 0.0f, drop_shown_ = 0.0f, colour_push_ = 0.0f;
    uint64_t last_beat_ = 0, last_drop_ = 0, last_section_ = 0;

    void build();
    void listen(float dt);
    void move_blobs();

public:
    using Scene::Scene;

    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void initialize(int width, int height) override;
    void register_properties() override;

    [[nodiscard]] bool supports_virtual_time() const override { return true; }
    tmillis_t get_default_duration() override { return 30000; }
    int get_default_weight() override { return 1; }
    [[nodiscard]] std::string get_name() const override { return "metablob"; }
    [[nodiscard]] std::string get_category() const override { return "Ambient"; }
    // 2: the free-floating blobs moved into a lava lamp.
    [[nodiscard]] int remote_contract_version() const override { return 2; }
    [[nodiscard]] Scenes::SceneDescriptor get_descriptor() const override;

    Scenes::SceneCapabilities get_capabilities() const override
    {
        auto caps = Scenes::Scene::get_capabilities();
        caps.supports_audio = true;
        caps.supports_remote_rendering = true;
        return caps;
    }

    [[nodiscard]] Previews::SceneSpec get_preview_spec() const override
    {
        auto spec = Previews::SceneSpec::with_inputs({Previews::Inputs::Audio});
        spec.set_property("audio_reactive", true).set_property("audio_strength", 1.0f);
        return spec;
    }
};

class MetaBlobSceneWrapper : public Plugins::SceneWrapper {
    std::unique_ptr<Scenes::Scene> create() override;
};
}  // namespace AmbientScenes
