#include "MetaBlobScene.h"

#include <algorithm>
#include <cmath>
#include <shared/matrix/audio_state.h>

namespace AmbientScenes {
using namespace ShaderPort;

namespace {
// Layout in a 128×128 design space.
constexpr float LampX = 62.0f, GlassTop = 17.0f, GlassBottom = 91.0f, TableY = 111.0f;
// Radius at which a lone blob's field reaches the surface level.
constexpr float Surface = 0.5625f, Reach = 2.0f;

struct Mood {
    V3 hot, cool;  // wax at the bulb and at the top
    V3 liquid;
    V3 light;  // on the wall
};
constexpr std::array<Mood, 4> Moods{{
    {{1.00f, 0.42f, 0.06f}, {0.95f, 0.06f, 0.10f}, {0.30f, 0.03f, 0.16f}, {1.00f, 0.36f, 0.18f}},
    {{1.00f, 0.34f, 0.50f}, {0.72f, 0.08f, 0.62f}, {0.07f, 0.05f, 0.36f}, {0.78f, 0.28f, 0.80f}},
    {{0.72f, 1.00f, 0.24f}, {0.05f, 0.72f, 0.30f}, {0.02f, 0.14f, 0.26f}, {0.28f, 0.82f, 0.46f}},
    {{1.00f, 0.80f, 0.20f}, {1.00f, 0.34f, 0.05f}, {0.02f, 0.20f, 0.28f}, {0.95f, 0.60f, 0.24f}},
}};

Mood mood_at(double turns)
{
    const double t = turns * Moods.size();
    const size_t i = static_cast<size_t>(std::floor(t)) % Moods.size(), j = (i + 1) % Moods.size();
    const float f = smoothstep(0.55f, 1.0f, static_cast<float>(t - std::floor(t)));  // rest on each mood, then blend
    const auto &a = Moods[i], &b = Moods[j];
    return {mix(a.hot, b.hot, f), mix(a.cool, b.cool, f), mix(a.liquid, b.liquid, f), mix(a.light, b.light, f)};
}

// Half width of the glass: narrow at the cap, widest low down.
float glass_half(float y)
{
    const float t = clamp01((y - GlassTop) / (GlassBottom - GlassTop));
    return 11.5f + 12.5f * smoothstep(0.0f, 0.78f, t) - 6.0f * smoothstep(0.76f, 1.05f, t);
}
// Half width of the metal parts: the cap and the hourglass foot.
float metal_half(float y)
{
    if (y >= 7.0f && y < GlassTop + 1.0f)
        return 7.5f + 4.5f * (y - 7.0f) / 10.0f;
    if (y >= GlassBottom - 1.0f && y < TableY + 3.0f) {
        const float t = (y - GlassBottom) / (TableY + 3.0f - GlassBottom);
        return t < 0.35f ? mixf(20.0f, 11.5f, t / 0.35f) : mixf(11.5f, 21.0f, smoothstep(0.35f, 1.0f, t));
    }
    return 0.0f;
}
}  // namespace

void MetaBlobScene::initialize(int width, int height)
{
    Scene::initialize(width, height);
    w_ = width;
    h_ = height;
    flow_ = 0.0;
    colour_ = 0.0;
    bass_ = energy_ = beat_ = beat_shown_ = drop_ = drop_shown_ = colour_push_ = 0.0f;
    last_beat_ = last_drop_ = last_section_ = 0;
    build();
}

void MetaBlobScene::build()
{
    const size_t n = static_cast<size_t>(w_ * h_);
    const float sx = static_cast<float>(w_) / 128.0f, sy = static_cast<float>(h_) / 128.0f;
    room_.assign(n, V3{});
    metal_.assign(n, V3{});
    px_.assign(n, V3{});
    lit_.assign(n, 0.0f);
    glass_.clear();

    const auto cover = [](float d) { return clamp01(d + 0.5f); };
    for (int y = 0; y < h_; ++y)
        for (int x = 0; x < w_; ++x) {
            const size_t i = static_cast<size_t>(y * w_ + x);
            const float dx = (static_cast<float>(x) + 0.5f) / sx, dy = (static_cast<float>(y) + 0.5f) / sy;
            const float lx = std::abs(dx - LampX);
            const bool table = dy >= TableY;

            // Seventies wallpaper: rows of nested arches.
            constexpr float Tile = 21.0f;
            const float row = std::floor(dy / Tile), shift = static_cast<int>(row) % 2 ? 0.5f : 0.0f;
            const float ax = (fract(dx / Tile + shift + 0.05f) - 0.5f) * Tile, ay = (1.0f - fract(dy / Tile)) * Tile;
            const float ring = std::sqrt(ax * ax + ay * ay * 0.55f) / (Tile * 0.5f);
            V3 c{0.30f, 0.21f, 0.17f};
            if (ring < 0.94f)
                c = ring > 0.74f   ? V3{0.62f, 0.40f, 0.24f}
                    : ring > 0.50f ? V3{0.40f, 0.22f, 0.17f}
                    : ring > 0.26f ? V3{0.74f, 0.56f, 0.36f}
                                   : V3{0.34f, 0.17f, 0.15f};
            float reach = 1.0f / (1.0f + std::pow(std::max(0.0f, lx - 14.0f) / 26.0f, 2.0f) + std::pow((dy - 58.0f) / 44.0f, 2.0f));
            float ambient = 0.055f;

            // Things on the sideboard; each keeps its own colour and catches the lamp from its side.
            const auto put = [&](float a, const V3& colour, float light) {
                if (a <= 0.0f)
                    return;
                c = mix(c, colour, a);
                reach = mixf(reach, light, a);
                ambient = mixf(ambient, 0.075f, a);
            };
            const float left = clamp01((dx - 4.0f) / 26.0f);
            // A cactus in a clay pot.
            {
                const auto arm = [&](float x0, float y0, float x1, float y1, float r) {
                    const float vx = x1 - x0, vy = y1 - y0;
                    const float t = clamp01(((dx - x0) * vx + (dy - y0) * vy) / (vx * vx + vy * vy));
                    const float ex = dx - x0 - vx * t, ey = dy - y0 - vy * t;
                    return cover(r - std::sqrt(ex * ex + ey * ey));
                };
                const float body = std::max({arm(17, 95, 17, 72, 4.2f), arm(17, 88, 8.5f, 86, 2.2f), arm(8.5f, 86, 8.5f, 79, 2.2f),
                                             arm(17, 84, 25, 82, 2.0f), arm(25, 82, 25, 76, 2.0f)});
                const float ribs = 0.75f + 0.25f * sin_(dx * 2.9f);
                put(body, V3{0.20f, 0.52f, 0.22f} * ribs, 0.35f + 0.75f * left);
                put(cover(2.2f - std::hypot(dx - 17.0f, dy - 67.5f)), {1.0f, 0.42f, 0.62f}, 0.9f);
                const float pot = 7.0f - 0.16f * (dy - 95.0f);
                if (dy > 94.0f && dy < TableY + 1.0f)
                    put(cover(pot + (dy < 98.0f ? 1.2f : 0.0f) - std::abs(dx - 17.0f)), {0.72f, 0.32f, 0.16f}, 0.25f + 0.75f * left);
            }
            // Books lying in a pile with a cup on top.
            {
                const float right = clamp01((126.0f - dx) / 26.0f);
                const std::array<V3, 3> spines{{{0.18f, 0.36f, 0.62f}, {0.78f, 0.24f, 0.18f}, {0.84f, 0.68f, 0.30f}}};
                const std::array<std::array<float, 2>, 3> span{{{95, 124}, {97, 126}, {99, 121}}};
                for (size_t b = 0; b < 3; ++b) {
                    const float bottom = TableY + 1.0f - 6.0f * static_cast<float>(b), top = bottom - 5.6f;
                    if (dy < top || dy > bottom || dx < span[b][0] || dx > span[b][1])
                        continue;
                    const bool pages = dx < span[b][0] + 1.4f || dy > bottom - 0.9f;
                    const bool band = std::abs(dx - span[b][0] - 6.0f) < 1.0f;
                    put(1.0f, pages ? V3{0.55f, 0.50f, 0.42f} : band ? V3{0.95f, 0.85f, 0.6f} : spines[b], 0.25f + 0.80f * right);
                }
                if (dy > 84.0f && dy < 94.6f) {
                    put(cover(1.7f - std::abs(std::hypot(dx - 115.8f, dy - 89.0f) - 3.2f)) * (dx > 114.0f ? 1.0f : 0.0f),
                        {0.80f, 0.78f, 0.72f}, 0.4f);
                    put(cover(5.0f - std::abs(dx - 109.5f)), {0.88f, 0.86f, 0.80f}, 0.35f + 0.75f * clamp01((116.0f - dx) / 10.0f));
                }
            }
            if (table) {
                const float grain = 0.72f + 0.22f * noise3(dx * 0.10f, dy * 1.1f, 3.0f) + 0.14f * noise1(dy * 2.0f + dx * 0.05f);
                c = V3{0.46f, 0.25f, 0.13f} * grain * (dy < TableY + 1.0f ? 1.5f : 1.0f);
                reach = 0.95f / (1.0f + std::pow(lx / 34.0f, 2.0f)) * (1.0f - 0.35f * (dy - TableY) / 17.0f);
                ambient = 0.05f;
            }
            // The lamp's own foot shades the table right below it.
            room_[i] = c;
            lit_[i] = reach;
            metal_[i] = c * V3{0.55f, 0.62f, 1.0f} * ambient;  // dim evening light from the room

            const float half = metal_half(dy);
            const float m = half > 0.0f ? cover(half - lx) : 0.0f;
            if (m > 0.0f) {
                const float u = (dx - LampX) / half;
                // Brushed metal: two soft highlights and a dark core.
                const float shine =
                    0.16f + 0.75f * std::exp(-std::pow((u + 0.52f) / 0.17f, 2.0f)) + 0.32f * std::exp(-std::pow((u - 0.62f) / 0.12f, 2.0f));
                const bool lip = std::abs(dy - GlassTop) < 1.0f || std::abs(dy - GlassBottom) < 1.0f || std::abs(dy - 7.5f) < 0.6f;
                metal_[i] = mix(metal_[i], V3{0.30f, 0.30f, 0.36f} * (shine * (lip ? 1.4f : 0.8f)), m);
                room_[i] = mix(c, {0.80f, 0.78f, 0.78f}, m);
                const float glow = dy > 60.0f ? std::exp(-(dy - GlassBottom) * 0.10f) : 0.75f;
                lit_[i] = mixf(reach, shine * 0.75f * std::max(0.2f, glow), m);
            }
            if (dy > GlassTop && dy < GlassBottom) {
                const float g = glass_half(dy), a = cover(g - lx);
                if (a > 0.0f)
                    glass_.push_back({static_cast<int>(i), dx, dy, clamp01(lx / g), a});
            }
        }
}

void MetaBlobScene::listen(float dt)
{
    const auto audio = AudioState::snapshot();
    const bool fresh = audio_reactive->get() && audio.fresh();
    const auto feature = [&](AudioProtocol::Feature f) { return fresh ? audio.feature(f) : 0.0f; };
    const float response = 1.0f - std::exp(-dt * 8.0f);
    bass_ += (0.5f * (feature(AudioProtocol::Feature::SubBass) + feature(AudioProtocol::Feature::Bass)) - bass_) * response;
    energy_ +=
        ((feature(AudioProtocol::Feature::LowMid) + feature(AudioProtocol::Feature::Mid) + feature(AudioProtocol::Feature::HighMid)) /
             3.0f -
         energy_) *
        response;
    if (fresh) {
        if (audio.beat_counter != last_beat_)
            beat_ = std::max(beat_, 0.55f + 0.45f * feature(AudioProtocol::Feature::Kick));
        if (audio.drop_counter != last_drop_ && last_drop_ != 0)
            colour_push_ += 1.0f / Moods.size();
        if (audio.drop_counter != last_drop_)
            drop_ = 1.0f;
        else if (audio.section_counter != last_section_ && last_section_ != 0)
            colour_push_ += 1.0f / Moods.size();
        last_beat_ = audio.beat_counter;
        last_drop_ = audio.drop_counter;
        last_section_ = audio.section_counter;
    }
    beat_ *= std::exp(-dt * 4.5f);
    drop_ *= std::exp(-dt * 0.7f);
    // Pulses swell in over a few frames, so the wax breathes instead of jumping.
    beat_shown_ += (beat_ - beat_shown_) * (1.0f - std::exp(-dt * 16.0f));
    drop_shown_ += (drop_ - drop_shown_) * (1.0f - std::exp(-dt * 4.0f));
}

void MetaBlobScene::move_blobs()
{
    const int count = std::max(1, num_blobs->get());
    const float crowd = std::pow(9.0f / static_cast<float>(std::max(4, count)), 0.42f), strength = audio_strength->get();
    const float travel = 0.52f + 0.48f * move_range->get();
    blobs_.resize(static_cast<size_t>(count));
    for (int i = 0; i < count; ++i) {
        const auto id = static_cast<uint32_t>(i);
        auto& b = blobs_[id];
        const float phase = static_cast<float>(std::fmod(flow_ * (0.72f + 0.56f * hash(id * 37u + 5u)), static_cast<double>(Tau))) +
                            Tau * fract(static_cast<float>(i) * 0.618f + 0.1f);
        // Wax lingers at the bulb and under the cap and passes the middle faster.
        const float wave = sin_(phase), lift = 0.5f + 0.5f * wave * (1.32f - 0.32f * wave * wave);
        b.r = (4.2f + 4.0f * hash(id * 91u + 2u)) * crowd * (1.10f - 0.20f * lift) *
              (1.0f + strength * (0.20f * bass_ + 0.16f * beat_shown_));
        const float low = GlassBottom - 3.0f, high = GlassTop + 7.0f;
        b.y = low + (high - low) * (0.5f + (lift - 0.5f) * travel + 0.5f * (travel - 1.0f) * 0.35f);
        const float room = std::max(0.0f, glass_half(b.y) - b.r * 0.85f);
        b.x = LampX + room * 0.92f * sin_(phase * 0.5f * (hash(id * 7u) > 0.5f ? 1.0f : -1.0f) + Tau * hash(id * 53u + 1u));
        b.stretch = 1.0f + 0.30f * std::abs(sin_.cos(phase));
        b.inv_reach2 = 1.0f / (Reach * Reach * b.r * b.r);
    }
}

bool MetaBlobScene::render(rgb_matrix::FrameCanvas* canvas)
{
    if (w_ <= 0)
        return false;
    // A stall or pause never jumps the animation.
    const float dt = std::clamp(static_cast<float>(frame_context().delta_seconds), 0.0f, 0.1f);
    listen(dt);
    const float strength = audio_strength->get();
    flow_ += dt * speed->get() * 0.95 * (1.0 + strength * (0.9 * energy_ + 1.6 * drop_shown_));
    const float push = colour_push_ * (1.0f - std::exp(-dt * 0.8f));
    colour_push_ -= push;
    colour_ += dt * color_speed->get() * 0.5 + push;
    if (flow_ > 1.0e5)
        flow_ = 0.0;
    colour_ -= std::floor(colour_);
    move_blobs();

    const Mood mood = mood_at(colour_);
    const float lamp = 0.80f + strength * (0.16f * beat_shown_ + 0.35f * drop_shown_);
    const V3 light = mood.light * (0.62f * lamp);
    for (size_t i = 0; i < px_.size(); ++i) px_[i] = metal_[i] + room_[i] * light * lit_[i];

    const float iso = Surface * std::pow(threshold->get() / 0.0003f, 0.35f);
    for (const auto& g : glass_) {
        // The pool of wax on the bulb is part of the field, so blobs pinch off from it.
        const float pool_y = GlassBottom - 3.0f + 1.2f * sin_(g.x * 0.22f + static_cast<float>(flow_) * 1.7f);
        const float pool = clamp01(1.0f - (pool_y - g.y) / 11.0f);
        float field = pool * pool, nx = 0.0f, ny = -2.0f * pool / 11.0f;
        for (const auto& b : blobs_) {
            const float dy = (g.y - b.y) / b.stretch, dy2 = dy * dy * b.inv_reach2;
            if (dy2 >= 1.0f)
                continue;
            const float dx = (g.x - b.x) * b.stretch, q = dx * dx * b.inv_reach2 + dy2;
            if (q >= 1.0f)
                continue;
            const float k = 1.0f - q;
            field += k * k;
            nx += 4.0f * k * dx * b.inv_reach2;
            ny += 4.0f * k * dy * b.inv_reach2;
        }
        const float heat = clamp01((g.y - GlassTop) / (GlassBottom - GlassTop));  // hot at the bulb
        const float side = g.edge * g.edge;
        V3 c = mood.liquid * ((0.34f + 0.95f * heat * heat) * (1.0f - 0.45f * side) * lamp);
        // Light from the wax around bleeds into the liquid.
        c += mood.cool * (0.20f * std::min(field, 1.0f) * lamp);
        // Coverage from the distance to the surface, about a pixel wide.
        const float slope = std::sqrt(nx * nx + ny * ny) + 0.02f;
        const float in = clamp01((field - iso) / slope + 0.5f);
        if (in > 0.0f) {
            const float depth = std::sqrt(clamp01((field - iso) * 1.5f));
            const float inv = 1.0f / std::sqrt(nx * nx + ny * ny + 0.0016f + 0.02f * depth);
            const float ux = nx * inv, uy = ny * inv;  // surface normal in the picture plane
            const float below = 0.5f + 0.5f * uy;      // facing the bulb
            const float spec = std::max(0.0f, -0.55f * ux - 0.75f * uy) * depth;
            V3 wax = mix(mood.cool, mood.hot, clamp01(heat * 0.75f + 0.35f * below * depth - 0.05f));
            wax = wax * ((0.42f + 0.40f * heat + 0.42f * below) * (0.70f + 0.30f * depth) * lamp);
            wax += V3{1.0f, 0.86f, 0.78f} * (0.34f * spec * spec * spec);
            c = mix(c, wax, in);
        }
        // Reflections on the glass: a long window streak and a bright rim.
        const float streak = std::exp(-std::pow((g.edge - 0.72f) * 11.0f, 2.0f));
        if (g.x < LampX && g.y < 78.0f)
            c += V3{0.55f, 0.60f, 0.75f} * (0.20f * streak);
        c += mood.light * (0.16f * side * side);
        auto& out = px_[static_cast<size_t>(g.index)];
        out = mix(out, c, g.cover);
    }
    out_.blit(px_, w_, h_, canvas);
    wait_until_next_frame();
    return true;
}

void MetaBlobScene::register_properties()
{
    num_blobs->label("Blob count").description("Number of wax blobs in the glass.").group("Wax");
    threshold->label("Surface threshold").description("Higher values give smaller blobs that merge less.").group("Wax").step(0.00001);
    speed->label("Motion speed").description("How fast the wax rises and sinks.").group("Motion").step(0.01);
    move_range->label("Travel range").description("How far up the glass the blobs travel.").group("Motion").step(0.05);
    color_speed->label("Color drift").description("How fast the lamp moves through its colours.").group("Appearance").step(0.005);
    audio_reactive->label("Audio reactive")
        .description("Bass swells the wax, the music sets its pace and drops change the colour.")
        .group("Audio");
    audio_strength->label("Audio strength")
        .description("Overall amount of music-driven modulation.")
        .group("Audio")
        .visible_if("audio_reactive", true)
        .step(0.05);

    add_property(num_blobs);
    add_property(threshold);
    add_property(speed);
    add_property(move_range);
    add_property(audio_reactive);
    add_property(audio_strength);
    add_property(color_speed);
}

Scenes::SceneDescriptor MetaBlobScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "lava_lamp";
    d.tags = {"ambient", "organic", "fluid", "lava-lamp", "retro", "indoor", "audio-reactive"};
    d.intensity = 0.34f;
    d.motion = 0.30f;
    d.music_affinity = 0.58f;
    d.performance_cost = 0.30f;
    d.variants = {
        {"calm",
         "Slow lamp",
         "A few large blobs in no hurry",
         {{"num_blobs", 7}, {"speed", 0.16f}, {"move_range", 0.75f}, {"color_speed", 0.015f}, {"audio_reactive", false}},
         {"calm", "organic"},
         0.20f,
         0.22f,
         0.15f,
         0.28f},
        {"dense",
         "Full glass",
         "Many blobs merging and splitting",
         {{"num_blobs", 15}, {"speed", 0.24f}, {"move_range", 0.95f}, {"color_speed", 0.02f}},
         {"dense", "fluid"},
         0.48f,
         0.42f,
         0.40f,
         0.34f},
        {"music",
         "Music lamp",
         "The wax breathes and boils with the track",
         {{"num_blobs", 11}, {"speed", 0.34f}, {"move_range", 0.9f}, {"audio_reactive", true}, {"audio_strength", 1.15f}},
         {"music", "beat-driven"},
         0.58f,
         0.52f,
         1.0f,
         0.32f},
    };
    return d;
}

std::unique_ptr<Scenes::Scene> MetaBlobSceneWrapper::create()
{
    return std::make_unique<MetaBlobScene>();
}
}  // namespace AmbientScenes
