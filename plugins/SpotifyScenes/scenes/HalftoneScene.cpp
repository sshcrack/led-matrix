#include "HalftoneScene.h"

#include <algorithm>
#include <cmath>

using namespace Scenes;
using namespace Scenes::ArtworkPaint;

SpotifyArtworkScene::ArtworkOptions HalftoneScene::artwork_options() const
{
    return {matrix_width, matrix_height, std::max(matrix_width, matrix_height), 16};
}

void HalftoneScene::build_screen(int W, int H, int dot, bool square)
{
    screen_w_ = W;
    screen_h_ = H;
    screen_dot_ = dot;
    screen_square_ = square;
    screen_.resize(static_cast<size_t>(W * H));
    // Dots sit on a 45 degree lattice of whole pixels, so all of them look the same.
    const float half = std::max(2.0f, std::round(dot * 0.7071f));
    pitch_ = square ? static_cast<float>(dot) : half * 1.4142f;
    const float mx = W * 0.5f, my = H * 0.5f;
    int rings = 0;
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            const float px = x + 0.5f - mx, py = y + 0.5f - my;
            float cx, cy, bevel = 0.0f;
            if (square) {
                cx = (std::floor(px / dot) + 0.5f) * dot;
                cy = (std::floor(py / dot) + 0.5f) * dot;
                const float ex = px - cx, ey = py - cy, edge = dot * 0.5f - 2.0f;
                if (std::max(std::fabs(ex), std::fabs(ey)) > edge)
                    bevel = -ex - ey > 0.0f ? 1.0f : -1.0f;
            }
            else {
                const float u = std::round((px + py) / (2.0f * half)), v = std::round((px - py) / (2.0f * half));
                cx = (u + v) * half;
                cy = (u - v) * half;
            }
            const float qx = px - cx, qy = py - cy;
            const float dist = square ? std::max(std::fabs(qx), std::fabs(qy)) : std::sqrt(qx * qx + qy * qy);
            const int ring = static_cast<int>(std::sqrt(cx * cx + cy * cy));
            rings = std::max(rings, ring + 1);
            screen_[static_cast<size_t>(y * W + x)] = {dist, bevel, ring};
        }
    ripple_.assign(static_cast<size_t>(rings), 0.0f);
    wave_ = wipe_ = ripple_;
}

void HalftoneScene::separate(const Artwork& art, std::vector<Ink>& out, int W, int H) const
{
    out.resize(static_cast<size_t>(W * H));
    const int S = art.cover_size;
    float lo = 1.0f, hi = 0.0f;
    for (const auto& c : art.cover) {
        lo = std::min(lo, value_of(c));
        hi = std::max(hi, value_of(c));
    }
    const float span = std::max(0.15f, hi - lo);
    // Shadows are printed in a deep version of the cover's darkest accent instead of black.
    const Rgb shadow = *std::min_element(art.accent.begin(), art.accent.end(), [](Rgb a, Rgb b) { return luma(a) < luma(b); });
    const int dot = screen_dot_;
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            const auto at = [&](int px, int py) {
                return art.cover[static_cast<size_t>(std::clamp(py + (S - H) / 2, 0, S - 1) * S + std::clamp(px + (S - W) / 2, 0, S - 1))];
            };
            Rgb c = at(x, y);
            if (screen_square_) {
                // A tile is one glaze: mostly its average, with a trace of the picture in it.
                const int tx = W / 2 + static_cast<int>(std::floor((x + 0.5f - W * 0.5f) / dot)) * dot;
                const int ty = H / 2 + static_cast<int>(std::floor((y + 0.5f - H * 0.5f) / dot)) * dot;
                Rgb sum{};
                for (int j = 0; j < 4; ++j)
                    for (int i = 0; i < 4; ++i) sum = sum + at(tx + (2 * i + 1) * dot / 8, ty + (2 * j + 1) * dot / 8);
                c = mix(sum * (1.0f / 16.0f), c, 0.38f);
            }
            const float v = std::clamp((value_of(c) - lo) / span, 0.0f, 1.0f);
            const float l = luma(c) * 255.0f;
            const Rgb rich{std::max(0.0f, l + (c.r - l) * 1.25f), std::max(0.0f, l + (c.g - l) * 1.25f),
                           std::max(0.0f, l + (c.b - l) * 1.25f)};
            const Rgb light = rich * (std::min(1.0f, value_of(c) * 1.14f + 0.07f) / std::max(value_of(rich), 0.04f));
            out[static_cast<size_t>(y * W + x)] = {light + shadow * (0.10f * (1.0f - v)), rich * 0.40f + shadow * 0.055f, v};
        }
}

void HalftoneScene::draw(rgb_matrix::FrameCanvas* canvas, float dt)
{
    const int W = canvas->width(), H = canvas->height();
    const auto& art = current();
    const Artwork* prev = previous();
    const int dot = std::clamp(dot_size->get(), 3, 12);
    const bool square = square_dots->get();
    const bool rebuild = W != screen_w_ || H != screen_h_ || dot != screen_dot_ || square != screen_square_;
    if (rebuild)
        build_screen(W, H, dot, square);
    if (rebuild || ink_track_ != art.track_id) {
        ink_track_ = art.track_id;
        std::swap(prev_ink_, ink_);
        separate(art, ink_, W, H);
        if (prev && (rebuild || prev_ink_.size() != ink_.size()))
            separate(*prev, prev_ink_, W, H);
    }

    // Rings from the centre on beats.
    if (beat_ && ripple_strength->get() > 0.0f) {
        ripples_.push_back(0.0f);
        if (ripples_.size() > 4)
            ripples_.erase(ripples_.begin());
    }
    for (auto& age : ripples_) age += dt;
    std::erase_if(ripples_, [](float age) { return age > 2.5f; });
    const float max_d = 0.5f * std::sqrt(static_cast<float>(W * W + H * H));
    const float speed = max_d / 1.3f, ring_w = pitch_ * 1.7f;
    for (size_t r = 0; r < ripple_.size(); ++r) {
        const float d = static_cast<float>(r);
        float ripple = 0.0f;
        for (const float age : ripples_) {
            const float off = (d - age * speed) / ring_w;
            if (std::fabs(off) < 2.5f)
                ripple += std::exp(-off * off - age / 1.0f);
        }
        ripple_[r] = ripple * ripple_strength->get();
        wave_[r] = 1.0f + 0.16f * breathing->get() * std::sin(time_ * 0.9f - d * 0.09f) * (0.6f + 0.6f * level_) + 0.42f * ripple_[r];
        // A new cover grows out of the dots, from the centre outwards.
        const float t = std::clamp(transition() * 1.9f - d / max_d * 0.9f, 0.0f, 1.0f);
        wipe_[r] = smooth01(t) * pitch_ * 0.80f;
    }

    const float deep_gain = 0.80f + background_glow->get() * (1.4f + 0.8f * level_);
    const float full = pitch_ * (square ? 0.5f : 0.56f);
    const auto print = [&](const Ink& ink, const ScreenPixel& s, float ripple, float wave) {
        if (square) {
            const float cov = std::clamp(full * std::min(1.0f, 0.86f * wave) - s.dist + 0.35f, 0.0f, 1.0f);
            const float gain = 0.88f + 0.55f * ripple + (s.bevel > 0.0f ? 0.20f : s.bevel < 0.0f ? -0.26f : 0.0f);
            return mix(ink.deep * (0.5f * deep_gain), ink.light * gain, cov);
        }
        const float radius = full * (0.26f + 0.72f * std::sqrt(ink.tone)) * wave;
        const float cov = std::clamp(radius - s.dist + 0.5f, 0.0f, 1.0f);
        return mix(ink.deep * deep_gain, ink.light * (1.0f + 0.45f * ripple), cov);
    };
    for (size_t i = 0; i < screen_.size(); ++i) {
        const auto& s = screen_[i];
        const auto r = static_cast<size_t>(s.ring);
        if (prev && wipe_[r] < pitch_ * 0.79f) {
            const Rgb before = print(prev_ink_[i], s, ripple_[r], wave_[r]);
            const float in = std::clamp(wipe_[r] - s.dist + 0.5f, 0.0f, 1.0f);
            frame_[i] = in > 0.0f && wipe_[r] > 0.0f ? mix(before, print(ink_[i], s, 0.3f, 1.0f), in) : before;
        }
        else
            frame_[i] = print(ink_[i], s, ripple_[r], wave_[r]);
    }
    present(canvas);
}

void HalftoneScene::register_properties()
{
    add_property(dot_size);
    add_property(ripple_strength);
    add_property(breathing);
    add_property(background_glow);
    add_property(square_dots);
    add_property(scene_weight_if_new_song);
}

SceneDescriptor HalftoneScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "album-art";
    d.tags = {"music", "media", "album-art", "spotify", "audio-reactive", "pixel-art", "graphic"};
    d.intensity = 0.42f;
    d.motion = 0.40f;
    d.music_affinity = 1.0f;
    d.performance_cost = 0.22f;
    d.variants = {
        {"fine",
         "Fine print",
         "Small dots that keep the artwork recognisable, soft beat rings",
         {{"dot_size", 4}, {"ripple_strength", 0.35f}, {"background_glow", 0.08f}},
         {"album-art", "calm"},
         0.34f,
         0.30f,
         1.0f,
         0.24f},
        {"tiles",
         "Pixel tiles",
         "A mosaic of large glazed tiles that light up in rings with every beat",
         {{"dot_size", 9}, {"square_dots", true}, {"ripple_strength", 0.8f}, {"breathing", 0.6f}},
         {"pixel-art", "energetic"},
         0.55f,
         0.52f,
         1.0f,
         0.22f},
    };
    return d;
}

std::unique_ptr<Scene> HalftoneSceneWrapper::create()
{
    return std::make_unique<HalftoneScene>();
}
