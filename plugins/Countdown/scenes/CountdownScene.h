#pragma once

#include <array>
#include <random>
#include <string>
#include <vector>

#include "graphics.h"
#include "matrix/CountdownPreviewFixture.h"
#include "shared/matrix/Scene.h"
#include "shared/matrix/environment/look.h"
#include "shared/matrix/environment/paint.h"
#include "shared/matrix/painter/Draw.h"
#include "shared/matrix/painter/Lettering.h"
#include "shared/matrix/plugin/property.h"
#include "shared/matrix/wrappers.h"

namespace Scenes {
/// Counts down to the new year above a snowy old town. The numbers grow as
/// midnight comes closer; then the year stands in the fireworks for a day.
class CountdownScene : public Scene {
public:
    CountdownScene();
    ~CountdownScene() override = default;

    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void initialize(int width, int height) override;
    void register_properties() override;
    void set_random_seed(uint32_t seed) override;
    [[nodiscard]] bool supports_virtual_time() const override { return true; }

    [[nodiscard]] string get_name() const override { return "countdown"; }
    [[nodiscard]] std::string get_category() const override { return "Utility"; }
    tmillis_t get_default_duration() override { return 30000; }
    int get_default_weight() override { return 50; }
    [[nodiscard]] int get_weight() const override;
    [[nodiscard]] Previews::SceneSpec get_preview_spec() const override
    {
        return Previews::SceneSpec::with_inputs({CountdownPreviewFixture::InputId});
    }

private:
    struct Moment {
        double left = 0.0;  // seconds until midnight, negative afterwards
        int year = 0;
    };
    struct Spark {
        float x, y, vx, vy, life, span;
        Painting::Rgb color;
    };
    struct Rocket {
        float x, y, vy, burst_y;
        Painting::Rgb color;
    };
    struct Scrap {  // confetti
        float x, y, vx, vy, phase;
        Painting::Rgb color;
    };

    [[nodiscard]] Moment moment() const;
    void launch();
    void burst(float x, float y, Painting::Rgb color);
    void update_fireworks(const Moment& now, float dt);
    void draw_fireworks();
    void update_confetti(bool falling, float dt);
    void draw_clock(const Moment& now);
    void draw_people(const Moment& now);
    void draw_numbers(const Moment& now);
    float random(float from, float to) { return std::uniform_real_distribution<float>(from, to)(rng_); }

    PropertyPointer<int> target_year = MAKE_PROPERTY("target_year", int, 2027);
    PropertyPointer<bool> fireworks = MAKE_PROPERTY("fireworks", bool, true);
    PropertyPointer<bool> confetti = MAKE_PROPERTY("confetti", bool, true);
    PropertyPointer<bool> big_digits = MAKE_PROPERTY("big_digits", bool, true);
    PropertyPointer<float> pulse_speed = MAKE_PROPERTY("pulse_speed", float, 1.0f);
    PropertyPointer<rgb_matrix::Color> digit_color = MAKE_PROPERTY("digit_color", rgb_matrix::Color, rgb_matrix::Color(255, 180, 60));
    PropertyPointer<int> show_seconds = MAKE_PROPERTY("show_seconds", int, 1);
#ifdef ENABLE_EMULATOR
    // Repeats the last seconds and the fireworks.
    PropertyPointer<bool> debug = MAKE_PROPERTY("debug", bool, false);
#endif

    Environment::Look look_;
    Painting::Canvas cv_, backdrop_;
    std::vector<uint8_t> sky_, rgb_;
    std::vector<float> halo_;  // soft light behind the numbers
    Environment::Precipitation snow_;
    Painting::Numerals numerals_;
    Painting::Lettering lettering_;
    std::vector<Spark> sparks_;
    std::vector<Rocket> rockets_;
    std::vector<Scrap> scraps_;
    Painting::Rgb light_{};  // of the latest burst, falls on the town
    float t_ = 0.0f, next_launch_ = 0.0f, scrap_carry_ = 0.0f;
    std::mt19937 rng_;
};

class CountdownSceneWrapper : public Plugins::SceneWrapper {
public:
    std::unique_ptr<Scenes::Scene> create() override;
};
}  // namespace Scenes
