#pragma once

#include <array>
#include <complex>
#include <cstdint>
#include <vector>

#include "shared/matrix/Scene.h"
#include "shared/matrix/plugin/main.h"

namespace Scenes {
enum class JuliaLook { SPIRAL = 0, LAGOON = 1, GALAXY = 2 };

class JuliaSetSceneWrapper final : public Plugins::SceneWrapper {
public:
    std::unique_ptr<Scene> create() override;
};

/// Julia sets drawn as lit relief. Every pixel also iterates the derivative,
/// which gives its distance to the set: the distance antialiases the fine
/// structure (detail smaller than a pixel melts into one glow colour instead
/// of speckle) and its direction lights the slopes.
class JuliaSetScene final : public Scene {
public:
    void initialize(int width, int height) override;
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    [[nodiscard]] string get_name() const override { return "julia_set"; }
    [[nodiscard]] std::string get_category() const override { return "Fractals"; }
    [[nodiscard]] SceneDescriptor get_descriptor() const override;
    [[nodiscard]] bool supports_virtual_time() const override { return true; }
    [[nodiscard]] int remote_contract_version() const override { return 2; }

    tmillis_t get_default_duration() override { return 20000; }
    int get_default_weight() override { return 1; }

protected:
    void register_properties() override;

private:
    using Rgb = std::array<float, 3>;
    struct Sample {
        Rgb color;
        float relief;  // -1..1, slope towards the light
        bool fine;     // detail smaller than a pixel: worth a second sample
    };

    std::array<Rgb, 256> bands_{};  // cyclic gradient outside the set
    std::array<Rgb, 64> inside_{};  // from the heart of the set to its rim
    Rgb glow_{};
    float trap_scale_ = 1.0f;
    int palette_ = -1;
    std::vector<uint8_t> frame_;
    unsigned field_ = 0;

    PropertyPointer<Plugins::EnumProperty<JuliaLook>> look_ = MAKE_ENUM_PROPERTY("look", JuliaLook, JuliaLook::SPIRAL);
    PropertyPointer<float> zoom_ = MAKE_PROPERTY_MINMAX("zoom", float, 1.0f, 0.1f, 3.0f);
    PropertyPointer<float> move_speed_ = MAKE_PROPERTY_MINMAX("move_speed", float, 0.1f, 0.0f, 1.0f);
    PropertyPointer<int> max_iterations_ = MAKE_PROPERTY_MINMAX("max_iterations", int, 100, 10, 500);
    PropertyPointer<bool> animate_params_ = MAKE_PROPERTY("animate_params", bool, true);
    PropertyPointer<float> color_shift_ = MAKE_PROPERTY_MINMAX("color_shift", float, 0.0f, 0.0f, 1.0f);

    void build_palette(JuliaLook look);
    [[nodiscard]] Sample sample(float zr, float zi, std::complex<float> c, int max_iter, float inv_pixel, float phase, float lx,
                                float ly) const;
};
}  // namespace Scenes
