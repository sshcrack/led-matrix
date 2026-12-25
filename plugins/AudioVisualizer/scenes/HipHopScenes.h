#pragma once

// Hip hop showcase places (style:hiphop):
//
//   audio_graffiti_wall - a sunny wall where a painter on a ladder sprays one
//                         mural after the other; paint bursts land on beats
//   audio_lowrider      - a candy-painted lowrider on a wet neon
//                         boulevard; the hydraulics hop on the bass
//   audio_block_party   - a closed street at blue hour: string lights between
//                         the houses, a DJ at the end, a crowd in front of us
//   audio_turntable     - a cat at the record player by lamp light: it
//                         scratches on onsets, the record shelf is the spectrum

#include <vector>

#include "BeatTiming.h"
#include "kit/AmbientMusicScene.h"
#include "kit/StreetKit.h"

namespace Scenes {

// --------------------------------------------------------------------------
class AudioGraffitiWallScene final : public AmbientMusicScene {
public:
    // The painted area of the wall, in design pixels.
    static constexpr int MuralW = 116, MuralH = 78;
    struct Mural {
        struct Step {
            uint8_t x, y;
            bool spray;  // false while the can only travels
        };
        Painting::Canvas art;          // the finished picture
        std::vector<uint8_t> label;    // which shape a pixel belongs to
        std::vector<uint8_t> line;     // chalk sketch, later the black outline
        std::vector<uint16_t> order;   // step of the path that paints a pixel
        std::vector<Step> path;
    };

private:
    struct Leaf {
        float x, y, vx, phase;
        uint8_t tone;
    };
    struct Drip {
        int x;
        float y, end;
    };
    enum class Phase : uint8_t { Prime, Paint, Rest };

    Painting::Canvas wall_, frame_;
    std::vector<float> relief_;   // brick relief the paint follows, over the mural
    std::vector<float> shade_;    // moving shadow of the tree, wider than the wall
    std::vector<Mural> murals_;
    std::vector<Leaf> leaves_;
    std::vector<Drip> drips_;
    size_t now_ = 0, before_ = 0;  // the picture in work and the one below it
    Phase phase_ = Phase::Paint;
    float progress_ = 0.0f;        // along Mural::path
    float primed_ = 1e3f;          // the roller has covered everything left of this
    float rest_ = 0.0f, ripple_ = 1e3f;
    float bodyX_ = 60.0f, feetY_ = 118.0f, canX_ = 60.0f, canY_ = 60.0f, step_ = 0.0f, wag_ = 0.0f;
    AudioKit::Envelope beat_, kick_, drop_;
    PropertyPointer<float> paintSpeed_ = MAKE_PROPERTY_MINMAX("paint_speed", float, 1.0f, 0.3f, 3.0f);

    void paint_wall();
    void draw_painter(bool spraying, Painting::Rgb paint);
    void draw_dog();

public:
    AudioGraffitiWallScene() { art_canvas_ = true; }
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void register_properties() override;
    std::string get_name() const override { return "audio_graffiti_wall"; }
    [[nodiscard]] SceneDescriptor get_descriptor() const override;
    // 2: a painter on a sunny wall instead of an abstract piece at night.
    [[nodiscard]] int remote_contract_version() const override { return 2; }
};

// --------------------------------------------------------------------------
class AudioLowriderScene final : public AmbientMusicScene {
    BeatTiming timing_;
    struct Axle {
        float lift = 0.0f, vel = 0.0f;  // body height over the axle, design px (up is positive)
        float air = 0.0f;               // wheel off the ground after a big hop
    };
    struct Spark {
        float x, y, vx, vy, life;
    };
    struct CarPixel {
        uint8_t part = 0;
        float shade = 0.0f;  // of the paint
        Painting::Rgb own;   // everything that is not paint
    };
    Axle front_, rear_;
    std::vector<Spark> sparks_;
    Painting::Canvas sky_, frame_;       // evening sky with the far hills
    Painting::Canvas street_, neon_;     // the shop row, longer than the panel, and its glowing tubes
    std::vector<uint8_t> street_mask_;   // where the row covers the sky
    std::vector<uint8_t> neon_band_;     // which part of the spectrum lights a tube
    std::vector<CarPixel> car_;
    std::vector<Painting::Rgb> mirror_;  // columns of the picture for the wet road
    float scroll_ = 0.0f, scrollNear_ = 0.0f, wheel_ = 0.0f;
    int beatCount_ = 0;
    AudioKit::Envelope beat_, kick_, drop_, glowPulse_;
    AudioKit::HueCycle paint_{{338.0f, 22.0f, 285.0f, 200.0f, 160.0f}};
    PropertyPointer<float> bounce_ = MAKE_PROPERTY_MINMAX("hop_strength", float, 1.0f, 0.2f, 2.0f);
    PropertyPointer<bool> underglow_ = MAKE_PROPERTY("underglow", bool, true);

    void paint_sky();
    void paint_street();
    void paint_car();
    void hit(Axle& a, float amount);
    void step(Axle& a, float target, float dt, float x);
    void draw_street();
    void draw_car(Painting::Rgb candy, Painting::Rgb glow, float glow_level);

public:
    AudioLowriderScene() { art_canvas_ = true; }
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void register_properties() override;
    std::string get_name() const override { return "audio_lowrider"; }
    [[nodiscard]] SceneDescriptor get_descriptor() const override;
    // 2: repainted as a neon boulevard after the rain.
    [[nodiscard]] int remote_contract_version() const override { return 2; }
};

// --------------------------------------------------------------------------
class AudioBlockPartyScene final : public AmbientMusicScene {
    struct Person {
        float x, y, size;  // feet line below the frame; size 1 is the front row
        float phase;
        int move;          // 0 nod, 1 two-step, 2 hands up, 3 wave
        int look;
    };
    struct Bulb {
        float x, y, size;
        uint8_t band;
        uint8_t tone;
    };
    struct Drop {
        float x, y, vx, vy, life;
    };
    Painting::Canvas street_, frame_;
    std::vector<Painting::Sprite> bodies_;  // per person: the body, once for each size and look
    std::vector<Person> people_;
    std::vector<Bulb> bulbs_;
    std::vector<Drop> water_;
    std::vector<Painting::Point> confetti_;
    std::vector<float> fall_;
    float cone_ = 0.0f, coneVel_ = 0.0f, waterClock_ = 0.0f, bars_ = 0.0f;
    int beats_ = 0;
    AudioKit::Envelope beat_, kick_, drop_;
    AudioKit::HueCycle palette_{{28.0f, 325.0f, 185.0f, 275.0f, 48.0f}};
    PropertyPointer<bool> hydrant_ = MAKE_PROPERTY("open_hydrant", bool, true);

    void paint_street();
    void cast_people();
    void draw_stage(Painting::Rgb light);
    void draw_person(const Person& p, size_t index, Painting::Rgb light);
    void draw_hydrant(float dt, float energy);

public:
    AudioBlockPartyScene() { art_canvas_ = true; }
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void register_properties() override;
    std::string get_name() const override { return "audio_block_party"; }
    [[nodiscard]] SceneDescriptor get_descriptor() const override;
    // 2: seen down the whole street instead of against one house front.
    [[nodiscard]] int remote_contract_version() const override { return 2; }
};

// --------------------------------------------------------------------------
class AudioTurntableScene final : public AmbientMusicScene {
    struct Spine {
        int x, width, height;
        Painting::Rgb color;
        uint8_t mark;  // printed bands on the back of the sleeve
    };
    struct Groove {
        uint8_t x, y;
        float r, angle, sheen;
    };
    Painting::Canvas room_, frame_;
    Painting::Sprite head_, body_;
    std::vector<Spine> spines_;
    std::vector<float> pulled_;    // how far each record stands out of the shelf
    std::vector<Groove> grooves_;  // polar coordinates of every platter pixel
    std::vector<float> marble_;    // pattern of the vinyl, angle x radius
    float angle_ = 0.0f;           // of the record
    float scratch_ = 1.0f;         // 0..1 progress of the current scratch, 1 = idle
    float scratchAmp_ = 0.0f, handOffset_ = 0.0f;
    float tail_ = 0.0f, blink_ = 3.0f, lean_ = 0.0f, leanV_ = 0.0f;
    int beats_ = 0;
    AudioKit::Envelope beat_, kick_, drop_, press_;
    AudioKit::HueCycle palette_{{186.0f, 330.0f, 42.0f, 266.0f, 150.0f}};
    PropertyPointer<bool> scratching_ = MAKE_PROPERTY("scratching", bool, true);

    void paint_room();
    void paint_cat();
    void draw_shelf(float dt);
    void draw_record(Painting::Rgb tint);
    void draw_cat(float dt);

public:
    AudioTurntableScene() { art_canvas_ = true; }
    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void register_properties() override;
    std::string get_name() const override { return "audio_turntable"; }
    [[nodiscard]] SceneDescriptor get_descriptor() const override;
    // 2: a cat at the deck in a lamp-lit room instead of a booth from above.
    [[nodiscard]] int remote_contract_version() const override { return 2; }
};

using AudioGraffitiWallSceneWrapper = AmbientSceneWrapper<AudioGraffitiWallScene>;
using AudioLowriderSceneWrapper = AmbientSceneWrapper<AudioLowriderScene>;
using AudioBlockPartySceneWrapper = AmbientSceneWrapper<AudioBlockPartyScene>;
using AudioTurntableSceneWrapper = AmbientSceneWrapper<AudioTurntableScene>;

}  // namespace Scenes
