// The "Listening room" look of the cover-only scene (`listening_room`).
#include <algorithm>
#include <cmath>

#include "CoverOnlyScene.h"
#include "shared/matrix/painter/Draw.h"

using namespace Scenes;
using namespace Scenes::ArtworkPaint;

void CoverOnlyScene::build_room(int W, int H, int horizon, int lip)
{
    room_w_ = W;
    room_h_ = H;
    horizon_ = horizon;
    lip_ = lip;
    room_.resize(static_cast<size_t>(W * H));
    const float s = std::min(W, H) / 128.0f;
    const int pitch = std::max(3, static_cast<int>(std::round(6.0f * s)));
    const auto noise = [](int x, int y) {
        return Painting::hash01(static_cast<uint32_t>(x + 4096) * 73856093U ^ static_cast<uint32_t>(y + 4096) * 19349663U);
    };
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            Rgb c;
            if (y < horizon) {
                // Wall of round wooden slats with dark gaps, each slat a slightly different board.
                const int k = x + pitch * 64 - W / 2 + pitch / 2, slat = k / pitch, in = k % pitch;
                const float board = 0.84f + 0.26f * noise(slat, 7);
                const float grain = 0.93f + 0.14f * noise(slat * 31 + in, static_cast<int>((y / s + 40.0f * noise(slat, in)) / 9.0f));
                const float round = in == 0 ? 0.20f : in == 1 ? 1.12f : in == pitch - 1 ? 0.62f : 0.92f;
                c = Rgb{1.0f, 0.90f, 0.80f} * (board * grain * round);
            }
            else if (y < lip) {
                // Polished top, seen flat: long grain, a bright line where it meets the wall.
                const float grain = 0.84f + 0.28f * noise(static_cast<int>(x / (11.0f * s) + 7.0f * noise(3, y)), y);
                c = Rgb{0.95f, 0.66f, 0.45f} * (grain * (y == horizon ? 0.45f : 1.0f));
            }
            else {
                const float grain = 0.88f + 0.2f * noise(static_cast<int>(x / (17.0f * s) + 5.0f * noise(5, y)), y);
                c = Rgb{0.72f, 0.46f, 0.30f} * (grain * (y == lip ? 2.1f : 0.62f));
            }
            room_[static_cast<size_t>(y * W + x)] = c;
        }
}

void CoverOnlyScene::draw_room(rgb_matrix::FrameCanvas* canvas, float dt)
{
    const int W = canvas->width(), H = canvas->height();
    const auto& art = current();
    const Artwork* prev = previous();
    const float t = transition(), fade = prev ? stage(t, 0.10f, 0.80f) : 1.0f;
    const float s = std::min(W, H) / 128.0f;
    const float beat_light = pulse_ * beat_pulse_strength->get();

    // --- where things stand -----------------------------------------------------
    const int size = art.cover_size;
    const int free = std::max(0, H - size);
    const int bar_h = show_progress->get() ? std::clamp(progress_bar_height->get(), 1, std::max(1, H / 8)) : 0;
    const int foot = H - std::max(bar_h > 0 ? std::min(free, bar_h + 1) : 0, static_cast<int>(std::round(free * 0.62f)));
    const int top = foot - size, left = (W - size) / 2;
    const int face =
        free < 12 * s ? bar_h : std::max(bar_h + static_cast<int>(3 * s), static_cast<int>(std::round(std::min(9.0f * s, free * 0.24f))));
    const int lip = std::max(foot, H - face);
    const int horizon = std::min(lip, foot - static_cast<int>(std::round(std::min(4.0f * s, free * 0.15f))));
    if (W != room_w_ || H != room_h_ || horizon != horizon_ || lip != lip_)
        build_room(W, H, horizon, lip);
    const float cx = W * 0.5f, cy = top + size * 0.5f, half = size * 0.5f;

    // --- the music, as one loop of light around the cover ----------------------------
    constexpr int Segments = 48;
    if (aura_.size() != Segments) {
        aura_.assign(Segments, 0.3f);
        aura_peak_.assign(Segments, 0.1f);
    }
    for (int i = 0; i < Segments; ++i) {
        // Mirror left/right; bass at the bottom, treble at the top.
        const float m = 1.0f - std::fabs(static_cast<float>(i) / Segments * 2.0f - 1.0f);
        float target = 0.0f;
        if (spectrum_aura->get()) {
            if (live_ && !spectrum_.empty()) {
                // Skip the (often empty) lowest bins; normalise each segment against its own
                // slowly decaying peak so every part moves.
                const auto bin = std::min(spectrum_.size() - 1, static_cast<size_t>((0.03f + m * 0.75f) * spectrum_.size()));
                const float v = spectrum_[bin];
                auto& pk = aura_peak_[static_cast<size_t>(i)];
                pk = std::max({v, pk * std::exp(-dt / 5.0f), 0.05f});
                target = std::pow(std::clamp(v / pk, 0.0f, 1.0f), 1.6f);
            }
            else
                target = 0.35f + 0.25f * std::sin(time_ * 1.3f + m * 6.0f) * std::sin(time_ * 0.7f + m * 21.0f) + 0.4f * pulse_;
        }
        auto& a = aura_[static_cast<size_t>(i)];
        a += (target - a) * (1.0f - std::exp(-dt / (target > a ? 0.06f : 0.30f)));
    }

    // --- light on the room -------------------------------------------------------------
    // The cover glows onto the wall in the colours of its nearest edge, and lamps behind the
    // sideboard send a column of light up the slats for every part of the spectrum.
    {
        const int Step = render_quality_scale() >= 0.8f ? 2 : 4;
        const int gw = W / Step + 2, gh = H / Step + 2;
        grid_.resize(static_cast<size_t>(gw * gh));
        const float a = time_ * 0.16f * background_motion->get();
        const float brightness = background_brightness->get() / 42.0f;
        const float nearness = (0.16f + 0.9f * cover_border_glow_intensity->get()) * (0.80f + 0.4f * level_ + 1.6f * beat_light);
        const float reach = (15.0f + 8.0f * level_) * s;
        for (int gx = 0; gx < gw; ++gx) {
            const float x = static_cast<float>(gx * Step), dx = std::max(0.0f, std::fabs(x - cx) - half);
            const float m = std::clamp(std::fabs(x - cx) / (W * 0.5f), 0.0f, 0.999f);  // bass in the middle
            const float level = aura_[static_cast<size_t>(m * 0.5f * Segments)];
            const float rise = (0.10f + 0.80f * level) * horizon;
            Rgb column = sample_accent(art, 0.10f + 0.75f * m + 0.03f * a);
            if (prev)
                column = mix(sample_accent(*prev, 0.10f + 0.75f * m), column, fade);
            for (int gy = 0; gy < gh; ++gy) {
                const float y = static_cast<float>(gy * Step), dy = std::max(0.0f, std::fabs(y - cy) - half);
                const float u = 0.5f + (x - cx) / size, v = 0.5f + (y - cy) / size;
                const float su = std::clamp(u, 0.08f, 0.92f) + 0.07f * std::sin(v * 5.0f + a * 1.3f);
                const float sv = std::clamp(v, 0.08f, 0.92f) + 0.07f * std::sin(u * 4.3f - a * 1.1f + 1.7f);
                Rgb c = as_light(sample_bilinear(art.backdrop, art.backdrop_size, su, sv));
                if (prev)
                    c = mix(as_light(sample_bilinear(prev->backdrop, prev->backdrop_size, su, sv)), c, fade);
                const float d = std::sqrt(dx * dx + dy * dy);
                Rgb light = c * (0.13f + nearness * std::exp(-d / reach));
                const float up = horizon - y;
                if (up > -2.0f && spectrum_aura->get()) {
                    const float over = std::max(0.0f, up - rise);
                    light = light + column * ((0.16f + 0.42f * level) * std::exp(-over / (9.0f * s)) *
                                              (0.55f + 0.45f * std::exp(-up / (40.0f * s))));
                }
                else if (up <= -2.0f)
                    light = light * 0.80f + column * 0.12f + Rgb{34, 28, 22};
                grid_[static_cast<size_t>(gy * gw + gx)] = light * brightness;
            }
        }
        const float inv = 1.0f / static_cast<float>(Step);
        const int hide_x1 = left + size - 1;
        for (int y = 0; y < H; ++y) {
            const int gy = y / Step;
            const float fy = (y - gy * Step) * inv;
            const Rgb* r0 = &grid_[static_cast<size_t>(gy * gw)];
            const Rgb* r1 = r0 + gw;
            const bool hidden = !prev && y >= top && y < foot;
            for (int x = 0; x < W; ++x) {
                if (hidden && x >= left && x <= hide_x1) {
                    x = hide_x1;
                    continue;
                }
                const int gx = x / Step;
                const float fx = (x - gx * Step) * inv;
                const auto i = static_cast<size_t>(y * W + x);
                frame_[i] = multiply(mix(mix(r0[gx], r0[gx + 1], fx), mix(r1[gx], r1[gx + 1], fx), fy), room_[i]);
            }
        }
    }

    // --- dust in the light, stirred up on beats ------------------------------------------
    if (beat_sparkles->get() && beat_ && horizon > 0) {
        const int count = 2 + static_cast<int>(level_ * 4.0f);
        for (int i = 0; i < count; ++i) {
            const bool right = random01() > 0.5f;
            const float beside = random01() * (W * 0.5f - half * 0.9f);
            sparkles_.push_back({right ? W - 1 - beside : beside, horizon * (0.25f + 0.75f * random01()), (random01() - 0.5f) * 4.0f,
                                 -(4.0f + random01() * 7.0f) * s, 0.0f, 1.8f + random01() * 1.8f,
                                 static_cast<int>(random01() * art.accent.size()) % static_cast<int>(art.accent.size())});
        }
    }
    for (auto& p : sparkles_) {
        p.life += dt;
        p.x += (p.vx + 2.0f * std::sin(time_ * 1.1f + p.max_life * 9.0f)) * dt;
        p.y += p.vy * dt;
    }
    std::erase_if(sparkles_, [](const Sparkle& p) { return p.life >= p.max_life; });
    if (sparkles_.size() > 48)
        sparkles_.erase(sparkles_.begin(), sparkles_.begin() + static_cast<long>(sparkles_.size() - 48));
    for (const auto& p : sparkles_) {
        const float a = std::sin(Pi * p.life / p.max_life) * 0.75f;
        const Rgb col = mix(art.accent[static_cast<size_t>(p.color)], Rgb{255, 240, 215}, 0.4f);
        const int x0 = static_cast<int>(std::floor(p.x)), y0 = static_cast<int>(std::floor(p.y));
        const float fx = p.x - x0, fy = p.y - y0;
        for (int k = 0; k < 4; ++k) {
            const int x = x0 + (k & 1), y = y0 + (k >> 1);
            if (x < 0 || y < 0 || x >= W || y >= horizon)
                continue;
            const float w = ((k & 1) ? fx : 1.0f - fx) * ((k >> 1) ? fy : 1.0f - fy);
            auto& px = frame_[static_cast<size_t>(y * W + x)];
            px = px + col * (a * w);
        }
    }

    // --- sleeves: always copied pixel by pixel, so the artwork stays crisp ----------------
    // Every few seconds a soft reflection crosses the shrink wrap.
    const float gloss = std::fmod(time_, 11.0f) / 2.2f * (2.6f * size) - 0.3f * size;
    const auto draw_sleeve = [&](const Artwork& c, int ox) {
        const int S = c.cover_size, x0 = (W - S) / 2 + ox, y0 = foot - S;
        for (int x = std::max(0, x0 - 3); x < std::min(W, x0 + S + 3); ++x) {
            const int sx = x - x0;
            if (sx < 0 || sx >= S) {
                // Soft shadow on both sides, where the sleeve stands on the wood.
                const float k = 0.30f + 0.15f * (sx < 0 ? -sx - 1 : sx - S);
                for (int y = std::max(0, y0 + 1); y < std::min(H, foot + 1); ++y) {
                    auto& p = frame_[static_cast<size_t>(y * W + x)];
                    p = p * (y >= horizon ? k : 0.55f + 0.5f * k);
                }
                continue;
            }
            for (int y = std::max(0, y0); y < std::min(H, foot); ++y) {
                const int sy = y - y0;
                Rgb col = c.cover[static_cast<size_t>(sy * S + sx)];
                const float g = std::fabs(sx + sy * 0.6f - gloss) / (0.10f * S);
                if (g < 1.0f)
                    col = col + Rgb{255, 255, 255} * (0.13f * (1.0f - g) * (1.0f - g));
                // Cardboard edge: light along the top and left, dark at the right and bottom.
                if (sy == 0 || sx == 0)
                    col = mix(col, Rgb{235, 232, 226}, 0.38f);
                else if (sx == S - 1 || sy == S - 1)
                    col = col * 0.55f;
                frame_[static_cast<size_t>(y * W + x)] = col;
            }
            // Mirrored in the polish, fading towards the viewer.
            const float depth = std::max(1.0f, static_cast<float>(lip - foot));
            for (int y = foot; y < std::min(H, lip); ++y) {
                const int sy = S - 1 - (y - foot);
                if (sy < 1)
                    break;
                const float k = y == foot ? 0.0f : 0.62f * (1.0f - 0.72f * (y - foot) / depth);
                const Rgb r = mix(c.cover[static_cast<size_t>(sy * S + sx)], c.cover[static_cast<size_t>((sy - 1) * S + sx)], 0.5f);
                auto& p = frame_[static_cast<size_t>(y * W + x)];
                p = p * (y == foot ? 0.2f : 0.55f) + r * k;
            }
        }
    };
    if (prev) {
        // Both travel together: the next record pushes the old one off the board.
        const float travel = (W + size) * 0.5f + 5.0f * s;
        const float e = smooth01(t / 0.92f);
        draw_sleeve(*prev, static_cast<int>(std::round(-travel * e)));
        draw_sleeve(art, static_cast<int>(std::round(travel * (1.0f - e))));
    }
    else
        draw_sleeve(art, 0);

    // --- progress: a strip of light in the front edge ----------------------------------------
    if (bar_h > 0) {
        const float filled = progress() * W;
        const int bar_top = std::max(foot, H - bar_h - (face - bar_h) / 3);
        for (int x = 0; x < W; ++x) {
            const float on = std::clamp(filled - x, 0.0f, 1.0f);
            Rgb col = sample_accent(art, 0.15f + 0.7f * static_cast<float>(x) / W);
            if (prev)
                col = mix(sample_accent(*prev, 0.15f + 0.7f * static_cast<float>(x) / W), col, fade);
            const float head = std::exp(-std::fabs(filled - x) / (2.5f * s)) * (0.6f + 0.4f * pulse_);
            for (int y = std::max(lip, bar_top - 3); y < H; ++y) {
                auto& p = frame_[static_cast<size_t>(y * W + x)];
                if (y >= bar_top && y < bar_top + bar_h)
                    p = mix(p * 0.25f, col * 0.85f + Rgb{255, 255, 255} * (0.45f * head), on);
                else
                    p = p + col * (0.16f * on + 0.10f * head);  // light spilling onto the wood
            }
        }
    }
    present(canvas);
}
