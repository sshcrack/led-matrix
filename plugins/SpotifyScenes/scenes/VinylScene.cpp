#include "VinylScene.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "shared/matrix/painter/Draw.h"

using namespace Scenes;
using namespace Scenes::ArtworkPaint;

namespace {
constexpr float DiscFraction = 0.445f;  // disc radius relative to the shorter side
constexpr float LightAngle = -2.35f;   // fixed light from the upper left
constexpr float SpindleR = 0.034f;

float label_fraction(int percent)
{
    return std::clamp(percent, 30, 100) / 100.0f;
}

float noise(int x, int y)
{
    return Painting::hash01(static_cast<uint32_t>(x + 4096) * 73856093U ^ static_cast<uint32_t>(y + 4096) * 19349663U);
}
}  // namespace

SpotifyArtworkScene::ArtworkOptions VinylScene::artwork_options() const
{
    const float radius = std::min(matrix_width, matrix_height) * DiscFraction;
    const int size = std::max(8, static_cast<int>(std::round(2.0f * radius * label_fraction(label_percent->get()))));
    return {matrix_width, matrix_height, size, 20};
}

void VinylScene::on_track_changed()
{
    // The next record is laid down with its picture upright.
    prev_angle_ = angle_;
    angle_ = 0.0f;
}

void VinylScene::build_geometry(int W, int H)
{
    disc_w_ = W;
    disc_h_ = H;
    unit_ = std::min(W, H) / 128.0f;
    radius_ = std::min(W, H) * DiscFraction;
    // A little left and down, which leaves the upper right corner to the tonearm.
    cx_ = W * 0.5f - (W > H ? std::min(radius_ * 0.25f, (W - H) * 0.5f) : 3.0f * unit_);
    cy_ = H * 0.5f + 2.5f * unit_;
    pivot_x_ = W > H ? std::min(cx_ + radius_ * 1.05f, W - 13.0f * unit_) : W - 13.0f * unit_;
    pivot_y_ = 14.0f * unit_;
    disc_.clear();
    rim_.clear();
    inside_.assign(static_cast<size_t>(W * H), 0);
    const float rim_in = radius_ + 0.6f * unit_, rim_out = radius_ + 3.6f * unit_;
    const float dots = std::round(2.0f * Pi * radius_ / 5.0f);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            const float px = x + 0.5f - cx_, py = y + 0.5f - cy_;
            const float dist = std::sqrt(px * px + py * py);
            const float theta = std::atan2(py, px);
            const float facing = std::cos(theta - LightAngle);
            const float on_rim = std::clamp(dist - rim_in + 0.5f, 0.0f, 1.0f) * std::clamp(rim_out - dist + 0.5f, 0.0f, 1.0f);
            if (on_rim > 0.0f)
                rim_.push_back({y * W + x, theta / (2.0f * Pi) * dots, on_rim, 0.62f + 0.38f * std::fabs(facing) * facing});
            const float edge = std::clamp(radius_ - dist + 0.5f, 0.0f, 1.0f);
            if (edge <= 0.0f)
                continue;
            const float r = dist / radius_;
            // Grooves: a fine concentric relief with a few quiet gaps between "tracks".
            float groove = 0.5f + 0.5f * std::sin(dist * 1.9f + 1.6f * std::sin(r * 23.0f));
            for (const float gap : {0.58f, 0.71f, 0.84f}) groove *= std::clamp(std::fabs(r - gap) / 0.014f, 0.0f, 1.0f);
            // Two opposite light wedges that stay put while the record turns.
            const float w = std::fabs(facing);
            const float wedge = 0.72f * std::pow(w, 26.0f) + 0.28f * std::pow(w, 5.0f);
            const float sheen = wedge * std::clamp((r - 0.10f) / 0.35f, 0.0f, 1.0f) * (facing > 0.0f ? 1.0f : 0.7f);
            disc_.push_back({y * W + x, px / radius_, py / radius_, r, groove, sheen, edge});
            if (edge >= 1.0f)
                inside_[static_cast<size_t>(y * W + x)] = 1;
        }
    paint_deck(W, H);
}

void VinylScene::paint_deck(int W, int H)
{
    const float s = unit_;
    Painting::Canvas art;
    art.resize(W, H);
    // --- walnut plinth: long grain with darker streaks and two cathedral figures ---
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            const float u = x / s, v = y / s;
            const float bend = 5.0f * std::sin(u * 0.028f + 0.6f) + 2.0f * std::sin(u * 0.071f + v * 0.03f);
            const float ring = std::sin((v + bend) * 0.62f + 1.7f * std::sin((v + bend) * 0.17f));
            const float pore = noise(static_cast<int>(u / 7.0f + noise(0, y) * 9.0f), y);
            const float tone = 0.62f + 0.20f * ring + 0.22f * (pore - 0.5f);
            // Room light from the upper left.
            const float light = 1.22f - 0.62f * (u + v) / 256.0f;
            art.set(x, y, {0.56f * tone * light, 0.285f * tone * light, 0.135f * tone * light});
        }
    // Bevelled edges of the plinth.
    const int bevel = std::max(1, static_cast<int>(std::round(1.4f * s)));
    for (int k = 0; k < bevel; ++k) {
        for (int x = k; x < W - k; ++x) {
            art.blend(x, k, {1.0f, 0.78f, 0.50f}, 0.42f);
            art.blend(x, H - 1 - k, {0, 0, 0}, 0.60f);
        }
        for (int y = k; y < H - k; ++y) {
            art.blend(k, y, {1.0f, 0.78f, 0.50f}, 0.30f);
            art.blend(W - 1 - k, y, {0, 0, 0}, 0.52f);
        }
    }
    // --- platter: shadow in the wood, dark well, slipmat -----------------------------
    for (int i = 5; i > 0; --i)
        art.ellipse(cx_ + 1.6f * s, cy_ + 2.2f * s, radius_ + (3.0f + i) * s, radius_ + (3.0f + i) * s, 0, {0, 0, 0}, 0.17f);
    art.ellipse(cx_, cy_, radius_ + 4.6f * s, radius_ + 4.6f * s, 0, {0.02f, 0.02f, 0.025f});
    art.ellipse(cx_, cy_, radius_, radius_, 0, {0.105f, 0.10f, 0.115f});
    for (const float r : {0.93f, 0.66f, 0.36f}) {
        art.ellipse(cx_, cy_, radius_ * r, radius_ * r, 0, {0.19f, 0.18f, 0.20f});
        art.ellipse(cx_, cy_, radius_ * r - 1.2f * s, radius_ * r - 1.2f * s, 0, {0.115f, 0.11f, 0.125f});
    }
    art.ellipse(cx_, cy_, 2.0f * s, 2.0f * s, 0, {0.75f, 0.76f, 0.80f});
    // --- hardware in the corners -------------------------------------------------------
    const auto disc = [&](float x, float y, float r, Painting::Rgb top, Painting::Rgb low) {
        art.ellipse(x + 1.2f * s, y + 1.6f * s, r + 0.8f * s, r + 0.8f * s, 0, {0, 0, 0}, 0.55f);
        art.ellipse(x, y, r, r, 0, low);
        art.ellipse(x - 0.5f * s, y - 0.6f * s, r - 0.9f * s, r - 0.9f * s, 0, top);
    };
    // Tonearm base, 45 adapter puck, lamp housing and the start button's plate.
    disc(pivot_x_, pivot_y_, 9.5f * s, {0.34f, 0.35f, 0.38f}, {0.72f, 0.73f, 0.78f});
    disc(pivot_x_, pivot_y_, 6.4f * s, {0.13f, 0.13f, 0.15f}, {0.50f, 0.51f, 0.55f});
    disc(9.5f * s, H - 9.5f * s, 6.0f * s, {0.70f, 0.68f, 0.64f}, {0.36f, 0.34f, 0.33f});
    art.ellipse(9.5f * s, H - 9.5f * s, 3.2f * s, 3.2f * s, 0, {0.40f, 0.38f, 0.37f});
    art.ellipse(9.5f * s, H - 9.5f * s, 1.4f * s, 1.4f * s, 0, {0.05f, 0.05f, 0.05f});
    disc(9.0f * s, 9.5f * s, 4.8f * s, {0.10f, 0.10f, 0.11f}, {0.62f, 0.63f, 0.67f});
    disc(W - 10.0f * s, H - 10.0f * s, 6.0f * s, {0.12f, 0.12f, 0.13f}, {0.66f, 0.67f, 0.71f});

    deck_.resize(static_cast<size_t>(W * H));
    spill_.resize(deck_.size());
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            const float* c = art.at(x, y);
            const auto i = static_cast<size_t>(y * W + x);
            deck_[i] = {c[0] * 255.0f, c[1] * 255.0f, c[2] * 255.0f};
            const float dx = x + 0.5f - cx_, dy = y + 0.5f - cy_;
            const float out = std::sqrt(dx * dx + dy * dy) - radius_ - 3.0f * s;
            // Weighed by the brightness of the wood, so the grain stays visible in it.
            spill_[i] = (out < 0.0f ? 0.25f : std::exp(-out / (13.0f * s))) * (luma(deck_[i]) * 2.2f + 0.05f);
        }
}

void VinylScene::spot(float x, float y, float r, Rgb col, float alpha, int W, int H)
{
    for (int py = std::max(0, static_cast<int>(y - r - 1)); py <= std::min(H - 1, static_cast<int>(y + r + 1)); ++py)
        for (int px = std::max(0, static_cast<int>(x - r - 1)); px <= std::min(W - 1, static_cast<int>(x + r + 1)); ++px) {
            const float dx = px + 0.5f - x, dy = py + 0.5f - y;
            const float cov = std::clamp(r - std::sqrt(dx * dx + dy * dy) + 0.5f, 0.0f, 1.0f) * alpha;
            auto& p = frame_[static_cast<size_t>(py * W + px)];
            p = mix(p, col, cov);
        }
}

void VinylScene::draw(rgb_matrix::FrameCanvas* canvas, float dt)
{
    const int W = canvas->width(), H = canvas->height();
    if (W != disc_w_ || H != disc_h_)
        build_geometry(W, H);
    const auto& art = current();
    const Artwork* prev = previous();
    const float t = prev ? transition() : 1.0f;
    const float speed = rpm->get() / 60.0f * 2.0f * Pi;
    // The record only turns once it lies on the platter.
    angle_ = std::fmod(angle_ + speed * dt * stage(t, 0.72f, 0.95f), 2.0f * Pi);
    prev_angle_ = std::fmod(prev_angle_ + speed * dt * (1.0f - stage(t, 0.10f, 0.24f)), 2.0f * Pi);
    platter_ = std::fmod(platter_ + speed * dt * (1.0f - 0.7f * stage(t, 0.05f, 0.2f) * (1.0f - stage(t, 0.75f, 0.95f))), 2.0f * Pi);

    // --- the deck, lit by the room and by the colours of the cover ----------------------
    const float bright = std::sqrt(background_brightness->get() / 30.0f) * 0.76f;
    const float spill = bright * (0.55f + 0.35f * level_ + 0.20f * pulse_);
    const float drift = time_ * 0.05f, swap = stage(t, 0.3f, 0.75f);
    // The coloured light is smooth, so it is sampled coarsely and interpolated.
    constexpr int Step = 4;
    const int gw = W / Step + 2, gh = H / Step + 2;
    glow_.resize(static_cast<size_t>(gw * gh));
    for (int gy = 0; gy < gh; ++gy)
        for (int gx = 0; gx < gw; ++gx) {
            const float u = static_cast<float>(gx * Step) / W, v = static_cast<float>(gy * Step) / H;
            const float su = u + 0.05f * std::sin(drift + v * 2.0f), sv = v + 0.05f * std::cos(drift * 0.8f + u * 2.0f);
            Rgb glow = as_light(sample_bilinear(art.backdrop, art.backdrop_size, su, sv));
            if (prev)
                glow = mix(as_light(sample_bilinear(prev->backdrop, prev->backdrop_size, su, sv)), glow, swap);
            glow_[static_cast<size_t>(gy * gw + gx)] = glow * spill;
        }
    for (int y = 0; y < H; ++y) {
        const Rgb* row = &glow_[static_cast<size_t>(y / Step * gw)];
        const float fy = static_cast<float>(y % Step) / Step;
        for (int x = 0; x < W; ++x) {
            const auto i = static_cast<size_t>(y * W + x);
            if (!prev && inside_[i])
                continue;
            const int gx = x / Step;
            const float fx = static_cast<float>(x % Step) / Step;
            const Rgb glow = mix(mix(row[gx], row[gx + 1], fx), mix(row[gx + gw], row[gx + gw + 1], fx), fy);
            frame_[i] = deck_[i] * bright + glow * spill_[i];
        }
    }
    // Platter rim: polished metal with strobe dots that travel with it.
    const float turn = platter_ / (2.0f * Pi) * std::round(2.0f * Pi * radius_ / 5.0f);
    for (const auto& p : rim_) {
        const float f = p.turn - turn;
        const float d = std::fabs(f - std::floor(f) - 0.5f);
        const float dot = std::clamp((0.31f - d) * 6.0f, 0.0f, 1.0f);
        auto& px = frame_[static_cast<size_t>(p.index)];
        px = mix(px, mix(Rgb{58, 58, 64}, Rgb{225, 224, 230}, dot) * (p.light * (0.55f + 0.45f * bright)), p.cover);
    }

    // --- the records -----------------------------------------------------------------------
    if (prev) {
        const float away = stage(t, 0.14f, 0.48f), in = 1.0f - stage(t, 0.36f, 0.72f);
        if (away < 1.0f)
            draw_record(*prev, prev_angle_, static_cast<int>(-away * away * W * 1.08f), static_cast<int>(-away * H * 0.16f), W, H);
        if (in < 1.0f)
            draw_record(art, angle_, static_cast<int>(-in * W * 0.10f), static_cast<int>(in * H * 1.08f), W, H);
    }
    else
        draw_record(art, angle_, 0, 0, W, H);

    draw_lamps(W, H);
    if (show_tonearm->get()) {
        const float label = label_fraction(label_percent->get());
        const float inner = std::max(0.36f, label >= 0.99f ? 0.40f : label + 0.07f);
        const float lifted = prev ? stage(t, 0.0f, 0.15f) * (1.0f - stage(t, 0.80f, 1.0f)) : 0.0f;
        draw_tonearm(W, H, 0.93f + (inner - 0.93f) * progress(), lifted);
    }
    present(canvas);
}

void VinylScene::draw_record(const Artwork& art, float angle, int ox, int oy, int W, int H)
{
    const float ca = std::cos(angle), sa = std::sin(angle);
    const bool moving = ox != 0 || oy != 0;
    if (moving) {
        // Shadow of the record in the hand, further off the higher it is.
        const float lift = std::min(1.0f, (std::abs(ox) + std::abs(oy)) / (30.0f * unit_));
        const float sx = cx_ + ox + 5.0f * lift * unit_, sy = cy_ + oy + 7.0f * lift * unit_;
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x) {
                const float dx = x + 0.5f - sx, dy = y + 0.5f - sy;
                const float cov = std::clamp((radius_ + 4.0f * unit_ - std::sqrt(dx * dx + dy * dy)) / (8.0f * unit_), 0.0f, 1.0f);
                if (cov > 0.0f)
                    frame_[static_cast<size_t>(y * W + x)] = frame_[static_cast<size_t>(y * W + x)] * (1.0f - 0.6f * cov * lift);
            }
    }
    const float label = label_fraction(label_percent->get());
    const bool picture = label >= 0.99f;
    const bool smooth = render_quality_scale() >= 0.8f;
    // The light on the grooves swells with the music; a pressing is never quite flat, so it also sways.
    const float sheen_gain = sheen_strength->get() * (0.75f + 0.30f * pulse_ + 0.30f * level_ + 0.12f * std::sin(angle * 2.0f));
    std::array<Rgb, 32> tints;  // colour of the reflection across the record
    for (size_t i = 0; i < tints.size(); ++i)
        tints[i] = mix(Rgb{255, 244, 226}, sample_accent(art, 0.25f + 0.5f * i / tints.size()), picture ? 0.15f : 0.35f) * 0.62f;
    for (const auto& p : disc_) {
        int index = p.index;
        if (moving) {
            const int x = index % W + ox, y = index / W + oy;
            if (x < 0 || y < 0 || x >= W || y >= H)
                continue;
            index = y * W + x;
        }
        // Rotate into record space: the artwork turns, light and grooves do not.
        const float rx = p.dx * ca + p.dy * sa, ry = -p.dx * sa + p.dy * ca;
        Rgb col;
        float shine = p.sheen * sheen_gain;
        if (p.r < SpindleR) {
            const float facing = -(p.dx + p.dy) / SpindleR;
            // The spindle; a record still in the hand only has its hole.
            col = moving ? Rgb{12, 12, 14} : Rgb{168, 170, 180} * (0.75f + 0.45f * facing);
            shine = 0.0f;
        }
        else if (p.r < label) {
            const float u = 0.5f + rx * 0.5f / label, v = 0.5f + ry * 0.5f / label;
            col = smooth ? sample_bilinear(art.cover, art.cover_size, u, v) : sample_nearest(art.cover, art.cover_size, u, v);
            if (p.r < SpindleR + 0.022f)
                col = col * 0.35f;
            if (picture) {
                // Picture disc: the print shows through clear vinyl; the grooves only shade it.
                const float relief = std::clamp((p.r - 0.30f) / 0.03f, 0.0f, 1.0f);
                col = col * (1.0f - 0.15f * (1.0f - p.groove) * relief);
                if (p.r > 0.972f)
                    col = col * 0.40f + Rgb{34, 34, 40};
                shine *= 0.62f * (0.55f + 0.45f * p.groove * relief);
            }
            else {
                shine *= 0.22f;
                if (p.r > label - 0.025f)
                    col = col * 0.55f;  // the label's pressed edge
            }
        }
        else {
            // Black vinyl: dead wax right after the label, grooves from there on.
            const float relief = std::clamp((p.r - label - 0.04f) / 0.03f, 0.0f, 1.0f);
            const float g = p.groove * relief;
            col = {13 + 19 * g, 13 + 19 * g, 17 + 22 * g};
            if (p.r > 0.972f)
                col = {46, 46, 54};
            shine *= 0.40f + 0.60f * g;
        }
        if (shine > 0.004f)
            col = col + tints[static_cast<size_t>(std::clamp((rx + 1.0f) * 16.0f, 0.0f, 31.0f))] * shine;
        auto& px = frame_[static_cast<size_t>(index)];
        px = p.edge >= 1.0f ? col : mix(px, col, p.edge);
    }
}

void VinylScene::draw_lamps(int W, int H)
{
    const float s = unit_;
    const Rgb lamp = as_light(sample_accent(current(), time_ * 0.01f));
    // The strobe lamp by the platter glows with the loudness, the start button blinks along softly.
    const auto light = [&](float x, float y, float core, float reach, Rgb col, float level) {
        for (int py = std::max(0, static_cast<int>(y - reach)); py <= std::min(H - 1, static_cast<int>(y + reach)); ++py)
            for (int px = std::max(0, static_cast<int>(x - reach)); px <= std::min(W - 1, static_cast<int>(x + reach)); ++px) {
                const float dx = px + 0.5f - x, dy = py + 0.5f - y;
                const float d = std::sqrt(dx * dx + dy * dy) / reach;
                if (d < 1.0f) {
                    auto& p = frame_[static_cast<size_t>(py * W + px)];
                    p = p + col * (0.42f * level * (1.0f - d) * (1.0f - d));
                }
            }
        spot(x, y, core, mix(col * 0.35f, col + Rgb{60, 60, 60}, level), 1.0f, W, H);
    };
    light(8.6f * s, 9.0f * s, 2.3f * s, 15.0f * s, {255, 150, 62}, std::clamp(0.40f + 0.75f * level_, 0.0f, 1.0f));
    light(W - 10.4f * s, H - 10.5f * s, 2.8f * s, 15.0f * s, lamp, std::clamp(0.35f + 0.65f * pulse_, 0.0f, 1.0f));
}

void VinylScene::draw_tonearm(int W, int H, float needle_r, float lifted)
{
    // The needle is where the arm (fixed length) meets the requested groove radius.
    const float s = unit_, R = radius_;
    const float px = pivot_x_, py = pivot_y_;
    const float dxp = px - cx_, dyp = py - cy_;
    const float d = std::sqrt(dxp * dxp + dyp * dyp);
    // Tiny panels have no room for an arm.
    if (d < 8.0f)
        return;
    const float arm = d * 0.93f;
    const float nr = std::clamp(needle_r * R, std::fabs(d - arm) + 0.5f, d + arm - 0.5f);
    // Circle-circle intersection; take the lower of the two solutions.
    const float a = (nr * nr - arm * arm + d * d) / (2.0f * d);
    const float h = std::sqrt(std::max(0.0f, nr * nr - a * a));
    const float mx = cx_ + a * dxp / d, my = cy_ + a * dyp / d;
    float nx = mx + h * dyp / d, ny = my - h * dxp / d;
    const float ox = mx - h * dyp / d, oy = my + h * dxp / d;
    if (oy > ny) {
        nx = ox;
        ny = oy;
    }
    // Lifted, the arm swings out to its rest along the right edge.
    const float play = std::atan2(ny - py, nx - px), rest = Pi * 0.5f - 0.05f;
    const float angle = play + (rest - play) * lifted;
    const float ux = std::cos(angle), uy = std::sin(angle);
    nx = px + ux * arm;
    ny = py + uy * arm;

    const auto segment = [&](float x0, float y0, float x1, float y1, float width, Rgb col, float alpha) {
        const int bx0 = std::max(0, static_cast<int>(std::min(x0, x1) - width - 2)),
                  bx1 = std::min(W - 1, static_cast<int>(std::max(x0, x1) + width + 2));
        const int by0 = std::max(0, static_cast<int>(std::min(y0, y1) - width - 2)),
                  by1 = std::min(H - 1, static_cast<int>(std::max(y0, y1) + width + 2));
        const float sx = x1 - x0, sy = y1 - y0, sl = std::max(1e-4f, sx * sx + sy * sy);
        for (int y = by0; y <= by1; ++y)
            for (int x = bx0; x <= bx1; ++x) {
                const float qx = x + 0.5f - x0, qy = y + 0.5f - y0;
                const float t = std::clamp((qx * sx + qy * sy) / sl, 0.0f, 1.0f);
                const float ex = qx - sx * t, ey = qy - sy * t;
                const float cov = std::clamp(width * 0.5f - std::sqrt(ex * ex + ey * ey) + 0.5f, 0.0f, 1.0f) * alpha;
                if (cov <= 0.0f)
                    continue;
                auto& p = frame_[static_cast<size_t>(y * W + x)];
                p = mix(p, col, cov);
            }
    };
    // Straight tube, then the headshell turned inwards.
    const float head = 9.0f * s, bend = angle + 0.38f;
    const float hx = std::cos(bend), hy = std::sin(bend);
    const float ex = nx - hx * head, ey = ny - hy * head;
    const float drop = (2.0f + 3.0f * lifted) * s;
    segment(px + drop, py + drop, ex + drop, ey + drop, 3.0f * s, {0, 0, 0}, 0.42f);
    segment(ex + drop, ey + drop, nx + drop, ny + drop, 5.0f * s, {0, 0, 0}, 0.42f);
    const float lx = -uy * 0.55f * s, ly = ux * 0.55f * s;  // towards the light
    segment(px, py, ex, ey, 2.9f * s, {112, 114, 124}, 1.0f);
    segment(px + lx, py + ly, ex + lx, ey + ly, 1.2f * s, {244, 244, 250}, 1.0f);
    segment(ex, ey, nx, ny, 4.6f * s, {38, 38, 44}, 1.0f);
    segment(ex + hx * s, ey + hy * s, nx - hx * 1.5f * s, ny - hy * 1.5f * s, 2.0f * s, {206, 208, 216}, 1.0f);
    // Counterweight behind the pivot, and the bearing.
    segment(px - ux * 5.0f * s, py - uy * 5.0f * s, px - ux * 9.0f * s, py - uy * 9.0f * s, 7.0f * s, {52, 52, 60}, 1.0f);
    segment(px - ux * 5.0f * s + lx, py - uy * 5.0f * s + ly, px - ux * 9.0f * s + lx, py - uy * 9.0f * s + ly, 2.4f * s, {150, 152, 162},
            1.0f);
    spot(px, py, 4.2f * s, {92, 94, 104}, 1.0f, W, H);
    spot(px - 0.6f * s, py - 0.6f * s, 2.0f * s, {226, 228, 236}, 1.0f, W, H);
}

void VinylScene::register_properties()
{
    add_property(label_percent);
    add_property(rpm);
    add_property(sheen_strength);
    add_property(background_brightness);
    add_property(show_tonearm);
    add_property(scene_weight_if_new_song);
}

SceneDescriptor VinylScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "album-art";
    d.tags = {"music", "media", "album-art", "spotify", "audio-reactive", "retro", "calm"};
    d.intensity = 0.30f;
    d.motion = 0.30f;
    d.music_affinity = 1.0f;
    d.performance_cost = 0.30f;
    d.variants = {
        {"classic",
         "Black vinyl",
         "Black record with the album art as its centre label and bright groove reflections",
         {{"label_percent", 52}, {"sheen_strength", 0.7f}, {"rpm", 8.0f}},
         {"retro", "album-art"},
         0.30f,
         0.30f,
         1.0f,
         0.28f},
        {"slow_spin",
         "Slow spin",
         "Picture disc turning very slowly on the turntable, without a tonearm",
         {{"rpm", 2.0f}, {"show_tonearm", false}, {"sheen_strength", 0.35f}, {"background_brightness", 22}},
         {"calm", "minimal", "album-art"},
         0.20f,
         0.14f,
         1.0f,
         0.28f},
    };
    return d;
}

std::unique_ptr<Scene> VinylSceneWrapper::create()
{
    return std::make_unique<VinylScene>();
}
