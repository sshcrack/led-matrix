#include "TidalAquariumScene.h"

#include <shared/matrix/utils/rgb_blit.h>

#include <algorithm>
#include <cmath>

namespace AmbientScenes {
using namespace Painting;

namespace {
constexpr float TurtlePeriod = 74.0f;
constexpr Rgb FarWater{0.04f, 0.34f, 0.55f};

struct Path {
    float cx, cy, rx, ry, pace, phase;
    [[nodiscard]] Point at(float t) const
    {
        const float a = t * pace + phase;
        return {cx + rx * std::sin(a) + 0.12f * rx * std::sin(a * 2.7f + 1.0f),
                cy + ry * std::sin(a * 1.63f + 0.7f) + 1.2f * std::sin(t * 0.55f + phase)};
    }
    /// Where the fish looks (it turns over a moment) and how steep it swims.
    void heading(float t, float& facing, float& tilt) const
    {
        const Point a = at(t - 0.35f), b = at(t + 0.35f);
        const float dx = b.x - a.x;
        facing = dx / std::sqrt(dx * dx + 0.9f);
        tilt = std::clamp((a.y - b.y) / (std::fabs(dx) + 2.0f), -0.35f, 0.35f);
    }
};
}  // namespace

float TidalAquariumScene::rnd()
{
    seed_ = seed_ * 1664525u + 1013904223u;
    return hash01(seed_);
}

void TidalAquariumScene::register_properties()
{
    music_->label("Follow music").description("The reef plays along while music is heard; off keeps it calm.").group("Music");
    sensitivity_->label("Sensitivity")
        .description("How strongly the reef answers the music.")
        .group("Music")
        .visible_if("music_reactive", true)
        .step(0.1);
    fish_count_->label("School size").description("Small fish in the school.").group("Reef");
    jelly_count_->label("Jellyfish").description("Jellyfish drifting in the open water.").group("Reef");
    add_property(music_);
    add_property(sensitivity_);
    add_property(fish_count_);
    add_property(jelly_count_);
}

void TidalAquariumScene::initialize(int width, int height)
{
    Scene::initialize(width, height);
    cv_.resize(Reef::Size, Reef::Size);
    picture_ = Reef::paint_picture();
    water_ = picture_.water;
    water_live_ = -1.0f;
    for (size_t i = 0; i < sprites_.size(); ++i) sprites_[i] = Reef::paint_fish(static_cast<Reef::Species>(i));
    for (size_t i = 0; i < wave_.size(); ++i) {
        const float s = 0.5f + 0.5f * std::sin(kTau * static_cast<float>(i) / static_cast<float>(wave_.size()));
        wave_[i] = s * s * s;
    }

    // Kelp groves at both sides; the bands are spread so lows and highs mix.
    kelp_.clear();
    struct Root {
        float x, height, width;
    };
    static constexpr Root roots[] = {{3, 82, 2.3f},  {9, 66, 2.0f},   {33, 58, 1.8f},  {38, 40, 1.7f},  {44, 50, 2.0f}, {50, 31, 1.6f},
                                     {93, 34, 1.6f}, {100, 62, 2.0f}, {106, 76, 2.2f}, {118, 60, 2.0f}, {125, 88, 2.3f}};
    for (size_t i = 0; i < std::size(roots); ++i)
        kelp_.push_back({roots[i].x, roots[i].height, roots[i].width, kTau * hash01(static_cast<uint32_t>(i) * 3u + 1u),
                         static_cast<float>((i * 5) % std::size(roots)) / static_cast<float>(std::size(roots)), 0.0f});

    bubbles_.clear();
    for (int i = 0; i < 9; ++i)
        bubbles_.push_back({59.0f + 3.0f * rnd(), 112.0f - 12.5f * static_cast<float>(i), 0.8f + rnd(), rnd() * kTau});
    jellies_.clear();
    static constexpr Rgb Tints[] = {{0.86f, 0.62f, 1.0f}, {0.52f, 0.86f, 1.0f}, {1.0f, 0.62f, 0.80f}};
    for (int i = 0; i < jelly_count_->get(); ++i)
        jellies_.push_back({58.0f + 30.0f * static_cast<float>(i % 3) - 9.0f * static_cast<float>(i / 3),
                            26.0f + 17.0f * static_cast<float>((i * 2) % 3), 0.0f, 5.6f + 2.2f * hash01(static_cast<uint32_t>(i) + 40u),
                            0.0f, 0.8f * static_cast<float>(i), Tints[i % 3]});
}

void TidalAquariumScene::update_audio(float dt)
{
    AudioState::Snapshot audio;
    bool playing = false;
    if (music_->get()) {
        audio = AudioState::snapshot();
        playing =
            audio.fresh() && !audio.event(AudioProtocol::Silent) && AudioKit::feature(audio, AudioProtocol::Feature::Loudness) > 0.02f;
    }
    // In over about a second, out over two, so a pause never snaps the reef.
    live_ = std::clamp(live_ + (playing ? dt / 1.2f : -dt / 2.2f), 0.0f, 1.0f);
    beat_ *= std::exp(-dt / 0.24f);
    rush_ *= std::exp(-dt / 1.1f);
    if (!playing) {
        events_ = {};
        bass_ *= std::exp(-dt / 0.5f);
        for (auto& v : spectrum_.value) v *= std::exp(-dt / 0.6f);
        return;
    }
    events_.update(audio);
    spectrum_.update(audio, dt, 0.08f, 0.38f);
    bass_ += (spectrum_.band(0.0f, 0.25f) - bass_) * (1.0f - std::exp(-dt * 9.0f));
    if (events_.beatHit) {
        beat_ = 1.0f;
        for (auto& j : jellies_) {
            j.pulse = 1.0f;
            j.vy = std::max(j.vy - 7.0f, -9.0f);
        }
    }
    if (events_.dropHit)
        rush_ = 1.0f;
    if (events_.onsetHit)
        stream_ = std::min(stream_ + 0.6f, 3.0f);
}

void TidalAquariumScene::light_water()
{
    // With music the tank lamps go down to actinic blue, where polyps glow.
    if (std::fabs(live_ - water_live_) < 0.015f && !(live_ == 0.0f && water_live_ != 0.0f))
        return;
    water_live_ = live_;
    const float r = 1.0f - 0.38f * live_, g = 1.0f - 0.40f * live_, b = 1.0f - 0.10f * live_;
    for (size_t i = 0; i < water_.px.size(); i += 3) {
        water_.px[i] = picture_.water.px[i] * r;
        water_.px[i + 1] = picture_.water.px[i + 1] * g;
        water_.px[i + 2] = picture_.water.px[i + 2] * b;
    }
}

void TidalAquariumScene::draw_shafts()
{
    // Slanted light from the surface, breathing with the swell and the bass.
    for (int k = 0; k < 5; ++k) {
        const float fk = static_cast<float>(k);
        const float top = 14.0f + 27.0f * fk + 5.0f * std::sin(time_ * 0.13f + fk * 1.9f);
        const float power = (0.15f + 0.07f * std::sin(time_ * 0.43f + fk * 2.3f)) * (1.0f + live_ * (0.7f * bass_ + 0.5f * beat_));
        const float width = 5.0f + 2.5f * hash01(static_cast<uint32_t>(k) + 9u);
        for (int y = 0; y < 106; ++y) {
            const float v = static_cast<float>(y) / 106.0f, centre = top - 0.34f * static_cast<float>(y), half = width * (0.7f + 0.9f * v);
            const float fall = power * (1.0f - v) * (1.0f - 0.35f * v), inv = 1.0f / half;
            const int x0 = std::max(0, static_cast<int>(centre - half)), x1 = std::min(Reef::Size - 1, static_cast<int>(centre + half));
            float* p = cv_.at(x0, y);
            for (int x = x0; x <= x1; ++x, p += 3) {
                const float u = (static_cast<float>(x) + 0.5f - centre) * inv, a = std::max(0.0f, 1.0f - u * u) * fall;
                p[0] += 0.50f * a;
                p[1] += 0.98f * a;
                p[2] += 0.95f * a;
            }
        }
    }
    // The underside of the surface: moving silver ripples.
    for (int y = 0; y < 9; ++y) {
        const float fade = 1.0f - static_cast<float>(y) / 9.0f;
        float* p = cv_.at(0, y);
        for (int x = 0; x < Reef::Size; ++x, p += 3) {
            const float a = static_cast<float>(x) * (0.16f + 0.012f * static_cast<float>(y)) + time_ * 0.9f;
            const float b = static_cast<float>(x) * 0.093f - time_ * 0.6f + static_cast<float>(y) * 0.7f;
            const float w = wave_[static_cast<uint8_t>(static_cast<int>(a * 40.74f))] +
                            wave_[static_cast<uint8_t>(static_cast<int>(b * 40.74f + 4096.0f))];
            const float l = fade * (0.10f + 0.34f * w);
            p[0] += 0.62f * l;
            p[1] += 0.95f * l;
            p[2] += 0.92f * l;
        }
    }
}

void TidalAquariumScene::draw_kelp()
{
    const float dim = 1.0f - 0.30f * live_;
    for (auto& k : kelp_) {
        // The swell bends the whole plant; its band of the music stretches it.
        const float height = k.height * (1.0f - live_ * 0.52f * (1.0f - k.level));
        const float base = Reef::sand_line(k.x) + 3.0f;
        const float glow = live_ * k.level;
        const int rows = static_cast<int>(height);
        for (int s = 0; s < rows; ++s) {
            const float t = static_cast<float>(s) / height, up = static_cast<float>(s);
            const float bend = std::sin(time_ * 0.62f + k.phase - t * 2.3f) * 6.0f * t + 4.0f * std::sin(k.phase * 3.0f) * t * t;
            const float x = k.x + bend, y = base - up;
            // A broad ribbon with ruffled edges, bright along the rib and at the tip.
            const float half = k.width * std::sqrt(std::max(0.0f, (1.0f - t) * (0.35f + 2.0f * t)));
            const float ruffle = 0.55f * std::sin(up * 0.62f + k.phase * 5.0f + time_ * 0.5f);
            const float left = x - half - ruffle, right = x + half - ruffle * 0.6f;
            Rgb c = scale(mix({0.10f, 0.27f, 0.13f}, {0.50f, 0.66f, 0.15f}, t), (0.72f + 0.45f * t) * dim);
            c = mix(c, {0.50f, 1.0f, 0.46f}, 0.60f * glow * smoothstep(0.45f, 1.0f, t));
            // Folds catch the light as they pass.
            const float fold = 0.90f + 0.20f * std::sin(up * 0.31f - time_ * 0.8f + k.phase);
            for (int px = static_cast<int>(std::floor(left)); px <= static_cast<int>(right); ++px) {
                const float in = std::min(static_cast<float>(px) + 1.0f - left, right - static_cast<float>(px));
                const float u = (static_cast<float>(px) + 0.5f - x) / std::max(0.6f, half);
                const float f = std::fabs(u) < 0.28f ? 1.30f : u < 0.0f ? 1.02f : 0.70f;
                cv_.blend(px, static_cast<int>(y), scale(c, f * fold), std::clamp(in, 0.0f, 1.0f));
            }
        }
    }
}

void TidalAquariumScene::draw_jellies(float dt)
{
    for (auto& j : jellies_) {
        // Without a beat to follow each jellyfish keeps its own slow rhythm.
        j.rest -= dt;
        if (j.rest <= 0.0f) {
            j.rest = 2.6f + 1.2f * rnd();
            if (live_ < 0.5f) {
                j.pulse = 1.0f;
                j.vy = -7.5f;
            }
        }
        j.vy += (2.6f - j.vy) * (1.0f - std::exp(-dt / 0.9f));
        // Soft bounds keep them in the open water, never leaving at the top.
        j.vy += (std::max(0.0f, 20.0f - j.y) - std::max(0.0f, j.y - 62.0f)) * dt * 1.6f;
        j.y += j.vy * dt;
        j.x += std::sin(time_ * 0.21f + j.size * 3.0f) * 1.7f * dt;
        j.pulse *= std::exp(-dt / 0.42f);

        const float rx = j.size * (1.10f - 0.24f * j.pulse), ry = j.size * (0.86f + 0.22f * j.pulse);
        const float light = 0.50f + 0.35f * j.pulse + 0.25f * live_ * bass_;
        cv_.glow(j.x, j.y - ry * 0.3f, j.size * 2.6f, j.color, 0.10f + 0.16f * j.pulse * (0.5f + 0.5f * live_));
        for (int t = 0; t < 7; ++t) {  // trailing arms, frilled in the middle
            const float u = (static_cast<float>(t) - 3.0f) / 3.0f, len = j.size * (t % 2 ? 2.7f : 1.9f);
            for (int s = 0; s < static_cast<int>(len); ++s) {
                const float d = static_cast<float>(s) / len;
                const float x = j.x + u * rx * 0.72f * (1.0f - 0.35f * d) +
                                std::sin(time_ * 1.7f - static_cast<float>(s) * 0.42f + u * 2.0f) * 1.6f * d;
                cv_.blend(static_cast<int>(x), static_cast<int>(j.y + static_cast<float>(s)), j.color,
                          (t % 2 ? 0.55f : 0.32f) * (1.0f - d) * (0.7f + light * 0.5f));
            }
        }
        for (int y = static_cast<int>(j.y - ry - 1); y <= static_cast<int>(j.y + 1); ++y)
            for (int x = static_cast<int>(j.x - rx - 1); x <= static_cast<int>(j.x + rx + 1); ++x) {
                const float nx = (static_cast<float>(x) + 0.5f - j.x) / rx, ny = (static_cast<float>(y) + 0.5f - j.y) / ry;
                const float d = nx * nx + ny * ny;
                if (d > 1.0f || ny > 0.10f)
                    continue;
                const float rim = smoothstep(0.45f, 1.0f, d),
                            crown = std::max(0.0f, 1.0f - ((nx + 0.3f) * (nx + 0.3f) + (ny + 0.55f) * (ny + 0.55f)) * 6.0f);
                const float rib = 0.12f * std::fabs(std::sin(nx * 7.0f));
                cv_.blend(x, y, mix(scale(j.color, 0.55f + 0.45f * light), {1, 1, 1}, 0.45f * crown + 0.15f * rim),
                          0.34f + 0.42f * rim + rib + 0.3f * crown);
            }
    }
}

void TidalAquariumScene::draw_school()
{
    // Each fish trails the leader a little, so a turn runs through the school.
    const auto& sprite = sprites_[static_cast<size_t>(Reef::Species::Anthias)];
    const Path lead{68.0f, 50.0f, 40.0f, 13.0f, 0.13f, 0.4f};
    const int count = static_cast<int>(static_cast<float>(fish_count_->get()) * (render_quality_scale() < 0.75f ? 0.7f : 1.0f));
    for (int i = 0; i < count; ++i) {
        const uint32_t id = static_cast<uint32_t>(i);
        const float t = swim_ - 2.4f * hash01(id + 50u);
        const Point c = lead.at(t);
        Reef::Pose pose{};
        lead.heading(t, pose.facing, pose.tilt);
        const float spread = 1.0f + 1.3f * rush_;
        pose.x = c.x + spread * ((hash01(id * 3u + 11u) - 0.5f) * 32.0f + 1.6f * std::sin(time_ * 0.7f + static_cast<float>(i)));
        pose.y = c.y + spread * ((hash01(id * 5u + 23u) - 0.5f) * 21.0f + 1.4f * std::sin(time_ * 0.9f + static_cast<float>(i) * 1.9f));
        pose.length = 8.6f + 3.0f * hash01(id + 90u);
        pose.tail = std::sin(swim_ * 9.0f + static_cast<float>(i) * 1.7f);
        pose.haze = 0.20f - 0.18f * hash01(id + 90u);
        Reef::draw_fish(cv_, sprite, pose, FarWater);
    }
}

void TidalAquariumScene::draw_turtle()
{
    const float age = std::fmod(time_ + 58.0f, TurtlePeriod);
    const float x = -26.0f + age * 6.2f;
    if (x > 154.0f)
        return;
    const float y = 34.0f + 5.0f * std::sin(age * 0.24f), stroke = std::sin(age * 1.25f);
    const auto tone = [&](Rgb c) { return mix(c, FarWater, 0.30f); };
    const Rgb hide = tone({0.42f, 0.56f, 0.38f}), dark = tone({0.20f, 0.32f, 0.28f});
    // The far flipper, the tail end, then the shell and the near flipper.
    cv_.capsule(x + 7, y + 1, 1.8f, x + 3 - 4 * stroke, y - 7 * stroke - 2, 0.8f, dark);
    cv_.capsule(x - 10, y + 2, 1.6f, x - 16, y + 3.5f + 1.5f * stroke, 0.7f, hide);
    cv_.capsule(x + 11, y - 0.5f, 2.3f, x + 17, y - 2.0f, 2.5f, hide);
    cv_.ellipse(x + 18.2f, y - 2.3f, 2.6f, 2.2f, 0.1f, tone({0.56f, 0.68f, 0.44f}));
    cv_.set(static_cast<int>(x + 19), static_cast<int>(y - 3), {0.02f, 0.04f, 0.05f});
    cv_.ellipse(x, y + 2.0f, 12.0f, 4.2f, 0.0f, tone({0.80f, 0.76f, 0.52f}));
    for (int py = static_cast<int>(y - 8); py <= static_cast<int>(y + 3); ++py)
        for (int px = static_cast<int>(x - 14); px <= static_cast<int>(x + 14); ++px) {
            const float u = (static_cast<float>(px) + 0.5f - x) / 13.0f, v = (static_cast<float>(py) + 0.5f - y - 1.8f) / 8.8f;
            if (u * u + v * v > 1.0f || v > 0.08f)
                continue;
            const float seam = std::min(std::fabs(std::sin(u * 7.0f + v * 1.4f)), std::fabs(std::sin(v * 6.0f - 0.6f)) + 0.12f);
            const float shade = 0.62f + 0.55f * -v - 0.12f * u;
            cv_.set(px, py, tone(scale(seam < 0.24f ? Rgb{0.78f, 0.66f, 0.34f} : Rgb{0.42f, 0.30f, 0.14f}, shade)));
        }
    const float reach = y + 3 + 9.5f * stroke;
    cv_.capsule(x + 7.5f, y + 2, 2.3f, x + 1.5f - 3 * std::fabs(stroke), reach, 1.0f, dark);
    cv_.capsule(x + 7.2f, y + 1.6f, 1.8f, x + 1.2f - 3 * std::fabs(stroke), reach - 0.6f, 0.7f, hide);
}

void TidalAquariumScene::draw_reef_fish()
{
    struct Resident {
        Reef::Species species;
        Path path;
        float length;
    };
    static const std::array<Resident, 4> residents{{
        {Reef::Species::YellowTang, {66.0f, 66.0f, 34.0f, 9.0f, 0.115f, 3.6f}, 22.0f},
        {Reef::Species::Idol, {70.0f, 84.0f, 27.0f, 6.0f, 0.096f, 0.4f}, 25.0f},
        {Reef::Species::BlueTang, {64.0f, 94.0f, 30.0f, 6.0f, 0.104f, 4.4f}, 27.0f},
        {Reef::Species::YellowTang, {70.0f, 58.0f, 36.0f, 8.0f, 0.115f, 3.1f}, 18.0f},
    }};
    for (size_t i = 0; i < residents.size(); ++i) {
        const auto& r = residents[i];
        const Point p = r.path.at(swim_);
        Reef::Pose pose{p.x, p.y, r.length};
        r.path.heading(swim_, pose.facing, pose.tilt);
        pose.tail = std::sin(swim_ * 4.6f + static_cast<float>(i) * 2.0f);
        pose.haze = i == 3 ? 0.14f : 0.0f;
        Reef::draw_fish(cv_, sprites_[static_cast<size_t>(r.species)], pose, FarWater);
    }
}

void TidalAquariumScene::draw_anemone()
{
    // Long soft arms in the swell on the rock in the middle; the tips light up.
    constexpr float cx = 86.0f, base = 114.0f;
    cv_.ellipse(cx, base + 2.0f, 9.0f, 4.2f, 0, {0.34f, 0.16f, 0.30f});
    const float glow = 0.35f + 0.65f * live_ * (0.4f * beat_ + 0.6f * bass_);
    for (int i = 0; i < 22; ++i) {
        const uint32_t id = static_cast<uint32_t>(i);
        const float u = (static_cast<float>(i * 9 % 22) + 0.5f) / 22.0f * 2.0f - 1.0f;
        const float len = 8.5f + 3.5f * hash01(id + 5u) - 2.5f * u * u;
        const float sway = std::sin(time_ * 0.95f + u * 1.8f + hash01(id) * 1.4f) * 2.6f;
        const float x0 = cx + u * 8.0f, y0 = base + 1.0f - 1.5f * (1.0f - u * u) + 1.5f * hash01(id + 70u);
        const float x1 = x0 + u * 4.5f + sway, y1 = y0 - len;
        const Rgb c = mix({0.44f, 0.62f, 0.34f}, {0.60f, 0.78f, 0.46f}, hash01(id + 30u));
        cv_.capsule(x0, y0, 0.95f, (x0 + x1) * 0.5f + u, (y0 + y1) * 0.5f, 0.85f, scale(c, 0.72f));
        cv_.capsule((x0 + x1) * 0.5f + u, (y0 + y1) * 0.5f, 0.85f, x1, y1, 0.75f, c);
        cv_.ellipse(x1, y1, 1.15f, 1.15f, 0, mix({0.92f, 0.44f, 0.86f}, {1.0f, 0.82f, 1.0f}, glow));
    }
}

void TidalAquariumScene::draw_clownfish()
{
    // A pair that never strays far from its anemone.
    const auto& sprite = sprites_[static_cast<size_t>(Reef::Species::Clown)];
    static constexpr Path paths[] = {{80.0f, 99.0f, 14.0f, 4.0f, 0.36f, 0.6f}, {89.0f, 105.0f, 9.0f, 3.0f, 0.47f, 2.9f}};
    for (int i = 0; i < 2; ++i) {
        const Point p = paths[i].at(swim_);
        Reef::Pose pose{p.x, p.y, i == 0 ? 19.0f : 15.0f};
        paths[i].heading(swim_, pose.facing, pose.tilt);
        pose.tail = std::sin(swim_ * 7.0f + static_cast<float>(i) * 2.0f);
        Reef::draw_fish(cv_, sprite, pose, FarWater);
    }
}

void TidalAquariumScene::draw_light()
{
    // Rippled light on sand and coral, from two waves crossing.
    const int t1 = static_cast<int>(time_ * 38.0f), t2 = static_cast<int>(time_ * 27.0f);
    const float power = (1.0f + live_ * 0.8f * bass_) * (1.0f - 0.35f * live_);
    const float bent = 40.74f;
    std::array<int, Reef::Size> bow{};
    for (int i = 0; i < Reef::Size; ++i)
        bow[static_cast<size_t>(i)] = static_cast<int>(bent * 1.6f * std::sin(static_cast<float>(i) * 0.13f + time_ * 0.35f));
    for (const auto& c : picture_.caustics) {
        const int a = c.x * 13 + c.y * 21 + bow[static_cast<size_t>(c.y)] + t1, b = c.x * 9 - c.y * 17 + bow[static_cast<size_t>(c.x)] - t2;
        const float l = (wave_[static_cast<size_t>(a & 255)] * 0.7f + wave_[static_cast<size_t>(b & 255)] * 0.7f);
        const float s = l * l * power;
        float* p = &cv_.px[static_cast<size_t>(c.index)];
        p[0] += c.color.r * s;
        p[1] += c.color.g * s;
        p[2] += c.color.b * s;
    }
    // Polyps: a faint shimmer by day, a glowing spectrum with music.
    std::array<float, 32> level{};
    for (size_t i = 0; i < level.size(); ++i) {
        const float at = static_cast<float>(i) / static_cast<float>(level.size());
        const float idle = 0.10f + 0.08f * std::sin(time_ * 0.8f + at * 23.0f);
        level[i] = idle * (1.0f - live_) + live_ * (0.14f + 1.05f * spectrum_.band(at * 0.9f, at * 0.9f + 0.12f));
    }
    const float strength = 0.4f + 0.6f * std::min(1.5f, sensitivity_->get());
    for (const auto& c : picture_.polyps) {
        const float s = level[static_cast<size_t>(c.band * 31.0f)] * strength;
        float* p = &cv_.px[static_cast<size_t>(c.index)];
        p[0] += c.color.r * s;
        p[1] += c.color.g * s;
        p[2] += c.color.b * s;
    }
}

void TidalAquariumScene::draw_bubbles(float dt)
{
    // Puffs from a vent in the sand, more of them when notes strike.
    bubble_in_ -= dt;
    if (bubble_in_ <= 0.0f) {
        stream_ = std::max(stream_, 4.0f + 4.0f * rnd());
        bubble_in_ = 5.0f + 5.0f * rnd();
    }
    if (stream_ > 0.0f && rnd() < dt * 4.5f && bubbles_.size() < 26) {
        stream_ -= 1.0f;
        bubbles_.push_back({59.0f + 3.0f * rnd(), 113.0f, 0.7f + 1.2f * rnd(), rnd() * kTau});
    }
    for (auto& b : bubbles_) {
        b.y -= (9.0f + 5.0f * b.r) * dt;
        b.r += 0.05f * dt;
        const float x = b.x + 1.5f * std::sin(b.phase + b.y * 0.16f);
        if (b.r < 1.15f) {
            cv_.add(static_cast<int>(x), static_cast<int>(b.y), {0.55f, 0.85f, 0.90f}, 0.75f);
            continue;
        }
        for (int py = static_cast<int>(b.y - b.r - 1); py <= static_cast<int>(b.y + b.r + 1); ++py)
            for (int px = static_cast<int>(x - b.r - 1); px <= static_cast<int>(x + b.r + 1); ++px) {
                const float dx = static_cast<float>(px) + 0.5f - x, dy = static_cast<float>(py) + 0.5f - b.y;
                const float ring = 1.0f - std::fabs(std::sqrt(dx * dx + dy * dy) - b.r) * 1.25f;
                if (ring > 0.0f)
                    cv_.add(px, py, {0.42f, 0.76f, 0.82f}, ring * 0.8f);
            }
        cv_.add(static_cast<int>(x - b.r * 0.4f), static_cast<int>(b.y - b.r * 0.4f), {1, 1, 1}, 0.8f);
    }
    std::erase_if(bubbles_, [](const Bubble& b) { return b.y < 1.0f; });
}

bool TidalAquariumScene::render(rgb_matrix::FrameCanvas* canvas)
{
    if (cv_.w == 0)
        return false;
    const float dt = std::clamp(static_cast<float>(frame_context().delta_seconds), 0.0f, 0.1f);
    time_ += dt;
    update_audio(dt);
    swim_ += dt * (1.0f + live_ * (0.35f * spectrum_.level + 0.25f * beat_) + 3.2f * rush_);
    for (auto& k : kelp_) {
        const float target = std::min(1.0f, sensitivity_->get() * spectrum_.band(k.band, k.band + 0.10f));
        k.level += (target - k.level) * (1.0f - std::exp(-dt / (target > k.level ? 0.10f : 0.45f)));
    }

    light_water();
    cv_.px = water_.px;
    draw_shafts();
    draw_turtle();
    draw_school();
    draw_jellies(dt);
    draw_kelp();
    picture_.banks.draw(cv_);
    draw_anemone();
    draw_reef_fish();
    draw_clownfish();
    picture_.front.draw(cv_);
    draw_light();
    draw_bubbles(dt);

    RgbBlit::present(canvas, matrix_width, matrix_height, rgb_, [this](int x, int y, uint8_t* out) {
        const float* p = cv_.at(x * cv_.w / matrix_width, y * cv_.h / matrix_height);
        out[0] = RgbBlit::from_unit(p[0]);
        out[1] = RgbBlit::from_unit(p[1]);
        out[2] = RgbBlit::from_unit(p[2]);
    });
    return true;
}

Scenes::SceneCapabilities TidalAquariumScene::get_capabilities() const
{
    auto caps = Scene::get_capabilities();
    caps.supports_audio = true;
    return caps;
}

Scenes::SceneDescriptor TidalAquariumScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "aquarium";
    d.tags = {"ambient",  "scenic",         "organic",     "calm",           "soft",        "depth",        "underwater",
              "aquarium", "music-showcase", "style:chill", "style:acoustic", "style:party", "drop-reactive"};
    d.intensity = 0.36f;
    d.motion = 0.38f;
    d.music_affinity = 0.85f;
    d.performance_cost = 0.38f;
    return d;
}

std::unique_ptr<Scenes::Scene> TidalAquariumSceneWrapper::create()
{
    return std::make_unique<TidalAquariumScene>();
}

}  // namespace AmbientScenes
