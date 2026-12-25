#include "PlanetaryVistaScene.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace AmbientScenes {
using namespace ShaderPort;

namespace {
// Layout in a 128×128 design space.
constexpr float PlanetX = 76.0f, PlanetY = 53.0f, PlanetR = 45.0f, Horizon = 88.0f;
constexpr float RotationSeconds = 210.0f;

struct Palette {
    std::array<V3, 5> clouds;  // dark belts to bright zones
    V3 storm, rim, high, low, nebula, sea, foam, rock;
};

const Palette& palette(VistaWorld world)
{
    static const Palette violet{{{{0.13f, 0.05f, 0.30f}, {0.34f, 0.12f, 0.52f}, {0.72f, 0.28f, 0.60f}, {0.98f, 0.56f, 0.50f}, {1.00f, 0.84f, 0.66f}}},
                                {1.00f, 0.46f, 0.34f},
                                {0.55f, 0.50f, 1.00f},
                                {0.008f, 0.008f, 0.035f},
                                {0.22f, 0.10f, 0.26f},
                                {0.16f, 0.05f, 0.20f},
                                {0.010f, 0.020f, 0.060f},
                                {0.10f, 0.85f, 0.95f},
                                {0.030f, 0.018f, 0.050f}};
    static const Palette ember{{{{0.16f, 0.02f, 0.02f}, {0.42f, 0.07f, 0.03f}, {0.80f, 0.22f, 0.05f}, {1.00f, 0.52f, 0.14f}, {1.00f, 0.84f, 0.46f}}},
                               {1.00f, 0.90f, 0.60f},
                               {1.00f, 0.42f, 0.16f},
                               {0.018f, 0.006f, 0.016f},
                               {0.30f, 0.09f, 0.05f},
                               {0.18f, 0.04f, 0.04f},
                               {0.040f, 0.012f, 0.014f},
                               {1.00f, 0.42f, 0.10f},
                               {0.036f, 0.014f, 0.014f}};
    static const Palette ice{{{{0.02f, 0.14f, 0.30f}, {0.04f, 0.30f, 0.50f}, {0.12f, 0.55f, 0.68f}, {0.42f, 0.82f, 0.84f}, {0.88f, 1.00f, 0.98f}}},
                             {1.00f, 1.00f, 1.00f},
                             {0.36f, 0.85f, 1.00f},
                             {0.004f, 0.010f, 0.034f},
                             {0.05f, 0.18f, 0.28f},
                             {0.02f, 0.14f, 0.16f},
                             {0.006f, 0.026f, 0.050f},
                             {0.45f, 1.00f, 0.70f},
                             {0.014f, 0.026f, 0.044f}};
    return world == VistaWorld::EMBER ? ember : world == VistaWorld::ICE ? ice : violet;
}

V3 ramp(const std::array<V3, 5>& stops, float t)
{
    const float f = clamp01(t) * 4.0f;
    const int i = std::min(3, static_cast<int>(f));
    return mix(stops[static_cast<size_t>(i)], stops[static_cast<size_t>(i) + 1], f - static_cast<float>(i));
}

const V3 Light = [] {
    const V3 l{-0.62f, 0.50f, 0.60f};  // from the upper left, y up
    return l * (1.0f / std::sqrt(l.r * l.r + l.g * l.g + l.b * l.b));
}();

// Sea stacks on the horizon: height of the rock above the water, and an arch cut out of the big one.
float stack_height(float x)
{
    const auto rock = [x](float centre, float half, float height, float rough) {
        const float u = std::abs(x - centre) / half;
        return u >= 1.0f ? 0.0f : height * std::pow(1.0f - std::pow(u, 3.0f), 0.55f) * (1.0f - rough * noise1(x * 0.55f + centre));
    };
    return std::max({rock(16, 12, 29, 0.20f), rock(33, 5, 15, 0.30f), rock(42, 3, 6, 0.3f), rock(119, 8, 10, 0.35f)});
}
bool in_arch(float x, float above)
{
    const float u = (x - 18.0f) / 5.5f, v = above / 17.0f;
    return u * u + v * v < 1.0f;
}

// Height of the near shore above the lower edge.
float shore_height(float x)
{
    const float left = 21.0f * std::exp(-x / 26.0f), right = 15.0f * std::exp(-(127.0f - x) / 17.0f);
    return 2.0f + left + right + 3.2f * noise1(x * 0.21f + 4.0f) + 1.3f * noise1(x * 0.7f);
}
}  // namespace

void PlanetaryVistaScene::register_properties()
{
    world_->label("World").description("Colours of the planet, its sky and its sea.").group("Appearance");
    add_property(world_);
}

void PlanetaryVistaScene::initialize(int width, int height)
{
    Scene::initialize(width, height);
    w_ = width;
    h_ = height;
    build();
}

void PlanetaryVistaScene::build_clouds()
{
    const auto& p = palette(built_);
    clouds_.resize(static_cast<size_t>(TexW * TexH));
    for (int j = 0; j < TexH; ++j) {
        const float lat = -1.0f + 2.0f * (static_cast<float>(j) + 0.5f) / TexH;  // sine of the latitude
        const float rho = std::sqrt(std::max(0.0f, 1.0f - lat * lat));
        for (int i = 0; i < TexW; ++i) {
            const float lon = Tau * static_cast<float>(i) / TexW;
            const float x = rho * std::sin(lon), z = rho * std::cos(lon);
            // Belts sheared into swirls: noise bends the latitude the band is read at.
            const float swirl = cloud3(x * 2.6f + 5.0f, lat * 7.0f, z * 2.6f) - 0.5f;
            const float curl = cloud3(x * 6.0f, lat * 11.0f + swirl * 3.0f, z * 6.0f) - 0.5f;
            float bent = lat + 0.24f * swirl + 0.13f * curl;
            // The great storm pushes the belts aside.
            const float dlon = std::remainder(lon - 0.4f, Tau) * rho, dlat = lat + 0.30f;
            const float eye = std::sqrt(dlon * dlon / 0.075f + dlat * dlat / 0.017f);
            bent += 0.09f * std::exp(-eye * eye * 0.6f) * (dlat > 0.0f ? 1.0f : -1.0f);
            const float belts = 0.5f + 0.30f * std::sin(bent * 13.0f + 0.8f) + 0.20f * std::sin(bent * 29.0f);
            V3 c = ramp(p.clouds, belts + 0.35f * curl - 0.10f * std::abs(lat));
            // A chain of small white ovals in the southern belt, as on Jupiter.
            const float along = std::remainder(lon * 1.75f, Tau) / 1.75f * rho, across = lat - 0.52f - 0.03f * std::sin(lon * 3.0f);
            const float oval = std::sqrt(along * along / 0.012f + across * across / 0.0035f);
            c = mix(c, p.clouds[4] * 1.05f, 0.85f * (1.0f - smoothstep(0.55f, 1.1f, oval)));
            const float spiral = 0.75f + 0.25f * std::sin(eye * 7.0f + std::atan2(dlat * 2.1f, dlon) * 2.0f);
            c = mix(c, p.storm * spiral, 0.9f * (1.0f - smoothstep(0.75f, 1.05f, eye)));
            clouds_[static_cast<size_t>(j * TexW + i)] = c;
        }
    }
}

void PlanetaryVistaScene::build()
{
    built_ = world_->get().get();
    const auto& p = palette(built_);
    build_clouds();

    const size_t n = static_cast<size_t>(w_ * h_);
    const float sx = static_cast<float>(w_) / 128.0f, sy = static_cast<float>(h_) / 128.0f;
    horizon_ = static_cast<int>(Horizon * sy);
    px_.assign(n, V3{});
    sky_.assign(n, V3{});
    is_planet_.assign(n, 0);
    planet_.clear();
    stars_.clear();
    stacks_.reset(n);
    shore_.reset(n);
    foam_.assign(n, 0.0f);

    for (int y = 0; y < h_; ++y)
        for (int x = 0; x < w_; ++x) {
            const size_t i = static_cast<size_t>(y * w_ + x);
            const float dx = (static_cast<float>(x) + 0.5f) / sx, dy = (static_cast<float>(y) + 0.5f) / sy;

            const float up = clamp01(dy / Horizon);
            const float band = std::exp(-std::pow((dy + dx * 0.75f - 62.0f) / 26.0f, 2.0f));
            const float cloud = cloud3(dx * 0.045f, dy * 0.06f, 2.0f);
            V3 c = mix(p.high, p.low, up * up * up);
            c += p.nebula * (band * std::max(0.0f, cloud - 0.32f) * 2.6f);

            const float ux = (dx - PlanetX) / PlanetR, uy = (PlanetY - dy) / PlanetR, r2 = ux * ux + uy * uy, r = std::sqrt(r2);
            const float facing = (ux * Light.r + uy * Light.g) / std::max(r, 0.01f);
            if (r > 1.0f)  // the atmosphere glows outside the lit limb
                c += p.rim * (std::exp(-(r - 1.0f) * 13.0f) * (0.10f + 0.34f * std::max(0.0f, facing + 0.25f)));
            sky_[i] = c;

            const float cover = clamp01((1.0f - r) * PlanetR * sx + 0.5f);
            if (cover > 0.0f && y < horizon_) {
                const float uz = std::sqrt(std::max(0.0f, 1.0f - r2));
                const float sun = ux * Light.r + uy * Light.g + uz * Light.b;
                const float day = smoothstep(-0.16f, 0.80f, sun);
                const float limb = std::pow(1.0f - uz, 2.5f);
                // Haze towards the horizon ties the planet to the sea.
                const float haze = smoothstep(Horizon - 30.0f, Horizon, dy) * 0.42f;
                is_planet_[i] = 1;
                float lon = std::atan2(ux, uz);
                if (lon < 0.0f)
                    lon += Tau;
                planet_.push_back({static_cast<int>(i), lon / Tau * TexW,
                                   std::clamp((uy + 1.0f) * 0.5f * TexH - 0.5f, 0.0f, static_cast<float>(TexH) - 1.001f),
                                   (0.015f + 0.95f * day) * (1.0f - haze) * cover,
                                   p.rim * (limb * (0.05f + 0.75f * day) * cover) + p.low * (haze * (0.5f + 0.8f * day) * cover) +
                                       c * (1.0f - cover)});
            }

            const float height = stack_height(dx), above = Horizon - dy;
            if (above > 0.0f && height > 0.0f && !(in_arch(dx, above))) {
                const float in = clamp01(height - above + 0.5f);
                const float slope = stack_height(dx + 1.0f) - stack_height(dx - 1.0f);
                // The planet's light catches the sides facing it.
                const float lit = clamp01(-slope * 0.22f) + 0.55f * std::exp(-(height - above) * 0.9f);
                const float strata = 0.75f + 0.35f * noise1(above * 0.8f + dx * 0.12f);
                stacks_.paint(i, in, p.rock * strata + p.clouds[2] * (0.16f * lit * strata));
            }

            const float ground = 128.0f - shore_height(dx);
            const float land = clamp01(dy - ground + 0.5f);
            if (land > 0.0f) {
                const float depth = dy - ground;
                const float pebble = 0.7f + 0.6f * hash(static_cast<uint32_t>(x * 73 + y * 9176));
                shore_.paint(i, land, p.rock * (0.55f * pebble) + p.clouds[3] * (0.10f * std::exp(-depth * 0.7f)));
            }
            foam_[i] = (1.0f - land) * std::exp(-std::max(0.0f, ground - dy) * 0.42f);
        }

    for (uint32_t k = 0; k < 120; ++k) {
        const int x = static_cast<int>(hash(k * 7 + 1) * static_cast<float>(w_));
        const int y = static_cast<int>(hash(k * 13 + 5) * 0.86f * static_cast<float>(horizon_));
        const size_t i = static_cast<size_t>(y * w_ + x);
        if (is_planet_[i])
            continue;
        const float bright = 0.10f + 0.55f * std::pow(hash(k * 31 + 2), 4.0f);
        stars_.push_back({static_cast<int>(i), mix(V3{0.6f, 0.75f, 1.0f}, V3{1.0f, 0.82f, 0.62f}, hash(k * 17)) * bright,
                          0.4f + 1.1f * hash(k * 3 + 9), Tau * hash(k * 5)});
    }
}

void PlanetaryVistaScene::draw_moon(const Moon& m, bool shadow_on_planet)
{
    const float sx = static_cast<float>(w_) / 128.0f, sy = static_cast<float>(h_) / 128.0f;
    const auto each = [&](float cx, float cy, float reach, auto&& f) {
        for (int y = std::max(0, static_cast<int>((cy - reach) * sy)); y <= std::min(horizon_ - 1, static_cast<int>((cy + reach) * sy)); ++y)
            for (int x = std::max(0, static_cast<int>((cx - reach) * sx)); x <= std::min(w_ - 1, static_cast<int>((cx + reach) * sx)); ++x) {
                const float dx = (static_cast<float>(x) + 0.5f) / sx - cx, dy = (static_cast<float>(y) + 0.5f) / sy - cy;
                f(static_cast<size_t>(y * w_ + x), dx, dy);
            }
    };
    if (shadow_on_planet)
        each(m.x + 9.0f, m.y + 8.0f, m.r + 1.5f, [&](size_t i, float dx, float dy) {
            if (is_planet_[i])
                px_[i] *= 1.0f - 0.80f * (1.0f - smoothstep(m.r - 1.8f, m.r + 1.2f, std::sqrt(dx * dx + dy * dy)));
        });
    each(m.x, m.y, m.r + 1.0f, [&](size_t i, float dx, float dy) {
        const float d = std::sqrt(dx * dx + dy * dy);
        const float cover = clamp01(m.r - d + 0.5f);
        if (cover <= 0.0f)
            return;
        const float ux = dx / m.r, uy = -dy / m.r, uz = std::sqrt(std::max(0.0f, 1.0f - ux * ux - uy * uy));
        const float sun = smoothstep(-0.05f, 0.75f, ux * Light.r + uy * Light.g + uz * Light.b);
        const float ground = 0.62f + 0.55f * noise3(ux * 2.4f + static_cast<float>(m.seed), uy * 2.4f, uz * 2.4f);
        px_[i] = mix(px_[i], m.color * (0.03f + 0.95f * sun * ground), cover);
    });
}

void PlanetaryVistaScene::draw_meteor(float t)
{
    const float age = std::fmod(t + 15.0f, 19.0f);
    if (age > 1.3f)
        return;
    const uint32_t id = static_cast<uint32_t>((t + 15.0f) / 19.0f);
    const float sx = static_cast<float>(w_) / 128.0f, sy = static_cast<float>(h_) / 128.0f;
    const float x0 = 4.0f + 34.0f * hash(id * 7 + 1) + age * 34.0f, y0 = 4.0f + 14.0f * hash(id * 11 + 3) + age * 17.0f;
    const float fade = std::sin(Pi * age / 1.3f);
    for (int k = 0; k < 26; ++k) {
        const float f = static_cast<float>(k) * 0.55f;
        const int x = static_cast<int>((x0 - f) * sx), y = static_cast<int>((y0 - f * 0.5f) * sy);
        if (x < 0 || y < 0 || x >= w_ || y >= horizon_)
            continue;
        const size_t i = static_cast<size_t>(y * w_ + x);
        const float tail = 1.0f - static_cast<float>(k) / 26.0f;
        if (!is_planet_[i])
            px_[i] += V3{0.75f, 0.85f, 1.0f} * (fade * tail * tail * 1.6f);
    }
}

void PlanetaryVistaScene::draw_sea(float t)
{
    const auto& p = palette(built_);
    const float sx = static_cast<float>(w_) / 128.0f;
    const int rows = h_ - horizon_;
    for (int y = horizon_; y < h_; ++y) {
        const float d = static_cast<float>(y - horizon_) / static_cast<float>(rows);  // 0 at the horizon, 1 near
        const int mirror = std::max(0, horizon_ - 1 - static_cast<int>(static_cast<float>(y - horizon_) * 1.55f));
        const float fy = static_cast<float>(y);
        // Long swells: whole rows shift, more so close by.
        const float swell = (0.5f + 5.5f * d) * sx * (0.65f * sin_(5.2f / (0.14f + d) + t * 0.9f) + 0.35f * sin_(fy * 0.61f - t * 0.55f));
        const float keep = 0.78f - 0.34f * d;
        const float reach = 0.42f / (0.18f + d);
        const float row = 2.4f * noise1(fy * 0.8f) + 1.6f / (0.2f + d);
        for (int x = 0; x < w_; ++x) {
            const size_t i = static_cast<size_t>(y * w_ + x);
            if (shore_.keep[i] < 0.003f) {
                px_[i] = shore_.add[i];
                continue;
            }
            const float fx = static_cast<float>(x) / sx;
            const float chop = sin_(fx * reach * 0.8f + row * 7.0f + t * 1.1f) * sin_(fx * reach * 0.37f - row * 3.1f - t * 0.7f);
            const int from = std::clamp(static_cast<int>(static_cast<float>(x) + swell + chop * (1.0f + 2.0f * d)), 0, w_ - 1);
            const V3& above = px_[static_cast<size_t>(mirror * w_ + from)];
            // Crests catch more of the sky, troughs show the deep water.
            const float crest = chop > 0.45f ? 1.0f + (chop - 0.45f) * 2.4f : 0.86f + 0.14f * chop;
            V3 c = above * (keep * crest) + p.sea * (0.6f + 0.6f * d);
            if (foam_[i] > 0.02f) {
                const float wave = 0.5f + 0.5f * sin_(fx * 0.32f + t * 0.55f + 2.0f * sin_(fx * 0.11f - t * 0.2f));
                const float grain = hash(static_cast<uint32_t>(x * 31 + y * 7919));
                c += p.foam * (foam_[i] * (0.10f + 0.62f * wave * wave) * (0.35f + 0.65f * grain));
            }
            px_[i] = shore_.apply(i, c);
        }
    }
    // A thin bright line where the sea meets the sky.
    for (int x = 0; x < w_; ++x) {
        const size_t i = static_cast<size_t>(horizon_ * w_ + x);
        px_[i] += p.rim * (0.05f + 0.10f * static_cast<float>(is_planet_[i - static_cast<size_t>(w_)]));
    }
}

bool PlanetaryVistaScene::render(rgb_matrix::FrameCanvas* canvas)
{
    if (w_ <= 0)
        return false;
    if (built_ != world_->get().get())
        build();
    time_ += std::clamp(frame_context().delta_seconds, 0.0, 0.1);
    const float t = static_cast<float>(time_);

    std::copy(sky_.begin(), sky_.begin() + horizon_ * w_, px_.begin());
    for (const auto& s : stars_) px_[static_cast<size_t>(s.index)] += s.color * (0.70f + 0.30f * sin_(t * s.speed + s.phase));
    draw_meteor(t);

    const float shift = (1.0f - fract(t / RotationSeconds + 0.83f)) * TexW;
    for (const auto& q : planet_) {
        float u = q.lon + shift;
        if (u >= TexW)
            u -= TexW;
        const int i0 = std::min(TexW - 1, static_cast<int>(u)), i1 = (i0 + 1) & (TexW - 1);
        const int j0 = static_cast<int>(q.lat);
        const float fu = u - static_cast<float>(i0), fv = q.lat - static_cast<float>(j0);
        const V3* row0 = &clouds_[static_cast<size_t>(j0 * TexW)];
        const V3* row1 = row0 + TexW;
        px_[static_cast<size_t>(q.index)] = mix(mix(row0[i0], row0[i1], fu), mix(row1[i0], row1[i1], fu), fv) * q.light + q.rim;
    }

    // The near moon crosses the planet's face, the far one hangs in the open sky.
    const float pass = fract(t / 130.0f + 0.22f);
    draw_moon({-14.0f + 156.0f * pass, 47.0f - 26.0f * std::sin(Pi * pass), 5.2f, {0.92f, 0.86f, 0.80f}, 3}, true);
    const float drift = t * Tau / 420.0f;
    draw_moon({120.0f + 2.0f * sin_(drift), 13.0f + 2.0f * sin_.cos(drift), 3.2f, {0.55f, 0.66f, 0.85f}, 11}, false);

    for (size_t i = 0; i < static_cast<size_t>(horizon_ * w_); ++i) px_[i] = stacks_.apply(i, px_[i]);
    draw_sea(t);
    out_.blit(px_, w_, h_, canvas);
    return true;
}

Scenes::SceneDescriptor PlanetaryVistaScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "planetary";
    d.tags = {"ambient", "scenic", "scenery", "space", "sea", "calm", "soft", "depth", "fits:night", "fits:clear"};
    d.intensity = 0.32f;
    d.motion = 0.20f;
    d.music_affinity = 0.10f;
    d.performance_cost = 0.32f;
    const auto look = [](std::string id, std::string label, std::string description, const char* world) {
        Scenes::SceneVariant v;
        v.id = std::move(id);
        v.label = std::move(label);
        v.description = std::move(description);
        v.properties = {{"world", world}};
        return v;
    };
    d.variants = {look("violet", "Violet dusk", "A rose and violet giant over a glowing surf", "VIOLET"),
                  look("ember", "Ember world", "A burning orange giant over a dark red sea", "EMBER"),
                  look("ice", "Ice giant", "A pale turquoise giant over a cold sea", "ICE")};
    return d;
}

std::unique_ptr<Scenes::Scene> PlanetaryVistaSceneWrapper::create()
{
    return std::make_unique<PlanetaryVistaScene>();
}

}  // namespace AmbientScenes
