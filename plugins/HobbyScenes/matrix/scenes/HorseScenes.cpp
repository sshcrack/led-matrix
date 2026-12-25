#include "HorseScenes.h"

#include "Backdrop.h"
#include "Draw.h"

using namespace Hobbies;

// Both scenes are painted in the 128x128 art space of Painter.h.

// ---------------------------------------------------------------- sunset gallop
namespace {
constexpr float kSea = 66;   // the horizon
constexpr float kSand = 93;  // where the waves run out
constexpr float kSunX = 86, kSunY = 55;
struct Runner {
    float x, ground, size, offset;
    HorseCoat coat;
};
// Far to near. They hold their places while the beach runs past.
Runner runners(int i)
{
    HorseCoat bay, grey;
    bay.body = {0.27f, 0.12f, 0.10f};
    bay.mane = bay.legs = {0.07f, 0.03f, 0.05f};
    bay.hoof = {0.05f, 0.03f, 0.04f};
    grey.body = {0.50f, 0.32f, 0.33f};
    grey.mane = {0.72f, 0.48f, 0.42f};
    grey.legs = {0.30f, 0.18f, 0.20f};
    for (auto* c : {&bay, &grey}) {
        c->light = {1.0f, 0.66f, 0.36f};
        c->shine = 0.75f;
        c->contrast = 0.85f;
    }
    return i == 0 ? Runner{84, 103, 1.02f, 0.37f, grey} : Runner{49, 115, 1.48f, 0.0f, bay};
}
}  // namespace

SunsetGallopScene::SunsetGallopScene()
{
    // Always a sunset; the weather and the season follow reality.
    Environment::Adapt adapt;
    adapt.time = false;
    adapt.season_variants = {Environment::Season::Winter};  // a beach shows no spring or autumn
    use_environment({Environment::TimeOfDay::Dusk, Environment::Weather::Clear, Environment::Season::Summer}, adapt);
    use_music_layer();
}

void SunsetGallopScene::initialize(int width, int height)
{
    HobbySceneBase::initialize(width, height);
    use_art_canvas();
    backdrop_.clear();
    spray_.clear();
}

void SunsetGallopScene::build_backdrop()
{
    const auto& L = env();
    Canvas bg;
    bg.resize(128, 128);
    const float grey = std::clamp(L.overcast * 0.85f + L.fog * 0.4f, 0.0f, 1.0f);
    auto sky = [&](Rgb c, float amount = 1.0f) {
        return mix(c, scale({0.66f, 0.54f, 0.62f}, 0.22f + 0.55f * (c.r + c.g + c.b) / 3.0f), grey * amount);
    };
    const float sun = std::clamp(1.0f - 1.2f * L.overcast + 0.4f * L.fog, 0.0f, 1.0f) * (1.0f - L.rain);
    // Night comes in from above; banks of cloud glow from below.
    for (int y = 0; y < static_cast<int>(kSea); ++y)
        for (int x = 0; x < 128; ++x) {
            const float v = y / kSea;
            Rgb c = v < 0.45f  ? mix({0.13f, 0.11f, 0.34f}, {0.52f, 0.22f, 0.42f}, v / 0.45f)
                    : v < 0.8f ? mix({0.52f, 0.22f, 0.42f}, {0.96f, 0.44f, 0.28f}, (v - 0.45f) / 0.35f)
                               : mix({0.96f, 0.44f, 0.28f}, {1.0f, 0.70f, 0.36f}, (v - 0.8f) / 0.2f);
            c = sky(c, 1.0f - 0.55f * v);
            const float bank = soft_noise(x * 0.030f + y * 0.02f, y * 0.17f, 5) * 0.65f + soft_noise(x * 0.09f, y * 0.40f, 6) * 0.35f;
            const float under =
                soft_noise(x * 0.030f + (y + 2) * 0.02f, (y + 2) * 0.17f, 5) * 0.65f + soft_noise(x * 0.09f, (y + 2) * 0.40f, 6) * 0.35f;
            const float cloud = smoothstep(0.52f - 0.25f * L.overcast, 0.68f, bank) * (0.35f + 0.65f * v);
            const Rgb dark = sky({0.34f, 0.17f, 0.36f}), bright = sky({1.0f, 0.56f, 0.38f}, 0.7f);
            c = mix(c, mix(dark, bright, std::clamp((bank - under) * 7.0f + 0.25f, 0.0f, 1.0f)), cloud * 0.80f);
            const float d = std::hypot(x + 0.5f - kSunX, (y + 0.5f - kSunY) * 1.25f);
            c = mix(c, {1.0f, 0.74f, 0.40f}, (0.12f + 0.60f * sun) * std::pow(std::max(0.0f, 1.0f - d / 46), 2.0f));
            bg.set(x, y, c);
        }
    bg.glow(kSunX, kSunY, 30, {1.0f, 0.60f, 0.26f}, 0.35f * sun);
    bg.ellipse(kSunX, kSunY, 10.5f, 10.5f, 0, {1.0f, 0.90f, 0.62f}, sun * (1.0f - 0.5f * L.fog));
    sky_.assign(128 * 128, 0);
    std::fill_n(sky_.begin(), static_cast<size_t>(kSea) * 128, uint8_t{1});
    // The sea takes the colours of the sky, the wet sand after it.
    water_.assign(128 * 128, 0);
    const Rgb snow{0.74f, 0.62f, 0.72f};
    for (int y = static_cast<int>(kSea); y < 128; ++y)
        for (int x = 0; x < 128; ++x) {
            const float v = (y - kSea) / (kSand - kSea);
            const float light = std::exp(-std::pow((x - kSunX) / (16 + 26 * v), 2.0f));
            if (y < kSand) {
                Rgb c = mix(sky({0.82f, 0.42f, 0.36f}, 0.7f), sky({0.24f, 0.17f, 0.36f}), std::pow(v, 0.6f));
                c = mix(c, {1.0f, 0.62f, 0.36f}, 0.55f * light * (1 - 0.6f * v) * sun);
                bg.set(x, y, scale(c, 0.90f + 0.20f * soft_noise(x * 0.10f, y * 0.9f, 8)));
            }
            else {
                const float w = (y - kSand) / (128 - kSand);
                Rgb c = mix(sky({0.62f, 0.34f, 0.36f}, 0.8f), sky({0.30f, 0.17f, 0.24f}), w);
                c = mix(c, {1.0f, 0.60f, 0.36f}, 0.40f * light * (1 - w) * sun);
                c = mix(c, scale(snow, 1.05f - 0.45f * w),
                        L.snow_cover * smoothstep(0.35f, 0.6f, w + 0.4f * soft_noise(x * 0.08f, y * 0.2f, 3)));
                bg.set(x, y, c);
            }
            water_[static_cast<size_t>(y * 128 + x)] = 1;
        }
    backdrop_ = std::move(bg.px);
}

bool SunsetGallopScene::render(rgb_matrix::FrameCanvas* canvas)
{
    float dt;
    begin_frame(dt);
    const float rdt = dt / std::max(0.05f, speed_->get());
    const auto& L = env();
    if (environment_changed(backdropKey_) || backdrop_.empty())
        build_backdrop();
    const float before = gait_phase_;
    gait_phase_ = std::fmod(gait_phase_ + dt * gallopFrequency, 1.0f);
    const float pace = gallopStride * gallopFrequency * runners(1).size;
    scroll_ += dt * pace;
    cv_.px = backdrop_;
    const auto s = surface();
    const float grey = std::clamp(L.overcast * 0.85f + L.fog * 0.4f, 0.0f, 1.0f);
    auto dim = [&](Rgb c) { return mix(c, scale({0.62f, 0.52f, 0.60f}, 0.15f + 0.6f * (c.r + c.g + c.b) / 3.0f), grey); };
    paint_music_layer(&sky_, music_bars(kSea, 40.0f));

    // A cliff coast slides by on the horizon, a lower headland before it.
    for (int layer = 0; layer < 2; ++layer) {
        const float shift = scroll_ * (layer ? 0.045f : 0.018f);
        const Rgb rock = dim(layer ? Rgb{0.34f, 0.17f, 0.31f} : Rgb{0.60f, 0.29f, 0.36f});
        for (int x = 0; x < 128; ++x) {
            const float wx = x + shift;
            const float height = (layer ? 13.0f : 11.0f) *
                                     std::max(0.0f, hill(wx * (layer ? 0.8f : 0.6f), layer ? 0.4f : 3.1f) - (layer ? 0.52f : 0.30f)) *
                                     1.7f +
                                 1.4f * soft_noise(wx * 0.35f, 2, 4) - 1.0f;
            const int top = static_cast<int>(std::lround(kSea - height));
            for (int y = top; y < static_cast<int>(kSea); ++y) {
                const float f = 0.86f + 0.30f * soft_noise(wx * 0.45f, y * 0.14f, 9);
                cv_.set(x, y, mix(scale(rock, f), dim({1.0f, 0.60f, 0.38f}), y == top ? 0.40f : 0.0f));
            }
        }
    }
    // The sun's road on the water and rows of low waves.
    const MaskedLight water(cv_, water_);
    const float sun = std::clamp(1.0f - 1.2f * L.overcast + 0.4f * L.fog, 0.0f, 1.0f) * (1.0f - L.rain);
    water.light_path(t_, kSunX, kSea, static_cast<int>(kSea) + 1, 5, 13, {1.0f, 0.76f, 0.44f}, 0.9f * sun);
    for (int i = 0; i < 34; ++i) {
        const float v = hash01(i * 3u + 1u), y = kSea + 2 + (kSand - kSea - 3) * v, length = 3 + 9 * v * hash01(i * 7u);
        const float x = fract(hash01(i * 5u) - scroll_ * (0.0006f + 0.0022f * v)) * 148 - 14;
        water.streak(x, y, length, dim({1.0f, 0.66f, 0.50f}), 0.10f + 0.12f * std::sin(t_ * 1.2f + i * 1.7f));
    }
    // Surf running up the sand and drawing back.
    for (int wave = 0; wave < 3; ++wave) {
        const float cycle = fract(t_ * 0.11f + wave / 3.0f), run = std::sin(cycle * kPi);
        const float shore = kSand - 7 + 12 * run, fade = std::sin(cycle * kPi) * (cycle > 0.5f ? 1.6f - 1.2f * cycle : 1.0f);
        for (int x = 0; x < 128; ++x) {
            const float wx = x + scroll_ * 0.42f;
            const float edge = shore + 2.2f * std::sin(wx * 0.055f + wave * 2) + 1.3f * std::sin(wx * 0.13f + t_ * 0.3f) +
                               1.4f * (soft_noise(wx * 0.28f, static_cast<float>(wave), 6) - 0.5f);
            const int y = static_cast<int>(edge);
            cv_.blend(x, y, dim({1.0f, 0.86f, 0.78f}), 0.85f * fade);
            cv_.blend(x, y - 1, dim({1.0f, 0.78f, 0.70f}), 0.55f * fade);
            cv_.blend(x, y + 1, dim({0.26f, 0.14f, 0.24f}), 0.30f * fade);
            for (int j = 2; j < 8; ++j)
                if (soft_noise(wx * 0.33f, (y - j) * 0.55f, 7u + wave) > 0.60f)
                    cv_.blend(x, y - j, dim({1.0f, 0.78f, 0.70f}), 0.40f * fade * (1 - j / 8.0f));
        }
    }
    // Pebbles, shells and tracks race past close to the viewer.
    for (int i = 0; i < 46; ++i) {
        const float v = 0.18f + 0.82f * hash01(i * 11u), y = kSand + 6 + (128 - kSand - 6) * v, depth = (y - 40) / 75.0f;
        const float x = fract(hash01(i * 13u) - scroll_ * depth / 170.0f) * 170 - 20;
        cv_.capsule(x, y, 0.4f + 0.3f * v, x + 1.2f * v, y, 0.4f + 0.3f * v, dim({0.17f, 0.09f, 0.15f}), 0.50f);
        cv_.blend(static_cast<int>(x + 1), static_cast<int>(y) - 1, dim({1.0f, 0.66f, 0.46f}), 0.45f);
    }

    // Horses, each with its reflection in the wet sand.
    for (int i = 0; i < 2; ++i) {
        Runner r = runners(i);
        r.coat.body = dim(r.coat.body);
        r.coat.shine *= 0.35f + 0.65f * sun;
        const float phase = gait_phase_ + r.offset, x = r.x + (i ? 2.5f : 5.0f) * std::sin(t_ * (i ? 0.19f : 0.13f) + i);
        before_ = cv_.px;
        horse(cv_, x, r.ground, r.size, 1, phase, Gait::Gallop, r.coat);
        const int line = static_cast<int>(r.ground);
        const auto drawn = cv_.px;
        for (int y = line + 1; y < 128; ++y) {
            const int from = 2 * line - y;
            const float a = 0.46f * (1.0f - (y - line) / (30.0f * r.size)) * (1.0f - 0.75f * L.snow_cover);
            if (from < 0 || a <= 0.0f)
                break;
            const int sway = static_cast<int>(std::lround(1.1f * std::sin(y * 0.9f + t_ * 2.0f)));
            for (int px = 1; px < 127; ++px) {
                const size_t at = static_cast<size_t>((from * 128 + std::clamp(px + sway, 0, 127)) * 3);
                if (std::fabs(drawn[at] - before_[at]) + std::fabs(drawn[at + 1] - before_[at + 1]) +
                        std::fabs(drawn[at + 2] - before_[at + 2]) >
                    0.05f)
                    cv_.blend(px, y, scale({drawn[at], drawn[at + 1], drawn[at + 2]}, 0.62f), a);
            }
        }
        horse(cv_, x, r.ground, r.size, 1, phase, Gait::Gallop, r.coat);
        // Water flies up where a hoof really lands.
        for (int hoof = 0; hoof < 4; ++hoof) {
            const float elapsed = fract(phase - gallopOffsets[hoof]), step = fract(gait_phase_ - before);
            if (elapsed >= step || spray_.size() > 160)
                continue;
            const bool front = hoof % 2 == 1;
            const float hx = x + (front ? 13.3f : -1.0f) * r.size;
            for (int n = 0; n < 9; ++n)
                spray_.push_back(
                    {hx + 2 * rnd(), r.ground - 0.5f, (-26 + 30 * rnd()) * r.size, -(7 + 21 * rnd()) * r.size, 1.0f, r.ground, r.size});
        }
    }
    for (auto& d : spray_) {
        d.x += d.vx * dt;
        d.y += d.vy * dt;
        d.vy += 62.0f * dt;
        d.life -= dt * 1.5f;
        const Rgb drop = mix(dim({1.0f, 0.78f, 0.60f}), {0.92f, 0.88f, 0.96f}, L.snow_cover);
        cv_.blend(static_cast<int>(d.x), static_cast<int>(d.y), drop, std::clamp(d.life * 1.2f, 0.0f, 0.9f));
        if (d.size > 1.2f)
            cv_.blend(static_cast<int>(d.x - 1), static_cast<int>(d.y), drop, std::clamp(d.life * 0.6f, 0.0f, 0.5f));
    }
    std::erase_if(spray_, [](const Spray& d) { return d.life <= 0.0f || d.y > d.ground + 1.5f; });
    Environment::paint_fog(s, L, t_, 44, 112);
    paint_weather(rdt, kSea, [](float) { return 114.0f; });
    present(canvas);
    wait_until_next_frame();
    return true;
}

Scenes::SceneDescriptor SunsetGallopScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "horses";
    d.tags = {"horse", "scenery", "sunset", "beach", "sea", "fits:dawn", "fits:dusk", "landscape", "calm"};
    d.intensity = 0.4f;
    d.motion = 0.7f;
    d.music_affinity = 0.2f;
    d.performance_cost = 0.3f;
    environment_->add_variants(d);
    music_layer_->describe(d);
    return d;
}

// ---------------------------------------------------------------- misty herd
namespace {
constexpr float kPastureHorizon = 72;
constexpr int kShoreFar = 76, kShoreNear = 89;
constexpr int kRails[] = {115, 120};  // fence rails at the left end
float pasture_top(float x)
{
    return kShoreNear - 1.5f + 2.6f * std::sin(x * 0.045f + 0.8f) + 1.2f * std::sin(x * 0.13f);
}
}  // namespace

MistyHerdScene::MistyHerdScene()
{
    // Designed as a soft, low morning sun through mist.
    use_environment({Environment::TimeOfDay::Dawn, Environment::Weather::Clear, Environment::Season::Summer, 7.0f, 0.28f});
    use_music_layer();
}

void MistyHerdScene::initialize(int width, int height)
{
    HobbySceneBase::initialize(width, height);
    use_art_canvas();
    backdrop_.clear();
    drift_.reset();
    // Far to near: two at the water, a mare with her foal, a grey at the fence.
    herd_ = {{34, 94, 0.52f, 1, 0}, {78, 95, 0.55f, -1, 1}, {88, 109, 0.98f, -1, 2}, {62, 111, 0.60f, 1, 3}, {31, 117, 1.18f, 1, 4}};
    for (size_t i = 0; i < herd_.size(); ++i) {
        auto& m = herd_[i];
        m.home = m.x;
        m.phase = hash01(static_cast<uint32_t>(i) * 7u + 3u);
        m.graze = i == 4 || i == 1 ? 0.0f : 1.0f;
        m.state = i == 1 ? Mood::Walk : i == 4 ? Mood::Watch : Mood::Graze;
        m.timer = 4.0f + 3.0f * static_cast<float>(i);
    }
}

void MistyHerdScene::build_backdrop()
{
    const auto& L = env();
    Canvas bg;
    bg.resize(128, 128);
    const Environment::Surface s{bg.px.data(), 128, 128, 1.0f};
    Environment::paint_sky(s, L, kPastureHorizon);
    Environment::paint_sun(s, L, Environment::sun_point(L, 128, kPastureHorizon), 7.5f);
    Environment::paint_moon(s, L, Environment::moon_point(L, 128, kPastureHorizon), 5.0f);
    const std::vector<float> skyStage = bg.px;
    Painter p(bg, L);
    p.fill = scale({0.12f, 0.14f, 0.20f}, L.night);
    const float mist = 0.75f + 0.5f * L.fog;

    // Three ranges of hills, each paler than the one in front of it.
    for (int layer = 0; layer < 3; ++layer) {
        p.depth = 1.0f - 0.22f * layer;
        const float base = 62.0f + 6 * layer, amp = 26.0f - 7 * layer;
        for (int x = 0; x < 128; ++x) {
            const float top = base - amp * hill(x + 40.0f * layer, 2.0f + layer) - 1.5f * soft_noise(x * 0.3f, 1, 4u + layer);
            for (int y = static_cast<int>(top); y < 80; ++y) {
                const Rgb c = mix({0.46f, 0.50f, 0.62f}, p.leaves({0.32f, 0.45f, 0.30f}, 0.6f), layer * 0.5f);
                p.dot(x, y,
                      scale(p.snowy(c, 0.8f),
                            (y == static_cast<int>(top) ? 1.14f : 0.92f + 0.16f * soft_noise(x * 0.12f, y * 0.35f, 6u + layer))));
            }
        }
        p.mist(base - 12, base + 10, 0.42f * mist, 3u + layer);
    }
    // A wood on the far shore, up to its knees in mist.
    p.depth = 0.55f;
    for (int i = 0; i < 22; ++i) {
        const uint32_t id = 40u + i;
        const float x = i * 6.2f + 4 * hash01(id), size = 9 + 8 * hash01(id + 5) + 5 * std::fabs(x - 60) / 64;
        if (hash01(id + 9) < 0.4f)
            p.conifer(x, kShoreFar, size + 2, id);
        else
            p.foliage(x, kShoreFar - size * 0.45f, 5.0f, size * 0.42f, p.leaves({0.23f, 0.38f, 0.17f}), id, 1.0f - 0.75f * L.winter);
    }
    p.mist(62, 80, 0.55f * mist, 11);
    // The lake, holding sky and shore upside down.
    p.depth = 0.35f;
    for (int y = kShoreFar; y < 96; ++y) {
        const Rgb c = mix(from_env(L.sky(0.9f - 0.03f * (y - kShoreFar))), p.lit({0.28f, 0.40f, 0.48f}), 0.35f);
        for (int x = 0; x < 128; ++x) bg.set(x, y, c);
    }
    const std::vector<float> above = bg.px;
    p.mirror(kShoreFar, 96, above, [](int, int y) { return 0.58f - 0.014f * (y - kShoreFar); });
    p.mist(72, 90, 0.40f * mist, 13);
    const std::vector<float> lakeStage = bg.px;

    // The pasture, dewy and full of small flowers, with a path trodden by hooves.
    p.depth = 0.0f;
    p.meadow(pasture_top, {0.42f, 0.54f, 0.26f}, {0.17f, 0.32f, 0.11f}, 9, 0.30f);
    const float bare = 1.0f - L.snow_cover;
    for (int i = 0; i < 26; ++i) {  // reeds along the water
        const float x = hash01(i * 3u + 2u) * 128, y = pasture_top(x) + 1.5f, h = 3.5f + 4 * hash01(i * 7u);
        bg.capsule(x, y, 0.35f, x + 0.8f, y - h, 0.25f, p.lit(p.snowy(p.grass({0.32f, 0.44f, 0.18f}), 0.3f)));
        if (i % 2)
            bg.capsule(x + 0.7f, y - h + 0.4f, 0.55f, x + 0.8f, y - h - 0.8f, 0.5f, p.lit({0.42f, 0.27f, 0.15f}));
    }
    for (int i = 0; i < static_cast<int>(120 * (L.spring + 0.8f * L.summer + 0.25f * L.autumn) * bare); ++i) {
        static constexpr Rgb blooms[] = {{0.98f, 0.96f, 0.90f}, {0.98f, 0.82f, 0.28f}, {0.72f, 0.54f, 0.95f}};
        const float y = 94 + 34 * std::sqrt(hash01(i * 3u + 61u)), x = (hash01(i / 6 * 17u) + 0.13f * (hash01(i * 5u) - 0.5f)) * 128;
        p.dot(static_cast<int>(x), static_cast<int>(y), blooms[i / 6 % 3], 0.9f);
    }
    // Low light rakes across the grass.
    p.shine(p.side < 0 ? 10.0f : 118.0f, 100, 96, 18, from_env(L.sun_color), 0.30f * L.twilight * (1 - L.overcast));
    // An old oak on the right, birches on the left.
    p.depth = 0.05f;
    Painter::TreeStyle oak;
    oak.crown = {0.26f, 0.43f, 0.16f};
    oak.width = 0.40f;
    p.tree(112, 101, 58, 33, oak);
    Painter::TreeStyle birch;
    birch.crown = {0.40f, 0.54f, 0.20f};
    birch.bark = {0.80f, 0.78f, 0.74f};
    birch.width = 0.24f;
    p.tree(6, 98, 40, 21, birch);
    p.tree(15, 96, 32, 24, birch);
    p.depth = 0.0f;
    // A weathered fence runs out of the picture in front.
    const Rgb wood{0.52f, 0.42f, 0.33f};
    for (int x = 62; x < 128; ++x)
        for (int rail = 0; rail < 2; ++rail) {
            const int y = 115 + rail * 5 + (x - 62) / 12 + (x / 17 % 2);
            const float f = 0.85f + 0.3f * grain(x / 3, rail);
            p.dot(x, y, p.snowy(scale(wood, 1.25f * f), 0.9f));
            p.dot(x, y + 1, scale(wood, 0.70f * f));
        }
    for (int x = 62; x < 128; x += 16) {
        const int y = 111 + (x - 62) / 12;
        p.box(x, y, x + 2, y + 15, wood);
        p.box(p.side < 0 ? x : x + 2, y, p.side < 0 ? x : x + 2, y + 15, scale(wood, 1.4f));
        p.box(p.side < 0 ? x + 2 : x, y, p.side < 0 ? x + 2 : x, y + 15, scale(wood, 0.6f));
        p.snow_ledge(x, x + 2, y - 1);
        for (int i = -2; i <= 4; ++i)
            bg.capsule(x + i, y + 17, 0.4f, x + i * 1.3f, y + 11.0f + std::abs(i - 1), 0.25f, p.lit(p.grass({0.26f, 0.44f, 0.15f})), bare);
    }
    sky_ = open_sky(bg, skyStage);
    water_.assign(128 * 128, 0);
    for (size_t i = kShoreFar * 128; i < water_.size(); ++i) water_[i] = unchanged(bg, lakeStage, i);
    backdrop_ = std::move(bg.px);
}

bool MistyHerdScene::render(rgb_matrix::FrameCanvas* canvas)
{
    float dt;
    begin_frame(dt);
    const float rdt = dt / std::max(0.05f, speed_->get());
    const auto& L = env();
    if (environment_changed(backdropKey_) || backdrop_.empty())
        build_backdrop();
    cv_.px = backdrop_;
    const auto s = surface();
    paint_music_layer(&sky_, music_bars(kPastureHorizon - 12, 36.0f));
    Environment::paint_stars(s, L, 34, t_, 7, 60);
    paint_clouds_behind(cv_, backdrop_, sky_, L, t_, kPastureHorizon, 3, 32, 11);

    // Light trembles on the lake.
    const MaskedLight water(cv_, water_);
    const bool moon = L.night > 0.5f;
    const float lx = moon ? Environment::moon_point(L, 128, kPastureHorizon).x : Environment::sun_point(L, 128, kPastureHorizon).x;
    water.light_path(t_, lx, kShoreFar, kShoreFar + 1, 4, 9, moon ? Rgb{0.74f, 0.82f, 1.0f} : from_env(L.sun_color),
                     (moon ? 0.7f * L.moon_light : 0.8f * std::min(1.0f, L.daylight * 2)) * (1.0f - 0.9f * L.overcast));
    for (int i = 0; i < 12; ++i)
        water.streak(10 + 108 * hash01(i * 3u) + 2 * std::sin(t_ * 0.3f + i), kShoreFar + 2 + 11 * hash01(i * 5u), 3 + 6 * hash01(i * 7u),
                     from_env(L.sky(0.6f)), 0.10f + 0.08f * std::sin(t_ * 0.9f + i * 2.0f));

    // Bands of mist drift over the water and between the horses.
    const Rgb haze = mix(lit({0.98f, 0.94f, 0.90f}, 0.5f), from_env(L.haze), 0.45f);
    auto band = [&](float y, float half, float amount, float pace, uint32_t seed) {
        for (int py = static_cast<int>(y - half); py < static_cast<int>(y + half); ++py) {
            const float fall = 1.0f - std::fabs(py + 0.5f - y) / half;
            for (int x = 0; x < 128; ++x) {
                const float n = soft_noise(x * 0.030f - t_ * pace, py * 0.10f, seed) * 0.7f +
                                soft_noise(x * 0.075f - t_ * pace * 1.8f, py * 0.2f, seed + 1) * 0.3f;
                cv_.blend(x, py, haze, amount * fall * smoothstep(0.25f, 0.80f, n) * (1.0f + 0.6f * L.fog));
            }
        }
    };
    band(77, 12, 0.80f, 0.045f, 3);

    // Mixed coats: bay, chestnut, black mare, her foal, a dapple grey.
    static const HorseCoat coats[] = {{{0.50f, 0.27f, 0.14f}, {0.10f, 0.07f, 0.06f}, {0.13f, 0.09f, 0.08f}},
                                      {{0.66f, 0.36f, 0.16f}, {0.80f, 0.54f, 0.28f}, {0.66f, 0.38f, 0.20f}},
                                      {{0.42f, 0.21f, 0.12f}, {0.09f, 0.06f, 0.06f}, {0.11f, 0.07f, 0.07f}},
                                      {{0.62f, 0.36f, 0.20f}, {0.28f, 0.16f, 0.10f}, {0.46f, 0.28f, 0.18f}},
                                      {{0.80f, 0.78f, 0.76f}, {0.55f, 0.53f, 0.54f}, {0.50f, 0.48f, 0.50f}}};
    const float dark = std::max(L.night, 0.7f * L.storm);
    for (auto& m : herd_) {
        // Graze for a while, look up, wander on a few steps, graze again.
        m.timer -= dt;
        if (m.timer <= 0.0f) {
            m.state = m.state == Mood::Graze   ? (rnd() < 0.6f ? Mood::Watch : Mood::Walk)
                      : m.state == Mood::Watch ? (rnd() < 0.5f ? Mood::Walk : Mood::Graze)
                                               : Mood::Graze;
            m.timer = m.state == Mood::Graze ? 9 + 9 * rnd() : m.state == Mood::Watch ? 4 + 4 * rnd() : 4 + 3 * rnd();
            if (m.state == Mood::Walk && std::fabs(m.x - m.home) > 7)
                m.dir = m.x > m.home ? -1 : 1;
        }
        const bool walking = m.state == Mood::Walk && m.graze < 0.25f;
        if (walking) {
            m.phase = std::fmod(m.phase + dt * walkFrequency, 1.0f);
            m.x += m.dir * dt * walkStride * walkFrequency * m.size;
            if (std::fabs(m.x - m.home) > 17 && (m.x > m.home) == (m.dir > 0)) {
                m.state = Mood::Graze;  // far enough, there is grass here too
                m.timer = 8 + 6 * rnd();
            }
        }
        m.graze += ((m.state == Mood::Graze ? 1.0f : 0.0f) - m.graze) * (1.0f - std::exp(-dt * 1.9f));
        HorseCoat coat = coats[m.look];
        const float fade = std::clamp((112 - m.y) / 22.0f, 0.0f, 1.0f) * (1.0f - 0.45f * dark) * 0.50f;
        // Moonlight lifts each coat in its own colour.
        for (Rgb* c : {&coat.body, &coat.mane, &coat.legs, &coat.hoof}) *c = mix(subject(scale(*c, 1.0f + 0.7f * dark)), haze, fade);
        coat.light = mix(from_env(L.sun_color), {0.70f, 0.78f, 1.0f}, dark);
        coat.shine = 0.18f + 0.40f * L.twilight * (1 - L.overcast) + 0.15f * dark;
        coat.blaze = m.look == 2 || m.look == 1;
        coat.graze = m.graze;
        coat.clock = t_ + m.home;
        cv_.ellipse(m.x, m.y + 0.2f, 14 * m.size, 1.9f * m.size, 0, lit({0.05f, 0.10f, 0.05f}), 0.42f * (1 - fade));
        horse(cv_, m.x, m.y, m.size, static_cast<float>(m.dir), m.phase, Gait::Walk, coat);
        if (m.look == 4)  // dapples on the grey
            for (int i = 0; i < 9; ++i)
                cv_.blend(static_cast<int>(m.x + m.dir * (-11 + 2.0f * i) * m.size),
                          static_cast<int>(m.y - (17.5f - 3.0f * hash01(i * 3u)) * m.size), scale(coat.body, 0.72f), 0.45f);
        if (m.y > 100 && L.snow_cover < 0.5f)  // hooves stand in the grass
            for (int i = -6; i <= 6; ++i)
                cv_.blend(static_cast<int>(m.x + i * 2.0f * m.size), static_cast<int>(m.y), lit(from_env(L.grass({0.30f, 0.48f, 0.18f}))),
                          0.75f);
        if (m.look == 1)
            band(96, 7, 0.55f, 0.06f, 9);
    }
    // The fence stands in front of them.
    for (int y = 110; y < 128; ++y)
        for (int x = 62; x < 128; ++x) {
            const int slope = (x - 62) / 12, post = (x - 62) % 16;
            const bool rail = std::any_of(std::begin(kRails), std::end(kRails), [&](int r) {
                const int top = r + slope + (x / 17 % 2);
                return y == top || y == top + 1;
            });
            if (rail || (post < 3 && y >= 111 + slope))
                std::copy_n(&backdrop_[static_cast<size_t>((y * 128 + x) * 3)], 3, cv_.at(x, y));
        }

    const auto groundAt = [](float x) { return 94.0f + 32.0f * hash01(static_cast<uint32_t>(std::max(0.0f, x) * 7.0f)); };
    drift_.update(rdt, L, 128, 128, groundAt, 0.7f);
    drift_.draw(s, L);
    Environment::paint_fog(s, L, t_, 56, 128);
    paint_weather(rdt, kPastureHorizon, groundAt);
    present(canvas);
    wait_until_next_frame();
    return true;
}

Scenes::SceneDescriptor MistyHerdScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "horses";
    d.tags = {"horse", "scenery", "dawn", "mist", "fits:dawn", "fits:fog", "landscape", "calm"};
    d.intensity = 0.2f;
    d.motion = 0.3f;
    d.music_affinity = 0.05f;
    d.performance_cost = 0.35f;
    environment_->add_variants(d);
    music_layer_->describe(d);
    return d;
}
