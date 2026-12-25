#pragma once

#include <chrono>
#include <expected>
#include <future>
#include <optional>
#include <random>
#include <string>
#include <vector>

#include "WeatherPicture.h"
#include "matrix/WeatherParser.h"
#include "shared/matrix/Scene.h"
#include "shared/matrix/environment/look.h"
#include "shared/matrix/environment/paint.h"
#include "shared/matrix/painter/Lettering.h"
#include "shared/matrix/wrappers.h"

namespace Scenes {
// Colour themes: AUTO keeps the painted colours, the others tint the picture.
enum class ColorTheme { AUTO = 0, BLUE = 1, GREEN = 2, PURPLE = 3, ORANGE = 4, GRAYSCALE = 5 };

/// The weather as a painted landscape: a cottage under the current sky with the
/// temperature over it, a shelf of details and a small window per forecast day.
class WeatherScene final : public Scene {
public:
    WeatherScene();
    ~WeatherScene() override = default;

    bool render(rgb_matrix::FrameCanvas* canvas) override;
    void initialize(int width, int height) override;
    void after_render_stop() override;
    void register_properties() override;

    [[nodiscard]] string get_name() const override { return "weather"; }
    [[nodiscard]] std::string get_category() const override { return "Weather"; }
    tmillis_t get_default_duration() override { return 30000; }
    int get_default_weight() override { return 6; }

    // Offline previews and --preview-option looks come from a fixture.
    [[nodiscard]] Previews::SceneSpec get_preview_spec() const override { return Previews::SceneSpec::with_inputs({"weather.forecast"}); }
    [[nodiscard]] SceneCapabilities get_capabilities() const override
    {
        auto caps = Scene::get_capabilities();
        caps.requires_network = true;
        return caps;
    }

private:
    using Clock = std::chrono::steady_clock;

    // ---- report ----
    void start_fetch();
    void poll_fetch(bool wait);
    std::optional<WeatherData> data_;
    std::future<std::expected<WeatherData, std::string>> fetch_;
    std::string location_key_;
    Clock::time_point next_fetch_{}, received_at_{};
    bool failed_ = false;

    // ---- picture ----
    void update_look();
    void repaint();
    void paint_shelf();
    void paint_forecast();
    void build_rays();
    [[nodiscard]] WeatherPicture::Grade grade() const;
    [[nodiscard]] float effect_amount() const;

    Environment::Look look_;
    std::array<float, 13> look_key_{};
    std::string picture_key_;
    Painting::Canvas cv_, backdrop_, previous_;
    std::vector<uint8_t> open_sky_;
    WeatherPicture::CloudLayer clouds_;
    struct Ray {
        uint32_t index;
        float turn, strength;
    };
    std::vector<Ray> rays_;
    float look_age_ = 0.0f;
    float fade_ = 0.0f;  // 1..0 while the previous picture gives way
    bool painted_ = false;

    // ---- motion ----
    void draw_sky_effects(float dt);
    void draw_weather(float dt);
    void draw_forecast_weather();
    void draw_smoke();
    void draw_text();
    void draw_shelf_text();
    float t_ = 0.0f, cloud_shift_ = 0.0f, shelf_t_ = 0.0f;
    uint32_t star_seed_ = 7;
    Environment::Precipitation precipitation_;
    Environment::Lightning lightning_;
    float strike_in_ = 2.5f, flicker_ = 0.0f;
    struct ShootingStar {
        float x = 0, y = 0, life = 0;
    } meteor_;
    float meteor_wait_ = 5.0f;

    Painting::Numerals numerals_;
    Painting::Lettering lettering_;
    std::vector<uint8_t> rgb_;
    std::mt19937 rng_{std::random_device{}()};

    // Location
    PropertyPointer<std::string> location_lat = MAKE_PROPERTY("location_lat", std::string, "52.5200");
    PropertyPointer<std::string> location_lon = MAKE_PROPERTY("location_lon", std::string, "13.4050");
    // Layout
    PropertyPointer<bool> enable_clock = MAKE_PROPERTY("enable_clock", bool, true);
    PropertyPointer<bool> show_border = MAKE_PROPERTY("show_border", bool, true);
    PropertyPointer<bool> gradient_background = MAKE_PROPERTY("gradient_background", bool, true);
    PropertyPointer<bool> show_sunrise_sunset = MAKE_PROPERTY("show_sunrise_sunset", bool, true);
    PropertyPointer<bool> show_indoor_temperature = MAKE_PROPERTY("show_indoor_temperature", bool, true);
    PropertyPointer<Plugins::EnumProperty<ColorTheme>> color_theme = MAKE_ENUM_PROPERTY("color_theme", ColorTheme, ColorTheme::AUTO);
    // Motion
    PropertyPointer<bool> enable_animations = MAKE_PROPERTY("enable_animations", bool, true);
    PropertyPointer<int> animation_intensity = MAKE_PROPERTY("animation_intensity", int, 5);
    PropertyPointer<float> animation_speed_multiplier = MAKE_PROPERTY_MINMAX("animation_speed_multiplier", float, 1.0f, 0.1f, 3.0f);
    PropertyPointer<int> particle_density = MAKE_PROPERTY_MINMAX("particle_density", int, 5, 1, 10);
    PropertyPointer<bool> reset_stars_on_exit = MAKE_PROPERTY("reset_stars_on_exit", bool, true);
    PropertyPointer<int> shooting_star_chance = MAKE_PROPERTY("shooting_star_chance", int, 2);
    PropertyPointer<int> shooting_star_frame_threshold =
        MAKE_PROPERTY_MINMAX("shooting_star_random_chance_frame_count", int, 0, 0, get_target_fps());
    PropertyPointer<bool> enable_lightning = MAKE_PROPERTY("enable_lightning", bool, true);
    PropertyPointer<bool> enable_sun_rays = MAKE_PROPERTY("enable_sun_rays", bool, true);
    PropertyPointer<bool> enable_aurora = MAKE_PROPERTY("enable_aurora", bool, false);
    PropertyPointer<bool> enable_rainbow = MAKE_PROPERTY("enable_rainbow", bool, true);
};

class WeatherSceneWrapper final : public Plugins::SceneWrapper {
    std::unique_ptr<Scenes::Scene> create() override { return std::make_unique<WeatherScene>(); }
};
}  // namespace Scenes
