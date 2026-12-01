#include "PlanetaryVistaScene.h"

#include <algorithm>
#include <cmath>

namespace AmbientScenes {
using namespace ShaderPort;

namespace {
float dot(const V3& a, const V3& b)
{
    return a.r * b.r + a.g * b.g + a.b * b.b;
}
float length(const V3& a)
{
    return std::sqrt(dot(a, a));
}
V3 normalize(const V3& a)
{
    return a * (1.0f / length(a));
}

// The shader's sin hash and noise, for the static parts (same stars and ridges).
float shash(float x, float y, float z)
{
    const double d = std::sin(static_cast<double>(x) * 127.1 + static_cast<double>(y) * 311.7 + static_cast<double>(z) * 74.7) * 43758.5453;
    return static_cast<float>(d - std::floor(d));
}
float snoise(float x, float y, float z)
{
    const float cx = std::floor(x), cy = std::floor(y), cz = std::floor(z);
    float fx = x - cx, fy = y - cy, fz = z - cz;
    fx = fx * fx * (3 - 2 * fx);
    fy = fy * fy * (3 - 2 * fy);
    fz = fz * fz * (3 - 2 * fz);
    const auto h = [&](float a, float b, float c) { return shash(cx + a, cy + b, cz + c); };
    return mixf(mixf(mixf(h(0, 0, 0), h(1, 0, 0), fx), mixf(h(0, 1, 0), h(1, 1, 0), fx), fy),
                mixf(mixf(h(0, 0, 1), h(1, 0, 1), fx), mixf(h(0, 1, 1), h(1, 1, 1), fx), fy), fz);
}

constexpr V3 Camera{0.0f, 0.0f, 6.2f};
constexpr V3 Center{0.15f, 0.50f, 0.0f};
constexpr float Radius = 1.01f;
const V3 Light = normalize(V3{-0.65f, 0.8f, 1.25f});
const V3 RingNormal = normalize(V3{0.25f, 0.77f, 0.55f});
constexpr float MoonPeriod = 150.0f;

float sphere_hit(const V3& origin, const V3& ray, const V3& center, float radius)
{
    const V3 q = origin - center;
    const float b = dot(q, ray);
    const float disc = b * b - dot(q, q) + radius * radius;
    return disc < 0.0f ? 1000.0f : -b - std::sqrt(disc);
}

float ring_opacity(float r)
{
    const float edge = smoothstep(1.22f, 1.26f, r) * (1.0f - smoothstep(1.85f, 1.91f, r));
    const float u = (r - 1.61f) / 0.026f;
    const float cassini = 1.0f - 0.8f * std::exp(-u * u);
    const float dust = 0.7f + 0.14f * std::sin(r * 110.0f) + 0.10f * std::sin(r * 47.0f);
    return edge * cassini * dust * 0.80f;
}

float ridge_at(float x, float layer)
{
    const float n = snoise(x * (3.2f + 2.0f * layer) + layer * 5.0f, layer * 7.0f, 0.0f);
    return -0.33f - 0.060f * layer + 0.085f * n * n * (1.0f - 0.25f * layer) +
           0.020f * snoise(x * (13.0f + 5.0f * layer), layer * 3.0f, 1.0f) + 0.007f * snoise(x * 44.0f, layer, 2.0f);
}

float segment(float px, float py, float ax, float ay, float bx, float by)
{
    const float qx = px - ax, qy = py - ay, vx = bx - ax, vy = by - ay;
    const float h = std::clamp((qx * vx + qy * vy) / (vx * vx + vy * vy), 0.0f, 1.0f);
    const float dx = qx - vx * h, dy = qy - vy * h;
    return std::sqrt(dx * dx + dy * dy);
}
}  // namespace

float PlanetaryVistaScene::px_x(int x) const
{
    return (static_cast<float>(x) + 0.5f - 0.5f * static_cast<float>(w_)) / static_cast<float>(h_);
}
float PlanetaryVistaScene::px_y(int y) const
{
    return (0.5f * static_cast<float>(h_) - static_cast<float>(y) - 0.5f) / static_cast<float>(h_);
}

void PlanetaryVistaScene::initialize(int width, int height)
{
    Scene::initialize(width, height);
    w_ = width;
    h_ = height;
    build_static();
}

void PlanetaryVistaScene::build_static()
{
    const size_t n = static_cast<size_t>(w_ * h_);
    const float aa = 0.75f / static_cast<float>(h_);
    px_.assign(n, V3{});
    sky_.assign(n, V3{});
    atmo_.assign(n, V3{});
    nebula_band_.assign(n, 0.0f);
    is_planet_.assign(n, 0);
    hidden_.assign(n, 0);
    planet_.clear();
    stars_.clear();
    rings_.reset(n);
    land_.reset(n);

    // Cloud bands of the planet on its surface, by longitude and latitude.
    bands_.resize(static_cast<size_t>(TexW * TexH));
    for (int j = 0; j < TexH; ++j) {
        const float ny = -1.0f + 2.0f * (static_cast<float>(j) + 0.5f) / TexH;
        const float rho = std::sqrt(std::max(0.0f, 1.0f - ny * ny));
        for (int i = 0; i < TexW; ++i) {
            const float lon = Tau * static_cast<float>(i) / TexW;
            const V3 q{rho * std::sin(lon), ny, rho * std::cos(lon)};
            const float turbulence = cloud3(q.r * 6.0f, q.g * 6.0f, q.b * 6.0f);
            const float stripes = 0.5f + 0.5f * std::sin(q.g * 34.0f + turbulence * 3.5f);
            const float broad = 0.5f + 0.5f * std::sin(q.g * 13.0f + turbulence);
            bands_[static_cast<size_t>(j * TexW + i)] = stripes * 0.55f + broad * 0.45f;
        }
    }

    const float toward = dot(Light, RingNormal);
    const V3 l2 = normalize(V3{-0.65f, 0.8f, 0.0f});
    for (int y = 0; y < h_; ++y)
        for (int x = 0; x < w_; ++x) {
            const size_t i = static_cast<size_t>(y * w_ + x);
            const float px = px_x(x), py = px_y(y);
            const V3 ray = normalize(V3{px, py, -1.55f});
            const float planet = sphere_hit(Camera, ray, Center, Radius);

            // Background and atmosphere (the nebula itself is refreshed per frame).
            {
                const float u = (py - px * 0.4f + 0.15f) * 3.3f;
                nebula_band_[i] = std::exp(-u * u);
                const V3 rel = Camera - Center;
                const float closest = std::max(0.0f, -dot(rel, ray));
                const V3 lp = rel + ray * closest;
                const float atmosphere = std::exp(-std::max(0.0f, length(lp) - Radius) * 52.0f);
                const float sun_side = std::max(0.0f, dot(normalize(lp), Light));
                atmo_[i] = V3{0.12f, 0.20f, 0.30f} * (atmosphere * sun_side * 0.26f);
            }

            // Rings: opacity and colour where they pass in front of the planet or the sky.
            const float denom = dot(ray, RingNormal);
            if (std::abs(denom) > 0.001f) {
                const float rd = dot(Center - Camera, RingNormal) / denom;
                if (rd > 0.0f && rd < planet) {
                    const V3 rp = Camera + ray * rd - Center;
                    const float r = length(rp);
                    const float op = ring_opacity(r);
                    if (op > 0.0f) {
                        const float sd = sphere_hit(Center + rp + Light * 0.01f, Light, Center, Radius);
                        const float shadow = sd > 0.0f && sd < 10.0f ? 0.20f : 1.0f;
                        const V3 color = mix(V3{0.31f, 0.23f, 0.15f}, V3{0.56f, 0.45f, 0.30f}, 1.0f - smoothstep(1.25f, 1.85f, r)) * shadow;
                        rings_.paint(i, op, color);
                    }
                }
            }

            if (planet < 100.0f) {
                is_planet_[i] = 1;
                const V3 hit = Camera + ray * planet;
                const V3 nn = normalize(hit - Center);
                const float diffuse = smoothstep(-0.08f, 0.85f, dot(nn, Light));
                const float limb = std::pow(1.0f - std::max(0.0f, -dot(nn, ray)), 3.0f);
                const float bu = (nn.g + 0.15f) * 24.0f;
                float k = 1.0f - 0.10f * std::exp(-bu * bu);
                if (std::abs(toward) > 0.001f) {
                    const float t = dot(Center - hit, RingNormal) / toward;
                    if (t > 0.0f)
                        k *= 1.0f - 0.72f * ring_opacity(length(hit + Light * t - Center));
                }
                float lon = std::atan2(nn.r, nn.b);
                if (lon < 0.0f)
                    lon += Tau;
                planet_.push_back({static_cast<int>(i), lon / Tau * TexW,
                                   std::clamp((nn.g + 1.0f) * 0.5f * TexH - 0.5f, 0.0f, static_cast<float>(TexH - 1)),
                                   (diffuse * 0.82f + 0.035f) * k, V3{0.13f, 0.23f, 0.34f} * (limb * diffuse * 0.40f * k)});
            }

            // Layered terrain with planetshine on slopes facing the light, mist
            // pooling behind the nearer ridges, then the vignette.
            for (int layer_i = 0; layer_i < 3; ++layer_i) {
                const float layer = static_cast<float>(layer_i);
                const float ridge = ridge_at(px, layer);
                const float slope = (ridge_at(px + 0.004f, layer) - ridge_at(px - 0.004f, layer)) / 0.008f;
                const V3 nrm = normalize(V3{-slope, 1.0f, 0.0f});
                const float facing = std::max(0.0f, nrm.r * l2.r + nrm.g * l2.g);
                const float mountain = 1.0f - smoothstep(ridge - aa, ridge + aa, py);
                const float below = std::max(0.0f, ridge - py);
                V3 rock = mix(V3{0.050f, 0.066f, 0.10f}, V3{0.009f, 0.014f, 0.022f}, layer * 0.5f);
                rock += V3{0.020f, 0.026f, 0.034f} * (std::exp(-below * 60.0f) * (1.0f - 0.5f * layer));
                // The far ridge gets a broader cool face so the layers separate on the panel.
                if (layer_i == 0)
                    rock += V3{0.022f, 0.034f, 0.058f} * std::exp(-below * 22.0f);
                rock += V3{0.16f, 0.11f, 0.065f} * (std::exp(-below * 70.0f) * facing * facing * facing * (0.55f + 0.35f * layer));
                rock *= 0.92f + 0.08f * snoise(px * 60.0f, py * 60.0f, layer);
                if (layer_i > 0)
                    land_.add[i] += V3{0.020f, 0.026f, 0.040f} * (std::exp(-std::max(0.0f, py - ridge) * 40.0f) * (1.0f - mountain));
                land_.paint(i, mountain, rock);
            }
            land_.darken(i, 0.90f + 0.10f * std::exp(-2.0f * (px * px + py * py)));
            hidden_[i] = land_.keep[i] < 0.002f ? 1 : 0;
        }

    // Stars: 45 small discs, never on the planet.
    for (int k = 0; k < 45; ++k) {
        const float fk = static_cast<float>(k);
        const float sx = shash(fk, 1, 4) - 0.5f, sy = shash(fk, 7, 3) - 0.5f;
        const float size = mixf(0.0014f, 0.003f, shash(fk, 9, 1));
        const V3 color = mix(V3{0.38f, 0.51f, 0.68f}, V3{0.76f, 0.62f, 0.43f}, shash(fk, 8, 2));
        const float speed = 0.18f + 0.1f * shash(fk, fk, fk);
        const int cx = static_cast<int>(std::lround(sx * h_ + 0.5f * w_ - 0.5f));
        const int cy = static_cast<int>(std::lround(0.5f * h_ - 0.5f - sy * h_));
        for (int y = cy - 2; y <= cy + 2; ++y)
            for (int x = cx - 2; x <= cx + 2; ++x) {
                if (x < 0 || y < 0 || x >= w_ || y >= h_)
                    continue;
                const size_t i = static_cast<size_t>(y * w_ + x);
                if (is_planet_[i] || hidden_[i])
                    continue;
                const float dx = px_x(x) - sx, dy = px_y(y) - sy;
                const float disc = 1.0f - smoothstep(size, size + aa, std::sqrt(dx * dx + dy * dy));
                if (disc > 0.002f)
                    stars_.push_back({static_cast<int>(i), color * disc, speed, fk});
            }
    }

    for (int y = 0; y < h_; ++y) refresh_nebula_row(y, 0.0f);
    nebula_row_ = 0;
}

void PlanetaryVistaScene::refresh_nebula_row(int y, float t)
{
    for (int x = 0; x < w_; ++x) {
        const size_t i = static_cast<size_t>(y * w_ + x);
        if (is_planet_[i] || hidden_[i])
            continue;
        const float px = px_x(x), py = px_y(y);
        V3 c{0.006f, 0.008f, 0.022f};
        if (nebula_band_[i] > 0.003f) {
            const float neb = cloud3(px * 3.0f, py * 3.0f, t * 0.006f);
            c += mix(V3{0.014f, 0.018f, 0.04f}, V3{0.055f, 0.024f, 0.048f}, neb) * (nebula_band_[i] * neb);
        }
        sky_[i] = c + atmo_[i];
    }
}

void PlanetaryVistaScene::draw_moon(float t, bool behind)
{
    const float a = t * Tau / MoonPeriod + 2.3f;
    const float lx = std::cos(a) * 0.44f, ly = std::sin(a) * 0.29f, z = std::sin(a);
    if ((z > 0.0f) != behind)
        return;
    const float tilt = -0.10f;
    const float ox = 0.0375f + lx * std::cos(tilt) - ly * std::sin(tilt);
    const float oy = 0.125f + lx * std::sin(tilt) + ly * std::cos(tilt);
    const float H = static_cast<float>(h_);
    const float aa = 0.75f / H;
    const float radius = 0.043f * (1.0f - 0.12f * z);
    const int cx = static_cast<int>(ox * H + 0.5f * w_), cy = static_cast<int>(0.5f * H - oy * H);
    const int span = static_cast<int>((radius + aa) * H) + 2;
    for (int y = std::max(0, cy - span); y <= std::min(h_ - 1, cy + span); ++y)
        for (int x = std::max(0, cx - span); x <= std::min(w_ - 1, cx + span); ++x) {
            const size_t i = static_cast<size_t>(y * w_ + x);
            if (behind && is_planet_[i])
                continue;
            const float mx = px_x(x) - ox, my = px_y(y) - oy;
            const float dist = std::sqrt(mx * mx + my * my);
            const float cover = 1.0f - smoothstep(radius - aa, radius + aa, dist);
            if (cover <= 0.0f)
                continue;
            const float ux = mx / radius, uy = my / radius;
            const float uz = std::sqrt(std::max(0.0f, 1.0f - ux * ux - uy * uy));
            const float shade = smoothstep(-0.05f, 0.6f, ux * Light.r + uy * Light.g + uz * Light.b);
            const float terrain = 0.7f + 0.3f * cloud3(ux * 7.0f + 3.0f, uy * 7.0f + 3.0f, uz * 7.0f + 3.0f);
            V3 moon = V3{0.20f, 0.34f, 0.43f} * (shade * terrain + 0.025f);
            moon += V3{0.16f, 0.26f, 0.34f} * smoothstep(0.70f, 1.0f, std::min(1.0f, dist / radius));
            if (behind)  // the atmosphere glow lies in front of a moon behind the planet
                px_[i] = mix(px_[i] - atmo_[i], moon, cover) + atmo_[i];
            else
                px_[i] = mix(px_[i], moon, cover);
        }
}

void PlanetaryVistaScene::draw_meteor(float t)
{
    const float event = static_cast<float>(std::fmod(static_cast<double>(t) + 9.0, 23.0));
    const float fade = smoothstep(0.0f, 0.7f, event) * (1.0f - smoothstep(2.0f, 3.0f, event));
    if (fade <= 0.0f)
        return;
    const float ax = -0.47f + event * 0.24f, ay = 0.45f - event * 0.10f;
    const float bx = ax - 0.095f, by = ay + 0.04f;
    const float H = static_cast<float>(h_);
    const int x0 = std::max(0, static_cast<int>(std::min(ax, bx) * H + 0.5f * w_) - 2);
    const int x1 = std::min(w_ - 1, static_cast<int>(std::max(ax, bx) * H + 0.5f * w_) + 2);
    const int y0 = std::max(0, static_cast<int>(0.5f * H - std::max(ay, by) * H) - 2);
    const int y1 = std::min(h_ - 1, static_cast<int>(0.5f * H - std::min(ay, by) * H) + 2);
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) {
            const float trail = std::exp(-segment(px_x(x), px_y(y), ax, ay, bx, by) * 600.0f);
            if (trail > 0.002f)
                px_[static_cast<size_t>(y * w_ + x)] += V3{0.28f, 0.38f, 0.48f} * (trail * fade);
        }
}

bool PlanetaryVistaScene::render(rgb_matrix::FrameCanvas* canvas)
{
    if (w_ <= 0)
        return false;
    time_ += std::clamp(frame_context().delta_seconds, 0.0, 0.1);
    const float t = static_cast<float>(time_);

    // The nebula drifts very slowly; a few rows per frame keep it current.
    const int rows = std::max(1, static_cast<int>(4.0f * render_quality_scale()));
    for (int k = 0; k < rows; ++k) {
        refresh_nebula_row(nebula_row_, t);
        nebula_row_ = (nebula_row_ + 1) % h_;
    }

    std::copy(sky_.begin(), sky_.end(), px_.begin());
    for (const auto& s : stars_) px_[static_cast<size_t>(s.index)] += s.color * (0.32f + 0.12f * sin_(t * s.speed + s.phase));
    draw_moon(t, true);

    // The planet turns: its baked cloud bands slide in longitude.
    const float shift = fract(t * 0.045f / Tau) * TexW;
    const V3 dark{0.40f, 0.24f, 0.13f}, light{0.76f, 0.62f, 0.40f};
    for (const auto& p : planet_) {
        float u = p.lon + shift;
        if (u >= TexW)
            u -= TexW;
        const int i0 = std::min(TexW - 1, static_cast<int>(u));
        const int i1 = (i0 + 1) % TexW;
        const int j0 = std::min(TexH - 2, static_cast<int>(p.lat));
        const float fu = u - static_cast<float>(i0), fv = p.lat - static_cast<float>(j0);
        const float* row0 = &bands_[static_cast<size_t>(j0 * TexW)];
        const float* row1 = row0 + TexW;
        const float s = mixf(mixf(row0[i0], row0[i1], fu), mixf(row1[i0], row1[i1], fu), fv);
        px_[static_cast<size_t>(p.index)] = mix(dark, light, s) * p.a + p.b;
    }

    for (size_t i = 0; i < px_.size(); ++i) px_[i] = rings_.apply(i, px_[i]);
    draw_moon(t, false);
    draw_meteor(t);
    for (size_t i = 0; i < px_.size(); ++i) px_[i] = land_.apply(i, px_[i]);

    out_.blit(px_, w_, h_, canvas);
    return true;
}

Scenes::SceneDescriptor PlanetaryVistaScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "planetary";
    d.tags = {"ambient", "scenic", "scenery", "space", "calm", "soft", "depth", "fits:night", "fits:clear"};
    d.intensity = 0.30f;
    d.motion = 0.18f;
    d.music_affinity = 0.10f;
    d.performance_cost = 0.30f;
    return d;
}

std::unique_ptr<Scenes::Scene> PlanetaryVistaSceneWrapper::create()
{
    return std::make_unique<PlanetaryVistaScene>();
}

}  // namespace AmbientScenes
