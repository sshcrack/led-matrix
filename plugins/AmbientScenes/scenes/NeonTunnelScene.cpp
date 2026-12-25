#include "NeonTunnelScene.h"

#include <shared/matrix/audio_state.h>
#include <shared/matrix/painter/Painter.h>
#include <shared/matrix/utils/rgb_blit.h>

#include <algorithm>
#include <cmath>

namespace AmbientScenes {
using namespace Painting;

namespace {
// Tunnel units: the vault is a circle of radius 1 around the eye, the road a
// flat floor below it.
constexpr float Focal = 62.0f, RoadY = -0.46f, RoadHalf = 0.8879f;  // sqrt(1 - RoadY²)
constexpr float Near = 0.45f, Far = 26.0f;
constexpr float TexPerUnit = 20.0f;  // texture rows per unit of road

float depth_step(float z)
{
    static const float scale_ = (NeonTunnelScene::Depths - 1) / std::log(Far / Near);
    return std::clamp(std::log(z / Near) * scale_, 0.0f, static_cast<float>(NeonTunnelScene::Depths - 1));
}
/// 0 at the left kerb, over the vault, to 1 at the right kerb.
float round_at(float x, float y)
{
    static const float kerb = std::acos(-RoadY);  // angle of the kerb from straight down
    const float a = std::atan2(x, -y);            // 0 straight down, ±pi at the crown
    const float up = (a < 0 ? -a : kTau - a) - kerb;
    return std::clamp(up / (kTau - 2.0f * kerb), 0.0f, 0.9999f);
}
}  // namespace

void NeonTunnelScene::initialize(int width, int height)
{
    Scene::initialize(width, height);
    cv_.resize(Size, Size);
    for (int i = 0; i < Depths; ++i)
        distance_[static_cast<size_t>(i)] = Near * std::exp(std::log(Far / Near) * static_cast<float>(i) / (Depths - 1));
    build_rays();
    paint_surfaces();
}

void NeonTunnelScene::build_rays()
{
    rays_.resize(static_cast<size_t>(Map * Map));
    for (int y = 0; y < Map; ++y)
        for (int x = 0; x < Map; ++x) {
            const float dx = (static_cast<float>(x) + 0.5f - Map / 2) / Focal, dy = -(static_cast<float>(y) + 0.5f - Map / 2) / Focal;
            const float r = std::sqrt(dx * dx + dy * dy);
            const float wall = 1.0f / r, floor = dy < 0.0f ? RoadY / dy : 1e9f;
            Ray ray{};
            if (floor < wall) {
                const float at = dx * floor;
                ray.road = 1;
                ray.depth = static_cast<uint16_t>(depth_step(floor));
                ray.round = static_cast<uint8_t>(std::clamp((at / RoadHalf * 0.5f + 0.5f) * (TexRound - 1), 0.0f, TexRound - 1.0f));
                // The mirrored ray leaves the road upwards: (dx z, RoadY + |dy|(z - floor)) meets the vault.
                const float up = -dy, c0 = RoadY - up * floor;
                const float a = dx * dx + up * up, b = 2.0f * c0 * up, c = c0 * c0 - 1.0f;
                const float z = (-b + std::sqrt(std::max(0.0f, b * b - 4.0f * a * c))) / (2.0f * a);
                ray.mirror_depth = static_cast<uint16_t>(depth_step(std::max(z, floor)));
                ray.mirror_round = static_cast<uint8_t>(round_at(dx * z, c0 + up * z) * TexRound);
                ray.shade = static_cast<uint8_t>(255.0f * (0.45f + 0.55f * smoothstep(0.0f, 0.16f, 1.0f - std::fabs(at) / RoadHalf)));
            }
            else {
                const float s = round_at(dx * wall, dy * wall);
                ray.depth = static_cast<uint16_t>(depth_step(wall));
                ray.round = static_cast<uint8_t>(s * TexRound);
                ray.shade = static_cast<uint8_t>(255.0f * (0.40f + 0.60f * smoothstep(0.0f, 0.05f, std::min(s, 1.0f - s))));
            }
            rays_[static_cast<size_t>(y * Map + x)] = ray;
        }
}

void NeonTunnelScene::paint_surfaces()
{
    wall_.resize(static_cast<size_t>(TexRound * TexLong));
    road_.resize(static_cast<size_t>(TexRound * TexLong));
    puddle_.resize(static_cast<size_t>(TexRound * TexLong));
    for (int v = 0; v < TexLong; ++v)
        for (int s = 0; s < TexRound; ++s) {
            const int side = std::min(s, TexRound - 1 - s);  // rows up from the kerb
            // Wrap the noise by blending, so the walls repeat without a seam.
            const auto wrapped = [&](float fs, float fv, uint32_t seed) {
                const float t = static_cast<float>(v) / TexLong;
                return soft_noise(s * fs, v * fv, seed) * (1.0f - t) + soft_noise(s * fs, (v - TexLong) * fv, seed) * t;
            };
            const float damp = wrapped(0.11f, 0.05f, 3), stain = wrapped(0.05f, 0.21f, 9);
            Rgb c;
            if (side < 5) {  // concrete kerb
                c = scale({0.60f, 0.58f, 0.56f}, (side == 4 ? 1.35f : 0.75f) * (0.8f + 0.4f * grain(s, v / 2, 1)));
            }
            else if (side < 33) {  // glazed tiles, white with a coloured course
                const int row = (side - 5) / 4, tile = (v + (row % 2) * 4) / 8;
                const bool joint = (side - 5) % 4 == 3 || (v + (row % 2) * 4) % 8 == 7;
                const Rgb glaze = row == 5 ? Rgb{0.30f, 0.62f, 0.72f} : Rgb{0.94f, 0.94f, 0.90f};
                c = scale(glaze, joint ? 0.52f : 0.78f + 0.30f * grain(tile, row + (s < 64 ? 0 : 50), 5));
                c = scale(c, 1.0f - 0.45f * std::max(0.0f, damp - 0.45f) - 0.25f * std::max(0.0f, stain - 0.5f));
            }
            else {  // the vault: ribbed concrete panels with streaks and bolts
                const bool joint = v % 32 == 31 || side == 33 || side == 48;
                c = scale({0.62f, 0.60f, 0.66f}, (0.62f + 0.38f * damp) * (0.85f + 0.25f * stain) * (0.90f + 0.20f * grain(s, v, 7)));
                if (joint)
                    c = scale(c, 0.42f);
                else if (v % 32 == 0)
                    c = scale(c, 1.35f);
                if (v % 32 == 4 && side % 5 == 0)
                    c = scale(c, 1.5f);
            }
            wall_[static_cast<size_t>(v * TexRound + s)] = c;

            const float across = static_cast<float>(s) / TexRound - 0.5f;
            Rgb r = scale({0.30f, 0.31f, 0.36f},
                          0.70f + 0.45f * grain(s / 2, v, 11) * wrapped(0.09f, 0.04f, 13) + 0.25f * wrapped(0.2f, 0.1f, 17));
            // Tyres have polished two tracks per lane; paint marks lane and edges.
            r = scale(r, 1.0f + 0.22f * std::cos(across * kTau * 4.0f));
            if (std::fabs(across) < 0.010f && v % 64 < 34)
                r = scale({1.0f, 0.96f, 0.84f}, 1.5f * (0.75f + 0.35f * grain(s, v, 19)));
            if (std::fabs(std::fabs(across) - 0.425f) < 0.013f)
                r = scale({1.0f, 0.80f, 0.36f}, 1.0f);
            road_[static_cast<size_t>(v * TexRound + s)] = r;
            puddle_[static_cast<size_t>(v * TexRound + s)] = smoothstep(0.42f, 0.66f, wrapped(0.075f, 0.055f, 23));
        }
}

void NeonTunnelScene::update_audio(float dt)
{
    AudioState::Snapshot audio;
    const bool wanted = audio_reactive->get();
    if (wanted)
        audio = AudioState::snapshot();
    const bool live = wanted && audio.fresh();
    using F = AudioProtocol::Feature;
    const auto follow = [&](float& v, float target, float rate) { v += ((live ? target : 0.0f) - v) * (1.0f - std::exp(-dt * rate)); };
    follow(bass_, 0.5f * (audio.feature(F::SubBass) + audio.feature(F::Bass)), 6.0f);
    follow(mids_, (audio.feature(F::LowMid) + audio.feature(F::Mid) + audio.feature(F::HighMid)) / 3.0f, 6.0f);
    follow(treble_, 0.5f * (audio.feature(F::Treble) + audio.feature(F::Air)), 8.0f);
    follow(balance_, audio.feature(F::StereoBalance), 2.0f);
    beat_ *= std::exp(-dt / 0.26f);
    drop_ *= std::exp(-dt / 0.9f);
    if (!live) {
        events_ = {};
        return;
    }
    events_.update(audio);
    if (events_.beatHit)
        beat_ = std::max(beat_, 0.6f + 0.4f * AudioKit::feature(audio, F::Kick));
    if (events_.dropHit)
        drop_ = 1.0f;
}

Rgb NeonTunnelScene::neon(long hoop) const
{
    // Zones of three hoops share a colour, so one mood glides into the next.
    static constexpr std::array<Rgb, 6> colours{{{0.06f, 0.78f, 1.0f},
                                                 {1.0f, 0.10f, 0.62f},
                                                 {0.46f, 0.22f, 1.0f},
                                                 {1.0f, 0.42f, 0.08f},
                                                 {0.08f, 1.0f, 0.66f},
                                                 {1.0f, 0.12f, 0.30f}}};
    const float at = static_cast<float>(hoop) / 3.0f + colour_;
    const float whole = std::floor(at), blend = smoothstep(0.62f, 1.0f, at - whole);
    const long i = ((static_cast<long>(whole) % 6) + 6) % 6;
    return mix(colours[static_cast<size_t>(i)], colours[static_cast<size_t>((i + 1) % 6)], blend);
}

void NeonTunnelScene::light_tunnel()
{
    const float strength = audio_reactive->get() ? audio_strength->get() : 0.0f;
    const float spacing = std::clamp(215.0f / distance_factor->get(), 0.9f, 6.0f);
    const float pulse = 1.0f + strength * (0.22f * bass_ + 0.45f * beat_ + 0.60f * drop_);
    // The road swings left and right and dips a little.
    const float turn = 1.25f * std::sin(time_ * 0.17f) + 0.7f * std::sin(time_ * 0.071f + 1.0f),
                rise = 0.45f * std::sin(time_ * 0.113f + 0.5f);

    const int rails = std::clamp(static_cast<int>(std::lround(angle_factor->get() / 4.0f)), 1, 4);
    if (rails != rails_) {
        rails_ = rails;
        rail_.fill(0.0f);
        static constexpr std::array<float, 4> heights{0.265f, 0.40f, 0.33f, 0.46f};
        for (int i = 0; i < rails; ++i)
            for (int s = 0; s < TexRound; ++s) {
                const float d = std::fabs(static_cast<float>(std::min(s, TexRound - 1 - s)) - heights[static_cast<size_t>(i)] * TexRound);
                rail_[static_cast<size_t>(s)] =
                    std::max(rail_[static_cast<size_t>(s)], std::max(0.0f, 1.25f - d) + 0.22f * std::exp(-d * 0.45f));
            }
    }

    const Rgb horizon = neon(static_cast<long>(std::floor((travel_ + 14.0) / spacing)));
    for (int i = 0; i < Depths; ++i) {
        const float z = distance_[static_cast<size_t>(i)];
        const double road = travel_ + z;
        auto& d = depths_[static_cast<size_t>(i)];
        const float pixel = z * z / Focal;  // tunnel length covered by one pixel
        const long hoop = static_cast<long>(std::floor(road / spacing));
        Rgb light{0.030f, 0.032f, 0.050f}, tube{};
        for (long k = hoop - 1; k <= hoop + 2; ++k) {
            const float away = std::fabs(static_cast<float>(road - (static_cast<double>(k) + 0.5) * spacing));
            const Rgb c = neon(k);
            // With music a wave of light runs down the tunnel on every beat.
            const float wave = 1.0f + strength * 0.8f * beat_ * std::max(0.0f, 1.0f - std::fabs(z - (1.0f - beat_) * 14.0f) * 0.22f);
            const float reach = 1.12f * pulse * wave / (1.0f + 3.4f * away * away);
            light = {light.r + c.r * reach, light.g + c.g * reach, light.b + c.b * reach};
            constexpr float Half = 0.050f;
            const float cover =
                std::clamp((Half + 0.5f * pixel - away) / pixel + 0.0f, 0.0f, 1.0f) * std::min(1.0f, 2.0f * Half / pixel + 0.35f);
            const float halo = 0.42f * std::exp(-away * 9.0f) * pulse;
            const Rgb core = mix(c, {1.0f, 1.0f, 1.0f}, 0.62f);
            tube = {tube.r + core.r * cover + c.r * halo, tube.g + core.g * cover + c.g * halo, tube.b + core.b * cover + c.b * halo};
        }
        const float haze = 1.0f - std::exp(-z * 0.085f), clear = 1.0f - haze;
        d.light = scale(light, clear);
        d.tube = scale(tube, clear * 0.95f + 0.05f);
        d.air = scale(horizon, haze * haze * 0.80f * pulse);
        d.along = static_cast<int>(static_cast<long>(road * TexPerUnit) & (TexLong - 1));
        d.detail = std::clamp(1.35f - pixel * TexPerUnit * 0.30f, 0.0f, 1.0f);
        d.rail = clear * (0.75f + 0.45f * strength * treble_ + 0.25f * strength * beat_) * std::min(1.0f, 3.2f / z);
        const float swing = std::min(z, 11.0f) * 0.019f * Focal;
        d.bend_x = static_cast<int>(std::lround(turn * swing));
        d.bend_y = static_cast<int>(std::lround(rise * swing));
    }
}

void NeonTunnelScene::draw_tunnel()
{
    // The near end of the tunnel shifts against the bend, as in a real curve.
    const auto& mid = depths_[static_cast<size_t>(depth_step(3.2f))];
    const float push = audio_reactive->get() ? balance_ * audio_strength->get() * 5.0f : 0.0f;
    const int cx = Map / 2 - Size / 2 + mid.bend_x + static_cast<int>(push), cy = Map / 2 - 58 + mid.bend_y;
    const Rgb rail_colour = neon(static_cast<long>(std::floor(travel_ / 15.0)) * 3 + 7);
    const Rgb wall_mean{0.60f, 0.60f, 0.62f}, road_mean{0.30f, 0.30f, 0.34f};

    // On a busy Pi every other column is interpolated (rows stay sharp).
    const int step = render_quality_scale() < 0.75f ? 2 : 1;
    constexpr int NearestBend = 90;  // about one tunnel radius ahead
    for (int y = 0; y < Size; ++y) {
        const int row = std::clamp(y + cy, 0, Map - 1) * Map;
        float* out = cv_.at(0, y);
        for (int x = 0; x < Size; x += step, out += 3 * step) {
            const int col = std::clamp(x + cx, 0, Map - 1);
            // Step along the bent tunnel until the ray meets it; near walls need no search.
            int at = row + col, depth = NearestBend;
            for (int k = 0; k < 7; ++k) {
                const auto& b = depths_[static_cast<size_t>(depth)];
                at = std::clamp(y + cy - b.bend_y, 0, Map - 1) * Map + std::clamp(x + cx - b.bend_x, 0, Map - 1);
                const int hit = rays_[static_cast<size_t>(at)].depth;
                if (hit <= depth + 3)
                    break;
                depth = k < 5 ? (depth + hit) / 2 : hit;
            }
            const Ray& ray = rays_[static_cast<size_t>(at)];
            const Depth& d = depths_[ray.depth];
            const float shade = static_cast<float>(ray.shade) * (1.0f / 255.0f);
            Rgb c;
            if (ray.road) {
                const Rgb& t = road_[static_cast<size_t>(d.along * TexRound + ray.round)];
                const Rgb a = mix(road_mean, t, d.detail);
                // Water on the asphalt: puddles mirror the neon, damp asphalt only smears it.
                const float wet = puddle_[static_cast<size_t>(d.along * TexRound + ray.round)] * d.detail + 0.35f * (1.0f - d.detail);
                constexpr int rough = 5;
                const Depth& m = depths_[static_cast<size_t>(std::min(ray.mirror_depth + rough, Depths - 1))];
                const Depth& n = depths_[static_cast<size_t>(std::max(ray.mirror_depth - rough, 0))];
                const float rail = rail_[ray.mirror_round] * m.rail * 0.9f, mirror = 0.07f + 0.40f * wet;
                c = {a.r * d.light.r * shade + mirror * (m.tube.r + n.tube.r + 0.40f * m.light.r + rail * rail_colour.r) + d.air.r,
                     a.g * d.light.g * shade + mirror * (m.tube.g + n.tube.g + 0.40f * m.light.g + rail * rail_colour.g) + d.air.g,
                     a.b * d.light.b * shade + mirror * (m.tube.b + n.tube.b + 0.40f * m.light.b + rail * rail_colour.b) + d.air.b};
            }
            else {
                const Rgb a = mix(wall_mean, wall_[static_cast<size_t>(d.along * TexRound + ray.round)], d.detail);
                const float rail = rail_[ray.round] * d.rail;
                c = {a.r * d.light.r * shade + d.tube.r + rail * rail_colour.r + d.air.r,
                     a.g * d.light.g * shade + d.tube.g + rail * rail_colour.g + d.air.g,
                     a.b * d.light.b * shade + d.tube.b + rail * rail_colour.b + d.air.b};
            }
            // Bright neon rolls off towards white instead of clipping.
            const float over = std::max(0.0f, std::max(c.r, std::max(c.g, c.b)) - 0.92f) * 0.35f;
            out[0] = c.r + over;
            out[1] = c.g + over;
            out[2] = c.b + over;
        }
        if (step == 2) {
            float* p = cv_.at(1, y);
            for (int x = 1; x < Size - 1; x += 2, p += 6)
                for (int k = 0; k < 3; ++k) p[k] = 0.5f * (p[k - 3] + p[k + 3]);
            std::copy_n(p - 3, 3, p);
        }
    }
}

void NeonTunnelScene::draw_car()
{
    // The car in front: it pulls away and lets us catch up again.
    const float z = 2.25f + 0.40f * std::sin(time_ * 0.19f) + 0.22f * std::sin(time_ * 0.31f + 2.0f) - 0.25f * drop_;
    const auto& mid = depths_[static_cast<size_t>(depth_step(3.2f))];
    const auto& d = depths_[static_cast<size_t>(depth_step(z))];
    const float unit = Focal / z;
    const float lane = 0.36f + 0.03f * std::sin(time_ * 0.6f);
    const float push = audio_reactive->get() ? static_cast<float>(static_cast<int>(balance_ * audio_strength->get() * 5.0f)) : 0.0f;
    const float x = Size / 2 - static_cast<float>(mid.bend_x) - push + static_cast<float>(d.bend_x) + lane * unit;
    const float ground = 58.0f - static_cast<float>(mid.bend_y) + static_cast<float>(d.bend_y) - RoadY * unit;
    const float bump = 0.25f * std::sin(time_ * 7.0f) * (0.4f + bass_);
    const float half = 0.27f * unit, y = ground + bump;
    const Rgb l = d.light;
    const auto lit = [&](Rgb a, float f) { return Rgb{a.r * (0.12f + l.r) * f, a.g * (0.12f + l.g) * f, a.b * (0.12f + l.b) * f}; };
    const Rgb paint{0.34f, 0.30f, 0.46f}, red{1.0f, 0.07f, 0.05f};

    // Its reflection first, then shadow, wheels, body, cabin and lights.
    for (int s : {-1, 1})
        for (int i = 0; i < static_cast<int>(0.62f * unit); ++i) {
            const float f = 1.0f - static_cast<float>(i) / (0.62f * unit),
                        wob = std::sin(static_cast<float>(i) * 1.3f + time_ * 5.0f) * 0.8f;
            for (int k = -2; k <= 2; ++k)
                cv_.add(static_cast<int>(x + s * half * 0.72f + wob) + k, static_cast<int>(ground + 1.0f) + i, red,
                        0.55f * f * (1.0f - 0.3f * std::fabs(static_cast<float>(k))));
        }
    cv_.ellipse(x, ground + 0.3f, half * 1.12f, std::max(1.0f, 0.035f * unit), 0, {0.01f, 0.01f, 0.02f}, 0.85f);
    for (int s : {-1, 1})
        cv_.capsule(x + s * half * 0.76f, y - 0.07f * unit, 0.052f * unit, x + s * half * 0.76f, y - 0.02f * unit, 0.050f * unit,
                    {0.02f, 0.02f, 0.03f});
    const auto slab = [&](float y0, float y1, float w0, float w1, Rgb top, Rgb low) {
        const int a = static_cast<int>(std::lround(y - y1 * unit)), b = static_cast<int>(std::lround(y - y0 * unit));
        for (int py = a; py < b; ++py) {
            const float t = (static_cast<float>(py - a) + 0.5f) / static_cast<float>(std::max(1, b - a));
            const float w = (w1 + (w0 - w1) * t) * half;
            for (int px = static_cast<int>(std::lround(x - w)); px < static_cast<int>(std::lround(x + w)); ++px)
                cv_.set(px, py, mix(top, low, t));
        }
    };
    slab(0.20f, 0.345f, 0.86f, 0.62f, lit(paint, 1.5f), lit(paint, 0.9f));                               // roof
    slab(0.205f, 0.315f, 0.74f, 0.56f, lit({0.5f, 0.6f, 0.8f}, 0.55f), lit({0.3f, 0.4f, 0.6f}, 0.35f));  // rear window
    slab(0.05f, 0.205f, 1.0f, 0.96f, lit(paint, 1.7f), lit(paint, 0.55f));                               // tail
    slab(0.115f, 0.165f, 0.93f, 0.93f, scale(red, 0.42f), scale(red, 0.30f));                            // light bar
    for (int s : {-1, 1}) {
        cv_.capsule(x + s * half * 0.84f, y - 0.142f * unit, 0.026f * unit + 0.25f, x + s * half * 0.56f, y - 0.142f * unit,
                    0.026f * unit + 0.25f, {1.0f, 0.22f, 0.14f});
        cv_.glow(x + s * half * 0.70f, y - 0.142f * unit, 0.27f * unit, red, 0.50f + 0.25f * beat_);
    }
}

bool NeonTunnelScene::render(rgb_matrix::FrameCanvas* canvas)
{
    if (rays_.empty())
        return false;
    const float dt = std::clamp(static_cast<float>(frame_context().delta_seconds), 0.0f, 0.1f);
    time_ += dt;
    update_audio(dt);
    // Speed is integrated: louder music pushes the drive, it never makes it jump.
    const float strength = audio_reactive->get() ? audio_strength->get() : 0.0f;
    travel_ += dt * std::max(0.05f, speed->get()) * 0.95f * (1.0f + strength * (0.55f * bass_ + 0.22f * beat_ + 0.7f * drop_));
    colour_ += dt * hue_shift_speed->get() * 0.035f;

    light_tunnel();
    draw_tunnel();
    draw_car();
    RgbBlit::present(canvas, matrix_width, matrix_height, rgb_, [this](int x, int y, uint8_t* out) {
        const float* p = cv_.at(x * Size / matrix_width, y * Size / matrix_height);
        out[0] = RgbBlit::from_unit(p[0]);
        out[1] = RgbBlit::from_unit(p[1]);
        out[2] = RgbBlit::from_unit(p[2]);
    });
    return true;
}

void NeonTunnelScene::register_properties()
{
    speed->label("Driving speed").description("How fast the drive through the tunnel is.").group("Motion").step(0.1);
    distance_factor->label("Neon hoops").description("How closely the neon hoops follow each other.").group("Tunnel").step(5.0);
    angle_factor->label("Light tubes").description("More light tubes along the walls at higher values.").group("Tunnel").step(1.0);
    hue_shift_speed->label("Color drift").description("How quickly the neon changes colour.").group("Appearance").step(0.1);
    audio_reactive->label("Audio reactive")
        .description("Bass drives faster, beats send light down the tunnel, treble lights the side tubes.")
        .group("Audio");
    audio_strength->label("Audio strength")
        .description("Overall amount of music-driven modulation.")
        .group("Audio")
        .visible_if("audio_reactive", true)
        .step(0.05);

    add_property(speed);
    add_property(distance_factor);
    add_property(angle_factor);
    add_property(audio_reactive);
    add_property(audio_strength);
    add_property(hue_shift_speed);
}

Scenes::SceneDescriptor NeonTunnelScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "tunnel";
    d.tags = {"ambient", "neon", "depth", "tunnel", "city", "audio-reactive"};
    d.intensity = 0.62f;
    d.motion = 0.78f;
    d.music_affinity = 0.78f;
    d.performance_cost = 0.40f;
    d.variants = {
        {"cruise",
         "Neon cruise",
         "An unhurried drive with wide gaps between the hoops",
         {{"speed", 0.9f}, {"distance_factor", 75.0f}, {"angle_factor", 6.0f}, {"hue_shift_speed", 0.45f}, {"audio_reactive", false}},
         {"calm", "depth"},
         0.38f,
         0.50f,
         0.20f,
         0.40f},
        {"hyperspace",
         "Full throttle",
         "Fast, with hoops close together, for high-energy moments",
         {{"speed", 4.2f}, {"distance_factor", 135.0f}, {"angle_factor", 13.0f}, {"hue_shift_speed", 2.1f}},
         {"energetic", "neon"},
         0.94f,
         1.0f,
         0.65f,
         0.45f},
        {"music",
         "Beat tunnel",
         "Beats send light down the tunnel and the bass drives faster",
         {{"speed", 1.8f}, {"audio_reactive", true}, {"audio_strength", 1.25f}, {"hue_shift_speed", 1.2f}},
         {"music", "beat-driven"},
         0.82f,
         0.90f,
         1.0f,
         0.45f},
    };
    Scenes::set_off_by_default(d, {"hyperspace"});
    return d;
}

std::unique_ptr<Scenes::Scene> NeonTunnelSceneWrapper::create()
{
    return std::make_unique<NeonTunnelScene>();
}

}  // namespace AmbientScenes
