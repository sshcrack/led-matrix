#pragma once

#include <vector>

#include "SpotifyArtworkScene.h"

namespace Scenes {
/// "spotify_vinyl": the current track as a record on a walnut hi-fi turntable,
/// seen from above. Either a picture disc printed with the album art, or black
/// vinyl with the art as its centre label. Grooves catch a fixed light, the
/// deck's lamps follow the music and the tonearm creeps inwards with the track
/// progress. For a new track the arm lifts, the old record is taken off and
/// the next one is laid on the platter.
class VinylScene final : public SpotifyArtworkScene {
    PropertyPointer<int> label_percent = MAKE_PROPERTY_MINMAX("label_percent", int, 100, 30, 100);
    PropertyPointer<float> rpm = MAKE_PROPERTY_MINMAX("rpm", float, 6.0f, 0.0f, 33.3f);
    PropertyPointer<float> sheen_strength = MAKE_PROPERTY_MINMAX("sheen_strength", float, 0.5f, 0.0f, 1.0f);
    PropertyPointer<int> background_brightness = MAKE_PROPERTY_MINMAX("background_brightness", int, 30, 0, 80);
    PropertyPointer<bool> show_tonearm = MAKE_PROPERTY("show_tonearm", bool, true);

    /// Static per-pixel geometry of the disc, rebuilt when the size changes.
    struct DiscPixel {
        int index;
        float dx, dy;  // offset from the centre in disc radii
        float r;       // distance from the centre in disc radii
        float groove;  // 0..1 groove relief, fixed (grooves are concentric)
        float sheen;   // 0..1 reflection of the fixed light
        float edge;    // anti-aliased coverage at the rim
    };
    /// A pixel of the platter's rim, whose strobe dots turn.
    struct RimPixel {
        int index;
        float turn;  // angle in dots
        float cover, light;
    };
    std::vector<DiscPixel> disc_;
    std::vector<RimPixel> rim_;
    std::vector<Rgb> deck_;     // the lit turntable without record, arm and lamps
    std::vector<float> spill_;  // how much cover-coloured light a deck pixel gets
    std::vector<Rgb> glow_;     // that light, on a coarse grid
    int disc_w_ = 0, disc_h_ = 0;
    float radius_ = 0, cx_ = 0, cy_ = 0, unit_ = 1;
    float pivot_x_ = 0, pivot_y_ = 0;  // of the tonearm
    float angle_ = 0, prev_angle_ = 0, platter_ = 0;
    std::vector<uint8_t> inside_;  // 1 where the disc fully covers the pixel

    void build_geometry(int W, int H);
    void paint_deck(int W, int H);
    void draw_record(const Artwork& art, float angle, int ox, int oy, int W, int H);
    void draw_lamps(int W, int H);
    void draw_tonearm(int W, int H, float needle_r, float lifted);
    void spot(float x, float y, float r, Rgb col, float alpha, int W, int H);

protected:
    [[nodiscard]] ArtworkOptions artwork_options() const override;
    void draw(rgb_matrix::FrameCanvas* canvas, float dt) override;
    void on_track_changed() override;
    float transition_seconds() const override { return 2.8f; }

public:
    void initialize(int width, int height) override
    {
        SpotifyArtworkScene::initialize(width, height);
        set_target_fps(30);  // slow ambient motion; 60 fps would double the Pi cost
    }
    [[nodiscard]] string get_name() const override { return "spotify_vinyl"; }
    [[nodiscard]] SceneDescriptor get_descriptor() const override;
    void register_properties() override;
    tmillis_t get_default_duration() override { return 25000; }
};

class VinylSceneWrapper : public Plugins::SceneWrapper {
    std::unique_ptr<Scenes::Scene> create() override;
};
}  // namespace Scenes
