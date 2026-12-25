#include "CountdownScene.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <ctime>

#include "TownPicture.h"
#include "matrix/Constants.h"
#include "shared/matrix/painter/Painter.h"
#include "shared/matrix/utils/rgb_blit.h"

using namespace Painting;
using TownPicture::kSize;

namespace {
constexpr double kCelebration = 24.0 * 3600.0;  // the new year is celebrated for a day

std::tm local_time(std::time_t t)
{
    std::tm out{};
#ifdef _WIN32
    localtime_s(&out, &t);
#else
    localtime_r(&t, &out);
#endif
    return out;
}

// Midnight where the panel hangs, not in UTC.
std::time_t new_year(int year)
{
    std::tm tm{};
    tm.tm_year = year - 1900;
    tm.tm_mday = 1;
    tm.tm_isdst = -1;
    return std::mktime(&tm);
}

constexpr std::array<Rgb, 7> kFire{{{1.0f, 0.78f, 0.34f},
                                    {1.0f, 0.36f, 0.30f},
                                    {0.42f, 0.86f, 1.0f},
                                    {0.52f, 1.0f, 0.52f},
                                    {0.86f, 0.50f, 1.0f},
                                    {1.0f, 0.56f, 0.80f},
                                    {1.0f, 0.95f, 0.84f}}};
}  // namespace

namespace Scenes {

CountdownScene::CountdownScene() : rng_(std::random_device{}())
{
    target_year->label("Year").description("The new year to count down to. A year that is over moves on to the next one.");
    fireworks->label("Fireworks").description("From the last ten seconds on.");
    confetti->label("Confetti").description("After midnight.");
    big_digits->label("Large numbers");
    pulse_speed->label("Glow speed").description("How fast the light behind the numbers breathes.");
    digit_color->label("Number colour");
}

void CountdownScene::register_properties()
{
    add_property(target_year);
    add_property(fireworks);
    add_property(confetti);
    add_property(big_digits);
    add_property(pulse_speed);
    add_property(digit_color);
    add_property(show_seconds);
#ifdef ENABLE_EMULATOR
    add_property(debug);
#endif
}

void CountdownScene::set_random_seed(uint32_t seed)
{
    rng_.seed(seed);
    snow_.set_seed(seed);
}

void CountdownScene::initialize(int width, int height)
{
    Scene::initialize(width, height);
    set_target_fps(30);
    cv_.resize(kSize, kSize);
    backdrop_.resize(kSize, kSize);
    look_ = TownPicture::winter_night();
    look_.snow = 0.55f;
    TownPicture::paint(backdrop_, sky_, look_);
    halo_.assign(sky_.size(), 0.0f);
    for (int y = 0; y < kSize; ++y)
        for (int x = 0; x < kSize; ++x) {
            const float u = (x + 0.5f - 62.0f) / 74.0f, v = (y + 0.5f - 38.0f) / 48.0f, d = std::sqrt(u * u + v * v);
            const auto i = static_cast<size_t>(y * kSize + x);
            if (d < 1.0f && sky_[i] != 0)
                halo_[i] = (1.0f - d) * (1.0f - d);
        }
    sparks_.clear();
    rockets_.clear();
    scraps_.clear();
    snow_.reset();
    light_ = {};
    t_ = next_launch_ = scrap_carry_ = 0.0f;
}

CountdownScene::Moment CountdownScene::moment() const
{
    if (const auto fixture = CountdownPreviewFixture::remaining())
        return {*fixture, target_year->get()};
#ifdef ENABLE_EMULATOR
    if (debug->get())
        return {11.0 - std::fmod(static_cast<double>(t_), 26.0), target_year->get()};
#endif
    const double now = std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count();
    int year = target_year->get();
    double left = static_cast<double>(new_year(year)) - now;
    if (left < -kCelebration) {
        // The chosen year is over: celebrate or await the current one.
        year = local_time(static_cast<std::time_t>(now)).tm_year + 1900;
        left = static_cast<double>(new_year(year)) - now;
        if (left < -kCelebration)
            left = static_cast<double>(new_year(++year)) - now;
    }
    return {left, year};
}

// ---------------------------------------------------------------- effects
void CountdownScene::launch()
{
    rockets_.push_back({random(12.0f, 100.0f), 84.0f, -random(62.0f, 78.0f), random(14.0f, 60.0f), kFire[rng_() % kFire.size()]});
}

void CountdownScene::burst(float x, float y, Rgb color)
{
    // Shells of evenly spread sparks: they stay readable as a flower of light,
    // where random directions look like noise at this size.
    const Rgb second = kFire[rng_() % kFire.size()];
    const float speed = random(44.0f, 66.0f), turn = random(0.0f, kTau), quality = render_quality_scale();
    struct Shell {
        float count, reach;
    };
    for (const Shell shell : {Shell{22.0f, 1.0f}, Shell{15.0f, 0.64f}, Shell{8.0f, 0.32f}}) {
        const int count = static_cast<int>(shell.count * quality);
        for (int i = 0; i < count && sparks_.size() < 360; ++i) {
            const float a = turn + shell.reach + kTau * i / count, v = speed * shell.reach * random(0.93f, 1.05f),
                        span = random(1.5f, 2.1f);
            sparks_.push_back({x, y, std::cos(a) * v, std::sin(a) * v, span, span, shell.reach > 0.5f ? color : second});
        }
    }
    light_ = {light_.r + color.r, light_.g + color.g, light_.b + color.b};
}

void CountdownScene::update_fireworks(const Moment& now, float dt)
{
    const bool party = now.left <= 0.0;
    if (fireworks->get() && now.left <= 10.0) {
        next_launch_ -= dt;
        if (party && (now.left > -dt || t_ <= dt * 1.5f))
            for (const float x : {26.0f, 64.0f, 98.0f})
                burst(x, 20.0f + 14.0f * std::fabs(x - 64.0f) / 38.0f, kFire[rng_() % kFire.size()]);
        if (next_launch_ <= 0.0f) {
            launch();
            // Single rockets before midnight, a finale after it, then a steady show.
            next_launch_ = !party ? random(1.4f, 2.4f) : now.left > -600.0 ? random(0.40f, 0.9f) : random(0.7f, 1.5f);
        }
    }
    for (auto& r : rockets_) {
        r.y += r.vy * dt;
        if (r.y <= r.burst_y)
            burst(r.x, r.y, r.color);
    }
    std::erase_if(rockets_, [](const Rocket& r) { return r.y <= r.burst_y; });
    const float drag = std::exp(-1.5f * dt);
    for (auto& s : sparks_) {
        s.vx *= drag;
        s.vy = s.vy * drag + 13.0f * dt;
        s.x += s.vx * dt;
        s.y += s.vy * dt;
        s.life -= dt;
    }
    std::erase_if(sparks_, [](const Spark& s) { return s.life <= 0.0f; });
    const float fade = std::exp(-3.2f * dt);
    light_ = {std::min(1.6f, light_.r) * fade, std::min(1.6f, light_.g) * fade, std::min(1.6f, light_.b) * fade};
}

void CountdownScene::draw_fireworks()
{
    const auto open = [&](int x, int y) {
        return x >= 0 && y >= 0 && x < kSize && y < kSize && sky_[static_cast<size_t>(y * kSize + x)] != 0;
    };
    for (const auto& r : rockets_)
        for (int i = 0; i < 7; ++i) {
            const int x = static_cast<int>(r.x + 0.6f * std::sin(r.y * 0.4f + i)), y = static_cast<int>(r.y) + i;
            if (open(x, y))
                cv_.add(x, y, {1.0f, 0.76f, 0.40f}, 0.9f * (1.0f - i / 7.0f));
        }
    for (const auto& s : sparks_) {
        const float age = 1.0f - s.life / s.span;
        // White hot at first, then the colour, twinkling out at the end.
        const Rgb c = mix({1.0f, 1.0f, 0.92f}, s.color, std::min(1.0f, age * 9.0f));
        const float glow = std::min(1.0f, 1.5f * (1.0f - age)) * (age > 0.72f ? 0.5f + 0.5f * std::sin(s.life * 34.0f + s.x) : 1.0f);
        const float length = std::sqrt(s.vx * s.vx + s.vy * s.vy) * 0.16f;
        const int steps = std::clamp(static_cast<int>(length), 1, 8);
        for (int i = 0; i <= steps; ++i) {
            const float back = 0.16f * i / steps;
            const int x = static_cast<int>(s.x - s.vx * back), y = static_cast<int>(s.y - s.vy * back);
            if (open(x, y))
                cv_.blend(x, y, c, glow * (1.0f - 0.85f * i / (steps + 1)));
        }
    }
    // Every burst lights the snow on the roofs and the square.
    const float bright = std::max({light_.r, light_.g, light_.b});
    if (bright < 0.02f)
        return;
    for (size_t i = 0; i < sky_.size(); ++i) {
        float* p = &cv_.px[i * 3];
        if (sky_[i] != 0) {
            p[0] += 0.030f * light_.r;
            p[1] += 0.030f * light_.g;
            p[2] += 0.030f * light_.b;
        }
        else {
            p[0] = std::min(1.0f, p[0] * (1.0f + 0.55f * light_.r));
            p[1] = std::min(1.0f, p[1] * (1.0f + 0.55f * light_.g));
            p[2] = std::min(1.0f, p[2] * (1.0f + 0.55f * light_.b));
        }
    }
}

void CountdownScene::update_confetti(bool falling, float dt)
{
    scrap_carry_ = falling ? scrap_carry_ + 26.0f * dt : 0.0f;
    for (; scrap_carry_ >= 1.0f; scrap_carry_ -= 1.0f)
        if (scraps_.size() < 110)
            scraps_.push_back(
                {random(-4.0f, 132.0f), -2.0f, random(-4.0f, 7.0f), random(15.0f, 27.0f), random(0.0f, kTau), kFire[rng_() % 6U]});
    for (auto& s : scraps_) {
        s.phase += 7.0f * dt;
        s.x += (s.vx + 8.0f * std::sin(s.phase * 0.5f)) * dt;
        s.y += s.vy * dt;
        // Paper flutters: it shows its face, then only its edge.
        const float turn = std::sin(s.phase);
        const Rgb c = scale(s.color, 0.60f + 0.40f * std::fabs(turn));
        cv_.set(static_cast<int>(s.x), static_cast<int>(s.y), c);
        if (std::fabs(turn) > 0.45f)
            cv_.set(static_cast<int>(s.x) + 1, static_cast<int>(s.y), scale(c, 0.85f));
    }
    std::erase_if(scraps_, [](const Scrap& s) { return s.y > 126.0f; });
}

// ---------------------------------------------------------------- picture
void CountdownScene::draw_clock(const Moment& now)
{
    // The tower shows the time the countdown implies, so it strikes twelve.
    const double minutes = std::fmod(-now.left / 60.0, 720.0);
    const auto hand = [&](double turn, float length, float width) {
        const float a = static_cast<float>(turn) * kTau;
        cv_.capsule(TownPicture::kClock.x, TownPicture::kClock.y, width, TownPicture::kClock.x + length * std::sin(a),
                    TownPicture::kClock.y - length * std::cos(a), width, {0.20f, 0.10f, 0.10f});
    };
    hand(minutes / 720.0, 2.6f, 0.75f);
    hand(minutes / 60.0, 4.6f, 0.45f);
}

void CountdownScene::draw_people(const Moment& now)
{
    static constexpr std::array<Rgb, 5> coats{
        {{0.62f, 0.20f, 0.20f}, {0.20f, 0.36f, 0.58f}, {0.70f, 0.52f, 0.22f}, {0.26f, 0.44f, 0.32f}, {0.50f, 0.30f, 0.52f}}};
    const bool party = now.left <= 0.0;
    for (int i = 0; i < 15; ++i) {
        const uint32_t id = static_cast<uint32_t>(i) * 17U + 5U;
        const int x = 3 + static_cast<int>(8.3f * i + 4.0f * hash01(id));
        // Everybody hops for joy, but not in step.
        const int jump = party ? static_cast<int>(2.4f * std::max(0.0f, std::sin(t_ * 6.0f + kTau * hash01(id + 1U)))) : 0;
        const int foot = 121 + static_cast<int>(5.0f * hash01(id + 2U)) - jump;
        const Rgb coat = coats[id % coats.size()];
        const Rgb lit = {coat.r * (1.0f + 0.5f * light_.r), coat.g * (1.0f + 0.5f * light_.g), coat.b * (1.0f + 0.5f * light_.b)};
        for (int s = -1; s < 4; ++s) cv_.blend(x + s, foot + jump + 1, {0.10f, 0.08f, 0.18f}, 0.45f);
        for (int y = foot - 5; y <= foot - 2; ++y)
            for (int k = 0; k < 3; ++k) cv_.set(x + k, y, scale(lit, k == 0 ? 0.75f : 1.0f));
        cv_.set(x, foot - 1, scale(lit, 0.4f));
        cv_.set(x + 2, foot - 1, scale(lit, 0.4f));
        cv_.set(x, foot, scale(lit, 0.35f));
        cv_.set(x + 2, foot, scale(lit, 0.35f));
        cv_.set(x + 1, foot - 6, {0.88f, 0.64f, 0.50f});
        cv_.set(x + 1, foot - 7, {0.88f, 0.64f, 0.50f});
        cv_.set(x + 1, foot - 8, scale(coats[(id + 2U) % coats.size()], 1.1f));
        if (party) {
            cv_.set(x - 1, foot - 7, lit);
            cv_.set(x + 3, foot - 7, lit);
            cv_.set(x - 1, foot - 6, lit);
            cv_.set(x + 3, foot - 6, lit);
        }
    }
}

void CountdownScene::draw_numbers(const Moment& now)
{
    const auto color = digit_color->get();
    const Rgb base{color.r / 255.0f, color.g / 255.0f, color.b / 255.0f};
    LetterStyle style;
    style.top = mix(base, {1.0f, 1.0f, 1.0f}, 0.62f);
    style.bottom = base;
    style.contour = {0.05f, 0.02f, 0.10f};
    style.contour_alpha = 0.85f;
    LetterStyle label = style;
    label.top = {1.0f, 0.98f, 0.92f};
    label.bottom = {1.0f, 0.90f, 0.72f};

    const int step = big_digits->get() ? 0 : 1;
    const auto number = [&](const std::string& text, int size, int middle, const LetterStyle& s) {
        size = std::max(1, size - step);
        numerals_.draw(cv_, (kSize - numerals_.width(text, size)) / 2, middle - Numerals::kHeight * size / 2, text, size, s);
    };
    const auto words = [&](const std::string& text, int baseline) {
        const auto& font = *CountdownFonts::HEADER_FONT;
        const int spacing = static_cast<int>(text.size()) * 8 <= 112 ? 1 : 0;
        const int w = Lettering::width_of(font, text) + spacing * static_cast<int>(text.size());
        lettering_.draw(cv_, font, (kSize - w) / 2, baseline, text, label, true, spacing);
    };

    const std::string year = std::to_string(now.year);
    if (now.left <= 0.0) {
        words("HAPPY NEW YEAR", 15);
        number(year, 2, 38, style);  // leaves the sky to the fireworks
        return;
    }
    const auto left = static_cast<long long>(std::ceil(now.left));
    const long long days = left / 86400;
    const int hours = static_cast<int>(left % 86400 / 3600), minutes = static_cast<int>(left % 3600 / 60),
              seconds = static_cast<int>(left % 60);
    char text[32];
    if (days > 0) {
        number(std::to_string(days), days > 999 ? 2 : 3, 24, style);
        words((days == 1 ? "DAY TO " : "DAYS TO ") + year, 60);
        std::snprintf(text, sizeof(text), show_seconds->get() ? "%02d:%02d:%02d" : "%02d:%02d", hours, minutes, seconds);
        LetterStyle clock = label;
        numerals_.draw(cv_, (kSize - 14 - numerals_.width(text, 1)) / 2, 65, text, 1, clock);
    }
    else if (left > 60) {
        // Hours and minutes, in the last hour minutes and seconds.
        const bool last_hour = left < 3600 && show_seconds->get();
        std::snprintf(text, sizeof(text), "%02d:%02d", last_hour ? minutes : hours, last_hour ? seconds : minutes);
        const bool three_rows = !last_hour && show_seconds->get();
        words("NEW YEAR " + year, 15);
        number(text, 2, three_rows ? 36 : 44, style);
        if (three_rows) {
            std::snprintf(text, sizeof(text), "%02d", seconds);
            number(text, 1, 64, label);
        }
    }
    else {
        // One huge number; every second flares and settles.
        const float in = static_cast<float>(std::ceil(now.left) - now.left);
        const float flare = std::exp(-in * 5.0f) * (left <= 10 ? 1.0f : 0.45f);
        const Rgb hot = left <= 10 ? mix(base, {1.0f, 0.34f, 0.20f}, 0.55f) : base;
        style.top = mix(style.top, {1.0f, 1.0f, 1.0f}, flare);
        style.bottom = mix(hot, {1.0f, 1.0f, 1.0f}, flare * 0.8f);
        cv_.glow(64.0f, 40.0f, 52.0f, hot, 0.55f * flare);
        number(std::to_string(left), 4, 40, style);
    }
}

bool CountdownScene::render(rgb_matrix::FrameCanvas* canvas)
{
    const float dt = std::clamp(static_cast<float>(frame_context().delta_seconds), 0.0f, 0.1f);
    t_ += dt;
    const Moment now = moment();

    cv_.px = backdrop_.px;
    const Environment::Surface s{cv_.px.data(), kSize, kSize, 1.0f};
    // The stars pale behind the glow of the town.
    for (int i = 0; i < 80; ++i) {
        const uint32_t id = static_cast<uint32_t>(i) * 31U + 3U;
        const int x = static_cast<int>(hash01(id) * kSize), y = static_cast<int>(hash01(id + 1U) * 74.0f);
        if (sky_[static_cast<size_t>(y * kSize + x)] != 0)
            cv_.add(x, y, {0.85f, 0.88f, 1.0f}, (0.45f + 0.25f * std::sin(t_ * (0.7f + hash01(id + 2U)) + i)) * (1.0f - y / 90.0f));
    }
    const auto color = digit_color->get();
    const float breath = 0.13f + 0.05f * std::sin(t_ * std::max(0.0f, pulse_speed->get()) * 1.6f);
    for (size_t i = 0; i < halo_.size(); ++i)
        if (halo_[i] > 0.0f) {
            float* p = &cv_.px[i * 3];
            p[0] += halo_[i] * breath * color.r / 255.0f;
            p[1] += halo_[i] * breath * color.g / 255.0f;
            p[2] += halo_[i] * breath * color.b / 255.0f;
        }

    update_fireworks(now, dt);
    draw_clock(now);
    draw_fireworks();
    Environment::paint_string_lights(s, look_, {-2.0f, 104.0f}, {54.0f, 105.0f}, 5.0f, t_, 12, 3);
    Environment::paint_string_lights(s, look_, {54.0f, 105.0f}, {106.0f, 104.0f}, 5.0f, t_, 11, 5);
    draw_people(now);
    snow_.set_max(static_cast<int>(110 * render_quality_scale()));
    snow_.update(dt, look_, kSize, kSize, [](float x) { return 118.0f + 9.0f * fract(x * 0.37f); });
    snow_.draw(s, look_);
    if (now.left > 0.0)
        scraps_.clear();
    update_confetti(confetti->get() && now.left <= 0.0, dt);
    draw_numbers(now);

    RgbBlit::present(canvas, matrix_width, matrix_height, rgb_, [this](int x, int y, uint8_t* out) {
        const float* p = cv_.at(x * kSize / matrix_width, y * kSize / matrix_height);
        for (int i = 0; i < 3; ++i) out[i] = RgbBlit::from_unit(p[i]);
    });
    wait_until_next_frame();
    return true;
}

int CountdownScene::get_weight() const
{
#ifdef ENABLE_EMULATOR
    return weight->get();
#else
    // Playlists only pick the scene on New Year's Eve and in the first hours of
    // the new year, by the clock on the wall.
    const std::tm now = local_time(std::time(nullptr));
    const bool party = (now.tm_mon == 11 && now.tm_mday == 31) || (now.tm_mon == 0 && now.tm_mday == 1 && now.tm_hour < 5);
    return party ? weight->get() : 0;
#endif
}

std::unique_ptr<Scene> CountdownSceneWrapper::create()
{
    return std::make_unique<CountdownScene>();
}
}  // namespace Scenes
