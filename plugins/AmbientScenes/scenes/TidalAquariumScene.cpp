#include "TidalAquariumScene.h"

#include <shared/matrix/audio_kit.h>

#include <algorithm>
#include <cmath>

namespace AmbientScenes {
using namespace ShaderPort;

namespace {
constexpr float FeedPeriod = 211.0f;
constexpr float VisitorPeriod = 73.0f;
constexpr V3 SandBase{0.15f, 0.17f, 0.105f};
constexpr V3 SandCaustic{0.04f, 0.07f, 0.035f};
constexpr V3 RockCaustic{0.05f, 0.08f, 0.05f};

// The shader's hash (for the fixed layout: plant roots, school offsets, ...).
float hash(float n)
{
    const double d = std::sin(static_cast<double>(n) * 127.1) * 43758.5453;
    return static_cast<float>(d - std::floor(d));
}
float fmodp(float a, float m)
{
    return a - m * std::floor(a / m);
}
float ellipse(float x, float y, float rx, float ry)
{
    return (std::sqrt((x / rx) * (x / rx) + (y / ry) * (y / ry)) - 1.0f) * std::min(rx, ry);
}

float feed_amount(float t)
{
    const float age = fmodp(t + 140.0f, FeedPeriod);
    return smoothstep(4.0f, 11.0f, age) * (1.0f - smoothstep(24.0f, 36.0f, age));
}

struct P2 {
    float x, y;
};
P2 wander(float t, float seed)
{
    const float w = 0.042f + 0.022f * hash(seed + 1.0f);
    const float ph = seed * 2.7f;
    return {0.5f + 0.40f * std::sin(w * t + ph) + 0.06f * std::sin(w * 2.3f * t + ph * 1.7f),
            0.28f + 0.38f * hash(seed + 5.0f) + 0.045f * std::sin(t * (0.11f + 0.05f * hash(seed + 9.0f)) + ph)};
}
P2 foreground_fish(float t, float seed)
{
    const P2 pos = wander(t, seed);
    const float feed = feed_amount(t);
    const P2 spot{0.50f + 0.16f * std::sin(seed * 4.1f + t * 0.21f), 0.70f + 0.06f * std::sin(t * 0.5f + seed)};
    return {mixf(pos.x, spot.x, feed * 0.75f), mixf(pos.y, spot.y, feed * 0.75f)};
}
float facing_from(float dx)
{
    return dx / std::sqrt(dx * dx + 1.0e-6f);
}
P2 school_center(float t)
{
    return {0.5f + 0.62f * std::sin(0.037f * t + 1.0f) + 0.05f * std::sin(0.11f * t),
            0.63f + 0.07f * std::sin(0.061f * t) + 0.03f * std::sin(0.13f * t + 2.0f)};
}
float surface_height(float x, float t)
{
    return 0.925f + 0.009f * std::sin(x * 9.0f + t * 0.70f) + 0.005f * std::sin(x * 23.0f - t * 1.10f);
}
}  // namespace

void TidalAquariumScene::Front::reset(size_t n)
{
    keep.assign(n, 1.0f);
    ws.assign(n, 0.0f);
    wr.assign(n, 0.0f);
    add.assign(n, V3{});
}
void TidalAquariumScene::Front::paint(size_t i, float m, const V3& color, float ws_new, float wr_new)
{
    if (m <= 0.0f)
        return;
    keep[i] *= 1.0f - m;
    add[i] = add[i] * (1.0f - m) + color * m;
    ws[i] = ws[i] * (1.0f - m) + ws_new * m;
    wr[i] = wr[i] * (1.0f - m) + wr_new * m;
}

float TidalAquariumScene::ux(int x) const
{
    return (static_cast<float>(x) + 0.5f) / static_cast<float>(h_) - x_off_;
}
float TidalAquariumScene::uy(int y) const
{
    return (static_cast<float>(h_) - static_cast<float>(y) - 0.5f) / static_cast<float>(h_);
}
int TidalAquariumScene::to_x(float u) const
{
    return static_cast<int>(std::floor((u + x_off_) * static_cast<float>(h_)));
}
int TidalAquariumScene::to_y(float v) const
{
    return static_cast<int>(std::floor(static_cast<float>(h_) * (1.0f - v)));
}
float TidalAquariumScene::cover(float d) const
{
    return 1.0f - smoothstep(-aa_, aa_, d);
}

void TidalAquariumScene::initialize(int width, int height)
{
    Scene::initialize(width, height);
    w_ = width;
    h_ = height;
    build_static();
}

void TidalAquariumScene::build_static()
{
    const size_t n = static_cast<size_t>(w_ * h_);
    const float H = static_cast<float>(h_);
    aa_ = 0.65f / H;
    x_off_ = (static_cast<float>(w_) / H - 1.0f) * 0.5f;
    px_.assign(n, V3{});
    water_.assign(n, V3{});
    vignette_.assign(n, 1.0f);
    back_sand_.clear();
    front_.reset(n);

    col_s39_.resize(static_cast<size_t>(w_));
    col_c39_.resize(static_cast<size_t>(w_));
    col_s43_.resize(static_cast<size_t>(w_));
    col_c43_.resize(static_cast<size_t>(w_));
    for (int x = 0; x < w_; ++x) {
        const float u = ux(x);
        col_s39_[static_cast<size_t>(x)] = std::sin(u * 39.0f);
        col_c39_[static_cast<size_t>(x)] = std::cos(u * 39.0f);
        col_s43_[static_cast<size_t>(x)] = std::sin(u * 43.0f);
        col_c43_[static_cast<size_t>(x)] = std::cos(u * 43.0f);
    }

    bottom_row_ = std::clamp(to_y(0.20f), 0, h_);
    surface_row_ = std::clamp(to_y(0.62f), 0, h_ - 1);

    for (int y = 0; y < h_; ++y)
        for (int x = 0; x < w_; ++x) {
            const size_t i = static_cast<size_t>(y * w_ + x);
            const float u = ux(x), v = uy(y);
            V3 c = mix(V3{0.008f, 0.045f, 0.060f}, V3{0.018f, 0.22f, 0.26f}, std::pow(std::max(v, 0.0f), 0.8f));
            const float g = (u - 0.35f) / 0.65f;
            c += V3{0.075f, 0.20f, 0.16f} * (std::exp(-2.7f * g * g) * v * v);
            water_[i] = c;
            const float du = u - 0.5f, dv = v - 0.5f;
            vignette_[i] = 0.85f + 0.15f * std::exp(-2.0f * (du * du + dv * dv));
            if (y < bottom_row_)
                continue;

            // Back sand bed.
            const float sand_line = 0.11f + 0.015f * std::sin(u * 7.0f) + 0.008f * std::sin(u * 19.0f);
            const float grain = 0.92f + 0.08f * std::sin(u * 211.0f + std::sin(v * 173.0f) * 3.0f);
            const float back = cover(v - sand_line);
            if (back > 0.0f)
                back_sand_.push_back({static_cast<int>(i), back, SandBase * ((0.6f + 0.3f * v / 0.12f) * grain), grain});

            // Rocks half buried in the sand, top-lit, with moss and a contact shadow.
            for (int k = 0; k < 3; ++k) {
                const float fk = static_cast<float>(k);
                // Two groups (a big and a small rock on the left, one on the
                // right) with open sand between them.
                const float cx = k == 0 ? 0.13f : (k == 1 ? 0.31f : 0.81f), cy = 0.040f;
                const float rx = (k == 1 ? 0.085f : 0.125f) + 0.01f * std::sin(fk), ry = 0.070f + 0.020f * hash(fk + 3.0f);
                const float px = u - cx, py = v - cy;
                const float d = ellipse(px, py, rx, ry) + 0.004f * std::sin(px * 61.0f + fk * 3.0f) + 0.003f * std::sin(px * 23.0f - fk);
                const float shadow = (1.0f - smoothstep(0.0f, 0.035f, d)) * (1.0f - smoothstep(0.07f, 0.16f, v));
                front_.keep[i] *= 1.0f - 0.40f * shadow;
                front_.add[i] *= 1.0f - 0.40f * shadow;
                front_.ws[i] *= 1.0f - 0.40f * shadow;
                front_.wr[i] *= 1.0f - 0.40f * shadow;
                const float nx = px / rx, ny = py / ry;
                const float top = smoothstep(-0.35f, 0.95f, ny);
                const float side = 0.5f + 0.5f * std::clamp(-nx * 0.6f + 0.3f, -1.0f, 1.0f);
                const float rgrain = 0.82f + 0.18f * std::sin(u * 67.0f + std::sin(v * 91.0f + fk)) * std::sin(v * 53.0f - u * 17.0f);
                const V3 rock = mix(V3{0.030f, 0.060f, 0.055f}, V3{0.21f, 0.25f, 0.18f}, top * (0.75f + 0.25f * side)) * rgrain;
                const float moss = smoothstep(0.55f, 0.85f, ny + 0.10f * std::sin(u * 140.0f + fk * 7.0f)) * 0.8f;
                front_.paint(i, cover(d), mix(rock, V3{0.06f, 0.19f, 0.07f} * (0.8f + 0.2f * rgrain), moss), 0.0f, top * (1.0f - moss));
            }
            // Front sand lip.
            const float front_sand = 0.030f + 0.007f * std::sin(u * 11.0f + 1.0f) + 0.004f * std::sin(u * 29.0f);
            front_.paint(i, cover(v - front_sand), SandBase * (1.05f * grain), grain, 0.0f);
        }
    caustic_s_.assign(static_cast<size_t>((h_ - bottom_row_) * w_), 0.0f);
    caustic_r_.assign(caustic_s_.size(), 0.0f);
}

void TidalAquariumScene::draw_shafts(float t, int step)
{
    // Five shafts hang from the surface and flicker with its ripples. Each
    // row only touches the columns near a shaft; at lower quality a row's
    // profile is reused for the next rows (the slant moves a fraction of a
    // pixel per row).
    float flicker[5], offset[5], width[5];
    for (int k = 0; k < 5; ++k) {
        const float fk = static_cast<float>(k);
        flicker[k] = (0.70f + 0.30f * sin_(t * (0.37f + 0.05f * fk) + fk * 2.3f)) * 0.26f;
        offset[k] = 0.06f + fk * 0.21f - 0.025f * sin_(t * 0.15f + fk);
        width[k] = 0.030f + 0.012f * hash(fk);
    }
    const V3 shaft{0.06f, 0.15f, 0.12f};
    for (int y0 = 0; y0 < h_; y0 += step) {
        const float v = uy(y0);
        for (int k = 0; k < 5; ++k) {
            // ray = u - offset + (1 - v)·0.25 → centre where ray = 0
            const float centre = offset[k] - (1.0f - v) * 0.25f;
            const float reach = width[k] * 3.2f;
            const int xa = std::max(0, to_x(centre - reach)), xb = std::min(w_ - 1, to_x(centre + reach));
            const float strength = (0.10f + 0.90f * v) * flicker[k];
            const float inv = 1.0f / width[k];
            for (int x = xa; x <= xb; ++x) {
                const float r = (ux(x) - centre) * inv;
                const V3 add = shaft * (exp_(r * r) * strength);
                for (int y = y0; y < std::min(h_, y0 + step); ++y) px_[static_cast<size_t>(y * w_ + x)] += add;
            }
        }
    }
}

void TidalAquariumScene::draw_caustics_and_back_sand(float t)
{
    // Caustic fields on the bottom rows: pow(.5 + .5·sin(a·u + B(v, t)), k),
    // with sin(a·u + B) expanded so each pixel costs a few multiplies.
    for (int y = bottom_row_; y < h_; ++y) {
        const float v = uy(y);
        const float bs = sin_(v * 32.0f + t * 0.6f) + t * 0.4f;
        const float br = sin_(v * 37.0f + t * 0.55f) + t * 0.35f;
        const float cs = sin_.cos(bs), ss = sin_(bs), cr = sin_.cos(br), sr = sin_(br);
        float* fs = &caustic_s_[static_cast<size_t>((y - bottom_row_) * w_)];
        float* fr = &caustic_r_[static_cast<size_t>((y - bottom_row_) * w_)];
        for (int x = 0; x < w_; ++x) {
            const size_t c = static_cast<size_t>(x);
            float a = 0.5f + 0.5f * (col_s39_[c] * cs + col_c39_[c] * ss);
            float b = 0.5f + 0.5f * (col_s43_[c] * cr + col_c43_[c] * sr);
            const float a2 = a * a, b2 = b * b;
            fs[x] = a2 * a2 * a;
            fr[x] = b2 * b2 * b2;
        }
    }
    for (const auto& s : back_sand_) {
        const size_t i = static_cast<size_t>(s.index);
        const V3 sand = s.base + SandCaustic * (s.grain * caustic_s_[i - static_cast<size_t>(bottom_row_ * w_)]);
        px_[i] = mix(px_[i], sand, s.cover);
    }
}

void TidalAquariumScene::draw_plants(float t, bool foreground)
{
    const float fg = foreground ? 1.0f : 0.0f;
    for (int i = 0; i < 13; ++i) {
        const float seed = static_cast<float>(i) + fg * 37.0f;
        const float root = hash(seed + 4.0f);
        const float height = (0.13f + 0.32f * hash(seed + 8.0f)) * mixf(0.75f, 1.0f, fg);
        const float half_w = 0.004f + 0.008f * hash(seed + 2.0f);
        const float alpha = mixf(0.55f, 0.95f, fg);
        const float curve = 0.07f * std::sin(seed);
        const int ya = std::max(0, to_y(0.07f + height + aa_ * 2.0f)), yb = std::min(h_ - 1, to_y(0.07f - aa_ * 2.0f));
        for (int y = ya; y <= yb; ++y) {
            const float yy = uy(y) - 0.07f;
            const float f = clamp01(yy / height);
            const float sway = (0.010f + 0.022f * f) * sin_(t * 0.43f + seed + f * 2.0f);
            const float centre = root + sway * f + curve * f * f;
            const float width = half_w * sin_(f * 2.6f + 0.35f);
            const float vert = std::max(-yy, yy - height);
            V3 blade = mix(V3{0.012f, 0.15f, 0.115f}, V3{0.12f, 0.34f, 0.14f}, f) * (0.65f + fg * 0.35f);
            const int xa = std::max(0, to_x(centre - width - 2.0f * aa_)), xb = std::min(w_ - 1, to_x(centre + width + 2.0f * aa_));
            for (int x = xa; x <= xb; ++x) {
                const float dx = std::abs(ux(x) - centre);
                const float m = cover(std::max(dx - width, vert)) * alpha;
                if (m <= 0.0f)
                    continue;
                const V3 c = blade + V3{0.04f, 0.08f, 0.025f} * exp_(dx * 1100.0f);
                V3& p = px_[static_cast<size_t>(y * w_ + x)];
                p = mix(p, c, m);
            }
        }
    }
}

void TidalAquariumScene::draw_leafy_plants(float t)
{
    for (int plant = 0; plant < 3; ++plant) {
        const float k = static_cast<float>(plant);
        const float root = plant == 0 ? 0.075f : (plant == 1 ? 0.91f : 0.25f);
        const float height = plant == 2 ? 0.24f : 0.43f;
        const int ya = std::max(0, to_y(0.075f + height + 2.0f * aa_)), yb = std::min(h_ - 1, to_y(0.075f - 2.0f * aa_));
        for (int y = ya; y <= yb; ++y) {
            const float yy = uy(y) - 0.075f;
            const float f = clamp01(yy / height);
            const float stem = root + 0.020f * sin_(t * 0.38f + k + f * 2.0f) * f;
            const float vert = std::max(-yy, yy - height);
            for (int x = std::max(0, to_x(stem - 0.01f)); x <= std::min(w_ - 1, to_x(stem + 0.01f)); ++x) {
                const float m = cover(std::max(std::abs(ux(x) - stem) - 0.0025f, vert));
                V3& p = px_[static_cast<size_t>(y * w_ + x)];
                p = mix(p, V3{0.09f, 0.23f, 0.075f}, m);
            }
        }
        for (int leaf = 0; leaf < 7; ++leaf) {
            const float j = static_cast<float>(leaf);
            const float h = 0.045f + j * height / 8.0f;
            const float side = (leaf % 2) * 2.0f - 1.0f;
            const float lean = 0.020f * sin_(t * 0.38f + k + h / height * 2.0f) * h / height;
            const float cx = root + lean + side * 0.022f, cy = 0.075f + h;
            const float taper = 1.0f - 0.045f * j;
            const float rx = 0.041f * taper, ry = 0.013f * taper;
            for (int y = std::max(0, to_y(cy + 0.05f)); y <= std::min(h_ - 1, to_y(cy - 0.05f)); ++y)
                for (int x = std::max(0, to_x(cx - 0.05f)); x <= std::min(w_ - 1, to_x(cx + 0.05f)); ++x) {
                    const float qx0 = ux(x) - cx, qy0 = uy(y) - cy;
                    const float qx = qx0 * 0.90f + qy0 * side * 0.44f, qy = -qx0 * side * 0.44f + qy0 * 0.90f;
                    const float m = cover(ellipse(qx, qy, rx, ry));
                    if (m <= 0.0f)
                        continue;
                    V3 c = mix(V3{0.025f, 0.16f, 0.10f}, V3{0.13f, 0.32f, 0.12f}, 0.5f + qy * 23.0f);
                    c += V3{0.045f, 0.065f, 0.016f} * exp_(std::abs(qy) * 750.0f);
                    V3& p = px_[static_cast<size_t>(y * w_ + x)];
                    p = mix(p, c, m);
                }
        }
    }
}

void TidalAquariumScene::draw_fish(float t, float cx, float cy, float size, float facing, float seed, float depth, Species species)
{
    const float dir = facing < 0.0f ? -1.0f : 1.0f;
    const float squeeze = dir / mixf(0.24f, 1.0f, std::abs(facing));
    const float wobble = 0.055f * std::sin(t * 0.8f + seed);
    const float beat = std::sin(t * (3.4f + seed * 0.07f) + seed * 2.0f);
    float bx, by;
    V3 tint;
    if (species == Tetra) {
        bx = 0.80f, by = 0.25f, tint = {0.16f, 0.22f, 0.30f};
    }
    else if (species == Angel) {
        bx = 0.52f, by = 0.46f, tint = {0.56f, 0.58f, 0.50f};
    }
    else {
        bx = 0.78f, by = 0.34f;
        tint = fract(seed * 0.37f) >= 0.5f ? V3{0.95f, 0.43f, 0.09f} : V3{0.12f, 0.65f, 0.68f};
    }
    const float stripe_pulse = 0.75f + 0.25f * std::sin(t * 1.7f + seed * 3.0f);
    const float ca = std::cos(-0.62f + 0.05f * beat), sa = std::sin(-0.62f + 0.05f * beat);
    const float cv = std::cos(0.62f - 0.05f * beat), sv = std::sin(0.62f - 0.05f * beat);
    const float ex = bx * 0.63f, ey = by * 0.24f;
    const V3 depth_color{0.015f, 0.15f, 0.19f};

    const float reach_x = 1.35f * size, reach_y = (species == Angel ? 1.15f : 0.75f) * size;
    const int x0 = std::max(0, to_x(cx - reach_x) - 1), x1 = std::min(w_ - 1, to_x(cx + reach_x) + 1);
    const int y0 = std::max(0, to_y(cy + reach_y) - 1), y1 = std::min(h_ - 1, to_y(cy - reach_y) + 1);
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) {
            float px = (ux(x) - cx) / size, py = (uy(y) - cy) / size;
            px *= squeeze;
            py += px * wobble;

            float fin;
            if (species == Tetra) {
                const float tx = px + 0.88f, ty = py - 0.07f * beat;
                const float tail = std::max(std::max(-tx - 0.30f, tx - 0.14f), std::abs(ty) - (0.14f - tx) * 0.60f);
                fin = std::min(tail, ellipse(px + 0.12f, py - 0.20f, 0.24f, 0.10f));
            }
            else if (species == Angel) {
                const float tx = px + 0.56f, ty = py - 0.06f * beat;
                const float tail = std::max(std::max(-tx - 0.36f, tx - 0.12f), std::abs(ty) - (0.24f - tx) * 0.80f);
                const float dx = px + 0.22f, dy = py - 0.52f, vx = px + 0.22f, vy = py + 0.52f;
                const float dorsal = ellipse(ca * dx + sa * dy, -sa * dx + ca * dy, 0.14f, 0.48f);
                const float ventral = ellipse(cv * vx + sv * vy, -sv * vx + cv * vy, 0.12f, 0.50f);
                fin = std::min(tail, std::min(dorsal, ventral));
            }
            else {
                const float tx = px + 0.86f, ty = py - 0.08f * beat;
                const float tail = std::max(std::max(-tx - 0.42f, tx - 0.17f), std::abs(ty) - (0.17f - tx) * 0.67f);
                fin =
                    std::min(tail, std::min(ellipse(px + 0.05f, py - 0.26f, 0.45f, 0.20f), ellipse(px + 0.13f, py + 0.25f, 0.32f, 0.16f)));
            }
            V3& out = px_[static_cast<size_t>(y * w_ + x)];
            const float fin_cover = cover(fin * size);
            const float body = ellipse(px, py, bx, by);
            const float mask = cover(body * size);
            if (fin_cover <= 0.0f && mask <= 0.0f)
                continue;
            V3 water = out;
            water = mix(water, mix(water, tint * 0.65f, 0.60f), fin_cover);
            if (mask > 0.0f) {
                const float qx = px / bx, qy = py / by;
                const float rounding = std::sqrt(std::max(0.0f, 1.0f - qx * qx - qy * qy));
                V3 color;
                if (species == Tetra) {
                    color = tint * (0.45f + 0.55f * rounding);
                    const float s = (py - 0.05f) * 13.0f;
                    const float stripe = exp_(s * s) * smoothstep(-0.70f, -0.35f, px) * (1.0f - smoothstep(0.45f, 0.65f, px));
                    const float red = smoothstep(0.10f, -0.05f, py) * smoothstep(0.15f, -0.15f, px);
                    color = mix(color, V3{0.85f, 0.10f, 0.07f} * (0.5f + 0.5f * rounding), red * 0.9f);
                    color += V3{0.10f, 0.62f, 1.0f} * (stripe * stripe_pulse);
                }
                else if (species == Angel) {
                    const float b1 = (px - 0.24f) * 13.0f, b2 = (px + 0.06f) * 11.0f, b3 = (px + 0.34f) * 13.0f;
                    const float bars = exp_(b1 * b1) + exp_(b2 * b2) * 1.1f + exp_(b3 * b3) * 0.8f;
                    color = tint * ((0.40f + 0.55f * rounding + 0.12f * py) * (1.0f - 0.72f * clamp01(bars)));
                    const float hl = (py - 0.20f) * 6.0f;
                    color += V3{0.18f, 0.16f, 0.06f} * (exp_(hl * hl) * rounding);
                }
                else {
                    const float stripes = 0.85f + 0.15f * smoothstep(-0.2f, 0.4f, std::sin(px * 19.0f + seed));
                    color = tint * ((0.38f + 0.48f * rounding + 0.18f * py) * stripes);
                    const float hl = (py - 0.16f) * 15.0f;
                    color += V3{0.24f, 0.29f, 0.18f} * (exp_(hl * hl) * rounding);
                    const float g = (px - 0.29f) * 35.0f;
                    color *= 1.0f - 0.20f * exp_(g * g) * (1.0f - smoothstep(0.08f, 0.30f, std::abs(py)));
                }
                color = mix(color, depth_color, depth);
                water = mix(water, color, mask);
                const float edx = px - ex, edy = py - ey;
                const float eye = cover((std::sqrt(edx * edx + edy * edy) - 0.075f) * size);
                water = mix(water, V3{0.012f, 0.025f, 0.025f}, eye * mask);
                const float lx = edx - 0.02f, ly = edy - 0.03f;
                const float light = cover((std::sqrt(lx * lx + ly * ly) - 0.025f) * size);
                water = mix(water, V3{0.65f, 0.76f, 0.60f}, light * mask * 0.65f * (1.0f - depth));
            }
            out = water;
        }
}

void TidalAquariumScene::draw_flakes(float t)
{
    const float feed_age = fmodp(t + 140.0f, FeedPeriod);
    if (feed_age >= 40.0f)
        return;
    const float top = surface_height(0.5f, t) - 0.005f;
    for (int i = 0; i < 12; ++i) {
        const float k = static_cast<float>(i);
        const float age = feed_age - 1.6f * k * hash(k + 70.0f);
        const float vis = smoothstep(0.0f, 0.6f, age) * (1.0f - smoothstep(22.0f, 28.0f, age));
        if (vis <= 0.0f)
            continue;
        const float fy = top - age * 0.020f, fx = 0.36f + 0.28f * hash(k + 80.0f) + 0.012f * std::sin(age * 1.3f + k);
        for (int y = std::max(0, to_y(fy) - 3); y <= std::min(h_ - 1, to_y(fy) + 3); ++y)
            for (int x = std::max(0, to_x(fx) - 3); x <= std::min(w_ - 1, to_x(fx) + 3); ++x) {
                const float dx = ux(x) - fx, dy = uy(y) - fy;
                px_[static_cast<size_t>(y * w_ + x)] += V3{0.55f, 0.32f, 0.10f} * (exp_((dx * dx + dy * dy) * 26000.0f) * vis * 0.9f);
            }
    }
}

void TidalAquariumScene::apply_front()
{
    for (int y = bottom_row_; y < h_; ++y)
        for (int x = 0; x < w_; ++x) {
            const size_t i = static_cast<size_t>(y * w_ + x);
            const size_t c = static_cast<size_t>((y - bottom_row_) * w_ + x);
            px_[i] = px_[i] * front_.keep[i] + front_.add[i] + SandCaustic * (front_.ws[i] * caustic_s_[c]) +
                     RockCaustic * (front_.wr[i] * caustic_r_[c]);
        }
}

void TidalAquariumScene::draw_bubbles_and_motes(float t)
{
    // A burst of bubbles rises from behind the right rock every 37 s.
    for (int i = 0; i < 9; ++i) {
        const float k = static_cast<float>(i);
        const float age = fmodp(t + k * 0.33f, 37.0f);
        const float vis = smoothstep(0.0f, 0.4f, age) * (1.0f - smoothstep(6.0f, 6.6f, age));
        if (vis <= 0.0f)
            continue;
        const float bx = 0.80f + 0.018f * std::sin(age * 2.0f + k), by = 0.12f + age * 0.125f;
        const float r = 0.006f + 0.003f * hash(k + 2.0f);
        const float inv = 1.0f / (aa_ * 0.8f);
        for (int y = std::max(0, to_y(by) - 3); y <= std::min(h_ - 1, to_y(by) + 3); ++y)
            for (int x = std::max(0, to_x(bx) - 3); x <= std::min(w_ - 1, to_x(bx) + 3); ++x) {
                const float dx = ux(x) - bx, dy = uy(y) - by;
                const float e = (std::sqrt(dx * dx + dy * dy) - r) * inv;
                px_[static_cast<size_t>(y * w_ + x)] += V3{0.11f, 0.28f, 0.27f} * (exp_(e * e) * vis * 0.55f);
            }
    }
    // Drifting motes.
    for (int i = 0; i < 14; ++i) {
        const float k = static_cast<float>(i);
        const float mx = hash(k + 30.0f) + 0.016f * sin_(t * 0.12f + k);
        const float my = fract(hash(k + 60.0f) + t * 0.003f);
        const float fade = smoothstep(0.0f, 0.10f, my) * (1.0f - smoothstep(0.80f, 0.90f, my));
        if (fade <= 0.0f)
            continue;
        for (int y = std::max(0, to_y(my) - 2); y <= std::min(h_ - 1, to_y(my) + 2); ++y)
            for (int x = std::max(0, to_x(mx) - 2); x <= std::min(w_ - 1, to_x(mx) + 2); ++x) {
                const float dx = ux(x) - mx, dy = uy(y) - my;
                px_[static_cast<size_t>(y * w_ + x)] += V3{0.06f, 0.12f, 0.10f} * (exp_((dx * dx + dy * dy) * 65000.0f) * fade);
            }
    }
}

void TidalAquariumScene::draw_surface(float t)
{
    // Underside of the water surface: a bright rippled band, the meniscus
    // line and a glow just beneath it. Per column, then the top rows.
    for (int x = 0; x < w_; ++x) {
        const float u = ux(x);
        const float s = 0.925f + 0.009f * sin_(u * 9.0f + t * 0.70f) + 0.005f * sin_(u * 23.0f - t * 1.10f);
        float ripple = 0.5f + 0.5f * sin_(u * 31.0f + sin_(u * 13.0f - t * 0.9f) * 2.0f + t * 0.6f);
        ripple *= 0.5f + 0.5f * sin_(u * 17.0f - t * 0.45f + 1.3f);
        const V3 under = mix(V3{0.05f, 0.25f, 0.27f}, V3{0.20f, 0.50f, 0.45f}, ripple);
        const V3 line_c = V3{0.20f, 0.38f, 0.32f} * (0.55f + 0.45f * ripple);
        const float line_inv = 1.0f / (aa_ * 1.4f);
        for (int y = 0; y <= surface_row_; ++y) {
            const float v = uy(y);
            V3& p = px_[static_cast<size_t>(y * w_ + x)];
            const float above = smoothstep(s - aa_, s + aa_, v);
            if (above > 0.0f)
                p = mix(p, under * (0.85f + 0.15f * smoothstep(1.0f, s, v)), above);
            const float l = (v - s) * line_inv;
            p += line_c * exp_(l * l);
            p += V3{0.04f, 0.11f, 0.10f} * (exp_(std::max(s - v, 0.0f) * 28.0f) * (1.0f - above));
        }
    }
}

bool TidalAquariumScene::render(rgb_matrix::FrameCanvas* canvas)
{
    if (w_ <= 0)
        return false;
    time_ += std::clamp(frame_context().delta_seconds, 0.0, 0.1);
    const float t = static_cast<float>(time_);

    std::copy(water_.begin(), water_.end(), px_.begin());
    draw_shafts(t, AudioKit::field_step(render_quality_scale()));
    draw_caustics_and_back_sand(t);
    draw_plants(t, false);
    draw_leafy_plants(t);

    // A hazy cichlid far back.
    {
        const P2 pos = wander(t * 0.8f, 61.0f);
        const float dx = pos.x - wander(t * 0.8f - 0.4f, 61.0f).x;
        draw_fish(t, pos.x, 0.50f + 0.10f * std::sin(t * 0.05f), 0.036f, facing_from(dx), 13.0f, 0.62f, Cichlid);
    }
    // Neon tetra school (a little tighter and larger than in the shader, so it
    // reads as one group on the panel): members lag the leader, so a turn ripples through;
    // they part around the visitor.
    const float visitor_age = fmodp(t + 48.0f, VisitorPeriod);
    const float vx = -0.30f + visitor_age * 0.08f;
    const float vy = 0.57f + 0.04f * std::sin(visitor_age * 0.22f);
    for (int i = 0; i < 14; ++i) {
        const float k = static_cast<float>(i);
        const float lt = t - 1.4f * hash(k + 50.0f);
        const P2 c = school_center(lt);
        float x = c.x + (hash(k + 11.0f) - 0.5f) * 0.15f + 0.010f * std::sin(t * 0.53f + k);
        float y = c.y + (hash(k + 23.0f) - 0.5f) * 0.075f + 0.010f * std::sin(t * 0.71f + k * 1.9f);
        const float dx = c.x - school_center(lt - 0.4f).x;
        const float pd = (x - vx) * 6.0f;
        y += std::exp(-pd * pd) * 0.08f * (y > vy ? 1.0f : -1.0f);
        draw_fish(t, x, y, 0.030f + 0.003f * hash(k), facing_from(dx), k + 21.0f, 0.30f, Tetra);
    }
    if (vx > -0.2f && vx < 1.2f + x_off_)
        draw_fish(t, vx, vy, 0.098f, 1.0f, 5.0f, 0.20f, Cichlid);
    for (int i = 0; i < 3; ++i) {
        const float k = static_cast<float>(i);
        const float seed = k * 3.3f + 4.0f;
        const P2 pos = foreground_fish(t, seed);
        const float dx = pos.x - foreground_fish(t - 0.4f, seed).x;
        const Species species = i == 2 ? Angel : Cichlid;
        const float size = species == Angel ? 0.080f : 0.064f + 0.010f * hash(k + 7.0f);
        draw_fish(t, pos.x, pos.y, size, facing_from(dx), i == 1 ? 4.0f : 7.0f, 0.06f, species);
    }
    draw_flakes(t);
    apply_front();
    draw_plants(t, true);
    draw_bubbles_and_motes(t);
    draw_surface(t);
    for (size_t i = 0; i < px_.size(); ++i) px_[i] *= vignette_[i];

    out_.blit(px_, w_, h_, canvas);
    return true;
}

Scenes::SceneDescriptor TidalAquariumScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "aquarium";
    d.tags = {"ambient", "scenic", "organic", "calm", "soft", "depth", "underwater", "aquarium"};
    d.intensity = 0.28f;
    d.motion = 0.26f;
    d.music_affinity = 0.10f;
    d.performance_cost = 0.32f;
    return d;
}

std::unique_ptr<Scenes::Scene> TidalAquariumSceneWrapper::create()
{
    return std::make_unique<TidalAquariumScene>();
}

}  // namespace AmbientScenes
