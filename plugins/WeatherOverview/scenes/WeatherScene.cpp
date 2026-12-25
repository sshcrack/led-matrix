#ifdef _WIN32
#include "shared/common/win_compat.h"
#endif
#include <spdlog/spdlog.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <tuple>

#include "WeatherScene.h"
#include "matrix/Constants.h"
#include "matrix/WeatherPreviewFixture.h"
#include "shared/matrix/painter/Painter.h"
#include "shared/matrix/utils/rgb_blit.h"

using namespace Painting;
using namespace std::chrono_literals;
using WeatherPicture::kGround;
using WeatherPicture::kSize;

namespace {
constexpr int kShelfTop = kGround, kShelfBottom = 87;  // rows of the wooden shelf
constexpr int kPaneTop = 89, kPaneBottom = 126, kPaneWidth = 40;
constexpr int kPaneSky = 27;  // rows of picture inside a pane
constexpr std::array<int, 3> kPaneX{2, 44, 86};
constexpr float kShelfPage = 7.0f;  // seconds per pair of details

constexpr LetterStyle kCream{{1.0f, 0.97f, 0.90f}, {1.0f, 0.90f, 0.74f}, {0.03f, 0.04f, 0.09f}, 0.75f, 1.0f};

// 7x7 pictograms for the shelf; every letter is a colour of icon_color().
using Icon = std::array<const char*, 7>;
constexpr Icon kSunrise{"...w...", "..www..", "...w...", "..yyy..", ".yyyyy.", "yyyyyyy", "ooooooo"};
constexpr Icon kSunset{"..ooo..", "...o...", "...o...", "..ooo..", ".ooooo.", "ooooooo", "rrrrrrr"};
constexpr Icon kDrop{"...b...", "...b...", "..bbb..", ".bwbbb.", ".bwbbb.", ".bbbbb.", "..bbb.."};
constexpr Icon kWind{"...cc..", ".....c.", "ccccc..", ".......", "ccccccc", "......c", "....cc."};
constexpr Icon kHome{"...r...", "..rrr..", ".rrrrr.", "rrrrrrr", ".wwyww.", ".wwyww.", ".wwyww."};
constexpr Icon kHigh{"...r...", "..rrr..", ".rrrrr.", "...r...", "...r...", "...r...", "......."};
constexpr Icon kLow{".......", "...b...", "...b...", "...b...", ".bbbbb.", "..bbb..", "...b..."};

Rgb icon_color(char c)
{
    switch (c) {
        case 'y':
            return {1.0f, 0.84f, 0.34f};
        case 'o':
            return {1.0f, 0.60f, 0.26f};
        case 'r':
            return {0.96f, 0.40f, 0.30f};
        case 'b':
            return {0.42f, 0.72f, 1.0f};
        case 'c':
            return {0.72f, 0.88f, 0.96f};
        default:
            return {1.0f, 0.97f, 0.88f};
    }
}

struct Detail {
    const Icon* icon;
    std::string text;
};

Environment::Look look_from(const Environment::Conditions& c)
{
    return Environment::target_look(c, {}, {}, Environment::TimeChoice::AUTO, Environment::WeatherChoice::AUTO,
                                    Environment::SeasonChoice::AUTO);
}

// Falling snow lies deep enough to turn the picture white.
void settle_snow(Environment::Look& look)
{
    if (look.weather != Environment::Weather::Snow)
        return;
    look.snow_cover = std::max(look.snow_cover, 0.92f);
    Environment::derive_palette(look);
}

double coordinate(const std::string& text)
{
    char* end = nullptr;
    const double v = std::strtod(text.c_str(), &end);
    return end != text.c_str() && std::isfinite(v) ? v : 0.0;
}

int rounded(float v)
{
    return static_cast<int>(std::lround(v));
}
}  // namespace

namespace Scenes {

WeatherScene::WeatherScene()
{
    gradient_background->label("Painted landscape").description("Off leaves only the sky and a meadow.");
    show_border->label("Window frames").description("Wooden frames around the forecast days.");
    color_theme->label("Colour theme").description("Auto keeps the painted colours; a theme tints the picture.");
    enable_rainbow->label("Rainbow").description("A rainbow over light rain and showers by day.");
    enable_aurora->label("Northern lights").description("On clear nights below freezing.");
}

void WeatherScene::register_properties()
{
    add_property(location_lat);
    add_property(location_lon);
    add_property(enable_animations);
    add_property(enable_clock);
    add_property(animation_intensity);
    add_property(show_border);
    add_property(gradient_background);
    add_property(show_sunrise_sunset);
    add_property(color_theme);
    add_property(reset_stars_on_exit);
    add_property(shooting_star_chance);
    add_property(shooting_star_frame_threshold);
    add_property(enable_lightning);
    add_property(enable_sun_rays);
    add_property(enable_aurora);
    add_property(enable_rainbow);
    add_property(animation_speed_multiplier);
    add_property(particle_density);
    add_property(show_indoor_temperature);
}

void WeatherScene::initialize(int width, int height)
{
    Scene::initialize(width, height);
    set_target_fps(30);
    for (auto* c : {&cv_, &backdrop_, &previous_}) c->resize(kSize, kSize);
    precipitation_.reset();
    painted_ = false;
    fade_ = 0.0f;
    start_fetch();
}

void WeatherScene::after_render_stop()
{
    if (reset_stars_on_exit->get())
        star_seed_ = rng_() % 1000U;
    meteor_.life = 0.0f;
    shelf_t_ = 0.0f;
    Scene::after_render_stop();
}

// ---------------------------------------------------------------- report
void WeatherScene::start_fetch()
{
    const std::string key = location_lat->get() + "," + location_lon->get();
    if (fetch_.valid() || (key == location_key_ && Clock::now() < next_fetch_))
        return;
    location_key_ = key;
    fetch_ = std::async(std::launch::async, WeatherParser::fetch, location_lat->get(), location_lon->get());
}

void WeatherScene::poll_fetch(bool wait)
{
    start_fetch();
    if (!fetch_.valid() || (!wait && fetch_.wait_for(0s) != std::future_status::ready))
        return;
    auto result = fetch_.get();
    const auto now = Clock::now();
    failed_ = !result;
    if (result) {
        data_ = std::move(*result);
        received_at_ = now;
        next_fetch_ = now + 15min;
    }
    else {
        // The last report stays up for a while; a failure is no reason to go dark.
        spdlog::warn("Could not get weather data: {}", result.error());
        next_fetch_ = now + 30s;
        if (data_ && now - received_at_ > 3h)
            data_.reset();
    }
    look_age_ = 1e9f;
}

// ---------------------------------------------------------------- picture
void WeatherScene::update_look()
{
    if (!data_) {
        look_ = look_from(Environment::current());
        return;
    }
    // The label comes from the weather code, so the picture shows the same code
    // (a measured precipitation of zero would turn rain into a dry sky).
    const auto& d = *data_;
    const Environment::WeatherReport report{.wmo_code = d.weather_code,
                                            .cloud_cover = d.cloud_cover,
                                            .temperature_c = d.temperature,
                                            .wind_speed_ms = d.wind_speed / 3.6f,
                                            .wind_direction_deg = d.wind_direction,
                                            .snow_depth_m = d.snow_depth,
                                            .precipitation_mm = -1.0f,
                                            .utc_offset_seconds = d.utc_offset_seconds};
    const auto when = WeatherPreviewFixture::api_response() ? d.observed_at : std::chrono::system_clock::now();
    look_ = look_from(
        Environment::conditions_at(coordinate(location_lat->get()), coordinate(location_lon->get()), when, report, d.utc_offset_seconds));
    settle_snow(look_);
}

WeatherPicture::Grade WeatherScene::grade() const
{
    switch (color_theme->get().get()) {
        case ColorTheme::BLUE:
            return {{0.62f, 0.98f, 1.65f}, 0.60f};
        case ColorTheme::GREEN:
            return {{0.70f, 1.30f, 0.78f}, 0.60f};
        case ColorTheme::PURPLE:
            return {{1.18f, 0.78f, 1.60f}, 0.60f};
        case ColorTheme::ORANGE:
            return {{1.55f, 0.98f, 0.52f}, 0.60f};
        case ColorTheme::GRAYSCALE:
            return {{1.0f, 1.0f, 1.0f}, 1.0f};
        default:
            return {};
    }
}

float WeatherScene::effect_amount() const
{
    // Both sliders default to 5 and mean "normal" there.
    return std::clamp(particle_density->get() / 5.0f, 0.2f, 2.0f) * std::clamp(animation_intensity->get() / 5.0f, 0.2f, 2.0f);
}

void WeatherScene::repaint()
{
    if (painted_) {
        previous_.px = cv_.px;
        fade_ = 1.0f;
    }
    WeatherPicture::paint_landscape(backdrop_, open_sky_, look_, gradient_background->get());
    clouds_.paint(look_, 5);
    build_rays();
    paint_shelf();
    paint_forecast();
    const auto g = grade();
    if (g.amount > 0.0f) {
        for (int y = 0; y < kSize; ++y)
            for (int x = 0; x < kSize; ++x) {
                const float* p = backdrop_.at(x, y);
                backdrop_.set(x, y, g({p[0], p[1], p[2]}));
            }
        for (size_t i = 0; i < clouds_.rgba.size(); i += 4) {
            const Rgb c = g({clouds_.rgba[i], clouds_.rgba[i + 1], clouds_.rgba[i + 2]});
            clouds_.rgba[i] = c.r;
            clouds_.rgba[i + 1] = c.g;
            clouds_.rgba[i + 2] = c.b;
        }
    }
    painted_ = true;
}

void WeatherScene::paint_shelf()
{
    // A plank under the picture and the dark wall the forecast windows sit in.
    for (int y = kShelfTop; y < kSize; ++y)
        for (int x = 0; x < kSize; ++x) {
            const bool shelf = y <= kShelfBottom;
            const float worn = 0.80f + 0.40f * soft_noise(x * 0.09f, y * 0.9f, 17) + 0.10f * (grain(x, y, 4) - 0.5f);
            Rgb c = shelf ? Rgb{0.25f, 0.155f, 0.10f} : Rgb{0.115f, 0.085f, 0.085f};
            c = scale(c, worn);
            if (y == kShelfTop)
                c = {0.52f, 0.35f, 0.22f};
            else if (y == kShelfBottom)
                c = {0.10f, 0.06f, 0.05f};
            backdrop_.set(x, y, c);
        }
}

void WeatherScene::paint_forecast()
{
    if (!data_)
        return;
    LetterStyle digits = kCream;
    for (size_t i = 0; i < std::min(kPaneX.size(), data_->forecast.size()); ++i) {
        const auto& day = data_->forecast[i];
        const int x0 = kPaneX[i], x1 = x0 + kPaneWidth - 1;
        Environment::Conditions c;
        c.forced_time = Environment::TimeOfDay::Day;
        c.weather_known = c.season_known = true;
        std::tie(c.weather, c.weather_intensity) = Environment::weather_from_wmo(day.weather_code);
        c.cloud_cover = 0.4f;
        c.season = look_.season;
        auto day_look = look_from(c);
        settle_snow(day_look);
        WeatherPicture::paint_day(backdrop_, x0 + 1, kPaneTop + 1, x1 - 1, kPaneTop + kPaneSky, day_look,
                                  5U + static_cast<uint32_t>(i) * 8U);
        for (int y = kPaneTop; y <= kPaneBottom; ++y)
            for (int x = x0; x <= x1; ++x) {
                const bool edge = x == x0 || x == x1 || y == kPaneTop || y == kPaneBottom;
                if (edge && show_border->get())
                    backdrop_.set(
                        x, y, scale({0.56f, 0.38f, 0.24f}, (y == kPaneTop || x == x0 ? 1.15f : 0.70f) * (0.85f + 0.3f * grain(x, y, 8))));
                else if (y > kPaneTop + kPaneSky)
                    backdrop_.set(x, y, scale({0.10f, 0.13f, 0.22f}, 0.9f + 0.2f * grain(x, y, 9)));
            }

        const auto& font = *WeatherFonts::BODY_FONT;
        digits.top = {1.0f, 1.0f, 1.0f};
        digits.bottom = {0.94f, 0.96f, 1.0f};
        lettering_.draw(backdrop_, font, x0 + 3, kPaneTop + 9, day.day_name, digits);
        if (day.precipitation_chance > 0.1f) {
            const std::string chance = std::to_string(rounded(day.precipitation_chance * 100)) + "%";
            digits.top = digits.bottom = {0.58f, 0.86f, 1.0f};
            lettering_.draw(backdrop_, font, x1 - 1 - Lettering::width_of(font, chance), kPaneTop + 9, chance, digits);
        }
        std::string high = std::to_string(day.temperature_max), low = std::to_string(day.temperature_min);
        if (high.size() + low.size() <= 5) {
            high += "°";
            low += "°";
        }
        digits.top = digits.bottom = {1.0f, 0.86f, 0.58f};
        lettering_.draw(backdrop_, font, x0 + 3, kPaneBottom - 2, high, digits);
        digits.top = digits.bottom = {0.58f, 0.80f, 1.0f};
        lettering_.draw(backdrop_, font, x1 - 1 - Lettering::width_of(font, low), kPaneBottom - 2, low, digits);
    }
}

void WeatherScene::build_rays()
{
    rays_.clear();
    const float strength = look_.daylight * (1.0f - look_.overcast) * (1.0f - look_.fog) * (1.0f - look_.rain);
    if (strength < 0.2f)
        return;
    const auto sun = WeatherPicture::sun_position(look_);
    for (int y = 0; y < kGround; ++y)
        for (int x = 0; x < kSize; ++x) {
            const float dx = x + 0.5f - sun.x, dy = y + 0.5f - sun.y, d = std::sqrt(dx * dx + dy * dy);
            if (d < 8.5f || d > 34.0f || open_sky_[static_cast<size_t>(y * kSize + x)] == 0)
                continue;
            const float fall = (34.0f - d) / 25.5f;
            rays_.push_back({static_cast<uint32_t>(y * kSize + x), std::atan2(dy, dx) / kTau * 9.0f, 0.26f * strength * fall * fall});
        }
}

// ---------------------------------------------------------------- motion
void WeatherScene::draw_sky_effects(float dt)
{
    const Environment::Surface s{cv_.px.data(), kSize, kGround, 1.0f};
    const bool animated = enable_animations->get();
    // Stars twinkle only where the sky is open, never on the roof.
    if (look_.night > 0.02f) {
        Environment::paint_stars(s, look_, 46.0f, animated ? t_ : 0.0f, star_seed_, 70);
        if (animated && look_.overcast < 0.5f && look_.fog < 0.5f) {
            meteor_wait_ -= dt;
            const int chance = std::clamp(shooting_star_chance->get(), 0, 100);
            if (meteor_wait_ <= 0.0f && chance > 0) {
                std::uniform_real_distribution<float> u(0.0f, 1.0f);
                meteor_ = {40.0f + 50.0f * u(rng_), 3.0f + 12.0f * u(rng_), 1.0f};
                // 2 % is a star about every quarter of a minute.
                const float rate = chance / (2.0f * (1.0f + shooting_star_frame_threshold->get() / 20.0f));
                meteor_wait_ = 5.0f - 10.0f * std::log(std::max(0.02f, u(rng_))) / rate;
            }
            if (meteor_.life > 0.0f) {
                meteor_.life -= dt * 1.4f;
                meteor_.x += 46.0f * dt;
                meteor_.y += 20.0f * dt;
                for (int i = 0; i < 12; ++i)
                    cv_.add(static_cast<int>(meteor_.x - i), static_cast<int>(meteor_.y - i * 0.43f), {0.85f, 0.92f, 1.0f},
                            std::max(0.0f, meteor_.life) * (1.0f - i / 12.0f));
            }
        }
    }
    if (enable_aurora->get() && animated && look_.night > 0.5f && look_.temperature < 0.0f)
        for (int x = 0; x < kSize; ++x) {
            const float curtain = 20.0f + 7.0f * std::sin(x * 0.05f + t_ * 0.10f) + 4.0f * std::sin(x * 0.13f - t_ * 0.16f);
            const float ray = 0.55f + 0.45f * std::sin(x * 0.41f + 2.0f * std::sin(x * 0.07f + t_ * 0.2f));
            for (int y = 0; y < 44; ++y) {
                const float v = (curtain + 12.0f - y) / 30.0f;
                if (v > 0.0f && v < 1.0f)
                    cv_.add(x, y, mix({0.16f, 0.95f, 0.55f}, {0.50f, 0.25f, 0.85f}, v),
                            0.42f * (1.0f - look_.overcast) * ray * v * (1.0f - v) * 3.2f);
            }
        }
    if (enable_sun_rays->get() && animated)
        for (const auto& r : rays_) {
            const float u = fract(r.turn + t_ * 0.05f) * 2.0f - 1.0f;
            const float a = r.strength * std::max(0.0f, 1.0f - 1.7f * std::fabs(u));
            float* p = &cv_.px[r.index * 3];
            p[0] += (1.0f - p[0]) * a;
            p[1] += (0.93f - p[1]) * a;
            p[2] += (0.70f - p[2]) * a;
        }
    if (animated)
        cloud_shift_ -= dt * (look_.wind < 0.0f ? -1.0f : 1.0f) * (0.8f + 5.0f * std::fabs(look_.wind));
    clouds_.draw(cv_, open_sky_, cloud_shift_);

    // A rainbow needs rain and light at once: only light rain and showers.
    const int code = data_ ? data_->weather_code : 0;
    const bool light_rain = code == 51 || code == 53 || code == 61 || code == 80 || code == 81;
    if (enable_rainbow->get() && animated && light_rain && look_.daylight > 0.4f) {
        static constexpr std::array<Rgb, 7> bands{{{0.55f, 0.32f, 0.85f},
                                                   {0.30f, 0.42f, 0.95f},
                                                   {0.25f, 0.75f, 0.90f},
                                                   {0.35f, 0.88f, 0.42f},
                                                   {0.98f, 0.90f, 0.36f},
                                                   {1.0f, 0.62f, 0.25f},
                                                   {0.95f, 0.30f, 0.28f}}};
        const float glow = 0.42f + 0.06f * std::sin(t_ * 0.4f);
        for (int x = 40; x < kSize; ++x)
            for (int y = 32; y < 62; ++y) {
                const float dx = x + 0.5f - 92.0f, dy = y + 0.5f - 82.0f;
                const float band = std::sqrt(dx * dx + dy * dy) - 42.0f;
                if (band >= 0.0f && band < 7.0f)
                    cv_.blend(x, y, bands[static_cast<size_t>(band)], glow * (1.0f - 0.35f * std::fabs(band - 3.0f) / 3.5f));
            }
    }
    // The land covers whatever the sky effects painted over it.
    for (size_t i = 0; i < open_sky_.size(); ++i)
        if (open_sky_[i] == 0)
            std::copy_n(&backdrop_.px[i * 3], 3, &cv_.px[i * 3]);
}

void WeatherScene::draw_smoke()
{
    // Cold days light the stove; the smoke leans with the wind.
    if (!gradient_background->get() || look_.temperature > 17.0f)
        return;
    const Rgb smoke = mix({0.30f, 0.32f, 0.42f}, {0.86f, 0.87f, 0.90f}, look_.daylight);
    for (int i = 0; i < 7; ++i) {
        const float age = fract(t_ * 0.13f + i / 7.0f);
        const float x = WeatherPicture::kChimneyX - 0.5f + look_.wind * 26.0f * age * age + 1.4f * std::sin(t_ * 0.8f + i * 2.1f) * age;
        cv_.puff(x, WeatherPicture::kChimneyY - 1.0f - 19.0f * age, 1.8f + 4.4f * age, smoke,
                 0.62f * (1.0f - age) * std::min(1.0f, age * 8.0f));
    }
}

void WeatherScene::draw_weather(float dt)
{
    const Environment::Surface s{cv_.px.data(), kSize, kGround, 1.0f};
    if (look_.fog > 0.05f)
        Environment::paint_fog(s, look_, t_, 26.0f, static_cast<float>(kGround));
    const float amount = effect_amount();
    auto falling = look_;
    falling.rain = std::min(1.8f, look_.rain * 1.3f * amount);
    falling.snow = std::min(2.2f, look_.snow * 1.5f * amount);
    precipitation_.set_max(static_cast<int>(200 * render_quality_scale()));
    precipitation_.update(dt, falling, kSize, kGround, [](float x) { return 66.0f + 8.0f * fract(x * 0.37f); });
    // Drawn twice: the shared drops are tuned for calm scenery, here the weather is the subject.
    precipitation_.draw(s, look_);
    precipitation_.draw(s, look_);

    look_.bolt = false;
    look_.flash = std::max(0.0f, look_.flash - dt * 3.2f);
    if (enable_lightning->get() && look_.storm > 0.2f) {
        strike_in_ -= dt;
        if (strike_in_ <= 0.0f) {
            look_.bolt = true;
            look_.flash = 0.8f;
            flicker_ = 0.16f;
            strike_in_ = 4.0f + 7.0f * std::uniform_real_distribution<float>(0.0f, 1.0f)(rng_);
        }
        if (flicker_ > 0.0f && (flicker_ -= dt) <= 0.0f)
            look_.flash = std::max(look_.flash, 0.6f);
        if (look_.flash > 0.0f)
            for (size_t i = 0; i < open_sky_.size(); ++i) {
                const float a = look_.flash * (open_sky_[i] != 0 ? 0.34f : 0.12f);
                float* p = &cv_.px[i * 3];
                for (int c = 0; c < 3; ++c) p[c] += (0.92f + 0.04f * c - p[c]) * a;
            }
        lightning_.update_and_draw(s, look_, dt, WeatherPicture::kHorizon);
    }
}

void WeatherScene::draw_forecast_weather()
{
    if (!data_)
        return;
    for (size_t i = 0; i < std::min(kPaneX.size(), data_->forecast.size()); ++i) {
        const auto [kind, intensity] = Environment::weather_from_wmo(data_->forecast[i].weather_code);
        using Environment::Weather;
        const bool snow = kind == Weather::Snow;
        if (!snow && kind != Weather::Rain && kind != Weather::Drizzle && kind != Weather::Storm)
            continue;
        const int left = kPaneX[i] + 6, top = kPaneTop + 18, tall = kPaneSky - 19;
        const int count = 7 + static_cast<int>(7.0f * intensity);
        for (int k = 0; k < count; ++k) {
            const uint32_t id = static_cast<uint32_t>(i * 100U) + static_cast<uint32_t>(k);
            const float fall = fract(hash01(id * 7U) + t_ * (snow ? 0.32f : 1.5f + 0.5f * hash01(id * 3U)));
            const int x = left + static_cast<int>((k + 0.6f * hash01(id * 5U)) * (kPaneWidth - 12.0f) / count);
            const int y = top + static_cast<int>(fall * tall);
            if (snow)
                cv_.blend(x + static_cast<int>(std::lround(std::sin(t_ + k))), y, {1.0f, 1.0f, 1.0f}, 0.95f);
            else
                for (int j = 0; j < 3; ++j) cv_.blend(x, y - j, {0.56f, 0.84f, 1.0f}, 0.95f - 0.28f * j);
        }
    }
}

// ---------------------------------------------------------------- text
void WeatherScene::draw_text()
{
    LetterStyle big = kCream;
    const float degrees = data_ ? data_->temperature : 15.0f;
    // Icy blue below zero, warm in the heat: readable before the digits are.
    big.top = {1.0f, 1.0f, 1.0f};
    big.bottom = degrees < 15.0f ? mix({1.0f, 0.95f, 0.84f}, {0.56f, 0.82f, 1.0f}, (10.0f - degrees) / 12.0f)
                                 : mix({1.0f, 0.95f, 0.84f}, {1.0f, 0.62f, 0.26f}, (degrees - 18.0f) / 14.0f);
    numerals_.draw(cv_, 4, 4, (data_ ? std::to_string(rounded(degrees)) : std::string("--")) + "*", 2, big);

    LetterStyle label = kCream;
    label.contour_alpha = 0.80f;
    const std::string words = data_ ? data_->description : failed_ ? "Offline" : "Loading";
    // Large letters when they fit left of the tree.
    const bool large = Lettering::width_of(*WeatherFonts::HEADER_FONT, words) <= 70;
    lettering_.draw(cv_, large ? *WeatherFonts::HEADER_FONT : *WeatherFonts::BODY_FONT, 4, large ? 45 : 42, words, label, large,
                    large ? 1 : 0);

    if (enable_clock->get()) {
        const std::time_t now = std::time(nullptr);
        std::tm local{};
#ifdef _WIN32
        localtime_s(&local, &now);
#else
        localtime_r(&now, &local);
#endif
        char text[8];
        std::strftime(text, sizeof(text), "%H:%M", &local);
        const auto& font = *WeatherFonts::HEADER_FONT;
        lettering_.draw(cv_, font, kSize - 3 - Lettering::width_of(font, text), 13, text, label, true);
    }
}

void WeatherScene::draw_shelf_text()
{
    if (!data_)
        return;
    const auto degrees = [](float v) { return std::to_string(rounded(v)) + "°"; };
    std::array<std::array<Detail, 2>, 4> pages;
    size_t count = 0;
    if (show_sunrise_sunset->get() && !data_->sunrise.empty() && !data_->sunset.empty())
        pages[count++] = {{{&kSunrise, data_->sunrise}, {&kSunset, data_->sunset}}};
    pages[count++] = {
        {{&kDrop, std::to_string(rounded(data_->humidity * 100)) + "%"}, {&kWind, std::to_string(rounded(data_->wind_speed)) + " km/h"}}};
    pages[count++] = {{{&kHigh, degrees(static_cast<float>(data_->today_max))}, {&kLow, degrees(static_cast<float>(data_->today_min))}}};
    if (const float indoor = indoor_temperature.load(); show_indoor_temperature->get() && indoor > -100.0f)
        pages[count++] = {{{&kHome, degrees(indoor)}, {nullptr, "indoors"}}};

    const float at = fract(shelf_t_ / (kShelfPage * count)) * count;
    const auto& page = pages[std::min(count - 1, static_cast<size_t>(at))];
    const float in = fract(at) * kShelfPage;
    LetterStyle text = kCream;
    text.alpha = std::clamp(std::min(in, kShelfPage - in) / 0.35f, 0.0f, 1.0f);
    const auto& font = *WeatherFonts::BODY_FONT;
    for (int half = 0; half < 2; ++half) {
        const auto& d = page[static_cast<size_t>(half)];
        const int icon_width = d.icon ? 10 : 0;
        int x = half * 64 + (64 - icon_width - Lettering::width_of(font, d.text)) / 2;
        if (d.icon)
            for (int y = 0; y < 7; ++y)
                for (int i = 0; i < 7; ++i)
                    if (const char c = (*d.icon)[static_cast<size_t>(y)][i]; c != '.')
                        cv_.blend(x + i, kShelfTop + 3 + y, icon_color(c), text.alpha);
        lettering_.draw(cv_, font, x + icon_width, kShelfTop + 9, d.text, text);
    }
}

bool WeatherScene::render(rgb_matrix::FrameCanvas* canvas)
{
    const float raw = std::clamp(static_cast<float>(frame_context().delta_seconds), 0.0f, 0.1f);
    const float dt = enable_animations->get() ? raw * std::clamp(animation_speed_multiplier->get(), 0.1f, 3.0f) : 0.0f;
    t_ += dt;
    shelf_t_ += raw;
    // Previews are short: wait for the report instead of showing the empty picture.
    poll_fetch(SceneExecution::is_preview() && !data_ && !failed_);

    look_age_ += raw;
    if (look_age_ > 20.0f || !painted_) {
        look_age_ = 0.0f;
        const float flash = look_.flash;
        update_look();
        look_.flash = flash;
        std::string key = std::to_string(static_cast<int>(color_theme->get().get())) + (gradient_background->get() ? "l" : "-") +
                          (show_border->get() ? "b" : "-") + std::to_string(received_at_.time_since_epoch().count());
        // `|`: look_changed() has to see every look.
        if (static_cast<int>(look_changed(look_, look_key_)) | static_cast<int>(key != picture_key_) | static_cast<int>(!painted_)) {
            picture_key_ = std::move(key);
            repaint();
        }
    }

    cv_.px = backdrop_.px;
    draw_sky_effects(dt);
    if (enable_animations->get()) {
        draw_smoke();
        draw_weather(dt);
        draw_forecast_weather();
    }
    draw_text();
    draw_shelf_text();
    if (fade_ > 0.0f) {
        fade_ = std::max(0.0f, fade_ - raw / 0.9f);
        for (size_t i = 0; i < cv_.px.size(); ++i) cv_.px[i] += (previous_.px[i] - cv_.px[i]) * fade_;
    }

    RgbBlit::present(canvas, matrix_width, matrix_height, rgb_, [this](int x, int y, uint8_t* out) {
        const float* p = cv_.at(x * kSize / matrix_width, y * kSize / matrix_height);
        for (int i = 0; i < 3; ++i) out[i] = RgbBlit::from_unit(p[i]);
    });
    wait_until_next_frame();
    return true;
}

}  // namespace Scenes
