#include "DesertDunesScene.h"

#include "Backdrop.h"

namespace Hobbies {
namespace {

// Camera: design rows (128 × 128 design space) and dune-field units.
constexpr float Horizon = 58.0f;  // design row at eye level
constexpr float Focal = 110.0f;   // design px per field unit at distance 1
constexpr float Eye = 7.0f;       // camera height above the sand floor
constexpr float NearZ = 6.0f, FarZ = 260.0f, ZGrowth = 1.012f;
constexpr int DustW = 256, DustH = 128;  // tileable dust texture; the width is a power of two
constexpr int Samples = 2;          // sub-samples per pixel along each axis
constexpr int ColumnsPerFrame = 6;  // backdrop columns rebuilt per frame after a change of light
constexpr float CrossfadeSeconds = 3.0f;
constexpr float CaravanZ = 36.0f;    // distance the caravan walks at
constexpr int Camels = 3;
constexpr float CamelGap = 25.0f;      // design px from one animal to the next
constexpr float CaravanSpeed = 2.6f;   // design px per second
constexpr float TrackLength = 46.0f;   // design px of hoof prints left behind the last camel
constexpr float NoCaravan = -1000.0f;  // caravan_ while no caravan is out

// A dromedary walking right, without its legs: hide, lit back (h) and shaded belly (d).
constexpr int CamelW = 15, CamelH = 9, CamelLegs = 5;
constexpr std::array<const char*, CamelH> CamelShape{
    "...........hh..",  //
    "...........####",  //
    "....hh.....##.d",  //
    "...h###....##..",  //
    "..h####h..##...",  //
    ".h######h###...",  //
    "############...",  //
    "#.#########....",  //
    "#..ddddddd.....",
};

// Clear mornings around sunrise, 0..1: the desert turns rose and lavender.
float dawn_weight(const Environment::Look& look)
{
    return look.morning ? std::min(1.0f, look.twilight * 1.4f) * (1.0f - look.overcast) * (1.0f - look.storm) : 0.0f;
}

// Wind direction across the field: crests run across it, slip faces face downwind.
constexpr float WindCos = 0.9004471f, WindSin = 0.4349655f;  // 0.45 rad

constexpr float DuneSpacing = 13.0f;  // field units from crest to crest
constexpr float CrestPhase = 0.72f;   // where the crest sits between two troughs

// Position within a dune, 0..1 downwind: windward slope up to CrestPhase, then the slip face.
float dune_phase(float u, float v, float detail)
{
    const float wander = 3.0f * std::sin(v / 7.0f) + 1.6f * std::sin(v / 17.0f + 2.0f) + 0.8f * detail * std::sin(v / 3.1f + 1.0f);
    const float p = (u + wander) / DuneSpacing;
    return p - std::floor(p);
}

// Height of the sand at field position (x, z). Transverse dunes with sinuous crests,
// a gentle windward slope and a steep slip face; `detail` fades the finest wiggles
// in the distance. Big hazy ridges far away shape the skyline.
float dune_height(float x, float z, float detail)
{
    const float u = x * WindCos + z * WindSin, v = -x * WindSin + z * WindCos;
    const float p = dune_phase(u, v, detail);
    constexpr float crest = CrestPhase;
    float profile;
    if (p < crest) {
        const float r = p / crest;
        profile = 0.5f * r + 0.5f * std::sin(0.5f * kPi * r);
    }
    else {
        const float r = (1.0f - p) / (1.0f - crest);
        profile = std::pow(r, 1.6f);
    }
    const float amp = 2.0f + 1.1f * std::sin(v / 21.0f + 0.5f) * std::sin(u / 29.0f) + 0.5f * std::sin(v / 9.0f + u / 11.0f);
    const float swell = 0.8f * std::sin(x / 23.0f + 1.3f) * std::sin(z / 31.0f);
    const float distant = smoothstep(70.0f, 170.0f, z);
    const float ridges = distant * (6.0f + 4.0f * std::sin(x / 41.0f + 0.7f) * std::sin(z / 57.0f + 1.1f));
    return amp * profile + swell + ridges;
}

// Slope (d/dx, d/dz) of the fine wind ripples on the near sand; they only bend the light.
std::pair<float, float> ripple_slope(float x, float z)
{
    const float u = x * WindCos + z * WindSin, v = -x * WindSin + z * WindCos;
    const float c = 0.012f * std::cos(u * 18.0f + 2.0f * std::sin(v * 1.3f));
    const float dv = 2.6f * std::cos(v * 1.3f);
    return {c * (18.0f * WindCos - dv * WindSin), c * (18.0f * WindSin + dv * WindCos)};
}

// The look without a lightning flash: a sandstorm's lightning would light the sand and
// camels a cold white for a frame, so the desert ignores it.
Environment::Look steady(const Environment::Look& look)
{
    Environment::Look calm = look;
    calm.flash = 0.0f;
    return calm;
}

}  // namespace

DesertDunesScene::DesertDunesScene()
{
    Environment::Adapt adapt;
    adapt.season = false;  // the desert looks the same all year
    // Clear skies and drifting cloud; a storm becomes a sandstorm.
    adapt.weather_allowed = {Environment::Weather::Clear, Environment::Weather::PartlyCloudy, Environment::Weather::Overcast,
                             Environment::Weather::Storm};
    use_environment({Environment::TimeOfDay::Dusk, Environment::Weather::Clear, Environment::Season::Summer}, adapt);
    use_music_layer();
}

void DesertDunesScene::initialize(int width, int height)
{
    HobbySceneBase::initialize(width, height);
    backdrop_.clear();
    previous_.clear();
    fade_ = 0.0f;
    build_.next = -1;
    grains_.clear();
    // The caravan is already on its way when the scene opens.
    caravan_ = 84.0f;
    caravanWait_ = 0.0f;
    spawn_ = 0.0f;
    // Torn, wind-drawn dust that tiles in both directions.
    dust_.resize(static_cast<size_t>(DustW * DustH));
    for (int y = 0; y < DustH; ++y)
        for (int x = 0; x < DustW; ++x) {
            const float u = 2.0f * kPi * x / DustW, v = 2.0f * kPi * y / DustH;
            const float n = std::sin(2 * u + 2 * v + 1.5f * std::sin(u - v)) +
                            0.6f * std::sin(3 * u - 3 * v + 1.6f * std::sin(2 * u + 2 * v)) +
                            0.35f * std::sin(5 * u + 5 * v + 1.4f * std::sin(3 * u - 2 * v));
            dust_[static_cast<size_t>(y * DustW + x)] = smoothstep(-0.7f, 1.9f, n);
        }
}

void DesertDunesScene::start_build()
{
    const auto& L = env();
    Canvas bg;
    bg.resize(cv_.w, cv_.h);
    const Environment::Surface s{bg.px.data(), bg.w, bg.h, 1.0f};
    const float W = static_cast<float>(bg.w), sy = bg.h / 128.0f, k = std::min(bg.w, bg.h) / 128.0f;
    const float horizon = Horizon * sy;

    Environment::paint_sky(s, L, horizon + 4 * sy);
    const float dawn = dawn_weight(L);
    if (dawn > 0.0f) {
        // Cool lavender overhead, a narrow rose band above the dunes.
        const Rgb top{0.17f, 0.21f, 0.47f}, middle{0.46f, 0.39f, 0.66f}, low{0.86f, 0.55f, 0.65f};
        for (int y = 0; y < std::min(bg.h, static_cast<int>(horizon + 4 * sy)); ++y) {
            const float v = (y + 0.5f) / horizon;
            const Rgb c = v < 0.62f ? mix(top, middle, v / 0.62f) : mix(middle, low, smoothstep(0.62f, 1.0f, v));
            for (int x = 0; x < bg.w; ++x) bg.blend(x, y, c, 0.82f * dawn);
        }
    }
    // Fine dust pales the sky just above the dunes by day.
    const float dustBand = 0.4f * (1.0f - dawn) * L.daylight * (1.0f - L.overcast) * (1.0f - L.storm);
    if (dustBand > 0.0f)
        for (int y = 0; y < std::min(bg.h, static_cast<int>(horizon + 4 * sy)); ++y)
            for (int x = 0; x < bg.w; ++x)
                bg.blend(x, y, Rgb{0.93f, 0.88f, 0.78f}, dustBand * smoothstep(horizon - 26 * sy, horizon, y + 0.5f));
    // Desert nights are clear and dark: plenty of stars and a large moon.
    Environment::paint_stars(s, L, horizon, 1.7f, 31, 90);
    Environment::paint_sun(s, L, Environment::sun_point(L, W, horizon), 7.0f * k);
    Environment::paint_moon(s, L, Environment::moon_point(L, W, horizon * 0.8f), 8.5f * k);

    auto& b = build_;
    b.skyStage = bg.px;
    b.px = std::move(bg.px);
    b.ground.assign(static_cast<size_t>(cv_.w), static_cast<float>(cv_.h));
    b.cover.assign(static_cast<size_t>(cv_.w), static_cast<float>(cv_.h));
    b.crests.clear();

    // Light comes from the sun by day and the moon at night. The field is mirrored
    // so the long windward slopes always face the light and the slip faces fall
    // into shadow, whichever side the light is on.
    const bool moon = L.night > 0.5f;
    const float lightX = moon ? Environment::moon_point(L, W, horizon).x / W : L.sun_x;
    b.mirror = lightX > 0.5f ? -1.0f : 1.0f;
    const float elevation = (moon ? 28.0f : std::max(L.sun_elevation, 14.0f - 4.0f * dawn)) * kPi / 180.0f;
    const float azimuth = (lightX - 0.5f) * 3.2f;
    b.lx = std::sin(azimuth) * std::cos(elevation) * b.mirror;
    b.ly = std::sin(elevation);
    b.lz = std::cos(azimuth) * std::cos(elevation);
    b.tanElevation = std::tan(elevation);
    // The view drifts slowly across the dune sea as the light moves through the day.
    b.pan = 70.0f * lightX;
    const float veiled = (1.0f - 0.7f * L.overcast) * (1.0f - 0.15f * L.storm);
    b.direct = veiled * (moon ? 0.5f + 0.8f * L.moon_light : 1.0f);
    b.ambient = (0.35f + 0.3f * (1.0f - veiled)) * (1.0f - 0.6f * L.night);
    b.fog = (1.0f - 0.6f * L.night) * (1.0f - 0.25f * L.daylight);

    const auto calm = steady(L);
    Rgb sand = from_env(calm.lit(to_env({0.92f, 0.68f, 0.42f})));
    if (L.night > 0.0f) {
        // Moonlit sand turns blue-grey.
        const float luma = 0.3f * sand.r + 0.55f * sand.g + 0.15f * sand.b;
        sand = mix(sand, scale(Rgb{0.58f, 0.66f, 0.98f}, luma * (0.6f + 0.5f * L.moon_light)), 0.75f * L.night);
    }
    // Under a sandstorm the light is dim but the airborne dust brightens the sand around it.
    b.sand = scale(sand, 1.0f + 0.3f * L.storm);
    // Shadows are a cool plum lit by the sky, never black.
    const float luma = 0.3f * sand.r + 0.55f * sand.g + 0.15f * sand.b;
    b.shade = mix(mix(scale(Rgb{0.42f, 0.30f, 0.44f}, luma * 1.6f), scale(from_env(L.zenith), 0.6f), 0.2f), Rgb{0.02f, 0.03f, 0.08f},
                  0.6f * L.night);
    b.moon = L.night * (1.0f - L.storm);
    b.silver = scale(Rgb{0.50f, 0.60f, 0.84f}, (0.55f + 0.45f * L.moon_light) * (1.0f - 0.45f * L.overcast));
    b.dark = {0.014f, 0.020f, 0.052f};
    b.toneFrom = 0.16f;
    b.toneTo = 0.88f;
    b.bounce = {0.045f, 0.080f, 0.200f};  // night sky reflected into the deepest shadows
    b.rim = mix(mix(scale(b.sand, 1.35f), Rgb{1.0f, 0.93f, 0.78f}, 0.25f * L.daylight), scale(b.silver, 1.45f), b.moon);
    b.rimStrength = (0.45f + 0.35f * b.moon) * (1.0f - 0.5f * L.overcast * (1.0f - L.storm));
    if (dawn > 0.0f) {
        // The first light is rose on the slopes and leaves long lavender shadows.
        b.toneFrom = std::lerp(b.toneFrom, 0.02f, dawn);
        b.toneTo = std::lerp(b.toneTo, 0.62f, dawn);
        b.silver = mix(b.silver, {0.88f, 0.55f, 0.58f}, dawn);
        b.dark = mix(b.dark, {0.17f, 0.14f, 0.32f}, dawn);
        b.bounce = mix(b.bounce, {0.10f, 0.08f, 0.13f}, dawn);
        b.rim = mix(b.rim, {1.0f, 0.78f, 0.76f}, dawn);
        b.rimStrength = std::lerp(b.rimStrength, 0.7f, dawn);
        b.moon = std::max(b.moon, 0.88f * dawn);
    }
    if (L.storm > 0.0f) {
        // The dunes have to stand out against bright dust: dark bodies with a pale, blown crest.
        b.direct = std::lerp(b.direct, 0.95f, L.storm);
        b.sand = mix(b.sand, scale(Rgb{0.88f, 0.54f, 0.27f}, 1.0f - 0.7f * L.night), 0.8f * L.storm);
        b.shade = mix(b.shade, scale(b.sand, 0.22f), L.storm);
        b.rim = mix(b.rim, scale(Rgb{1.0f, 0.74f, 0.42f}, 1.0f - 0.7f * L.night), L.storm);
        b.ambient *= 1.0f - 0.45f * L.storm;
    }
    b.next = 0;
}

void DesertDunesScene::build_columns(int count)
{
    auto& b = build_;
    const int W = cv_.w, H = cv_.h;
    const float sx = W / 128.0f, sy = H / 128.0f;
    const int rows = H * Samples;
    // Running sums of the dune colour per pixel row and how many sub-samples hit the dunes.
    std::vector<float> sum(static_cast<size_t>(H * 3));
    std::vector<int> hits(static_cast<size_t>(H));
    const int end = std::min(W, b.next + count);
    for (int x = b.next; x < end; ++x) {
        std::fill(sum.begin(), sum.end(), 0.0f);
        std::fill(hits.begin(), hits.end(), 0);
        // The haze takes on the colour of the sky right behind the dunes.
        const size_t hz = (static_cast<size_t>(std::clamp((Horizon - 2.0f) * sy, 0.0f, H - 1.0f)) * W + x) * 3;
        // By day it keeps some of the sand's warmth.
        const Rgb haze = mix(Rgb{b.skyStage[hz], b.skyStage[hz + 1], b.skyStage[hz + 2]}, b.sand, 0.3f * env().daylight);
        for (int sub = 0; sub < Samples; ++sub) {
            const float ray = ((x + (sub + 0.5f) / Samples) / sx - 64.0f) / Focal * b.mirror;
            const float pan = b.pan;
            int top = rows;  // first sub-row drawn so far, from the bottom up
            float lastZ = 0.0f;
            for (float z = NearZ; z < FarZ && top > 0; z *= ZGrowth) {
                const float fx = ray * z + pan;
                const float detail = std::clamp(1.0f - (z - 40.0f) / 80.0f, 0.0f, 1.0f);
                const float h = dune_height(fx, z, detail);
                const float row = (Horizon + (Eye - h) * Focal / z) * sy * Samples;
                if (sub == 0 && z >= CaravanZ && lastZ < CaravanZ)
                    b.ground[static_cast<size_t>(x)] = row / Samples;
                if (row >= top) {
                    continue;
                }
                const int y0 = std::max(0, static_cast<int>(std::floor(row)));
                // A big jump in distance means this sample shows over the crest of a nearer dune.
                if (sub == 0 && lastZ > 0.0f && z > lastZ * 1.25f && b.crests.size() < 800)
                    b.crests.push_back({x + 0.5f, static_cast<float>(top) / Samples, lastZ});

                // Light: surface normal from the slope, ripples on the near sand, shadows cast by nearer crests.
                // The slope is measured over a few pixels, so sharp crests catch the light as soft rims.
                const float nearFade = std::clamp((18.0f - z) / 8.0f, 0.0f, 1.0f);
                const float e = std::clamp(0.025f * z, 0.05f, 0.25f);
                const auto [rx, rz] = ripple_slope(fx, z);
                const float gx = (dune_height(fx + e, z, detail) - dune_height(fx - e, z, detail)) / (2.0f * e) + nearFade * rx;
                const float gz = (dune_height(fx, z + e, detail) - dune_height(fx, z - e, detail)) / (2.0f * e) + nearFade * rz;
                const float inv = 1.0f / std::sqrt(gx * gx + 1.0f + gz * gz);
                const float nx = -gx * inv, ny = inv, nz = -gz * inv;
                // A soft terminator, so slip faces darken over a few pixels below the crest.
                const float facing = nx * b.lx + ny * b.ly + nz * b.lz;
                float light = facing > 0.2f ? facing : 0.2f * smoothstep(-0.15f, 0.2f, facing);
                if (light > 0.0f) {
                    const float flat = 1.0f / std::sqrt(b.lx * b.lx + b.lz * b.lz);
                    const float hx = b.lx * flat, hz2 = b.lz * flat;
                    for (float t = 0.9f; t < 30.0f && light > 0.0f; t *= 1.45f) {
                        const float above = dune_height(fx + hx * t, z + hz2 * t, detail) - (h + t * b.tanElevation);
                        light *= std::clamp(1.0f - above * 1.4f, 0.0f, 1.0f);
                    }
                }
                // Far away the faces blend into soft bands instead of a field of dark specks.
                light = std::lerp(light, 0.6f, 0.7f * smoothstep(60.0f, 170.0f, z)) * b.direct;
                // Crest line: a bright rim about a pixel wide. The slip face is darkest right
                // below it and lightens toward the trough.
                const float phase = dune_phase(fx * WindCos + z * WindSin, -fx * WindSin + z * WindCos, detail);
                const float fromCrest = (phase - CrestPhase) * DuneSpacing;
                const float reach = 1.2f * z / Focal;
                const float crisp = smoothstep(130.0f, 45.0f, z);
                const float rim = std::max(0.0f, 1.0f - (fromCrest > 0.0f ? 2.5f : -0.7f) * fromCrest / reach) * crisp *
                                  (0.7f + 0.3f * std::sin(z * 0.9f + fx * 0.5f));
                if (fromCrest > 0.0f)
                    light *= std::lerp(1.0f, smoothstep(0.0f, 0.8f, (phase - CrestPhase) / (1.0f - CrestPhase)), 0.8f * crisp);
                const float sky = 0.55f + 0.25f * ny;
                Rgb c = scale(b.sand, (b.ambient + 0.9f * light) * sky * 1.45f);
                c = mix(c, b.shade, (1.0f - light) * 0.35f);
                if (b.moon > 0.0f) {
                    // Moonlight (and the first light of dawn) gets its own tones: silver where it
                    // lands, near-black where it does not, with sky light filling toward the trough.
                    const float hit = light / std::max(b.direct, 0.01f);
                    const float tone = smoothstep(b.toneFrom, b.toneTo, hit);
                    const float slip = std::max(0.0f, (phase - CrestPhase) / (1.0f - CrestPhase));
                    const float fill = fromCrest > 0.0f ? 0.12f + 0.88f * slip * slip : 0.55f;
                    const Rgb dim{b.dark.r + b.bounce.r * fill, b.dark.g + b.bounce.g * fill, b.dark.b + b.bounce.b * fill};
                    c = mix(c, mix(dim, b.silver, tone), b.moon);
                }
                c = mix(c, b.rim, rim * b.rimStrength);
                const float fog = std::pow(std::clamp((z - 15.0f) / 180.0f, 0.0f, 1.0f), 0.7f) * b.fog;
                c = mix(c, haze, 0.55f * fog);
                for (int y = y0; y < top; ++y) {
                    const size_t r = static_cast<size_t>(y / Samples);
                    sum[r * 3] += c.r;
                    sum[r * 3 + 1] += c.g;
                    sum[r * 3 + 2] += c.b;
                    ++hits[r];
                }
                top = y0;
                lastZ = z;
                if (sub == 0 && z < CaravanZ * 0.85f)
                    b.cover[static_cast<size_t>(x)] = static_cast<float>(top) / Samples;
            }
        }
        // Average the sub-samples; pixels the dunes never touched stay exactly the sky.
        constexpr int n = Samples * Samples;
        for (int y = 0; y < H; ++y) {
            const int k = hits[static_cast<size_t>(y)];
            if (k == 0)
                continue;
            float* p = &b.px[static_cast<size_t>((y * W + x) * 3)];
            for (int c = 0; c < 3; ++c) p[c] = (sum[static_cast<size_t>(y * 3 + c)] + p[c] * static_cast<float>(n - k)) / n;
        }
    }
    b.next = end;
}

void DesertDunesScene::finish_build()
{
    auto& b = build_;
    sky_.assign(static_cast<size_t>(cv_.w * cv_.h), 0);
    Canvas staged;
    staged.resize(cv_.w, cv_.h);
    staged.px = b.px;
    for (size_t i = 0; i < sky_.size(); ++i) sky_[i] = unchanged(staged, b.skyStage, i);
    // The music bars pass behind the sun instead of lighting up across it.
    barMask_ = sky_;
    const auto& L = env();
    if (L.daylight > 0.05f) {
        const auto sun = Environment::sun_point(L, static_cast<float>(cv_.w), Horizon * cv_.h / 128.0f);
        const float r = 8.0f * std::min(cv_.w, cv_.h) / 128.0f;
        for (int y = 0; y < cv_.h; ++y)
            for (int x = 0; x < cv_.w; ++x) {
                const float dx = x + 0.5f - sun.x, dy = y + 0.5f - sun.y;
                if (dx * dx + dy * dy < r * r)
                    barMask_[static_cast<size_t>(y * cv_.w + x)] = 0;
            }
    }
    if (!backdrop_.empty()) {
        previous_ = std::move(backdrop_);
        fade_ = 1.0f;
    }
    backdrop_ = std::move(b.px);
    groundRow_ = std::move(b.ground);
    coverRow_ = std::move(b.cover);
    crests_ = std::move(b.crests);
    // Sand blows off the crests toward the slip faces.
    windDir_ = b.mirror;
    b.next = -1;
}

void DesertDunesScene::draw_shimmer()
{
    // Hot air over the far dunes bends the light: rows near the horizon waver sideways.
    const auto& L = env();
    const float heat = L.daylight * (1.0f - L.overcast) * (1.0f - L.storm) * std::clamp((L.temperature - 8.0f) / 22.0f, 0.35f, 1.0f);
    if (heat < 0.05f)
        return;
    const float sy = cv_.h / 128.0f, sx = cv_.w / 128.0f;
    const int y0 = static_cast<int>((Horizon - 6) * sy), y1 = static_cast<int>((Horizon + 6) * sy);
    row_.resize(static_cast<size_t>(cv_.w * 3));
    for (int y = std::max(0, y0); y < std::min(cv_.h, y1); ++y) {
        const float fade = 1.0f - std::fabs((y - (y0 + y1) * 0.5f) / ((y1 - y0) * 0.5f));
        const float shift = heat * fade * 2.6f * sx * std::sin(t_ * 1.6f + y * 1.7f) * std::sin(t_ * 0.6f + y * 0.6f);
        std::copy_n(cv_.at(0, y), row_.size(), row_.begin());
        for (int x = 0; x < cv_.w; ++x) {
            const float src = std::clamp(x - shift, 0.0f, cv_.w - 1.001f);
            const int i = static_cast<int>(src);
            const float f = src - static_cast<float>(i);
            float* p = cv_.at(x, y);
            for (int c = 0; c < 3; ++c) p[c] = row_[i * 3 + c] * (1 - f) + row_[(i + 1) * 3 + c] * f;
        }
    }
}

void DesertDunesScene::draw_grains(float raw_dt)
{
    // Sand blows off the crests toward the slip faces in thin wisps, and low streams of
    // sand skim over the near slopes; a storm lifts much more.
    const auto& L = env();
    if (crests_.empty())
        return;
    const float sx = cv_.w / 128.0f, sy = cv_.h / 128.0f;
    const float wind = 0.35f + std::fabs(L.wind) + 1.5f * L.storm;
    spawn_ += raw_dt * (7.0f * wind + 60.0f * L.storm) * render_quality_scale();
    while (spawn_ >= 1.0f && grains_.size() < 240) {
        spawn_ -= 1.0f;
        Grain g{};
        if (rnd() < 0.35f) {
            // A stream of sand skimming over the near slopes.
            g.x = rnd() * cv_.w;
            g.y = (Horizon + 22.0f + rnd() * (128.0f - Horizon - 24.0f)) * sy;
            const float nearness = 0.6f + 0.8f * (g.y / cv_.h);
            g.vx = windDir_ * (12.0f + 10.0f * rnd()) * nearness * sx * (1.0f + 1.5f * L.storm);
            g.vy = 0.4f * (rnd() - 0.5f) * sy;
            g.trail = (2.0f + 3.0f * rnd()) * nearness * sx;
            g.max_life = g.life = 1.2f + 1.6f * rnd();
        }
        else {
            // A wisp off a crest; nearer crests are favoured so the wisps show.
            const Crest* c = &crests_[static_cast<size_t>(rnd() * (crests_.size() - 1))];
            for (int i = 0; i < 2; ++i) {
                const Crest* o = &crests_[static_cast<size_t>(rnd() * (crests_.size() - 1))];
                if (o->z < c->z)
                    c = o;
            }
            const float nearness = std::clamp(25.0f / c->z, 0.35f, 1.6f);
            const bool storm = L.storm * rnd() > 0.3f;
            g.x = c->x;
            g.y = storm ? (Horizon - 8 + rnd() * 70) * sy : c->y - rnd() * 1.2f * sy;
            g.vx = windDir_ * (7.0f + 9.0f * rnd()) * nearness * sx * (1.0f + 2.5f * L.storm);
            g.vy = (-1.5f + 3.0f * rnd()) * nearness * sy;
            g.trail = (3.0f + 5.0f * rnd() + 6.0f * L.storm) * nearness * sx;
            g.max_life = g.life = 0.7f + 1.1f * rnd();
        }
        grains_.push_back(g);
    }
    if (spawn_ > 1.0f)
        spawn_ = 0.0f;
    // Grains flying in a storm catch the same light as the sheets of dust.
    const Rgb dust =
        mix(from_env(steady(L).lit(to_env({0.98f, 0.84f, 0.62f}), 0.2f)), scale(Rgb{1.0f, 0.76f, 0.45f}, 1.0f - 0.7f * L.night), L.storm);
    for (auto& g : grains_) {
        g.life -= raw_dt;
        g.x += g.vx * raw_dt;
        g.y += g.vy * raw_dt;
        g.vy += 2.0f * sy * raw_dt;
        const float a = (0.45f - 0.1f * L.storm) * std::sin(kPi * std::clamp(g.life / g.max_life, 0.0f, 1.0f));
        // A short trail behind the grain, fading toward its tail.
        const int steps = std::max(1, static_cast<int>(g.trail + 0.5f));
        for (int i = 0; i < steps; ++i) {
            const float px = g.x - windDir_ * static_cast<float>(i) - 0.5f;
            const int col = static_cast<int>(std::floor(px));
            const float u = px - static_cast<float>(col);
            const float ai = a * (1.0f - static_cast<float>(i) / static_cast<float>(steps + 1));
            cv_.blend(col, static_cast<int>(g.y), dust, ai * (1.0f - u));
            cv_.blend(col + 1, static_cast<int>(g.y), dust, ai * u);
        }
    }
    const float w = static_cast<float>(cv_.w);
    std::erase_if(grains_, [w](const Grain& g) { return g.life <= 0.0f || g.x < -8.0f || g.x > w + 8.0f; });
}

void DesertDunesScene::draw_dawn_mist(float dawn)
{
    // Cold air pools between the dunes and drifts off as thin mist.
    if (dawn < 0.03f)
        return;
    const float sx = cv_.w / 128.0f, sy = cv_.h / 128.0f;
    const Rgb mist{0.78f, 0.68f, 0.82f};
    const float drift = t_ * 2.4f;
    const int whole = static_cast<int>(drift);
    const float part = drift - static_cast<float>(whole);
    const int y1 = std::min(cv_.h, static_cast<int>(96 * sy));
    for (int y = static_cast<int>((Horizon - 3) * sy); y < y1; ++y) {
        const float dy = (y + 0.5f) / sy;
        const float band = smoothstep(Horizon - 3.0f, Horizon + 3.0f, dy) * smoothstep(96.0f, 66.0f, dy) * 0.62f * dawn;
        const float* row = &dust_[static_cast<size_t>(static_cast<int>(dy * 1.4f) % DustH * DustW)];
        for (int x = 0; x < cv_.w; ++x) {
            const int i = static_cast<int>(static_cast<float>(x) / sx) - whole;
            const float a = row[static_cast<size_t>(i & (DustW - 1))], b = row[static_cast<size_t>((i - 1) & (DustW - 1))];
            cv_.blend(x, y, mist, band * (0.25f + 0.75f * (a + (b - a) * part)));
        }
    }
}

void DesertDunesScene::draw_caravan(float dt)
{
    if (caravan_ <= NoCaravan) {
        caravanWait_ -= dt;
        if (caravanWait_ > 0.0f)
            return;
        caravan_ = -static_cast<float>(CamelW);
    }
    caravan_ += CaravanSpeed * dt;
    const float tail = caravan_ - CamelGap * static_cast<float>(Camels - 1);
    if (tail - TrackLength > 134.0f) {
        caravan_ = NoCaravan;
        caravanWait_ = 15.0f + 25.0f * rnd();
        return;
    }
    const auto& L = env();
    const float sx = cv_.w / 128.0f, sy = cv_.h / 128.0f;
    // The visible sand line at the caravan's distance: a nearer ridge where one rises in front (design rows).
    const auto ground = [&](float x, int reach) {
        float total = 0.0f;
        int n = 0;
        for (int j = -reach; j <= reach; ++j) {
            const int col = static_cast<int>((x + static_cast<float>(j)) * sx);
            if (col < 0 || col >= cv_.w)
                continue;
            total += std::min(groundRow_[static_cast<size_t>(col)], coverRow_[static_cast<size_t>(col)]);
            ++n;
        }
        return n ? total / static_cast<float>(n) / sy : Horizon + 20.0f;
    };
    // One design pixel; on a small panel several share a pixel.
    const float share = std::min(1.0f, 0.4f + 0.6f * sx * sy);
    const auto put = [&](int x, int y, Rgb c, float a) {
        const int x0 = static_cast<int>(std::floor(x * sx)), y0 = static_cast<int>(std::floor(y * sy));
        const int x1 = std::max(x0 + 1, static_cast<int>(std::floor((x + 1) * sx)));
        const int y1 = std::max(y0 + 1, static_cast<int>(std::floor((y + 1) * sy)));
        for (int j = y0; j < y1; ++j)
            for (int i = x0; i < x1; ++i) cv_.blend(i, j, c, a * share);
    };
    // Dark animals with a lit back: they read against bright sand, moonlit slopes and dust alike.
    const auto calm = steady(L);
    const auto subject = [&](Rgb c) { return from_env(calm.subject(to_env(c))); };
    const float gloom = std::max(0.92f * L.night, 0.45f * L.twilight);
    const Rgb hide = mix(mix(subject({0.36f, 0.21f, 0.11f}), {0.030f, 0.024f, 0.045f}, gloom), {0.20f, 0.10f, 0.05f}, L.storm);
    const Rgb belly = scale(hide, 0.6f), lit = mix(hide, build_.rim, 0.62f);
    const Rgb red = mix(subject({0.72f, 0.16f, 0.12f}), {0.30f, 0.07f, 0.10f}, 0.7f * L.night);
    const Rgb blue = mix(subject({0.16f, 0.36f, 0.50f}), {0.08f, 0.16f, 0.32f}, 0.7f * L.night);
    const Rgb linen = mix(subject({0.88f, 0.80f, 0.66f}), {0.42f, 0.47f, 0.62f}, 0.8f * L.night);
    const float solid = 1.0f - 0.22f * L.storm;

    // Hoof prints, fading out behind the last camel; the wind covers them quickly in a storm.
    const float reach = TrackLength * (1.0f - 0.5f * L.storm);
    const Rgb print = mix(build_.shade, build_.dark, build_.moon);
    for (int x = std::max(0, static_cast<int>(tail - reach)); x < std::min(128, static_cast<int>(caravan_)); ++x) {
        if (x % 4 > 1)
            continue;
        const float age = std::max(0.0f, tail - static_cast<float>(x)) / reach;
        put(x, static_cast<int>(ground(static_cast<float>(x), 1)) + 1 + x % 4, print, 0.75f * (1.0f - age));
    }

    for (int n = Camels - 1; n >= 0; --n) {
        // Uneven gaps look less like a carousel.
        const float x = caravan_ - CamelGap * static_cast<float>(n) + (n == 1 ? 2.0f : 0.0f);
        if (x < -9.0f || x > 137.0f)
            continue;
        const int left = static_cast<int>(std::floor(x)) - CamelW / 2;
        const int foot = static_cast<int>(std::lround(ground(x - 1.0f, 5)));
        const float phase = x * 0.75f + static_cast<float>(n) * 2.1f;  // each animal in its own step
        const int top = foot - CamelLegs - CamelH + (std::sin(phase * 2.0f) > 0.55f ? 1 : 0);
        for (int i = 1; i < 12; ++i) put(left + i, foot + 1, print, 0.55f * solid);  // contact shadow
        // Camels pace: both legs of one side move together.
        for (int leg = 0; leg < 4; ++leg) {
            const bool distant = leg % 2 != 0;
            const float swing = 1.8f * std::sin(phase + (distant ? kPi : 0.0f));
            const int hip = left + (leg < 2 ? 3 : 9) + (distant ? 1 : 0);
            for (int j = 0; j < CamelLegs; ++j)
                put(hip + static_cast<int>(std::lround(swing * static_cast<float>(j) / (CamelLegs - 1))), foot - CamelLegs + 1 + j,
                    distant ? belly : hide, solid);
        }
        for (int j = 0; j < CamelH; ++j)
            for (int i = 0; i < CamelW; ++i) {
                const char part = CamelShape[static_cast<size_t>(j)][i];
                if (part != '.')
                    put(left + i, top + 1 + j, part == 'h' ? lit : part == 'd' ? belly : hide, solid);
            }
        // A saddle cloth with a pale hem; the others carry packs behind the hump.
        for (int i = 3; i <= 6; ++i) {
            put(left + i, top + 5, n == 1 ? blue : red, solid);
            put(left + i, top + 6, n == 1 ? blue : red, solid);
            put(left + i, top + 7, linen, 0.8f * solid);
        }
        if (n != 0) {
            for (int j = 0; j < 3; ++j)
                for (int i = 0; i < 3; ++i) put(left + 1 + i, top + 3 + j, j == 0 ? linen : scale(linen, 0.6f), solid);
            continue;
        }
        // The lead camel carries a rider in a red robe and pale headcloth.
        for (int j = 0; j < 4; ++j)
            for (int i = 0; i < 3; ++i) put(left + 4 + i, top - 1 + j, i == 0 ? scale(red, 0.65f) : red, solid);
        for (int j = 0; j < 2; ++j)
            for (int i = 0; i < 2; ++i) put(left + 5 + i, top - 3 + j, linen, solid);
        // After dark the rider carries a lantern, a small warm light moving over the dunes.
        if (L.night > 0.05f) {
            const float flicker = 0.85f + 0.15f * std::sin(t_ * 9.0f) * std::sin(t_ * 5.3f);
            cv_.glow((left + 8.5f) * sx, (top + 2.5f) * sy, 7.0f * sx, Rgb{1.0f, 0.58f, 0.22f}, 0.42f * L.night * flicker);
            put(left + 8, top + 2, {1.0f, 0.86f, 0.52f}, 0.95f * L.night);
        }
    }
}

void DesertDunesScene::draw_sandstorm()
{
    const auto& L = env();
    if (L.storm < 0.02f)
        return;
    // One wall of lit dust stands behind and over the dunes: it hides the horizon completely
    // and thins out toward the viewer, so the near dunes emerge from it. Torn sheets of sand
    // race through it, and now and then the wind drops and shows more of the dune field.
    const float sx = cv_.w / 128.0f, sy = cv_.h / 128.0f;
    const float bright = (0.80f + 0.20f * L.daylight) * (1.0f - 0.72f * L.night);
    const Rgb high = scale(Rgb{0.50f, 0.27f, 0.15f}, bright), low = scale(Rgb{0.90f, 0.57f, 0.28f}, bright);
    const Rgb gust = scale(Rgb{1.0f, 0.76f, 0.45f}, bright), glow = scale(Rgb{0.42f, 0.30f, 0.14f}, 1.0f - L.night);
    const float lull = smoothstep(-0.2f, 0.7f, std::sin(t_ * 0.3f));
    const size_t w = static_cast<size_t>(cv_.w);
    const float sunX = Environment::sun_point(L, static_cast<float>(cv_.w), Horizon * sy).x / sx;
    constexpr float SunY = 27.0f;
    columnTops_.resize(w);
    for (size_t x = 0; x < w; ++x) {
        const float off = ((static_cast<float>(x) + 0.5f) / sx - sunX) / 30.0f;
        columnTops_[x] = std::exp(-off * off);
    }
    // Two sheets: a slow, tall one far off and a fast, low one near the viewer.
    const int farShift = static_cast<int>(t_ * 26.0f), nearShift = static_cast<int>(t_ * 74.0f);
    const int step = windDir_ > 0.0f ? 1 : -1;
    for (int y = 0; y < cv_.h; ++y) {
        const float dy = (y + 0.5f) / sy;
        const Rgb wall = mix(high, low, smoothstep(0.0f, Horizon, dy));
        const float sunRow = std::exp(-(dy - SunY) * (dy - SunY) / 520.0f);
        const float veil = 1.0f - smoothstep(Horizon - 1.0f, Horizon + 36.0f, dy);
        const float cover = L.storm * (0.04f + 0.93f * veil * (1.0f - 0.25f * lull * (1.0f - veil)));
        const float farAmount = L.storm * (0.10f + 0.40f * veil);
        const float nearAmount =
            L.storm * (0.12f + 0.40f * smoothstep(24.0f, 74.0f, dy) - 0.26f * smoothstep(82.0f, 126.0f, dy)) * (1.0f - 0.45f * lull);
        const float* farRow = &dust_[static_cast<size_t>(static_cast<int>(dy) % DustH * DustW)];
        const float* nearRow = &dust_[static_cast<size_t>((static_cast<int>(dy) + 57) % DustH * DustW)];
        // Gaps between the sheets open the view to the crests in the middle distance.
        const float open = 0.62f * smoothstep(Horizon + 1.0f, Horizon + 9.0f, dy);
        const int lean = static_cast<int>(dy * 0.55f);
        for (int x = 0; x < cv_.w; ++x) {
            const size_t i = static_cast<size_t>(y * cv_.w + x);
            const int dx = static_cast<int>(static_cast<float>(x) / sx) * step;
            const float a = farRow[static_cast<size_t>((dx + lean - farShift) & (DustW - 1))];
            const float n = nearRow[static_cast<size_t>((dx - lean - nearShift) & (DustW - 1))];
            const float light = sunRow * columnTops_[static_cast<size_t>(x)];
            // Thicker dust between the sheets is darker, so they show against the sky as well.
            const float body = 0.80f + 0.30f * a;
            const Rgb air{(wall.r + glow.r * light) * body, (wall.g + glow.g * light) * body, (wall.b + glow.b * light) * body};
            cv_.blend(x, y, air, sky_[i] ? L.storm * 0.95f : cover * (1.0f - open * (1.0f - a)));
            cv_.blend(x, y, gust, farAmount * a * a * 0.6f + nearAmount * n * n);
        }
    }
    // The sun is a pale coin behind the dust and fades when a sheet passes it.
    if (L.night < 0.95f) {
        const float r = 6.5f;
        const float seen =
            0.75f - 0.35f * dust_[static_cast<size_t>((27 * DustW) + ((static_cast<int>(sunX) * step + 14 - farShift) & (DustW - 1)))];
        cv_.ellipse(sunX * sx, SunY * sy, r * sx, r * sy, 0.0f, Rgb{1.0f, 0.90f, 0.66f}, L.storm * (1.0f - L.night) * seen);
    }
}

bool DesertDunesScene::render(rgb_matrix::FrameCanvas* canvas)
{
    float dt = 0.0f;
    begin_frame(dt);
    const float raw = std::clamp(static_cast<float>(frame_context().delta_seconds), 0.0f, 0.1f);
    const auto& L = env();
    const float sx = cv_.w / 128.0f, sy = cv_.h / 128.0f;
    const bool changed = environment_changed(backdropKey_);
    if (backdrop_.empty()) {
        start_build();
        build_columns(cv_.w);
        finish_build();
    }
    else if (changed && build_.next < 0)
        start_build();
    if (build_.next >= 0) {
        build_columns(ColumnsPerFrame);
        if (build_.next >= cv_.w)
            finish_build();
    }
    cv_.px = backdrop_;
    if (fade_ > 0.0f && previous_.size() == backdrop_.size()) {
        for (size_t i = 0; i < cv_.px.size(); ++i) cv_.px[i] += (previous_[i] - cv_.px[i]) * fade_;
        fade_ = std::max(0.0f, fade_ - raw / CrossfadeSeconds);
    }

    MusicLayer::Placement bars;
    bars.base = Horizon * sy;
    bars.max_height = 43.0f * sy;
    bars.bar = std::max(1, static_cast<int>(std::lround(2.0f * sx)));
    bars.gap = std::max(1, static_cast<int>(std::lround(sx)));
    // Softest while the sky behind them glows, most of all in the pale dawn.
    const float dawn = dawn_weight(L);
    const float glow = L.twilight * (1.0f - L.night);
    bars.brightness = (0.55f + 0.45f * (1.0f - L.daylight)) * (1.0f - 0.12f * glow) * (1.0f - 0.35f * dawn);
    bars.headroom = 0.55f * glow;
    bars.peak = 1.15f - 0.55f * glow;
    paint_music_layer(&barMask_, bars);

    const Environment::Look* cloudLook = &L;
    if (dawn > 0.0f) {
        // Dawn clouds take the rose and lavender of the sky instead of evening gold.
        dawnLook_ = L;
        dawnLook_.sun_color = Environment::mix(L.sun_color, {0.92f, 0.62f, 0.80f}, dawn);
        dawnLook_.horizon = Environment::mix(L.horizon, {0.50f, 0.42f, 0.68f}, dawn);
        cloudLook = &dawnLook_;
    }
    paint_clouds_behind(cv_, backdrop_, sky_, *cloudLook, t_, Horizon * sy, 4 * sy, 38 * sy, 13);
    draw_shimmer();

    draw_dawn_mist(dawn);
    draw_sandstorm();
    // The caravan keeps to the ridges, in front of the haze, so it stays visible in every look.
    draw_caravan(dt);
    draw_grains(raw);
    present(canvas);
    wait_until_next_frame();
    return true;
}

Scenes::SceneDescriptor DesertDunesScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "scenery";
    d.tags = {"scenery", "landscape", "desert", "calm", "fits:clear", "fits:day", "fits:dusk", "fits:night"};
    d.intensity = 0.15f;
    d.motion = 0.18f;
    d.music_affinity = 0.05f;
    d.performance_cost = 0.25f;
    environment_->add_variants(d);
    music_layer_->describe(d);
    return d;
}

}  // namespace Hobbies
