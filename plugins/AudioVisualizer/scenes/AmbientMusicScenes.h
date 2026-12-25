#pragma once

// Four music-reactive "ambient environment" scenes. Each hides the music
// analysis inside a calm, recognisable place instead of drawing raw meters:
//   audio_ridgeline - mountain ranges that rise with the spectrum around a low sun, over a lake
//   audio_pond      - moonlit pond; beats send rings across the water, reeds sway with the mids
//   audio_skyline   - night city whose towers are an EQ, fireworks on drops
//   audio_planet    - total solar eclipse; the streamers of the corona are the spectrum
//   audio_campfire  - campfire whose flames follow the bass, sparks on hi-hats
//   audio_lighthouse - coast at night; wave layers are bands, beam sweeps on tempo
//   audio_stage      - concert stage; moving-head beams are bands, crowd jumps on kicks
//   audio_night_drive - night drive; streetlights pass on the beat, the car bounces on bass
//
// All of them carry the "music-showcase" tag, which both directors treat as
// the preferred, longer-dwelling tier while live music is playing.

#include <shared/matrix/environment/look.h>
#include <shared/matrix/environment/paint.h>
#include <shared/matrix/halo/layer.h>

#include <array>
#include <memory>
#include <vector>

#include "kit/AmbientMusicScene.h"
#include "kit/FigureKit.h"

namespace Scenes {

// --------------------------------------------------------------------------
class AudioRidgelineScene final : public AmbientMusicScene {
    static constexpr int Ranges = 6;
    static constexpr int Bins = 20;
    static constexpr int Memory = 96;  // frames of spectrum the far ranges lag behind
    struct Texel {
        int8_t face = 0;  // which way the rock looks: -127 left .. 127 right
        int8_t tone = 0;  // lighter or darker than its neighbours
        bool snow = false;
    };
    struct Mood {
        std::array<AudioKit::RGB, 5> sky;  // zenith .. horizon
        AudioKit::RGB haze, light, rock;   // far mist, sunlit faces, near shadow
    };
    std::vector<Texel> rock_;              // per range, tiles after 256 columns
    std::vector<float> crest_;             // height of the still mountains above their foot
    std::vector<float> cloud_, cloudLit_;  // evening clouds, tile as well
    AudioKit::Buffer sky_, shore_;         // sky in the current mood; pines and cabin, red < 0 = open
    std::vector<std::array<float, Bins>> memory_;
    AudioKit::Envelope beat_, drop_;
    Mood mood_{};
    size_t moodIndex_ = 0;
    float moodLeft_ = 0.0f, memoryClock_ = 0.0f, star_ = 0.0f;
    int head_ = 0, skyShift_ = -1;
    PropertyPointer<float> scrollSpeed_ = MAKE_PROPERTY_MINMAX("scroll_speed", float, 14.0f, 4.0f, 40.0f);
    PropertyPointer<bool> showSun_ = MAKE_PROPERTY("show_sun", bool, true);

    static const std::array<Mood, 4>& moods();
    void init_world();
    void paint_ranges();
    void paint_shore();
    void compose_sky();
    void draw_sun();
    void draw_ranges();
    void draw_lake();

public:
    AudioRidgelineScene() { art_canvas_ = true; }
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void register_properties() override;
    std::string get_name() const override { return "audio_ridgeline"; }
    // 2: the line landscape became painted mountains.
    [[nodiscard]] int remote_contract_version() const override { return 2; }
    [[nodiscard]] SceneDescriptor get_descriptor() const override;
};

// --------------------------------------------------------------------------
class AudioPondScene final : public AmbientMusicScene {
    // One view: from the bank across the water to the trees on the far shore.
    struct Pad {
        float x, y, r, turn;
        int flower;  // 0 none, 1 open lotus, 2 bud
    };
    struct Reed {
        float x, height, lean, phase;
        bool cattail;
    };
    struct Ring {
        float x, y, age, life, size, strength, dim;
    };
    struct Leaf {
        float x, y, phase;
        AudioKit::RGB color;
    };
    struct Firefly {
        float x, y, vx, vy, phase;
    };
    std::vector<Pad> pads_;
    std::vector<Reed> reeds_;
    std::vector<Ring> rings_;
    std::vector<Leaf> leaves_;
    std::vector<Firefly> flies_;
    AudioKit::Buffer art_, scene_, bank_;  // sky and far shore + plain water; the near bank
    std::vector<uint8_t> bankMask_;
    std::array<float, 128> rowShift_{};
    AudioKit::Envelope beat_, drop_;
    float drizzle_ = 0.0f, patter_ = 0.0f, leafClock_ = 0.0f;
    int heronX_ = 0;
    std::array<int, 12> builtFor_{};  // the look the cached picture was painted for
    PropertyPointer<float> rain_ = MAKE_PROPERTY_MINMAX("rain_amount", float, 1.0f, 0.0f, 3.0f);
    PropertyPointer<float> damping_ = MAKE_PROPERTY_MINMAX("ripple_damping", float, 0.985f, 0.95f, 0.998f);
    // Always night; follows the real weather (rain on the water, snow, fog, a
    // grey sky) and season (trees, pads, leaves, ice, fireflies).
    std::unique_ptr<Environment::SceneEnvironment> env_;

    void ripple(float x, float y, float size, float strength);
    void plant();
    void paint_scene(const Environment::Look& look);
    void paint_far_shore(const Environment::Look& look);
    void paint_bank(const Environment::Look& look);
    void draw_water(const Environment::Look& look);
    void draw_rings(const Environment::Look& look);
    void draw_pads(const Environment::Look& look);
    void draw_reeds(const Environment::Look& look);
    void draw_heron(const Environment::Look& look);
    void draw_weather(const Environment::Look& look);

public:
    AudioPondScene();
    void initialize(int width, int height) override;
    void set_random_seed(uint32_t seed) override
    {
        rng_.seed(seed);
        env_->set_random_seed(seed + 2);
    }
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void register_properties() override;
    std::string get_name() const override { return "audio_pond"; }
    [[nodiscard]] int remote_contract_version() const override { return 2; }
    [[nodiscard]] SceneDescriptor get_descriptor() const override;
};

// --------------------------------------------------------------------------
class AudioSkylineScene final : public AmbientMusicScene {
    struct Tower {
        int x, w, minH, maxH, band, style;
        float level;
        uint32_t seed;
    };
    struct Spark {
        float x, y, vx, vy, life, maxLife, hue;
    };
    std::vector<Tower> back_, front_;
    std::vector<Spark> sparks_;
    AudioKit::Buffer trail_;  // fading light behind the sparks
    float trailLife_ = 0.0f;
    std::vector<float> windowFlicker_;
    AudioKit::Envelope beat_, drop_;
    AudioKit::HueCycle palette_{{235.0f, 270.0f, 205.0f, 300.0f}};
    PropertyPointer<bool> fireworks_ = MAKE_PROPERTY("fireworks_on_drop", bool, true);
    PropertyPointer<bool> reflection_ = MAKE_PROPERTY("river_reflection", bool, true);

    void init_city();
    void firework(float x, float y, float hue, int count);

public:
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void register_properties() override;
    std::string get_name() const override { return "audio_skyline"; }
    [[nodiscard]] SceneDescriptor get_descriptor() const override;
};

// --------------------------------------------------------------------------
class AudioPlanetScene final : public AmbientMusicScene {
    static constexpr int Angles = 256;
    struct Flame {  // a prominence at the edge of the sun
        float angle, size, life;
    };
    struct Ray {  // polar position of a sky pixel around the sun
        float angle, dist;
    };
    std::vector<Ray> rays_;                 // cached per pixel
    std::vector<AudioKit::RGB> landscape_;  // cached twilight, hills and onlookers
    std::vector<uint8_t> land_;
    std::array<float, Angles> streamer_{}, filament_{};
    std::vector<Flame> flames_;
    AudioKit::Envelope beat_, drop_, diamond_;
    float diamondAngle_ = -0.9f, turn_ = 0.0f;
    AudioKit::HueCycle palette_{{38.0f, 205.0f, 318.0f, 262.0f}};
    PropertyPointer<float> corona_ = MAKE_PROPERTY_MINMAX("corona_size", float, 1.0f, 0.5f, 1.6f);

    void build();

public:
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void register_properties() override;
    void paint_halo(Halo::Layer& layer) const override;
    std::string get_name() const override { return "audio_planet"; }
    // 2: the ringed planet became a total eclipse; ring_tilt is gone.
    [[nodiscard]] int remote_contract_version() const override { return 2; }
    [[nodiscard]] SceneDescriptor get_descriptor() const override;
};

// --------------------------------------------------------------------------
class AudioCampfireScene final : public AmbientMusicScene {
    static constexpr int FireW = 36, FireH = 56;
    std::vector<float> heat_;
    struct Spark {
        float x, y, vx, vy, life, maxLife;
    };
    std::vector<Spark> sparks_;
    AudioKit::Envelope beat_, drop_;
    float glow_ = 0.5f;
    float drive_ = 0.5f;  // smoothed fire drive: beats would rise as horizontal bands
    PropertyPointer<float> fireSize_ = MAKE_PROPERTY_MINMAX("fire_size", float, 1.0f, 0.5f, 1.6f);
    // Always night; follows the real weather and season (snow, rain, mist).
    std::unique_ptr<Environment::SceneEnvironment> env_;
    Environment::Precipitation precip_;
    // The camp in moonlight and the same picture lit by the fire alone; every
    // frame adds the second one as bright as the flames burn.
    std::vector<AudioKit::RGB> moonlit_, firelit_;
    std::array<float, 13> paintedFor_{};
    void paint_camp();

public:
    [[nodiscard]] int remote_contract_version() const override { return 2; }
    AudioCampfireScene();
    void initialize(int width, int height) override;
    void set_random_seed(uint32_t seed) override
    {
        rng_.seed(seed);
        precip_.set_seed(seed + 1);
        env_->set_random_seed(seed + 2);
    }
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void register_properties() override;
    void paint_halo(Halo::Layer& layer) const override;
    std::string get_name() const override { return "audio_campfire"; }
    [[nodiscard]] SceneDescriptor get_descriptor() const override;
};

// --------------------------------------------------------------------------
class AudioLighthouseScene final : public AmbientMusicScene {
    std::vector<float> layerLevel_;
    AudioKit::Envelope beat_, drop_, lightning_;
    float lastStorm_ = 0.0f;  // lightning only strikes in stormy weather
    float beamAngle_ = 0.0f;
    std::vector<std::pair<float, float>> bolt_;
    PropertyPointer<int> beatsPerTurn_ = MAKE_PROPERTY_MINMAX("beats_per_rotation", int, 8, 2, 32);
    PropertyPointer<bool> storm_ = MAKE_PROPERTY("lightning_on_drop", bool, true);
    // Always night (the beam only reads in the dark); follows the real
    // weather and season: clouds, sea fog the beam lights up, rain, snow,
    // storms and a rougher sea in wind.
    std::unique_ptr<Environment::SceneEnvironment> env_;
    Environment::Precipitation precip_;
    Environment::Lightning lightningEnv_;
    float spray_ = 0.0f;
    Painting::Canvas sky_, land_;  // painted once per look
    std::vector<uint8_t> onLand_;  // where land_ covers sky and sea
    std::array<float, 13> paintedFor_{};
    void paint_coast();

public:
    [[nodiscard]] int remote_contract_version() const override { return 2; }
    AudioLighthouseScene();
    void initialize(int width, int height) override;
    void set_random_seed(uint32_t seed) override
    {
        rng_.seed(seed);
        precip_.set_seed(seed + 1);
        env_->set_random_seed(seed + 2);
        lightningEnv_.set_seed(seed + 3);
    }
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void register_properties() override;
    void paint_halo(Halo::Layer& layer) const override;
    std::string get_name() const override { return "audio_lighthouse"; }
    [[nodiscard]] SceneDescriptor get_descriptor() const override;
};

// --------------------------------------------------------------------------
class AudioStageScene final : public AmbientMusicScene {
    static constexpr int Lights = 6;
    struct Fan {
        float x;
        int row;                  // 0 at the stage, 2 right in front of us
        float phase, hand, pick;  // 0..1
    };
    struct Player {
        AudioKit::Vec foot;
        float facing;             // -1 left, 1 right
        float nod, strum, slide;  // 0..1
        float sway = 0.0f;        // -1..1, weight on the left or right foot
        float lift = 0.0f;        // 0..1: neck of the guitar or free arm of the singer up
        float stance = 5.2f;      // half the distance between the feet
        bool guitar = false, bass = false;
        AudioKit::RGB shirt{}, trousers{}, hair{}, instrument{}, rim{};
    };
    std::vector<Fan> crowd_;
    std::vector<float> lightLevel_;
    AudioKit::Buffer set_;              // cached truss, amps, riser and boards; red < 0 = haze shows
    std::vector<float> washA_, washB_;  // cached haze of the two light colours
    AudioKit::Envelope beat_, kick_, drop_, snare_;
    AudioKit::HueCycle palette_{{0.0f, 210.0f, 285.0f, 30.0f, 330.0f, 190.0f}};
    float sweep_ = 0.0f, strum_ = 0.0f, raise_ = 0.0f, groove_ = 0.0f, nod_ = 0.0f, swell_ = 0.0f;
    bool strumDown_ = false;
    int beats_ = 0;
    PropertyPointer<float> crowdSize_ = MAKE_PROPERTY_MINMAX("crowd_density", float, 1.0f, 0.0f, 2.0f);
    PropertyPointer<bool> strobe_ = MAKE_PROPERTY("blinder_on_drop", bool, true);

    void init_world();
    void draw_player(const Player& p);
    void draw_drummer(const AudioKit::RGB& rim, const AudioKit::RGB& accent);

public:
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void register_properties() override;
    std::string get_name() const override { return "audio_stage"; }
    [[nodiscard]] SceneDescriptor get_descriptor() const override;
    [[nodiscard]] int remote_contract_version() const override { return 2; }
};

// --------------------------------------------------------------------------
class AudioNightDriveScene final : public AmbientMusicScene {
    struct Lamp {
        float z;
        int side;
    };
    struct Tower {
        int x, w, h;
        uint32_t seed;
        int band;
    };
    std::vector<Lamp> lamps_;
    std::vector<Tower> towers_;
    AudioKit::Envelope kick_, beat_, drop_;
    AudioKit::HueCycle palette_{{280.0f, 200.0f, 320.0f, 250.0f}};
    float travel_ = 0.0f, speed_ = 8.0f, bounce_ = 0.0f, bounceV_ = 0.0f;
    PropertyPointer<float> baseSpeed_ = MAKE_PROPERTY_MINMAX("drive_speed", float, 1.0f, 0.3f, 2.5f);
    PropertyPointer<float> bounceAmount_ = MAKE_PROPERTY_MINMAX("bass_bounce", float, 1.0f, 0.0f, 2.0f);

    void init_city();

public:
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void register_properties() override;
    std::string get_name() const override { return "audio_night_drive"; }
    [[nodiscard]] SceneDescriptor get_descriptor() const override;
};

#define AMBIENT_WRAPPER(Name)                                                                  \
    class Name##Wrapper final : public Plugins::SceneWrapper {                                 \
    public:                                                                                    \
        std::unique_ptr<Scenes::Scene> create() override { return std::make_unique<Name>(); } \
    };
AMBIENT_WRAPPER(AudioRidgelineScene)
AMBIENT_WRAPPER(AudioPondScene)
AMBIENT_WRAPPER(AudioSkylineScene)
AMBIENT_WRAPPER(AudioPlanetScene)
AMBIENT_WRAPPER(AudioCampfireScene)
AMBIENT_WRAPPER(AudioLighthouseScene)
AMBIENT_WRAPPER(AudioStageScene)
AMBIENT_WRAPPER(AudioNightDriveScene)
#undef AMBIENT_WRAPPER

}  // namespace Scenes
