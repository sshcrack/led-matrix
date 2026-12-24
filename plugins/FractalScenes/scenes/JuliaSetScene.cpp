#include "JuliaSetScene.h"

#include <algorithm>
#include <bit>
#include <cmath>

using namespace Scenes;

namespace {
using Color = std::array<float, 3>;

/// log2 from the float's exponent and a small polynomial; good to about 0.005.
float fast_log2(float v)
{
    const auto bits = std::bit_cast<uint32_t>(v);
    const float m = std::bit_cast<float>((bits & 0x007FFFFFu) | 0x3F800000u);
    return static_cast<float>(static_cast<int>(bits >> 23) - 127) + (-0.33582878f * m + 2.0f) * m - 1.65871022f;
}

template <size_t N, size_t M>
void gradient(std::array<Color, N>& lut, const std::array<Color, M>& stops, bool cyclic)
{
    const size_t spans = cyclic ? M : M - 1;
    for (size_t i = 0; i < N; ++i) {
        const float at = static_cast<float>(i) * static_cast<float>(spans) / static_cast<float>(cyclic ? N : N - 1);
        const size_t s = std::min(static_cast<size_t>(at), spans - 1);
        const float t = at - static_cast<float>(s);
        const float k = t * t * (3.0f - 2.0f * t);
        for (size_t c = 0; c < 3; ++c) lut[i][c] = stops[s][c] + (stops[(s + 1) % M][c] - stops[s][c]) * k;
    }
}
}  // namespace

void JuliaSetScene::initialize(int width, int height)
{
    Scene::initialize(width, height);
    frame_.assign(static_cast<size_t>(matrix_width * matrix_height * 3), 0);
    field_ = 0;
}

void JuliaSetScene::build_palette(JuliaLook look)
{
    palette_ = static_cast<int>(look);
    switch (look) {
        case JuliaLook::LAGOON:
            gradient(bands_, std::array<Color, 4>{{{8, 34, 62}, {10, 92, 116}, {52, 164, 150}, {14, 70, 104}}}, true);
            gradient(inside_, std::array<Color, 4>{{{255, 232, 170}, {240, 158, 84}, {176, 70, 74}, {206, 84, 96}}}, false);
            trap_scale_ = 2.4f;
            glow_ = {236, 250, 214};
            break;
        case JuliaLook::GALAXY:
            gradient(bands_, std::array<Color, 5>{{{26, 10, 64}, {96, 22, 132}, {226, 52, 120}, {255, 150, 62}, {112, 30, 120}}}, true);
            gradient(inside_, std::array<Color, 5>{{{255, 226, 150}, {250, 120, 70}, {196, 36, 116}, {84, 22, 120}, {30, 12, 70}}}, false);
            trap_scale_ = 1.5f;
            glow_ = {255, 236, 176};
            break;
        default:
            gradient(bands_, std::array<Color, 5>{{{12, 14, 58}, {30, 40, 124}, {96, 50, 140}, {214, 104, 112}, {70, 34, 104}}}, true);
            gradient(inside_, std::array<Color, 5>{{{244, 252, 255}, {132, 216, 246}, {52, 128, 232}, {92, 62, 196}, {214, 96, 180}}},
                     false);
            trap_scale_ = 2.3f;
            glow_ = {255, 240, 206};
            break;
    }
}

JuliaSetScene::Sample JuliaSetScene::sample(float zr, float zi, std::complex<float> c, int max_iter, float inv_pixel, float phase, float lx,
                                            float ly) const
{
    constexpr float Bailout = 1024.0f;
    constexpr float Attracted = 1e-5f;
    const float cr = c.real(), ci = c.imag();
    float dr = 1.0f, di = 0.0f, trap = 1e9f;
    float norm = zr * zr + zi * zi;
    int n = 0;
    while (norm < Bailout && n < max_iter) {
        const float ndr = 2.0f * (zr * dr - zi * di);
        di = 2.0f * (zr * di + zi * dr);
        dr = ndr;
        const float nzr = zr * zr - zi * zi + cr;
        zi = 2.0f * zr * zi + ci;
        zr = nzr;
        norm = zr * zr + zi * zi;
        trap = std::min(trap, norm);
        ++n;
        if (n > 16 && dr * dr + di * di < Attracted)
            break;
    }

    // The closest approach of the orbit to the centre changes smoothly even
    // where the escape time is chaos, so it colours the set and its dust.
    const float ring = std::min(1.0f, std::sqrt(trap) * trap_scale_);
    Sample out{inside_[static_cast<size_t>(ring * 63.0f)], 0.0f, false};
    if (norm < Bailout)
        return out;
    const float slope2 = std::max(dr * dr + di * di, 1e-20f);
    const float log_norm = fast_log2(norm);
    const float inv_slope = 1.0f / std::sqrt(slope2);
    // Distance to the set in pixels: 0.5 * |z| ln|z|^2 / |z'|.
    const float distance = 0.34657359f * std::sqrt(norm) * log_norm * inv_slope * inv_pixel;
    const float smoothed = static_cast<float>(n) - fast_log2(log_norm);
    out.fine = distance < 1.6f && n < 48;  // the slowest pixels are not worth paying for twice
    // Colour bands narrower than the pixels can show fade into the glow.
    const float clear = std::clamp((distance - 0.25f) * 0.42f, 0.0f, 1.0f);
    const float keep = clear * (2.0f - clear);
    const float position = smoothed * 0.10f + phase;
    const auto& band = bands_[static_cast<size_t>((position - std::floor(position)) * 255.99f)];
    const float distant = std::min(1.0f, 0.55f + 0.07f * smoothed);  // calmer, darker towards the corners
    // A bright seam runs along the shore, between the bands and the set.
    const float seam = std::clamp(1.0f - std::fabs(distance - 1.3f) * 0.6f, 0.0f, 1.0f) * 0.55f;
    for (size_t k = 0; k < 3; ++k) {
        const float body = out.color[k] + (band[k] * distant - out.color[k]) * keep;
        out.color[k] = body + (glow_[k] - body) * seam;
    }
    const float ur = zr * dr + zi * di, ui = zi * dr - zr * di;  // z / z', the direction away from the set
    out.relief = (ur * lx + ui * ly) * inv_slope / std::sqrt(norm) * keep;
    return out;
}

bool JuliaSetScene::render(rgb_matrix::FrameCanvas* canvas)
{
    const auto look = look_->get().get();
    if (palette_ != static_cast<int>(look))
        build_palette(look);

    const auto elapsed = static_cast<float>(std::fmod(frame_context().elapsed_seconds, 36000.0));
    const float t = animate_params_->get() ? elapsed * move_speed_->get() : 0.0f;

    // Each look keeps the parameter c on a short closed path where the set has
    // one character, so it always moves and can never collapse into a blob.
    std::complex<float> c;
    float extent, turn;
    switch (look) {
        case JuliaLook::LAGOON:
            // Inside the period-3 bulb: rounded, connected "rabbit" lobes.
            c = {-0.1225f + 0.062f * std::cos(t * 1.1f), 0.7449f + 0.062f * std::sin(t * 1.1f)};
            extent = 1.22f;
            turn = 0.35f + 0.25f * std::sin(t * 0.31f);
            break;
        case JuliaLook::GALAXY:
            c = {-0.7269f + 0.010f * std::cos(t * 0.9f), 0.1889f + 0.010f * std::sin(t * 1.3f)};
            extent = 0.92f;
            turn = 0.7f + t * 0.35f;
            break;
        default: {
            // Just outside the main cardioid, where the arms wind into spirals.
            const float theta = 1.55f + 0.62f * std::sin(t * 0.55f + 0.4f);
            const float edge = 1.055f + 0.015f * std::sin(t * 0.8f + 1.3f);
            c = {edge * (0.5f * std::cos(theta) - 0.25f * std::cos(2.0f * theta)),
                 edge * (0.5f * std::sin(theta) - 0.25f * std::sin(2.0f * theta))};
            extent = 1.18f;
            turn = 0.5f + 0.35f * std::sin(t * 0.23f);
            break;
        }
    }

    const int W = matrix_width, H = matrix_height;
    const float pixel = 2.0f * extent / (static_cast<float>(std::min(W, H)) * std::max(0.1f, zoom_->get()));
    const float quality = render_quality_scale();
    const int max_iter = std::max(24, static_cast<int>(static_cast<float>(max_iterations_->get()) * (0.4f + 0.6f * quality)));
    const float ca = std::cos(turn) * pixel, sa = std::sin(turn) * pixel;
    const float phase = color_shift_->get() + elapsed * 0.012f;
    // The light stays at the upper left while the set turns.
    const float lx = (-0.62f * std::cos(turn) - 0.78f * std::sin(turn)), ly = (0.62f * std::sin(turn) - 0.78f * std::cos(turn));

    // J(c) is symmetric about its centre: half the panel is computed, the other
    // half is the same colour lit from the opposite side. At reduced quality
    // every other row is refreshed per frame; the set moves far less than a
    // pixel in that time.
    const int rows = (H + 1) / 2;
    const int interlace = quality < 0.85f && field_ > 0 ? 2 : 1;
    const auto put = [&](int x, int y, const Sample& s, float relief) {
        uint8_t* p = &frame_[static_cast<size_t>((y * W + x) * 3)];
        const float light = 0.88f + 0.40f * relief;
        const float shine = relief > 0.72f ? (relief - 0.72f) * 150.0f : 0.0f;
        for (size_t k = 0; k < 3; ++k) p[k] = static_cast<uint8_t>(std::clamp(s.color[k] * light + shine, 0.0f, 255.0f));
    };
    for (int y = interlace == 2 ? static_cast<int>(field_ & 1u) : 0; y < rows; y += interlace) {
        const float py = static_cast<float>(y) + 0.5f - 0.5f * static_cast<float>(H);
        for (int x = 0; x < W; ++x) {
            const float px = static_cast<float>(x) + 0.5f - 0.5f * static_cast<float>(W);
            Sample s = sample(px * ca + py * sa, py * ca - px * sa, c, max_iter, 1.0f / pixel, phase, lx, ly);
            if (s.fine && quality >= 0.85f) {
                const float qx = px + 0.5f, qy = py + 0.5f;
                const Sample other = sample(qx * ca + qy * sa, qy * ca - qx * sa, c, max_iter, 1.0f / pixel, phase, lx, ly);
                for (size_t k = 0; k < 3; ++k) s.color[k] = 0.5f * (s.color[k] + other.color[k]);
                s.relief = 0.5f * (s.relief + other.relief);
            }
            put(x, y, s, s.relief);
            put(W - 1 - x, H - 1 - y, s, -s.relief);
        }
    }
    ++field_;
    canvas->SetRGB(0, 0, W, H, frame_.data());
    wait_until_next_frame();
    return true;
}

Scenes::SceneDescriptor JuliaSetScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "fractal";
    d.tags = {"ambient", "fractal", "organic", "texture", "evolving"};
    d.intensity = 0.42f;
    d.motion = 0.30f;
    d.music_affinity = 0.16f;
    d.performance_cost = 0.72f;
    d.variants = {
        {"drift",
         "Fractal lagoon",
         "Rounded, connected lobes glowing in slow teal water",
         {{"look", "LAGOON"}, {"zoom", 1.0f}, {"move_speed", 0.07f}, {"max_iterations", 72}, {"animate_params", true}},
         {"calm", "texture", "organic"},
         0.30f,
         0.22f,
         0.08f,
         0.58f},
        {"vivid",
         "Fractal galaxy",
         "Magenta and orange spiral arms, slowly turning",
         {{"look", "GALAXY"},
          {"zoom", 1.0f},
          {"move_speed", 0.16f},
          {"max_iterations", 80},
          {"animate_params", true},
          {"color_shift", 0.16f}},
         {"vivid", "texture", "evolving"},
         0.58f,
         0.40f,
         0.18f,
         0.76f},
    };
    Scenes::set_off_by_default(d, {"vivid"});
    return d;
}

void JuliaSetScene::register_properties()
{
    look_->label("Look").description("Which family of Julia sets to wander through, with its own colours.").group("Appearance");
    zoom_->label("Zoom").group("Appearance");
    color_shift_->label("Colour shift").description("Where the colour bands start.").group("Appearance");
    max_iterations_->label("Detail").description("Most iterations per pixel; higher costs more.").group("Appearance");
    animate_params_->label("Animate").group("Motion");
    move_speed_->label("Speed").group("Motion").visible_if("animate_params", true);

    add_property(look_);
    add_property(zoom_);
    add_property(move_speed_);
    add_property(max_iterations_);
    add_property(animate_params_);
    add_property(color_shift_);
}

std::unique_ptr<Scene> JuliaSetSceneWrapper::create()
{
    return std::make_unique<JuliaSetScene>();
}
