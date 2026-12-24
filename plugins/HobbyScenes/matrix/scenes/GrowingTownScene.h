#pragma once

#include <optional>

#include "Backdrop.h"
#include "HobbyScene.h"
#include "TownPlan.h"

namespace Hobbies {

// A town by a lake that really grows: it starts as one farmhouse on the panel's first day
// and gains houses, a church, a windmill, boats and a big wheel over about two years.
// Every panel has its own town. The state is a function of the seed, the first day and the
// clock, so nothing is simulated or saved in between.
class GrowingTownScene final : public HobbySceneBase {
    struct Window {
        int x, y, w, h;
        Rgb glass;
        float offset;  ///< 0..1, when its people are home
    };
    struct Chimney {
        float x, y, offset;
    };
    PropertyPointer<int> age_days_ = MAKE_PROPERTY_MINMAX("age_days", int, -1, -1, 3650);

    std::optional<Town::Plan> plan_;
    std::uint32_t seed_ = 0;
    float age_ = 0;
    float drawn_age_ = -1;
    std::vector<float> backdrop_;
    std::vector<uint8_t> sky_;
    std::vector<Window> windows_;
    std::vector<Chimney> chimneys_;
    std::vector<Point> lamps_;
    EnvironmentKey key_{};

    void update_age();
    void build_backdrop();
    void draw_house(const Artwork& a, const Town::House& house);
    void draw_church(const Artwork& a);
    void draw_mill(const Artwork& a);
    void draw_wheel();
    void draw_sails();
    void draw_lights();
    void draw_smoke();
    void draw_lake();
    void draw_boats();

public:
    GrowingTownScene();
    void initialize(int width, int height) override;
    void register_properties() override;
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    [[nodiscard]] std::string get_name() const override { return "growing_town"; }
    [[nodiscard]] std::string get_category() const override { return "Ambient"; }
    [[nodiscard]] Scenes::SceneDescriptor get_descriptor() const override;
    [[nodiscard]] Previews::SceneSpec get_preview_spec() const override
    {
        auto spec = Previews::SceneSpec::with_inputs({Previews::Inputs::Audio});
        spec.set_property("age_days", 365);
        return spec;
    }
};

/// Gives this panel its town on the first start and publishes it for the scene, also on
/// the desktop worker (Runtime Input "town").
void publish_town(Config::MainConfig* config);

}  // namespace Hobbies
