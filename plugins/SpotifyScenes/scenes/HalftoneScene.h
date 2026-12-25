#pragma once

#include <vector>

#include "SpotifyArtworkScene.h"

namespace Scenes {
/// "spotify_halftone": the album cover as a pop-art screen print. Light ink sits
/// in a 45 degree dot screen over a deep tone of the same picture; every pixel is
/// screened on its own, so outlines stay sharp inside the dots. Beats send rings
/// through the screen and a new cover grows out of the dots of the old one.
/// Square dots turn the print into a mosaic of glazed tiles.
class HalftoneScene final : public SpotifyArtworkScene {
    PropertyPointer<int> dot_size = MAKE_PROPERTY_MINMAX("dot_size", int, 6, 3, 12);
    PropertyPointer<float> ripple_strength = MAKE_PROPERTY_MINMAX("ripple_strength", float, 0.5f, 0.0f, 1.0f);
    PropertyPointer<float> breathing = MAKE_PROPERTY_MINMAX("breathing", float, 0.4f, 0.0f, 1.0f);
    PropertyPointer<float> background_glow = MAKE_PROPERTY_MINMAX("background_glow", float, 0.12f, 0.0f, 0.5f);
    PropertyPointer<bool> square_dots = MAKE_PROPERTY("square_dots", bool, false);

    /// One pixel of the screen, rebuilt when the size or the dots change.
    struct ScreenPixel {
        float dist;   // to the centre of its dot
        float bevel;  // tiles: light on the edges
        int ring;     // dot centre to panel centre, whole pixels
    };
    /// One pixel of the artwork, separated into its two inks.
    struct Ink {
        Rgb light, deep;
        float tone;  // 0..1, decides the dot size
    };
    std::vector<ScreenPixel> screen_;
    std::vector<Ink> ink_, prev_ink_;
    std::vector<float> ripple_, wave_, wipe_;  // per ring
    int screen_w_ = 0, screen_h_ = 0, screen_dot_ = 0;
    bool screen_square_ = false;
    std::string ink_track_;
    std::vector<float> ripples_;  // ages in seconds
    float pitch_ = 6.0f;

    void build_screen(int W, int H, int dot, bool square);
    void separate(const Artwork& art, std::vector<Ink>& out, int W, int H) const;

protected:
    [[nodiscard]] ArtworkOptions artwork_options() const override;
    void draw(rgb_matrix::FrameCanvas* canvas, float dt) override;
    void on_track_changed() override { ripples_.clear(); }

public:
    void initialize(int width, int height) override
    {
        SpotifyArtworkScene::initialize(width, height);
        set_target_fps(30);  // slow ambient motion; 60 fps would double the Pi cost
    }
    [[nodiscard]] string get_name() const override { return "spotify_halftone"; }
    [[nodiscard]] SceneDescriptor get_descriptor() const override;
    void register_properties() override;
    tmillis_t get_default_duration() override { return 25000; }
    float transition_seconds() const override { return 1.8f; }
};

class HalftoneSceneWrapper : public Plugins::SceneWrapper {
    std::unique_ptr<Scenes::Scene> create() override;
};
}  // namespace Scenes
