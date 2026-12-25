#pragma once

// Five more music-reactive places, cast by genre. They lean towards the
// styles the owner actually plays most (German rap, indie/pop, rock/punk):
//
//   audio_rain_window - moody night window: city bokeh is the spectrum,
//                       raindrops run down the glass on beats    (hiphop, chill)
//   audio_boombox     - teal boombox on a rooftop wall at golden hour; the cones
//                       pump, the box rocks, pigeons nod along  (hiphop, party)
//   audio_volcano     - island volcano at dusk; lava glows with the bass,
//                       fountains on kicks, eruption on drops    (rock, edm)
//   audio_festival    - open-air festival at sunset; the LED wall is the
//                       spectrum, crowd jumps, confetti on drops (rock, party)
//   audio_disco       - club full of dancers; moves land on the beat, floor
//                       tiles change on beats                    (party, edm)

#include <array>
#include <vector>

#include "BeatTiming.h"
#include "kit/AmbientMusicScene.h"
#include "kit/StreetKit.h"

namespace Scenes {

// --------------------------------------------------------------------------
class AudioRainWindowScene final : public AmbientMusicScene {
    struct Window {
        int x, y, w, h;
        AudioKit::RGB color;
        int band;
        float floor;  // 0 street .. 1 roof: louder music lights higher floors
    };
    struct Drop {
        float x, y, vy, size, wobble;
    };
    std::vector<Window> windows_;
    Painting::Canvas city_, room_;  // the still view and what stands inside
    std::vector<uint8_t> inRoom_;   // where room_ covers the glass
    std::vector<Drop> drops_;     // running drops
    std::vector<float> beads_;    // static bead mask (0..1) on the glass
    std::vector<float> trail_;    // wet trails left by running drops
    AudioKit::Envelope beat_, drop_;
    AudioKit::HueCycle palette_{{32.0f, 200.0f, 330.0f, 45.0f, 280.0f}};
    PropertyPointer<float> rain_ = MAKE_PROPERTY_MINMAX("rain_amount", float, 1.0f, 0.0f, 3.0f);
    PropertyPointer<bool> showMug_ = MAKE_PROPERTY("show_mug", bool, true);

    void init_world();
    void paint_city();
    void paint_room();

public:
    AudioRainWindowScene() { art_canvas_ = true; }
    [[nodiscard]] int remote_contract_version() const override { return 2; }
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void register_properties() override;
    std::string get_name() const override { return "audio_rain_window"; }
    [[nodiscard]] SceneDescriptor get_descriptor() const override;
};

// --------------------------------------------------------------------------
class AudioVolcanoScene final : public AmbientMusicScene {
    struct Ember {
        float x, y, vx, vy, life, maxLife, heat;
    };
    struct Puff {
        float x, y, r, life;
        int shape;
    };
    struct Lava {
        int x, y;
        float along, edge, tip;  // way down the slope, distance from the middle, how far it has cooled
        int band;
    };
    struct Billow {  // one texel of a cauliflower-shaped ash puff
        float alpha, dusk, under;
    };
    std::vector<Ember> embers_;
    std::vector<Puff> smoke_, steam_;
    AudioKit::Buffer art_, back_, front_;
    std::vector<uint8_t> land_, frontMask_;  // the mountain hides the plume, the coast hides the sea
    std::vector<float> glow_;                // where lava light falls
    std::vector<float> crust_;               // tiling crust pattern carried by the flows
    std::vector<Lava> lava_;
    std::vector<Billow> billows_;
    std::vector<std::pair<float, float>> bolt_;
    AudioKit::Envelope kick_, drop_, bolt_env_, beatGlow_;
    float boltCooldown_ = 0.0f, heat_ = 0.7f, flow_ = 0.0f, puffClock_ = 0.0f, steamClock_ = 0.0f;
    PropertyPointer<float> eruption_ = MAKE_PROPERTY_MINMAX("eruption_strength", float, 1.0f, 0.3f, 2.0f);
    PropertyPointer<bool> lightning_ = MAKE_PROPERTY("ash_lightning", bool, true);

    void init_world();
    void paint_mountain();
    void paint_flows();
    void paint_coast();
    void step_plume(float dt, float energy);
    void draw_puff(const Puff& p, const AudioKit::RGB* tones, float light, float alpha);

public:
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void register_properties() override;
    std::string get_name() const override { return "audio_volcano"; }
    [[nodiscard]] int remote_contract_version() const override { return 2; }
    [[nodiscard]] SceneDescriptor get_descriptor() const override;
};

// --------------------------------------------------------------------------
class AudioDiscoScene final : public AmbientMusicScene {
    struct Spot {  // a ray from the mirror ball
        float lon, rise, size;
        int band;
        bool tinted;
    };
    struct Cell {            // what a pixel of the club shows
        AudioKit::RGB base;  // the dark room
        int16_t lamp = -1;   // floor tile or light tube that colours it
        float share = 0.0f;  // how much of that light it gives
    };
    static constexpr int TileCols = 8, TileRows = 10, Tiles = TileCols * TileRows;
    static constexpr int Arches = 6, Tubes = 12, Lamps = Tiles + Arches + Tubes;
    std::vector<Cell> room_;
    std::vector<Spot> spots_;
    std::array<AudioKit::RGB, Lamps> light_{};
    std::array<float, Tiles> tileHue_{}, tileLit_{};
    AudioKit::BeatClock clock_;
    AudioKit::Envelope beat_, kick_, drop_;
    AudioKit::HueCycle palette_{{318.0f, 188.0f, 36.0f, 266.0f, 344.0f}};
    float spin_ = 0.0f;
    uint32_t beatCount_ = 0;
    PropertyPointer<float> spinSpeed_ = MAKE_PROPERTY_MINMAX("spin_speed", float, 1.0f, 0.2f, 3.0f);
    PropertyPointer<int> spotCount_ = MAKE_PROPERTY_MINMAX("spot_count", int, 70, 10, 160);

    void build_room();
    void next_pattern();
    void draw_ball();
    void draw_booth();
    void draw_dancer(size_t index);

public:
    AudioDiscoScene() { art_canvas_ = true; }
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void register_properties() override;
    std::string get_name() const override { return "audio_disco"; }
    [[nodiscard]] SceneDescriptor get_descriptor() const override;
};

// --------------------------------------------------------------------------
class AudioFestivalScene final : public AmbientMusicScene {
    struct Sprite {  // a person seen from behind; rim < 0 = transparent
        int w = 0, h = 0, cx = 0, cy = 0;
        std::vector<AudioKit::RGB> color;
        std::vector<float> rim;
    };
    struct Fan {
        float x, y, phase, eager;
        int row, look;
        float lift = 0.0f;  // 0 arms down .. 1 up
    };
    struct Confetti {
        float x, y, vx, vy, spin, life;
        int color;
    };
    AudioKit::Buffer sky_;       // evening sky with clouds, two panels wide, tiles
    AudioKit::Buffer sunset_;    // light of the sun that has just set
    AudioKit::Buffer set_;       // hills, tents, stage and field; red < 0 = sky or screen
    std::vector<Sprite> looks_;  // rows x looks x poses
    std::vector<Fan> crowd_;
    std::vector<Confetti> confetti_;
    std::array<float, 14> wall_{}, wallPeak_{};
    AudioKit::Envelope beat_, kick_, drop_;
    AudioKit::HueCycle palette_{{28.0f, 330.0f, 190.0f, 45.0f, 275.0f}};
    AudioKit::BeatClock clock_;
    float energy_ = 0.3f, wheel_ = 0.4f, burst_ = 0.0f, burstDebt_ = 0.0f, crowdBuilt_ = -1.0f;
    PropertyPointer<float> crowdSize_ = MAKE_PROPERTY_MINMAX("crowd_density", float, 1.0f, 0.3f, 1.6f);
    PropertyPointer<bool> confettiOn_ = MAKE_PROPERTY("confetti_on_drop", bool, true);

    void init_world();
    void paint_sky();
    void paint_grounds();
    void paint_people();
    void gather_crowd();
    void draw_wheel();
    void draw_beams(const AudioKit::RGB& tint);
    void draw_screen();
    void draw_band(const AudioKit::RGB& tint);
    void draw_crowd(const AudioKit::RGB& tint, float dt);
    void draw_confetti(float dt);

public:
    AudioFestivalScene() { art_canvas_ = true; }
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void register_properties() override;
    std::string get_name() const override { return "audio_festival"; }
    [[nodiscard]] SceneDescriptor get_descriptor() const override;
    // 2: repainted festival grounds.
    [[nodiscard]] int remote_contract_version() const override { return 2; }
};

// --------------------------------------------------------------------------
class AudioBoomboxScene final : public AmbientMusicScene {
    BeatTiming timing_;
    struct Pigeon {
        float x, y;  // feet on the perch
        bool faces_left, on_box;
        float phase;
        float flight = 1.0f;  // 0..1 round trip after a drop, 1 = perched
    };
    struct Window {
        uint8_t x, y, band, floor;
    };
    Painting::Canvas backdrop_, frame_, box_;  // rooftop view, the frame in work, the box with its moving parts
    Painting::Sprite body_;
    std::vector<Window> windows_;  // skyline windows that rise with the spectrum
    std::vector<Pigeon> pigeons_;
    std::vector<Painting::Point> motes_;
    std::vector<float> eq_;
    AudioKit::Envelope beat_, kick_, drop_;
    float cone_ = 0.0f, coneV_ = 0.0f, reel_ = 0.0f, rock_ = 0.0f, rockV_ = 0.0f;
    int side_ = 1;
    PropertyPointer<float> pump_ = MAKE_PROPERTY_MINMAX("speaker_pump", float, 1.0f, 0.0f, 2.0f);

    void paint_rooftop();
    void paint_box();
    void draw_moving_parts(float push);
    void draw_pigeon(const Pigeon& p, float x, float y);

public:
    AudioBoomboxScene() { art_canvas_ = true; }
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void register_properties() override;
    std::string get_name() const override { return "audio_boombox"; }
    [[nodiscard]] SceneDescriptor get_descriptor() const override;
    // 3: repainted on a rooftop at golden hour, with pigeons.
    [[nodiscard]] int remote_contract_version() const override { return 3; }
};

using AudioRainWindowSceneWrapper = AmbientSceneWrapper<AudioRainWindowScene>;
using AudioVolcanoSceneWrapper = AmbientSceneWrapper<AudioVolcanoScene>;
using AudioDiscoSceneWrapper = AmbientSceneWrapper<AudioDiscoScene>;
using AudioFestivalSceneWrapper = AmbientSceneWrapper<AudioFestivalScene>;
using AudioBoomboxSceneWrapper = AmbientSceneWrapper<AudioBoomboxScene>;

}  // namespace Scenes
