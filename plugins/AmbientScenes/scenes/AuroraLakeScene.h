#pragma once

#include <shared/matrix/environment/look.h>
#include <shared/matrix/painter/Draw.h>

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

#include "ShaderPort.h"
#include "shared/matrix/Scene.h"
#include "shared/matrix/plugin/main.h"

namespace AmbientScenes {

/// Northern lights over a mountain lake: tall rays hanging in folded curtains,
/// a cabin with lit windows on the far shore, spruces in front, all of it
/// mirrored in the water. It is always a clear night; the land follows the
/// season (snow, spring green, autumn gold).
///
/// The mountains, shore and spruces are painted once per season. Each curtain
/// is a height profile table plus a few numbers per column, so a sky pixel
/// costs one lookup per curtain; the lake samples the finished rows above it.
class AuroraLakeScene : public Scenes::Scene {
public:
    static constexpr int Size = 128;
    static constexpr int Shore = 88;  // first row of water
    static constexpr int Curtains = 3;
    static constexpr int ProfileSize = 256;

private:
    struct LandPixel {
        int index;  // pixel
        float keep;
        Painting::Rgb color;  // premultiplied, by starlight
        float shine;          // how much aurora light it returns
    };
    struct Star {
        int index;
        Painting::Rgb color;
        float speed, phase;
    };
    struct Column {
        std::array<float, Curtains> base, inv_height, light, fringe;
    };

    Environment::SceneEnvironment environment_;
    std::array<float, 13> painted_look_{};
    float repaint_in_ = 0.0f;

    ShaderPort::Sin sin_;
    std::array<Painting::Rgb, ProfileSize> profile_{}, fringe_{};
    std::array<Column, Size> columns_{};
    std::array<Painting::Rgb, Size> glow_{};  // aurora light falling on the land, per column
    std::vector<Painting::Rgb> base_sky_;
    std::vector<Star> stars_;
    std::vector<LandPixel> far_, near_;
    Painting::Canvas cv_;
    std::vector<uint8_t> rgb_;
    double time_ = 0.0;

    void paint_land();
    void build_sky();
    void update_columns(float t, float storm);
    [[nodiscard]] Painting::Rgb aurora_at(int x, int y) const;
    void draw_sky(float t, int step);
    void draw_meteor(float t);
    void draw_layer(const std::vector<LandPixel>& layer);
    void draw_smoke(float t);
    void draw_lake(float t);

public:
    AuroraLakeScene();
    void initialize(int width, int height) override;
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void register_properties() override;
    void set_random_seed(uint32_t) override {}
    [[nodiscard]] bool supports_virtual_time() const override { return true; }
    // 2: repainted, follows the season.
    [[nodiscard]] int remote_contract_version() const override { return 2; }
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
