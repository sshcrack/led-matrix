#include "CoverEqualizerScene.h"

#include <algorithm>
#include <array>
#include <cmath>

using namespace Scenes;
using namespace Scenes::ArtworkPaint;

SpotifyArtworkScene::ArtworkOptions CoverEqualizerScene::artwork_options() const
{
    // Full-bleed: a square cover as large as the longer side, centre-cropped.
    return {matrix_width, matrix_height, std::max(matrix_width, matrix_height), 16};
}

void CoverEqualizerScene::on_track_changed()
{
    // The unlit print: the artwork's own light and dark, stretched so murky covers still
    // read, with a touch of the deep and bright accents and as cool as a room at night.
    prev_night_ = std::move(night_);
    const auto& art = current();
    night_.resize(art.cover.size());
    float lo = 1.0f, hi = 0.0f;
    for (const auto& c : art.cover) {
        lo = std::min(lo, luma(c));
        hi = std::max(hi, luma(c));
    }
    const float span = std::max(0.12f, hi - lo);
    const auto [deep, bright] = std::minmax_element(art.accent.begin(), art.accent.end(), [](Rgb a, Rgb b) { return luma(a) < luma(b); });
    for (size_t i = 0; i < night_.size(); ++i) {
        const float l = std::clamp((luma(art.cover[i]) - lo) / span, 0.0f, 1.0f);
        night_[i] = multiply(mix(mix(*deep * 0.16f, *bright, l), art.cover[i], 0.72f), Rgb{0.80f, 0.82f, 1.15f});
    }
}

void CoverEqualizerScene::draw(rgb_matrix::FrameCanvas* canvas, float dt)
{
    const int W = canvas->width(), H = canvas->height();
    const auto& art = current();
    const Artwork* prev = previous();
    const int N = std::clamp(bands->get(), 6, std::max(6, W / 2));
    follow_bands(level_bands_, band_peak_, N, dt, responsiveness->get());
    cap_.resize(static_cast<size_t>(N), 0.0f);
    cap_hold_.resize(static_cast<size_t>(N), 0.0f);

    const float dim = dim_level->get() * 1.25f;
    const int gap = std::clamp(band_gap->get(), 0, 3);
    const bool mirrored = mirror->get();
    const float span = mirrored ? H * 0.5f : static_cast<float>(H);
    const float px = std::max(1.0f, std::min(W, H) / 128.0f);
    // Light of a tube on the print above it, by half pixels.
    std::array<float, 64> falloff;
    for (size_t i = 0; i < falloff.size(); ++i) falloff[i] = std::exp(-0.5f * i / 7.0f) * (0.34f + 0.30f * pulse_);
    for (int b = 0; b < N; ++b) {
        const auto i = static_cast<size_t>(b);
        // Never empty: a tube always holds some of the artwork.
        float level = 0.14f + 0.80f * level_bands_[i];
        // New track: tube after tube fills with the new cover, then sinks to the music.
        float fill = 1.0f;
        if (prev) {
            const float t = transition() - 0.18f * static_cast<float>(b) / N;
            fill = stage(t, 0.0f, 0.42f);
            level = std::max(level, 1.04f * (1.0f - stage(t, 0.50f, 0.82f)));
        }
        if (level >= cap_[i]) {
            cap_[i] = level;
            cap_hold_[i] = 0.35f;
        }
        else if ((cap_hold_[i] -= dt) <= 0.0f)
            cap_[i] = std::max(level, cap_[i] - dt * 0.45f);

        const int x0 = b * W / N, x1 = (b + 1) * W / N;
        const float width = static_cast<float>(x1 - x0 - gap), mid = x0 + width * 0.5f, radius = width * 0.5f;
        const float old_h = level * span, h = prev ? fill * span * 1.04f : level * span;
        const bool filling = prev && fill < 1.0f;
        const float shown = prev && !filling ? level * span : h;
        const float cap_h = cap_[i] * span + 2.0f * px;
        const Rgb accent = sample_accent(art, 0.1f + 0.8f * static_cast<float>(b) / N + time_ * 0.01f);
        for (int x = x0; x < x1; ++x) {
            // Round glass: dark sides, a bright line left of the middle.
            const float u = std::clamp((x + 0.5f - mid) / std::max(1.0f, radius), -1.0f, 1.0f);
            const bool between = x + 0.5f > x0 + width;
            const float body = width < 3.0f ? 1.0f : 1.0f - 0.34f * u * u * u * u;
            const float shine = width < 5.0f ? 0.0f : std::clamp(1.0f - std::fabs(u + 0.5f) * radius * 0.9f, 0.0f, 1.0f) * 0.20f;
            const float dome = width < 4.0f ? 0.0f : (1.0f - std::sqrt(1.0f - 0.92f * u * u)) * std::min(radius, 5.0f * px);
            const int sx = std::clamp(x + (art.cover_size - W) / 2, 0, art.cover_size - 1);
            for (int y = 0; y < H; ++y) {
                const float above = mirrored ? std::fabs(y + 0.5f - H * 0.5f) : H - y - 0.5f;
                const int sy = std::clamp(y + (art.cover_size - H) / 2, 0, art.cover_size - 1);
                const auto k = static_cast<size_t>(sy * art.cover_size + sx);
                const bool old = filling && above > shown - dome;
                const Rgb real = old ? prev->cover[k] : art.cover[k];
                // The tube's light falls on the print right above it.
                const float over = above - shown + dome;
                const auto reach = static_cast<size_t>(std::max(0.0f, over) * 2.0f / px);
                const float spill = reach < falloff.size() ? falloff[reach] : 0.0f;
                Rgb out = (old ? prev_night_[k] : night_[k]) * (dim * (between ? 0.55f : 1.0f) + spill * 0.7f) + accent * (spill * 0.16f);
                const float lit = between ? 0.0f : std::clamp((old ? old_h : shown) - dome - above + 0.5f, 0.0f, 1.0f);
                if (lit > 0.0f) {
                    Rgb tube = real * (body * (0.94f + 0.08f * pulse_)) + Rgb{255, 255, 255} * (shine * (0.35f + value_of(real))) +
                               accent * (0.07f * body);
                    const float rim = over + 2.2f * px;  // the glowing surface at the top
                    if (!old && rim > 0.0f)
                        tube = mix(tube, accent * 0.6f + Rgb{110, 110, 110}, std::min(0.75f, rim / (2.2f * px)));
                    out = mix(out, tube, lit);
                }
                if (peak_caps->get() && !between && !filling) {
                    const float off = std::fabs(above - cap_h - 0.5f * px);
                    if (off < 4.0f * px && over > 0.0f) {
                        const float inner = std::fabs(u) * radius < radius - 0.6f ? 1.0f : 0.45f;
                        out = off < 0.8f * px ? mix(out, accent * 0.85f + Rgb{40, 40, 40}, 0.95f * inner)
                                              : out + accent * (0.14f * (1.0f - off / (4.0f * px)));
                    }
                }
                frame_[static_cast<size_t>(y * W + x)] = out;
            }
        }
    }
    present(canvas);
}

void CoverEqualizerScene::register_properties()
{
    add_property(bands);
    add_property(dim_level);
    add_property(mirror);
    add_property(peak_caps);
    add_property(band_gap);
    add_property(responsiveness);
    add_property(scene_weight_if_new_song);
}

SceneDescriptor CoverEqualizerScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "album-art";
    d.tags = {"music", "media", "album-art", "spotify", "audio-reactive", "spectrum", "energetic"};
    d.intensity = 0.62f;
    d.motion = 0.62f;
    d.music_affinity = 1.0f;
    d.performance_cost = 0.25f;
    d.variants = {
        {"mirror",
         "Mirrored",
         "Glass tubes open from the middle of the cover in both directions",
         {{"mirror", true}, {"bands", 20}, {"dim_level", 0.24f}},
         {"spectrum", "energetic"},
         0.66f,
         0.66f,
         1.0f,
         0.25f},
        {"wide",
         "Wide bands",
         "Eight broad tubes in front of a brighter print, gentle and slow",
         {{"bands", 8}, {"dim_level", 0.40f}, {"band_gap", 2}, {"responsiveness", 0.6f}, {"peak_caps", false}},
         {"calm", "album-art"},
         0.40f,
         0.38f,
         1.0f,
         0.24f},
    };
    return d;
}

std::unique_ptr<Scene> CoverEqualizerSceneWrapper::create()
{
    return std::make_unique<CoverEqualizerScene>();
}
