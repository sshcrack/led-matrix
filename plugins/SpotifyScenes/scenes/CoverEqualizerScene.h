#pragma once

#include <vector>

#include "SpotifyArtworkScene.h"

namespace Scenes {
/// "spotify_equalizer": the album cover fills the panel as a night print in
/// its own accent colours, and glass tubes full of the real artwork rise in
/// front of it with the music, lighting the print above them. A new track
/// fills the tubes to the top with its cover, then they settle into the music.
class CoverEqualizerScene final : public SpotifyArtworkScene {
    PropertyPointer<int> bands = MAKE_PROPERTY_MINMAX("bands", int, 16, 6, 32);
    PropertyPointer<float> dim_level = MAKE_PROPERTY_MINMAX("dim_level", float, 0.30f, 0.0f, 0.7f);
    PropertyPointer<bool> mirror = MAKE_PROPERTY("mirror", bool, false);
    PropertyPointer<bool> peak_caps = MAKE_PROPERTY("peak_caps", bool, true);
    PropertyPointer<int> band_gap = MAKE_PROPERTY_MINMAX("band_gap", int, 1, 0, 3);
    PropertyPointer<float> responsiveness = MAKE_PROPERTY_MINMAX("responsiveness", float, 1.0f, 0.3f, 2.0f);

    std::vector<float> level_bands_;       // smoothed band height 0..1
    std::vector<float> band_peak_;         // auto-gain per band
    std::vector<Rgb> night_, prev_night_;  // the unlit print, cover_size²
    std::vector<float> cap_;          // falling peak cap 0..1
    std::vector<float> cap_hold_;     // seconds a cap stays before falling

protected:
    [[nodiscard]] ArtworkOptions artwork_options() const override;
    void draw(rgb_matrix::FrameCanvas* canvas, float dt) override;
    void on_track_changed() override;
    float transition_seconds() const override { return 2.0f; }

public:
    void initialize(int width, int height) override
    {
        SpotifyArtworkScene::initialize(width, height);
        set_target_fps(30);  // slow ambient motion; 60 fps would double the Pi cost
    }
    [[nodiscard]] string get_name() const override { return "spotify_equalizer"; }
    [[nodiscard]] SceneDescriptor get_descriptor() const override;
    void register_properties() override;
    tmillis_t get_default_duration() override { return 25000; }
};

class CoverEqualizerSceneWrapper : public Plugins::SceneWrapper {
    std::unique_ptr<Scenes::Scene> create() override;
};
}  // namespace Scenes
