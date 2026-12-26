#pragma once

// More music-reactive places, cast from the owner's actual Spotify genre
// cache on ledmat (German indie/pop/hip hop, pop, rock/punk/metal, classic and
// yacht rock, eurodance/hard techno, drum and bass, NDW):
//
//   audio_skatepark     - half-pipe at dusk; tricks land on the beat, the
//                         mural and city windows follow bands (rock: punk, pop punk)
//   audio_storm_front   - a shelf cloud rolls over a fishing village;
//                         bolts on onsets strike the sea, windows glow per band,
//                         waves and spray with the bass   (rock: AC/DC, nu metal)
//   audio_drum_kit      - drummer behind a red sparkle kit; sticks strike the
//                         drum that matches the detected voice  (rock, hiphop)
//   audio_tesla_coil    - a giant coil in a vaulted lab; bolts jump on the beat
//                         and light the hall               (edm: hard techno, electro)
//   audio_roller_rink   - retro roller disco seen from the rail; skaters push
//                         on the beat, neon stripes follow bands (party, edm: pop, eurodance)
//   audio_marina_sunset - sunset marina; sun and water shimmer with the music
//                         (chill, acoustic: yacht rock, indie pop)
//   audio_string_lights - summer-evening garden with garlands; bulbs follow
//                         bands, fireflies drift           (acoustic, chill: German indie)
//   audio_cassette      - mixtape close-up; reels spool, LED bars are the
//                         spectrum                         (acoustic, party: NDW, britpop)

#include <array>
#include <cstdint>
#include <vector>

#include "BeatTiming.h"
#include "kit/AmbientMusicScene.h"
#include "kit/FigureKit.h"
#include "kit/GenreVistaKit.h"

namespace Scenes {

// --------------------------------------------------------------------------
class AudioSkateparkScene final : public AmbientMusicScene {
    AudioKit::Envelope beat_, kick_, drop_;
    AudioKit::HueCycle palette_{{300.0f, 175.0f, 50.0f, 340.0f, 130.0f}};
    struct Pose {
        AudioKit::Vec pos;               // where the wheels are, design px
        float angle = 0.0f;              // of the board, radians
        float twist = 0.0f;              // of the body against the board
        float bend = 0.0f;               // torso forward from the hips
        float facing = 1.0f;             // -1..1, foreshortened while turning
        float crouch = 0.0f;             // 0 legs straight, 1 tucked
        float armF = 0.0f, armB = 0.0f;  // 0 hanging, pi straight up
        float grab = 0.0f;               // hand on the board
        bool frontGrab = false;
        float boardRoll = 0.0f;  // kickflip, radians
        float boardGap = 0.0f;   // feet above the board, design px
        AudioKit::Vec plant;     // hand on the coping in a handplant
        float planted = 0.0f;
    };
    AudioKit::Buffer world_;        // cached park
    std::vector<int8_t> glowBand_;  // -1 static, 0.. sprayed field, 8.. arc of the mural, 16.. window
    std::vector<float> glowTint_;   // shade of the paint, above 1 = shine
    float ride_ = 1.0f;             // beats, 0..8: there and back
    float airHeight_ = 24.0f;
    int trick_ = 0, airs_ = 0;
    bool airborne_ = false, paintedGraffiti_ = true;
    PropertyPointer<float> speed_ = MAKE_PROPERTY_MINMAX("skater_speed", float, 1.0f, 0.3f, 2.5f);
    PropertyPointer<bool> graffiti_ = MAKE_PROPERTY("show_graffiti", bool, true);

    void init_world();
    void draw_skater(const Pose& pose);

public:
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void register_properties() override;
    std::string get_name() const override { return "audio_skatepark"; }
    [[nodiscard]] SceneDescriptor get_descriptor() const override;
    [[nodiscard]] int remote_contract_version() const override { return 2; }
};

// --------------------------------------------------------------------------
class AudioStormFrontScene final : public AmbientMusicScene {
    struct Bolt {
        std::vector<std::pair<float, float>> pts, branch;
        float life = 0.0f;
        float x = 0.0f;  // where it meets the sea
    };
    struct Streak {
        float x, y, speed;
    };
    struct CloudFlash {
        float x, y, r, life;
    };
    struct Spray {
        float x, y, vx, vy, life;
    };
    struct Pane {  // one lit window pixel
        int at, band;
        float bright;
    };
    AudioKit::Buffer clouds_;                                   // the shelf cloud, two panels wide, tiles
    std::vector<float> cloudBody_;                              // how much of a flash each cloud pixel shows
    AudioKit::Buffer glow_;                                     // light under the cloud and the far coast
    std::vector<float> lip_;                                    // lower edge of the cloud per column
    std::vector<int> landAt_;                                   // pixels of the village, in order
    std::vector<AudioKit::RGB> landDim_, landWarm_, landFull_;  // storm light, window light, lightning
    std::vector<uint8_t> onLand_;
    std::vector<Pane> panes_;
    std::vector<std::pair<int, int>> foot_;  // where the sea meets the quay and the rocks
    std::vector<Streak> rain_;
    std::vector<Bolt> bolts_;
    std::vector<CloudFlash> cloudFlashes_;
    std::vector<Spray> spray_;
    AudioKit::Envelope flash_, kick_, swell_;
    AudioKit::HueCycle palette_{{225.0f, 265.0f, 200.0f, 300.0f}};
    AudioKit::BeatClock clock_;
    float energy_ = 0.3f, waves_ = 0.0f, sinceStrike_ = 0.0f;
    PropertyPointer<float> rainAmount_ = MAKE_PROPERTY_MINMAX("rain_amount", float, 1.0f, 0.0f, 2.0f);
    PropertyPointer<float> boltRate_ = MAKE_PROPERTY_MINMAX("lightning_rate", float, 1.0f, 0.2f, 2.5f);

    void init_world();
    void paint_sky();
    void paint_village();
    void strike(float x);
    void draw_sky(float lightning);
    void draw_sea(float lightning);
    void draw_village(float lightning);
    void draw_trawler(float lightning);
    void draw_rain(float dt, float lightning, float treble);

public:
    AudioStormFrontScene() { art_canvas_ = true; }
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void register_properties() override;
    std::string get_name() const override { return "audio_storm_front"; }
    // 2: repainted harbour village under a shelf cloud.
    [[nodiscard]] int remote_contract_version() const override { return 2; }
    [[nodiscard]] SceneDescriptor get_descriptor() const override;
};

// --------------------------------------------------------------------------
class AudioDrumKitScene final : public AmbientMusicScene {
    struct Cymbal {
        AudioKit::Envelope ring;
        float angle = 0.0f, vel = 0.0f;  // swing on the stand
    };
    struct Hand {
        AudioKit::Vec tip, hand;          // smoothed, design px
        AudioKit::Vec overTip, overHand;  // place on the kit the arm has reached
        int target = 0;
        float since = 10.0f, power = 0.6f;  // seconds since the last stroke
        bool placed = false;
    };
    std::array<Cymbal, 3> cymbals_{};
    std::array<Hand, 2> hands_{};
    std::array<AudioKit::Vec, 2> elbow_{};
    AudioKit::Buffer room_, kit_;  // cached backdrop; cached shells and stands (red < 0 = transparent)
    std::vector<float> wash_;      // how much backlight a pixel catches
    AudioKit::Envelope kick_, snare_, tom1_, tom2_, floorTom_, beat_, drop_;
    AudioKit::HueCycle palette_{{205.0f, 275.0f, 165.0f, 320.0f, 30.0f}};
    uint32_t hits_ = 0;
    float hatOpen_ = 0.0f, swell_ = 0.0f, crashHold_ = 0.0f, fillClock_ = 0.0f, sway_ = 0.0f;
    int fill_ = 4;  // step of the running tom fill, 4 = none
    PropertyPointer<float> glowAmount_ = MAKE_PROPERTY_MINMAX("backlight", float, 1.0f, 0.2f, 2.0f);
    PropertyPointer<bool> sticks_ = MAKE_PROPERTY("show_sticks", bool, true);

    void init_world();
    void strike(int hand, int target, float power);
    void draw_cymbal(float cx, float cy, float r, float tilt, float ring);

public:
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void register_properties() override;
    std::string get_name() const override { return "audio_drum_kit"; }
    [[nodiscard]] SceneDescriptor get_descriptor() const override;
    [[nodiscard]] int remote_contract_version() const override { return 2; }
};

// --------------------------------------------------------------------------
class AudioTeslaCoilScene final : public AmbientMusicScene {
    struct Strike {  // a bolt from the big coil to one of the targets
        size_t target = 0;
        float life = 0.0f, power = 0.0f;
        uint32_t seed = 0;
    };
    BeatTiming timing_;
    std::array<Strike, 8> strikes_{};
    size_t nextStrike_ = 0, lastTarget_ = 0;
    AudioKit::Envelope beat_, drop_;
    AudioKit::HueCycle palette_{{268.0f, 198.0f, 318.0f, 168.0f}};
    PropertyPointer<int> coils_ = MAKE_PROPERTY_MINMAX("coil_count", int, 3, 1, 4);
    PropertyPointer<float> arcRate_ = MAKE_PROPERTY_MINMAX("arc_rate", float, 1.0f, 0.3f, 2.5f);

    AudioKit::Buffer hall_;      // the hall by lamplight and moonlight
    AudioKit::Buffer lit_;       // what it returns of a white light on the coil
    std::vector<float> plasma_;  // glowing air, fades within a few frames
    float light_ = 0.0f, wave_ = 0.0f;
    std::array<float, 5> tubes_{};
    int builtFor_ = 0;

    void build_hall();
    void paint_coil(float x, float base, float size);
    void strike(size_t target, float power);
    void stroke(float x0, float y0, float x1, float y1, float reach, float power);
    void bolt(float x0, float y0, float x1, float y1, float power, uint32_t seed, int forks);
    void draw_professor(const AudioKit::RGB& light);

public:
    AudioTeslaCoilScene() { art_canvas_ = true; }
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void register_properties() override;
    std::string get_name() const override { return "audio_tesla_coil"; }
    // 2: one big coil in a hall; coil_count now adds smaller coils behind it.
    [[nodiscard]] int remote_contract_version() const override { return 2; }
    [[nodiscard]] SceneDescriptor get_descriptor() const override;
};

// --------------------------------------------------------------------------
class AudioRollerRinkScene final : public AmbientMusicScene {
    struct Skater {
        float lane, phase, speed, offset;
        int look;        // picks clothes, hair and dance style
        float z = 2.0f;  // distance this frame
    };
    std::vector<Skater> skaters_;
    std::vector<uint8_t> order_;  // far to near
    AudioKit::Buffer hall_;       // cached walls and floor
    std::vector<int8_t> neon_;    // tube that lights a pixel, -1 = none
    std::vector<float> neonLevel_;
    std::vector<float> dotAngle_, dotFall_;  // mirror ball dots: position in the ring, strength
    AudioKit::Envelope beat_, kick_, drop_;
    AudioKit::HueCycle palette_{{320.0f, 190.0f, 50.0f, 270.0f, 150.0f}};
    float ballSpin_ = 0.0f, stride_ = 0.0f;
    int builtFor_ = -1;
    PropertyPointer<int> skaterCount_ = MAKE_PROPERTY_MINMAX("skater_count", int, 10, 4, 30);
    PropertyPointer<float> lapSpeed_ = MAKE_PROPERTY_MINMAX("lap_speed", float, 1.0f, 0.3f, 2.5f);

    void init_world();
    void draw_skater(const Skater& s, const AudioKit::Vec& foot, float scale, float across, float shade);

public:
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void register_properties() override;
    std::string get_name() const override { return "audio_roller_rink"; }
    [[nodiscard]] SceneDescriptor get_descriptor() const override;
    [[nodiscard]] int remote_contract_version() const override { return 2; }
};

// --------------------------------------------------------------------------
class AudioMarinaSunsetScene final : public AmbientMusicScene {
    struct Gull {
        float x, y, vx, flap, size;
    };
    struct Cloud {
        float cover, light;
    };
    std::vector<Gull> gulls_;
    AudioKit::Buffer art_, front_;
    std::vector<Cloud> clouds_;           // wide tiling strip that drifts over the sky
    std::vector<AudioKit::RGB> land_;     // distant hills and town, r < 0 where open
    std::vector<uint8_t> frontMask_;      // the jetty in front of everything
    std::array<AudioKit::RGB, 5> sky_{};  // current sky stops, zenith to horizon
    std::array<float, 128> rowShift_{};
    AudioKit::Envelope beat_, kick_, drop_;
    size_t palette_ = 0;
    float bob_ = 0.0f, sail_ = 0.0f, swell_ = 0.0f;
    PropertyPointer<bool> boat_ = MAKE_PROPERTY("show_sailboat", bool, true);
    PropertyPointer<float> gullRate_ = MAKE_PROPERTY_MINMAX("seagulls", float, 1.0f, 0.0f, 2.0f);

    void init_world();
    void paint_jetty();
    void plot(int x, int y, int waterline, const AudioKit::RGB& c);
    void draw_yacht(float x, int waterline, float size, int mast, const AudioKit::RGB& hull, float phase, float light);

public:
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void register_properties() override;
    std::string get_name() const override { return "audio_marina_sunset"; }
    [[nodiscard]] int remote_contract_version() const override { return 2; }
    [[nodiscard]] SceneDescriptor get_descriptor() const override;
};

// --------------------------------------------------------------------------
class AudioStringLightsScene final : public AmbientMusicScene {
    struct Fly {
        float x, y, phase, speed;
    };
    struct Bulb {
        float x, y, level, tint;
        int band, row;
    };
    struct Rustle {  // a pixel of foliage and when the breeze reaches it
        uint16_t pixel;
        float phase;
    };
    std::vector<Fly> flies_;
    std::vector<Bulb> bulbs_;
    std::vector<Rustle> flutter_;
    AudioKit::Buffer art_, base_, albedo_;     // dusk-lit garden, and what lamplight adds to it
    std::vector<std::array<float, 3>> light_;  // reach of the left, middle and right bulbs
    int builtRows_ = 0;
    std::array<float, 3> zone_{0.75f, 0.75f, 0.75f};  // eased light of the three bulb groups
    float festive_ = 0.0f, pulse_ = 0.0f;             // eased drop colours and beat glow
    AudioKit::Envelope beat_, drop_, sway_;
    AudioKit::HueCycle palette_{{38.0f, 12.0f, 320.0f, 195.0f, 55.0f}};
    PropertyPointer<int> rows_ = MAKE_PROPERTY_MINMAX("garland_rows", int, 3, 2, 5);
    PropertyPointer<bool> fireflies_ = MAKE_PROPERTY("fireflies", bool, true);

    void init_world();
    void hang_garlands();
    void paint_house();
    void paint_tree();
    void paint_terrace();
    void put(int x, int y, const AudioKit::RGB& albedo, float ambient = 0.30f);

public:
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void register_properties() override;
    std::string get_name() const override { return "audio_string_lights"; }
    [[nodiscard]] int remote_contract_version() const override { return 2; }
    [[nodiscard]] SceneDescriptor get_descriptor() const override;
};

// --------------------------------------------------------------------------
class AudioCassetteScene final : public AmbientMusicScene {
    AudioKit::Envelope beat_, kick_, drop_;
    AudioKit::HueCycle palette_{{25.0f, 190.0f, 335.0f, 130.0f}};
    float reelA_ = 0.0f, reelB_ = 0.0f, tape_ = 0.0f, wobble_ = 0.0f;
    PropertyPointer<float> spoolSpeed_ = MAKE_PROPERTY_MINMAX("spool_speed", float, 1.0f, 0.3f, 3.0f);
    PropertyPointer<bool> ledBars_ = MAKE_PROPERTY("led_bars", bool, true);
    Painting::Canvas deck_;  // the still tape deck, painted once
    float needleL_ = 0.3f, needleR_ = 0.3f;
    void paint_deck();

public:
    AudioCassetteScene() { art_canvas_ = true; }
    [[nodiscard]] int remote_contract_version() const override { return 2; }
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void register_properties() override;
    std::string get_name() const override { return "audio_cassette"; }
    [[nodiscard]] SceneDescriptor get_descriptor() const override;
};

using AudioSkateparkSceneWrapper = AmbientSceneWrapper<AudioSkateparkScene>;
using AudioStormFrontSceneWrapper = AmbientSceneWrapper<AudioStormFrontScene>;
using AudioDrumKitSceneWrapper = AmbientSceneWrapper<AudioDrumKitScene>;
using AudioTeslaCoilSceneWrapper = AmbientSceneWrapper<AudioTeslaCoilScene>;
using AudioRollerRinkSceneWrapper = AmbientSceneWrapper<AudioRollerRinkScene>;
using AudioMarinaSunsetSceneWrapper = AmbientSceneWrapper<AudioMarinaSunsetScene>;
using AudioStringLightsSceneWrapper = AmbientSceneWrapper<AudioStringLightsScene>;
using AudioCassetteSceneWrapper = AmbientSceneWrapper<AudioCassetteScene>;

}  // namespace Scenes
