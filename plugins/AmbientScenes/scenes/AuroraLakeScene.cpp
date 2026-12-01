#include "AuroraLakeScene.h"

#include <shared/matrix/audio_kit.h>

#include <algorithm>
#include <cmath>

namespace AmbientScenes {
using namespace ShaderPort;

namespace {
constexpr float Horizon = -0.15f;
constexpr float DMin = -1.2f, DMax = 1.2f;  // curtain-space distance range of the profile tables
constexpr V3 Green{0.06f, 0.90f, 0.47f};
constexpr V3 Violet{0.32f, 0.22f, 0.68f};
constexpr V3 Pink{0.55f, 0.10f, 0.32f};
constexpr V3 HazeColor{0.09f, 0.12f, 0.28f};

// The shader's hashes and noise, for the static geometry (same stars, ridges, trees).
float hash21(float x, float y)
{
    float a = fract(x * 0.1031f), b = fract(y * 0.1031f), c = fract(x * 0.1031f);
    const float d = a * (b + 33.33f) + b * (c + 33.33f) + c * (a + 33.33f);
    a += d;
    b += d;
    c += d;
    return fract((a + b) * c);
}
float hash11(float n) { return fract(std::sin(n * 127.1f) * 43758.5453f); }
float snoise1(float x)
{
    const float i = std::floor(x);
    float f = x - i;
    f = f * f * (3.0f - 2.0f * f);
    return mixf(hash11(i), hash11(i + 1.0f), f);
}

// Roughly every 2.6 minutes the curtains brighten, speed up and grow a pink
// fringe for ~20 s.
float substorm(double t)
{
    const float age = static_cast<float>(std::fmod(t + 70.0, 157.0));
    return smoothstep(0.0f, 7.0f, age) * (1.0f - smoothstep(14.0f, 30.0f, age));
}
// Extra curtain phase gained during substorms; monotonic, so the curtains never reverse.
float substorm_phase(double t)
{
    const double cycles = std::floor((t + 70.0) / 157.0);
    const float age = static_cast<float>(std::fmod(t + 70.0, 157.0));
    return static_cast<float>(6.0 * (cycles + smoothstep(0.0f, 30.0f, age)));
}
}  // namespace

V3 AuroraLakeScene::palette(float t) const
{
    return mix(Green, Violet, smoothstep(0.30f, 0.95f, 0.5f + 0.5f * sin_(Tau * t)));
}

void AuroraLakeScene::initialize(int width, int height)
{
    Scene::initialize(width, height);
    w_ = width;
    h_ = height;
    build_static();
}

void AuroraLakeScene::build_static()
{
    const float W = static_cast<float>(w_), H = static_cast<float>(h_);
    const float aa = 0.65f / H;
    const auto shader_x = [&](int x) { return (static_cast<float>(x) + 0.5f - 0.5f * W) / H; };
    const auto shader_y = [&](float y) { return (0.5f * H - y - 0.5f) / H; };
    const auto curtain_y = [](float y) { return (y - Horizon) * 1.45f - 0.43f; };

    sky_rows_ = 0;
    while (sky_rows_ < h_ && shader_y(static_cast<float>(sky_rows_)) >= Horizon) ++sky_rows_;

    col_x_.resize(static_cast<size_t>(w_));
    for (int x = 0; x < w_; ++x) col_x_[static_cast<size_t>(x)] = shader_x(x);
    sky_y_.resize(static_cast<size_t>(sky_rows_));
    for (int y = 0; y < sky_rows_; ++y) sky_y_[static_cast<size_t>(y)] = curtain_y(shader_y(static_cast<float>(y)));

    // Vertical profile of each curtain as a function of d = y - centre.
    profiles_.assign(Layers, {});
    for (int i = 0; i < Layers; ++i) {
        const float fi = static_cast<float>(i);
        const float width = 0.031f + fi * 0.0045f;
        for (int k = 0; k < ProfileSize; ++k) {
            const float d = DMin + (DMax - DMin) * (static_cast<float>(k) + 0.5f) / ProfileSize;
            const float crest = std::exp(-d * d / (width * width * 1.55f));
            const float halo = std::exp(-std::abs(d) / (0.062f + fi * 0.004f));
            const float below = std::max(0.0f, -d);
            const float curtain = std::exp(-below * (3.65f + fi * 0.16f)) * (1.0f - smoothstep(0.0f, 0.032f, d));
            const float u = (d + width * 1.6f) / width;
            auto& p = profiles_[static_cast<size_t>(i)][static_cast<size_t>(k)];
            p.a = crest * (0.16f + 0.035f * fi) + halo * (0.018f + 0.007f * fi);
            p.b = curtain;
            p.f = std::exp(-u * u);
            p.h = halo * 0.020f;
        }
    }

    // Static sky: gradient and horizon glow, vignetted; stars as a pixel list.
    const size_t sky_n = static_cast<size_t>(w_ * sky_rows_);
    sky_.assign(sky_n, V3{});
    sky_base_.resize(sky_n);
    vignette_.resize(sky_n);
    stars_.clear();
    for (int y = 0; y < sky_rows_; ++y)
        for (int x = 0; x < w_; ++x) {
            const size_t i = static_cast<size_t>(y * w_ + x);
            const float sx = col_x_[static_cast<size_t>(x)], sy = sky_y_[static_cast<size_t>(y)];
            const float uvy = sy + 0.5f;
            V3 c = V3{0.003f, 0.007f, 0.026f} + V3{0.012f, 0.020f, 0.060f} * (0.42f + 0.58f * (1.0f - uvy));
            c += V3{0.018f, 0.075f, 0.115f} * std::exp(-24.0f * std::abs(sy + 0.34f));
            const float vig = 0.84f + 0.16f * std::exp(-0.75f * (sx * sx + sy * sy));
            vignette_[i] = vig;
            sky_base_[i] = c * vig;

            const float gx = (sx + 1.08f) * 21.0f, gy = (sy + 0.57f) * 15.0f;
            const float cx = std::floor(gx), cy = std::floor(gy);
            const float seed = hash21(cx, cy);
            if (seed < 0.955f)
                continue;
            const float jx = (hash21(cx + 7.31f, cy + 7.31f) - 0.5f) * 0.55f;
            const float jy = (hash21(cx + 3.77f, cy + 3.77f) - 0.5f) * 0.55f;
            const float ux = gx - cx - 0.5f - jx, uy = gy - cy - 0.5f - jy;
            const float star = std::exp(-38.0f * (ux * ux + uy * uy)) * 0.20f;
            if (star < 0.002f)
                continue;
            stars_.push_back({static_cast<int>(i), mix(V3{0.35f, 0.58f, 1.0f}, V3{0.72f, 0.82f, 1.0f}, seed) * (star * vig),
                              0.34f + seed * 0.45f, seed * Tau});
        }

    // Lake: reflected sky row and ripple phases per water pixel.
    water_.clear();
    ripple_.clear();
    for (int y = sky_rows_; y < h_; ++y) {
        const float py = shader_y(static_cast<float>(y));
        const float mirrored = 2.0f * Horizon - py;
        const float fy = std::clamp(0.5f * H - 0.5f - H * mirrored, 0.0f, static_cast<float>(sky_rows_ - 1));
        const int y0 = std::min(static_cast<int>(fy), sky_rows_ - 2);
        water_.push_back({py, y0, fy - static_cast<float>(y0)});
        for (int x = 0; x < w_; ++x) {
            const float px = col_x_[static_cast<size_t>(x)];
            const float p1 = py * 230.0f + std::sin(px * 17.0f);
            const float p2 = py * 71.0f - px * 9.0f;
            // ripple = .88 + .08 sin(p1 + .5t) + .04 sin(p2 - .3t), times the lake's .48
            ripple_.push_back({0.48f * 0.08f * std::sin(p1), 0.48f * 0.08f * std::cos(p1), 0.48f * 0.04f * std::sin(p2),
                               0.48f * 0.04f * std::cos(p2)});
        }
    }

    // Land: two mountain ranges (lit by the aurora), the spruce line and the shore.
    land_.reset(static_cast<size_t>(w_ * h_), true);
    for (int y = 0; y < h_; ++y) {
        const float py = shader_y(static_cast<float>(y));
        const bool water = py < Horizon;
        const float ym = water ? 2.0f * Horizon - py : py;
        const float dim = water ? 0.5f : 1.0f;
        for (int x = 0; x < w_; ++x) {
            const size_t i = static_cast<size_t>(y * w_ + x);
            const float px = col_x_[static_cast<size_t>(x)];

            const float peak = 0.085f * std::max(0.0f, 1.0f - std::abs(px - 0.16f) / 0.19f) +
                               0.045f * std::max(0.0f, 1.0f - std::abs(px + 0.30f) / 0.14f);
            const float far = Horizon + 0.030f + peak + 0.040f * snoise1(px * 7.0f + 3.0f) + 0.014f * snoise1(px * 19.0f + 7.0f) +
                              0.006f * snoise1(px * 47.0f);
            float snow = smoothstep(0.075f, 0.115f, far - Horizon) * smoothstep(far - 0.035f, far - 0.004f, ym);
            snow *= 0.6f + 0.4f * snoise1(px * 90.0f);
            land_.paint(i, 1.0f - smoothstep(far - aa, far + aa, ym),
                        mix(V3{0.012f, 0.030f, 0.046f}, V3{0.05f, 0.075f, 0.10f}, snow) * dim, mixf(0.018f, 0.07f, snow) * dim);

            const float near = Horizon + 0.018f + 0.022f * snoise1(px * 9.0f + 11.0f) + 0.010f * snoise1(px * 26.0f + 2.0f) +
                               0.004f * snoise1(px * 61.0f);
            land_.paint(i, 1.0f - smoothstep(near - aa, near + aa, ym), V3{0.004f, 0.011f, 0.016f} * dim, 0.006f * dim);

            for (int k = 0; k < 30; ++k) {
                const float fk = static_cast<float>(k);
                if (hash21(fk, 9.0f) < 0.22f)
                    continue;
                const float seed = hash21(fk, 5.0f);
                const float tx = -0.54f + fk * 0.037f + 0.014f * (hash21(fk, 2.0f) - 0.5f);
                if (std::abs(px - tx) > 0.04f)
                    continue;
                // A little taller than in the shader so the spruces break the ridge line on the panel.
                const float height = (0.022f + 0.048f * seed * seed + 0.010f * hash21(fk, 4.0f)) * (seed > 0.55f ? 1.45f : 1.1f);
                const float ty = ym - Horizon;
                float width = (0.010f + 0.008f * seed) * (1.0f - clamp01(ty / height));
                width *= 0.74f + 0.26f * std::sin(ty * 520.0f + fk);
                const float d = std::max(std::abs(px - tx) - width, std::max(-ty, ty - height));
                land_.paint(i, 1.0f - smoothstep(-aa, aa, d), V3{0.002f, 0.008f, 0.010f});
            }

            const float s = (px + 0.38f) / 0.25f;
            const float shore = -0.50f + 0.08f * std::exp(-s * s);
            land_.paint(i, 1.0f - smoothstep(shore - aa, shore + aa, py), V3{0.002f, 0.006f, 0.008f});
        }
    }

    columns_.assign(static_cast<size_t>(w_), {});
    light_.assign(static_cast<size_t>(w_), V3{});
    px_.assign(static_cast<size_t>(w_ * h_), V3{});
}

void AuroraLakeScene::update_columns(float t, float storm, float storm_phase)
{
    const float boost = 1.0f + 0.75f * storm;
    for (int x = 0; x < w_; ++x) {
        const float px = col_x_[static_cast<size_t>(x)];
        const float uvx = px + 0.5f;
        const float wobble = sin_(px * 1.7f);
        auto& c = columns_[static_cast<size_t>(x)];
        for (int i = 0; i < Layers; ++i) {
            const float fi = static_cast<float>(i);
            const float phase = t * (0.105f + fi * 0.014f) + fi * 1.51f + storm_phase * (0.6f + 0.1f * fi);
            c.center[static_cast<size_t>(i)] = 0.34f - fi * 0.125f + 0.070f * sin_(px * (2.2f + fi * 0.24f) + phase) +
                                               0.026f * sin_(px * 5.8f - phase * 1.55f + fi);
            float folds = 0.58f + 0.42f * sin_(px * (4.1f + fi * 0.31f) + phase * 1.3f + wobble);
            folds *= folds;
            const V3 tint = palette(fract(0.13f * fi + uvx * 0.24f + t * 0.014f)) * boost;
            c.a[static_cast<size_t>(i)] = tint;
            c.b[static_cast<size_t>(i)] = tint * (folds * (0.021f + 0.009f * fi));
            c.f[static_cast<size_t>(i)] = Pink * (folds * storm * 0.38f);
        }
        light_[static_cast<size_t>(x)] = palette(fract(0.26f + uvx * 0.24f + t * 0.014f)) * (1.0f + 0.6f * storm);
    }
}

V3 AuroraLakeScene::aurora_at(int col, int row) const
{
    constexpr float Scale = ProfileSize / (DMax - DMin);
    const auto& c = columns_[static_cast<size_t>(col)];
    const float y = sky_y_[static_cast<size_t>(row)];
    V3 color;
    float haze = 0.0f;
    for (size_t i = 0; i < Layers; ++i) {
        const int k = std::clamp(static_cast<int>((y - c.center[i] - DMin) * Scale), 0, ProfileSize - 1);
        const Profile& p = profiles_[i][static_cast<size_t>(k)];
        color += c.a[i] * p.a + c.b[i] * p.b + c.f[i] * p.f;
        haze += p.h;
    }
    return color + HazeColor * haze;
}

void AuroraLakeScene::render_aurora(int step)
{
    if (step <= 1) {
        for (int y = 0; y < sky_rows_; ++y)
            for (int x = 0; x < w_; ++x) sky_[static_cast<size_t>(y * w_ + x)] = aurora_at(x, y);
        return;
    }
    // Coarse lattice (always including the last row and column), then bilinear fill.
    const auto lattice = [step](int n) {
        std::vector<int> at;
        for (int v = 0; v < n - 1; v += step) at.push_back(v);
        at.push_back(n - 1);
        return at;
    };
    const auto cols = lattice(w_), rows = lattice(sky_rows_);
    for (int y : rows) {
        V3* line = &sky_[static_cast<size_t>(y * w_)];
        for (int x : cols) line[x] = aurora_at(x, y);
        for (size_t k = 0; k + 1 < cols.size(); ++k) {
            const int x0 = cols[k], x1 = cols[k + 1];
            for (int x = x0 + 1; x < x1; ++x)
                line[x] = mix(line[x0], line[x1], static_cast<float>(x - x0) / static_cast<float>(x1 - x0));
        }
    }
    for (size_t k = 0; k + 1 < rows.size(); ++k) {
        const int y0 = rows[k], y1 = rows[k + 1];
        const V3* a = &sky_[static_cast<size_t>(y0 * w_)];
        const V3* b = &sky_[static_cast<size_t>(y1 * w_)];
        for (int y = y0 + 1; y < y1; ++y) {
            const float u = static_cast<float>(y - y0) / static_cast<float>(y1 - y0);
            V3* line = &sky_[static_cast<size_t>(y * w_)];
            for (int x = 0; x < w_; ++x) line[x] = mix(a[x], b[x], u);
        }
    }
}

bool AuroraLakeScene::render(rgb_matrix::FrameCanvas* canvas)
{
    if (w_ <= 0 || sky_rows_ < 2)
        return false;
    time_ += std::clamp(frame_context().delta_seconds, 0.0, 0.1);
    const float t = static_cast<float>(time_);
    const float storm = substorm(time_);
    update_columns(t, storm, substorm_phase(time_));
    render_aurora(AudioKit::field_step(render_quality_scale()));

    // Finish the sky: vignette, static base, twinkling stars.
    for (size_t i = 0; i < sky_.size(); ++i) sky_[i] = sky_[i] * vignette_[i] + sky_base_[i];
    for (const auto& s : stars_) {
        float tw = 0.35f + 0.65f * sin_(t * s.speed + s.phase);
        tw *= tw;
        sky_[static_cast<size_t>(s.index)] += s.color * tw;
    }

    for (size_t i = 0; i < sky_.size(); ++i) px_[i] = land_.apply(i, sky_[i], light_[i % static_cast<size_t>(w_)]);

    // Lake: the sky mirrored at the horizon with a slight sideways wobble and ripples.
    const float c1 = sin_.cos(0.5f * t), s1 = sin_(0.5f * t), c2 = sin_.cos(0.3f * t), s2 = sin_(0.3f * t);
    const V3 lake_add{0.003f, 0.011f, 0.021f};
    size_t r = 0;
    for (size_t row = 0; row < water_.size(); ++row) {
        const WaterRow& wr = water_[row];
        const float shift =
            static_cast<float>(h_) * (0.006f * sin_(wr.py * 170.0f + t * 0.7f) + 0.003f * sin_(wr.py * 390.0f - t * 0.4f));
        const int ix = static_cast<int>(std::floor(shift));
        const float fx = shift - static_cast<float>(ix);
        const V3* a = &sky_[static_cast<size_t>(wr.y0 * w_)];
        const V3* b = a + w_;
        const int y = sky_rows_ + static_cast<int>(row);
        for (int x = 0; x < w_; ++x, ++r) {
            const int x0 = std::clamp(x + ix, 0, w_ - 1), x1 = std::clamp(x + ix + 1, 0, w_ - 1);
            const V3 top = mix(a[x0], a[x1], fx), bottom = mix(b[x0], b[x1], fx);
            const auto& q = ripple_[r];
            const float ripple = 0.48f * 0.88f + q[0] * c1 + q[1] * s1 + q[2] * c2 - q[3] * s2;
            const size_t i = static_cast<size_t>(y * w_ + x);
            px_[i] = land_.apply(i, mix(top, bottom, wr.fy) * ripple + lake_add, light_[static_cast<size_t>(x)]);
        }
    }

    out_.blit(px_, w_, h_, canvas);
    return true;
}

Scenes::SceneDescriptor AuroraLakeScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "aurora";
    d.tags = {"ambient", "aurora", "scenic", "scenery", "flow", "calm", "night", "fits:night", "fits:clear", "fits:winter", "mountains", "lake"};
    d.intensity = 0.32f;
    d.motion = 0.25f;
    d.music_affinity = 0.10f;
    d.performance_cost = 0.30f;
    return d;
}

std::unique_ptr<Scenes::Scene> AuroraLakeSceneWrapper::create() { return std::make_unique<AuroraLakeScene>(); }

}  // namespace AmbientScenes
