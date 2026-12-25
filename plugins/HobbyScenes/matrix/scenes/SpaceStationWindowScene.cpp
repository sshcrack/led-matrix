#include "SpaceStationWindowScene.h"

#include <future>

#include "Backdrop.h"

namespace Hobbies {

// Equirectangular planet textures built from 3D noise on the sphere (no seams
// at the date line, no pinching at the poles).
struct Planet {
    static constexpr int W = 512, H = 256;
    std::vector<float> surface;  // RGB albedo by day
    std::vector<float> clouds, lights, water;
};

namespace {

// Planet in design space (128 × 128): a big disc whose top shows as a curved
// limb across the lower part of the window.
constexpr float CenterBelow = 111.0f;  // planet centre below the screen centre
constexpr float Radius = 128.0f;
// The window and the shelf below it.
constexpr float WindowX0 = 7.0f, WindowX1 = 121.0f, WindowY0 = 6.0f, WindowY1 = 101.0f, WindowCorner = 19.0f;
constexpr float FrameWidth = 5.5f;
constexpr int ShelfY = 106;
// The laptop's screen, inclusive.
constexpr int ScreenX0 = 13, ScreenY0 = 92, ScreenX1 = 33, ScreenY1 = 103;
constexpr float SpinRate = 0.0022f;   // planet turns per second (texture widths)
constexpr float CloudRate = 0.0006f;  // extra cloud drift
constexpr float LimbInside = 7.0f, LimbOutside = 14.0f;

float sq(float x)
{
    return x * x;
}

uint32_t hash3(int x, int y, int z)
{
    uint32_t h = static_cast<uint32_t>(x) * 374761393U + static_cast<uint32_t>(y) * 668265263U + static_cast<uint32_t>(z) * 1274126177U;
    h = (h ^ (h >> 13)) * 1274126177U;
    return h ^ (h >> 16);
}

float lattice(int x, int y, int z)
{
    return static_cast<float>(hash3(x, y, z) & 0xFFFFFFU) / 16777215.0f;
}

float value_noise(float x, float y, float z)
{
    const float fx0 = std::floor(x), fy0 = std::floor(y), fz0 = std::floor(z);
    const int ix = static_cast<int>(fx0), iy = static_cast<int>(fy0), iz = static_cast<int>(fz0);
    float fx = x - fx0, fy = y - fy0, fz = z - fz0;
    fx = fx * fx * (3 - 2 * fx);
    fy = fy * fy * (3 - 2 * fy);
    fz = fz * fz * (3 - 2 * fz);
    const auto row = [&](int dy, int dz) {
        const float a = lattice(ix, iy + dy, iz + dz), b = lattice(ix + 1, iy + dy, iz + dz);
        return a + (b - a) * fx;
    };
    const float y0 = row(0, 0) + (row(1, 0) - row(0, 0)) * fy;
    const float y1 = row(0, 1) + (row(1, 1) - row(0, 1)) * fy;
    return y0 + (y1 - y0) * fz;
}

float fbm(float x, float y, float z, int octaves, float base)
{
    float sum = 0, amp = 1, freq = base, norm = 0;
    for (int o = 0; o < octaves; ++o) {
        sum += amp * value_noise(x * freq + o * 17.1f, y * freq + o * 5.3f, z * freq + o * 11.7f);
        norm += amp;
        amp *= 0.5f;
        freq *= 2.03f;
    }
    return sum / norm;
}

Rgb lerp_rgb(Rgb a, Rgb b, float t)
{
    return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t};
}

Planet make_planet()
{
    Planet p;
    const int n = Planet::W * Planet::H;
    p.surface.resize(static_cast<size_t>(n) * 3);
    p.clouds.resize(static_cast<size_t>(n));
    p.lights.resize(static_cast<size_t>(n));
    p.water.resize(static_cast<size_t>(n));
    const Rgb green{0.24f, 0.44f, 0.16f}, forest{0.10f, 0.28f, 0.13f}, sand{0.84f, 0.64f, 0.38f};
    const Rgb tundra{0.38f, 0.36f, 0.30f}, ice{0.74f, 0.76f, 0.80f};
    const Rgb deep{0.03f, 0.15f, 0.40f}, shallow{0.10f, 0.50f, 0.62f};
    for (int ty = 0; ty < Planet::H; ++ty) {
        const float lat = (0.5f - (ty + 0.5f) / Planet::H) * kPi;
        const float alat = std::abs(lat) * 180.0f / kPi;
        const float band =
            0.10f * std::exp(-sq((alat - 4) / 6)) + 0.12f * std::exp(-sq((alat - 55) / 10)) - 0.08f * std::exp(-sq((alat - 25) / 8));
        for (int tx = 0; tx < Planet::W; ++tx) {
            const float lon = (tx + 0.5f) / Planet::W * kTau;
            const float x = std::cos(lat) * std::cos(lon), y = std::sin(lat), z = std::cos(lat) * std::sin(lon);
            const float warp = fbm(x, y, z, 3, 1.3f), warp2 = fbm(x, y, z, 3, 1.43f);
            const float height = fbm(x + 0.6f * warp, y + 0.6f * warp2, z - 0.5f * warp, 6, 1.6f);
            // Inland seas and lakes cut into the larger continents.
            const float lakes = smoothstep(0.64f, 0.67f, fbm(x + 5, y - 2, z + 1, 4, 3.2f)) * smoothstep(0.55f, 0.60f, height);
            const float land = smoothstep(0.50f, 0.52f, height) * (1.0f - lakes);
            const float coast = smoothstep(0.475f, 0.495f, height) * (1 - land) * (1.0f - lakes);
            const float detail = fbm(x, y, z, 4, 6.0f);
            const float moist = fbm(x + 3, y, z, 4, 2.2f);
            const float desert = smoothstep(0.5f, 0.65f, moist * 0.6f + 0.4f * std::clamp(1 - std::abs(alat - 24) / 20, 0.0f, 1.0f)) *
                                 (1.0f - smoothstep(36, 48, alat));
            const float patches = fbm(x - 2, y + 1, z, 3, 4.5f);
            const Rgb ochre{0.72f, 0.42f, 0.22f}, steppe{0.52f, 0.52f, 0.26f};
            const Rgb dryland = lerp_rgb(sand, ochre, smoothstep(0.4f, 0.65f, patches));
            Rgb c = lerp_rgb(lerp_rgb(green, forest, smoothstep(0.3f, 0.7f, detail)), steppe, 0.6f * smoothstep(0.5f, 0.7f, patches));
            c = lerp_rgb(c, dryland, desert);
            c = lerp_rgb(c, tundra, smoothstep(52, 62, alat + 8 * detail));
            c = lerp_rgb(lerp_rgb(deep, shallow, coast), c, land);
            const float icecap = smoothstep(68, 74, alat + 6 * detail);
            c = lerp_rgb(c, ice, icecap);

            const float swirl = fbm(x, y * 2.5f, z, 3, 1.5f);
            const float cloud = fbm(x + 1.2f * swirl, y + 0.6f * swirl, z - 1.2f * swirl, 6, 3.6f) +
                                0.30f * (fbm(x - 6 + 0.3f * swirl, y * 1.6f, z + 2, 3, 13.0f) - 0.5f);  // breaks up the big decks

            const float cities = fbm(x + 7, y, z, 3, 30.0f), cluster = fbm(x - 4, y, z, 3, 2.0f);
            const int i = ty * Planet::W + tx;
            const float spark = std::pow(hash01(static_cast<uint32_t>(i) * 2654435761U + 5U), 10.0f);
            const float coastal = smoothstep(0.45f, 0.53f, height) * (1 - smoothstep(0.53f, 0.6f, height));
            const float road = 1.0f - std::abs(2.0f * fbm(x + 9, y, z - 3, 3, 9.0f) - 1.0f);  // thin ridges link the towns
            float light =
                land * (1 - icecap) * (0.5f * smoothstep(0.62f, 0.75f, cities) + 1.5f * spark + 0.18f * smoothstep(0.94f, 0.98f, road));
            light *= smoothstep(0.5f, 0.65f, cluster + 0.15f * coastal) * (1 - smoothstep(55, 65, alat)) * (1 - 0.7f * desert);

            p.surface[static_cast<size_t>(i) * 3] = c.r;
            p.surface[static_cast<size_t>(i) * 3 + 1] = c.g;
            p.surface[static_cast<size_t>(i) * 3 + 2] = c.b;
            p.clouds[static_cast<size_t>(i)] = 0.95f * smoothstep(0.57f, 0.70f, cloud + band);
            p.lights[static_cast<size_t>(i)] = light;
            p.water[static_cast<size_t>(i)] = (1 - land) * (1 - icecap);
        }
    }
    return p;
}

// Built once per process on a worker thread, so the first frame never waits
// for it unless the scene starts right away.
std::shared_future<std::shared_ptr<const Planet>>& planet_future()
{
    static std::shared_future<std::shared_ptr<const Planet>> future =
        std::async(std::launch::async, [] { return std::make_shared<const Planet>(make_planet()); }).share();
    return future;
}

// Bilinear lookup with the texture wrapping around in longitude.
struct Tap {
    size_t i00, i10, i01, i11;
    float fx, fy;
};
Tap tap(float tx, float ty)
{
    tx -= std::floor(tx / Planet::W) * Planet::W;
    const int x0 = std::min(static_cast<int>(tx), Planet::W - 1), y0 = static_cast<int>(ty);
    const int x1 = (x0 + 1) % Planet::W, y1 = std::min(y0 + 1, Planet::H - 1);
    return {static_cast<size_t>(y0 * Planet::W + x0),
            static_cast<size_t>(y0 * Planet::W + x1),
            static_cast<size_t>(y1 * Planet::W + x0),
            static_cast<size_t>(y1 * Planet::W + x1),
            tx - x0,
            ty - y0};
}
float sample(const std::vector<float>& t, const Tap& s)
{
    const float top = t[s.i00] + (t[s.i10] - t[s.i00]) * s.fx;
    const float bottom = t[s.i01] + (t[s.i11] - t[s.i01]) * s.fx;
    return top + (bottom - top) * s.fy;
}
Rgb sample_rgb(const std::vector<float>& t, const Tap& s)
{
    Rgb c;
    float* out[3] = {&c.r, &c.g, &c.b};
    for (size_t k = 0; k < 3; ++k) {
        const float top = t[s.i00 * 3 + k] + (t[s.i10 * 3 + k] - t[s.i00 * 3 + k]) * s.fx;
        const float bottom = t[s.i01 * 3 + k] + (t[s.i11 * 3 + k] - t[s.i01 * 3 + k]) * s.fx;
        *out[k] = top + (bottom - top) * s.fy;
    }
    return c;
}

void normalize3(float v[3])
{
    const float len = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (len > 1e-6f)
        for (int k = 0; k < 3; ++k) v[k] /= len;
}

}  // namespace

SpaceStationWindowScene::SpaceStationWindowScene()
{
    Environment::Adapt adapt;
    adapt.weather = false;  // above the weather
    adapt.season = false;
    use_environment({Environment::TimeOfDay::Dusk, Environment::Weather::Clear, Environment::Season::Summer}, adapt);
    planet_future();  // start building the planet now
}

void SpaceStationWindowScene::initialize(int width, int height)
{
    HobbySceneBase::initialize(width, height);
    use_art_canvas();
    planet_ = planet_future().get();
    build_geometry();
    flashes_.clear();
    satLife_ = 0;
    satWait_ = 4.0f + 6.0f * rnd();
    aurora_ = auroraTarget_ = 0;
    auroraWait_ = 3.0f + 5.0f * rnd();
}

void SpaceStationWindowScene::build_geometry()
{
    const int w = cv_.w, h = cv_.h;
    const float k = 1.0f;
    scale_ = k;
    cx_ = 64.0f;
    cy_ = 64.0f + CenterBelow;
    radius_ = Radius;
    const size_t n = static_cast<size_t>(w * h);
    glass_.assign(n, 0.0f);
    rimLight_.assign(n, 0.0f);
    earth_.clear();
    limb_.clear();
    stars_.clear();
    paint_cabin();
    paint_space();

    // Earth's axis leans across the view, so the land drifts in at a slant.
    const float ax = -0.9f, az = 0.5f;
    const float cxr = std::cos(ax), sxr = std::sin(ax), czr = std::cos(az), szr = std::sin(az);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const size_t i = static_cast<size_t>(y * w + x);
            if (glass_[i] <= 0.0f)
                continue;
            const float dx = (x + 0.5f - cx_) / radius_, dy = (y + 0.5f - cy_) / radius_;
            const float r = std::sqrt(dx * dx + dy * dy);
            const float outside = (r - 1.0f) * Radius;  // design px
            if (outside > -LimbInside && outside < LimbOutside) {
                // The atmosphere is brightest at the crest and thins toward
                // the window's sides; its profile never changes.
                const float angle = std::atan2(dy, dx), off = (angle + 0.5f * kPi) / 0.6f, d = outside, out = std::max(d, 0.0f);
                const float taper = std::max(0.35f, 1.0f - 0.65f * off * off);
                LimbPixel l{static_cast<int>(i), dx / r, dy / r, d, angle, 0.0f, 0.0f, 0.0f};
                if (d > -0.5f) {
                    l.band = (std::exp(-sq((d - 0.6f) / (1.5f + 0.9f * taper))) * 0.85f + std::exp(-out / 4.5f) * 0.36f) * taper;
                    l.red = std::exp(-sq((d - 0.3f) / 1.5f)) * 1.1f;
                    l.airglow = std::exp(-sq(d - 2.0f)) * 0.26f + std::exp(-sq(d / 1.6f)) * 0.16f;
                }
                limb_.push_back(l);
            }
            const float cover = std::clamp((1.0f - r) * radius_ + 0.5f, 0.0f, 1.0f);
            if (cover <= 0.0f) {
                // Stars: a fixed scatter over open space.
                const float hsh = hash01(static_cast<uint32_t>(i) * 747796405U + 11U);
                if (hsh > 0.982f && r > 1.02f && space_[i * 3 + 2] < 0.5f) {
                    const float big = hash01(static_cast<uint32_t>(i) + 99U);
                    stars_.push_back({static_cast<int>(i), 0.16f + 0.84f * big * big * big, kTau * hash01(static_cast<uint32_t>(i) + 7U)});
                }
                continue;
            }
            const float rr = std::min(r, 1.0f);
            const float nx = dx / std::max(r, 1e-6f) * rr, ny = dy / std::max(r, 1e-6f) * rr;
            const float nz = std::sqrt(std::max(0.0f, 1.0f - rr * rr));
            // Earth frame: rotate about x, then about z.
            const float y1 = cxr * ny - sxr * nz, z1 = sxr * ny + cxr * nz;
            const float ex = czr * nx - szr * y1, ey = szr * nx + czr * y1, ez = z1;
            const float lat = std::asin(std::clamp(ey, -1.0f, 1.0f)), lon = std::atan2(ez, ex);
            const float tx = lon / kTau * Planet::W - 0.5f;
            const float ty = std::clamp((0.5f - lat / kPi) * Planet::H - 0.5f, 0.0f, Planet::H - 1.001f);
            const float edge = 1.0f - nz;
            earth_.push_back({static_cast<int>(i), nx, ny, nz, tx, ty, cover, edge * edge * std::sqrt(edge)});
        }
    const float vy = (h * 0.5f - cy_) / radius_;
    view_[0] = 0.0f;
    view_[1] = vy;
    view_[2] = std::sqrt(std::max(0.0f, 1.0f - vy * vy));
}

// The cabin around the window, painted once: padded wall panels, the window
// ring, and a shelf with a laptop and a small plant under its lamp.
void SpaceStationWindowScene::paint_cabin()
{
    Canvas cabin;
    cabin.resize(128, 128);
    Environment::Look studio_look = studio(env());
    studio_look.spring = studio_look.autumn = studio_look.winter = studio_look.snow_cover = 0.0f;
    studio_look.summer = 1.0f;
    studio_look.sun_x = 0.3f;
    Painter p(cabin, studio_look);

    const float mx = (WindowX0 + WindowX1) * 0.5f, my = (WindowY0 + WindowY1) * 0.5f;
    const float hx = (WindowX1 - WindowX0) * 0.5f - WindowCorner, hy = (WindowY1 - WindowY0) * 0.5f - WindowCorner;
    for (int y = 0; y < 128; ++y)
        for (int x = 0; x < 128; ++x) {
            const float qx = std::fabs(x + 0.5f - mx) - hx, qy = std::fabs(y + 0.5f - my) - hy;
            const float ox = std::max(qx, 0.0f), oy = std::max(qy, 0.0f), len = std::sqrt(ox * ox + oy * oy);
            const float d = len + std::min(std::max(qx, qy), 0.0f) - WindowCorner;  // px outside the glass
            const size_t i = static_cast<size_t>(y * 128 + x);
            glass_[i] = std::clamp(0.5f - d, 0.0f, 1.0f);
            // Quilted panels with stitched seams.
            const int sx = (x + 5) % 19, sy = (y + 8) % 23;
            Rgb c = scale({0.29f, 0.29f, 0.36f}, 0.80f + 0.30f * soft_noise(x * 0.18f, y * 0.18f, 3) + 0.10f * grain(x, y, 4));
            if (sx == 0 || sy == 0)
                c = scale(c, 0.55f);
            else if (sx == 1 || sy == 1)
                c = scale(c, 1.30f);
            if (d < FrameWidth + 2.0f) {
                // The ring: a rounded metal profile, lit from the upper left.
                const float across = std::clamp(d / FrameWidth, 0.0f, 1.0f);
                const float nx = len > 0.01f ? ox / len * (x < mx ? -1.0f : 1.0f) : 0.0f,
                            ny = len > 0.01f ? oy / len * (y < my ? -1.0f : 1.0f) : 0.0f;
                const float facing = (nx * -0.5f + ny * -0.85f) * (across - 0.42f) * 2.0f;
                const float brushed = 0.92f + 0.16f * grain(static_cast<int>(std::fabs(ny) > 0.7f ? x / 5 : y / 5), static_cast<int>(d), 7);
                const Rgb metal = scale({0.52f, 0.54f, 0.62f}, (0.72f + 0.42f * facing) * brushed);
                c = d > FrameWidth ? scale(c, 0.45f) : metal;
                if (d < 1.0f)
                    c = {0.07f, 0.07f, 0.10f};  // the seal
                else if (d < 2.0f)
                    c = scale(metal, 1.35f);
            }
            cabin.set(x, y, c);
            rimLight_[i] = std::exp(-sq((d - 1.6f) / 2.4f)) * (0.35f + 0.65f * (1.0f - y / 128.0f)) * (d > 0.0f ? 1.0f : 0.0f);
        }
    // Bolts all round the ring.
    for (int i = 0; i < 22; ++i) {
        const float a = kTau * (i + 0.5f) / 22, ca = std::cos(a), sa = std::sin(a);
        float r = 30.0f;
        while (r < 90.0f) {
            const float qx = std::fabs(ca * r) - hx, qy = std::fabs(sa * r) - hy;
            const float ox = std::max(qx, 0.0f), oy = std::max(qy, 0.0f);
            if (std::sqrt(ox * ox + oy * oy) + std::min(std::max(qx, qy), 0.0f) - WindowCorner > 3.4f)
                break;
            r += 0.25f;
        }
        const int x = static_cast<int>(mx + ca * r), y = static_cast<int>(my + sa * r);
        p.dot(x, y, {0.86f, 0.88f, 0.94f});
        p.dot(x + 1, y + 1, {0.16f, 0.17f, 0.22f});
        p.dot(x + 1, y, {0.50f, 0.52f, 0.60f});
        p.dot(x, y + 1, {0.42f, 0.44f, 0.52f});
    }

    const auto opaque = [&](int x, int y) {
        if (x >= 0 && y >= 0 && x < 128 && y < 128)
            glass_[static_cast<size_t>(y * 128 + x)] = 0.0f;
    };
    // The shelf: a worn metal top over a front of switches and drawers.
    for (int y = ShelfY; y < 128; ++y)
        for (int x = 0; x < 128; ++x) {
            Rgb c;
            if (y < ShelfY + 4)
                c = scale({0.60f, 0.61f, 0.68f},
                          (y == ShelfY ? 1.30f : 1.0f - 0.09f * (y - ShelfY)) * (0.88f + 0.20f * grain(x / 4, y, 9)));
            else {
                const int seam = x % 32;
                c = scale({0.25f, 0.26f, 0.35f}, (y == ShelfY + 4 ? 0.45f : 0.92f) * (0.88f + 0.22f * soft_noise(x * 0.2f, y * 0.3f, 5)));
                if (seam == 0)
                    c = scale(c, 0.5f);
                else if (seam == 1)
                    c = scale(c, 1.35f);
            }
            cabin.set(x, y, c);
            opaque(x, y);
        }
    // Rows of switches; a few of them are lit in draw_frame().
    for (int row = 0; row < 3; ++row)
        for (int x = 37; x < 62; x += 4) {
            const int y = ShelfY + 8 + 4 * row;
            p.box(x, y, x + 1, y + 1, scale({0.48f, 0.50f, 0.58f}, 0.8f + 0.4f * grain(x, y, 3)));
            p.dot(x, y + 2, {0.10f, 0.10f, 0.15f});
            p.dot(x + 1, y + 2, {0.10f, 0.10f, 0.15f});
        }
    // Two round gauges, a vent and a yellow handrail.
    for (const int gx : {71, 84}) {
        cabin.ellipse(gx + 0.5f, ShelfY + 13.5f, 5.0f, 5.0f, 0, {0.60f, 0.62f, 0.70f});
        cabin.ellipse(gx + 0.5f, ShelfY + 13.5f, 3.9f, 3.9f, 0, {0.05f, 0.08f, 0.13f});
        for (int i = 0; i < 7; ++i) {
            const float a = kPi * (0.85f + 0.215f * i);
            p.dot(static_cast<int>(gx + 0.5f + 3.1f * std::cos(a)), static_cast<int>(ShelfY + 13.5f + 3.1f * std::sin(a)),
                  i > 4 ? Rgb{0.96f, 0.42f, 0.22f} : Rgb{0.52f, 0.86f, 0.82f});
        }
    }
    for (int y = ShelfY + 8; y < 126; y += 2)
        for (int x = 3; x < 30; ++x) p.dot(x, y, {0.09f, 0.09f, 0.14f});
    for (int x = 96; x < 126; ++x) {
        p.dot(x, ShelfY + 11, {1.0f, 0.80f, 0.22f});
        p.dot(x, ShelfY + 12, {0.92f, 0.62f, 0.12f});
        p.dot(x, ShelfY + 13, {0.46f, 0.28f, 0.08f});
        p.dot(x, ShelfY + 15, {0.12f, 0.12f, 0.18f}, 0.6f);
    }
    for (const int x : {97, 123}) p.box(x, ShelfY + 9, x + 1, ShelfY + 15, {0.62f, 0.62f, 0.68f});

    // The laptop, open on the left.
    for (int y = ScreenY0 - 2; y <= ScreenY1 + 2; ++y)
        for (int x = ScreenX0 - 2; x <= ScreenX1 + 2; ++x) {
            const bool edge = y == ScreenY0 - 2 || x == ScreenX0 - 2;
            cabin.set(x, y, edge ? Rgb{0.52f, 0.54f, 0.60f} : Rgb{0.13f, 0.14f, 0.18f});
            opaque(x, y);
        }
    p.box(ScreenX0 - 3, ShelfY, ScreenX1 + 4, ShelfY + 1, {0.44f, 0.46f, 0.52f});
    p.box(ScreenX0 - 4, ShelfY + 2, ScreenX1 + 5, ShelfY + 2, {0.20f, 0.21f, 0.26f});
    // The orbit map: seas, coasts and the sine of the ground track.
    for (int y = ScreenY0; y <= ScreenY1; ++y)
        for (int x = ScreenX0; x <= ScreenX1; ++x) {
            const bool land = soft_noise(x * 0.28f, y * 0.33f, 12) > 0.56f;
            cabin.set(x, y, land ? Rgb{0.13f, 0.44f, 0.40f} : Rgb{0.04f, 0.15f, 0.30f});
        }
    for (int x = ScreenX0; x <= ScreenX1; ++x) cabin.set(x, track_row(x), {0.42f, 0.74f, 0.72f});

    // Lettuce and a flower in a pot, held under a small rose-coloured lamp.
    const Canvas before = cabin;
    const auto plant = [&] {
        p.foliage(104, 91, 9.5f, 6.0f, {0.26f, 0.56f, 0.20f}, 21, 1.0f, 1.4f);
        p.foliage(99, 95, 6.0f, 4.0f, {0.34f, 0.64f, 0.22f}, 22, 1.0f);
        p.foliage(110, 95, 6.0f, 4.0f, {0.22f, 0.50f, 0.20f}, 23, 1.0f);
        for (const auto& [x0, y0, x1, y1] : {std::array<float, 4>{103, 88, 99, 78}, {106, 88, 109, 75}})
            cabin.capsule(x0, y0, 0.6f, x1, y1, 0.5f, {0.30f, 0.56f, 0.22f});
        for (const auto& [fx, fy, r] : {std::array<float, 3>{99, 77, 2.8f}, {109, 73, 3.4f}}) {
            for (int i = 0; i < 7; ++i) {
                const float a = kTau * i / 7.0f;
                cabin.ellipse(fx + std::cos(a) * r * 0.8f, fy + std::sin(a) * r * 0.8f, r * 0.55f, r * 0.42f, a,
                              scale({1.0f, 0.84f, 0.42f}, 1.0f - 0.12f * std::sin(a)));
            }
            cabin.ellipse(fx, fy, r * 0.42f, r * 0.42f, 0, {0.52f, 0.22f, 0.10f});
        }
        for (int y = 97; y < ShelfY + 1; ++y) {
            const int half = 6 - (y - 97) / 3;
            for (int x = 104 - half; x <= 104 + half; ++x) {
                const float u = static_cast<float>(x - 104) / (half + 0.5f);
                cabin.set(x, y,
                          scale({0.86f, 0.44f, 0.28f}, (y < 99 ? 1.12f : 0.92f) * (0.92f - 0.30f * u) * (y == 99 ? 0.6f : 1.0f) *
                                                           (0.92f + 0.14f * grain(x, y, 6))));
            }
        }
    };
    plant();
    for (size_t i = 0; i < 128 * 128; ++i)
        if (!unchanged(cabin, before.px, i))
            glass_[i] = 0.0f;
    // Their light on the shelf and the ring.
    p.shine(104, 92, 26, 24, {1.0f, 0.55f, 0.62f}, 0.45f);
    p.shine(23, 107, 30, 13, {0.35f, 0.75f, 1.0f}, 0.75f);
    p.shine(64, 128, 70, 26, {1.0f, 0.72f, 0.46f}, 0.45f);
    frame_ = std::move(cabin.px);
    opaque_.clear();
    for (size_t i = 0; i < glass_.size(); ++i)
        if (glass_[i] < 1.0f)
            opaque_.push_back(i);
}

// Deep space behind the planet, painted once: the Milky Way with its dust
// lanes, and the station's own solar wing reaching in from the right.
void SpaceStationWindowScene::paint_space()
{
    Canvas sky;
    sky.resize(128, 128);
    for (int y = 0; y < 82; ++y)
        for (int x = 0; x < 128; ++x) {
            const float off = (y - 10.0f - 0.30f * x + 6.0f * std::sin(x * 0.05f)) / 16.0f;
            const float dust = 0.6f * soft_noise(x * 0.09f, y * 0.12f, 3) + 0.4f * soft_noise(x * 0.24f, y * 0.28f, 4);
            const float band = std::exp(-off * off) * smoothstep(0.26f, 0.72f, dust);
            Rgb c = mix({0.022f, 0.026f, 0.070f}, {0.045f, 0.035f, 0.115f}, soft_noise(x * 0.04f, y * 0.05f, 5));
            c = mix(c, mix({0.30f, 0.20f, 0.46f}, {0.56f, 0.44f, 0.52f}, dust * std::exp(-off * off * 3.0f)), 0.72f * band);
            if (band > 0.18f && grain(x, y, 8) > 0.90f)
                c = mix(c, {0.80f, 0.80f, 0.95f}, 0.45f * band + 0.10f);  // star dust
            sky.set(x, y, c);
        }
    space_ = std::move(sky.px);

    // The wing: a mast with two rows of blue-gold cells, seen at a slant.
    wing_.clear();
    const auto put = [&](int x, int y, Rgb c) {
        if (x >= 0 && y >= 0 && x < 128 && y < 128)
            wing_.push_back({y * 128 + x, c});
    };
    for (int x = 76; x < 126; ++x) {
        const float along = (x - 76) / 50.0f, mid = 27.0f - 12.0f * along, half = 5.0f + 3.0f * along;
        for (int y = static_cast<int>(mid - half); y <= static_cast<int>(mid + half); ++y) {
            const float v = (y + 0.5f - mid) / half;
            const int cell = static_cast<int>(std::pow(along, 0.85f) * 11.0f),
                      next = static_cast<int>(std::pow(along + 0.02f, 0.85f) * 11.0f);
            if (std::fabs(v) < 0.15f) {
                put(x, y, scale({0.80f, 0.80f, 0.86f}, x % 3 == 0 ? 0.55f : 1.0f));
                continue;
            }
            const bool line = cell != next || std::fabs(v) > 0.88f;
            const float sheen = smoothstep(0.35f, 0.0f, std::fabs(fract(along * 0.9f + v * 0.18f) - 0.55f));
            put(x, y,
                line ? Rgb{0.74f, 0.58f, 0.40f}
                     : scale(mix({0.12f, 0.17f, 0.50f}, {0.62f, 0.50f, 0.72f}, sheen), 0.80f + 0.35f * grain(cell, v > 0 ? 1 : 0, 6)));
        }
    }
}

void SpaceStationWindowScene::draw_wing()
{
    // Sunlit by day, warm at the terminator, a moonlit shape at night.
    const float warm = 4.0f * sunlit_ * (1.0f - sunlit_);
    const Rgb light =
        mix(mix({0.26f, 0.30f, 0.46f}, {1.05f, 1.02f, 1.0f}, smoothstep(0.0f, 0.7f, sunlit_)), {1.15f, 0.80f, 0.56f}, 0.6f * warm);
    for (const auto& c : wing_) cv_.set(c.index & 127, c.index >> 7, {c.color.r * light.r, c.color.g * light.g, c.color.b * light.b});
}

// The row of the station's ground track on the laptop's map.
int SpaceStationWindowScene::track_row(int x)
{
    return static_cast<int>(std::lround((ScreenY0 + ScreenY1) * 0.5f + 4.0f * std::sin((x - ScreenX0) * 0.36f)));
}

void SpaceStationWindowScene::draw_stars()
{
    const float exposure = 0.45f + 0.55f * (1.0f - sunlit_);  // bright Earth in view hides faint stars
    for (const auto& s : stars_) {
        const float b = s.brightness * exposure * (0.78f + 0.22f * std::sin(t_ * 1.3f + s.phase));
        float* p = &cv_.px[static_cast<size_t>(s.index) * 3];
        p[0] += b * 0.9f;
        p[1] += b * 0.93f;
        p[2] += b;
    }
}

void SpaceStationWindowScene::draw_earth(const float sun[3])
{
    const Planet& pl = *planet_;
    const auto& L = env();
    const bool fine = render_quality_scale() > 0.8f;
    const float spin = spin_ * Planet::W, drift = (spin_ + cloudDrift_) * Planet::W;
    float half[3] = {sun[0], sun[1], sun[2] + 1.0f};
    normalize3(half);
    const Rgb cloudWhite{0.98f, 0.98f, 1.0f}, atmosphere{0.38f, 0.68f, 1.0f};
    const Rgb city{1.0f, 0.74f, 0.36f}, moonlit{0.34f, 0.44f, 0.78f};
    const float nightClouds = 0.22f + 0.12f * L.moon_light;
    float daySum = 0.0f;
    for (const auto& e : earth_) {
        Tap s = tap(e.tx + spin, e.ty), c = tap(e.tx + drift, e.ty);
        if (!fine)
            s.fx = s.fy = c.fx = c.fy = 0.0f;
        Rgb ground = sample_rgb(pl.surface, s);
        const float cl = sample(pl.clouds, c);
        // Clouds stand above the ground: their sunward flanks shine, the far
        // ones fall into blue shade, and they darken the land beside them.
        const size_t west = c.i00 % Planet::W >= 3 ? c.i00 - 3 : c.i00;
        const float relief = std::clamp((pl.clouds[c.i00] - pl.clouds[west]) * 0.9f, -0.30f, 0.26f);
        ground = scale(ground, 1.0f - 0.45f * std::max(0.0f, pl.clouds[west] - cl));
        const float ndl = e.nx * sun[0] + e.ny * sun[1] + e.nz * sun[2];
        const float day = smoothstep(-0.10f, 0.20f, ndl);
        daySum += day;
        const float edge = 1.0f - e.nz;

        Rgb lit{};
        if (day > 0.0f) {
            const Rgb top = lerp_rgb(cloudWhite, Rgb{0.56f, 0.64f, 0.84f}, std::clamp(0.42f - 1.5f * relief - 0.3f * cl, 0.0f, 1.0f));
            const Rgb col = lerp_rgb(ground, top, std::min(1.0f, cl * 1.08f));
            const float lambert = ndl > 0.0f ? std::sqrt(ndl) : 0.0f;
            lit = scale(col, 0.34f + 0.80f * lambert);
            // The terminator burns: gold on the day side, rose in the shade.
            const float term = smoothstep(-0.10f, 0.03f, ndl) * (1.0f - smoothstep(0.05f, 0.24f, ndl));
            const float glow = term * (0.35f + 0.65f * cl);
            lit = {lit.r * (1.0f + 0.75f * term) + 0.26f * glow, lit.g * (1.0f + 0.05f * term) + 0.09f * glow,
                   lit.b * (1.0f - 0.25f * term) + 0.05f * glow};
            // Sun glint on open water.
            const float ndh = e.nx * half[0] + e.ny * half[1] + e.nz * half[2];
            if (fine && ndh > 0.95f) {
                const float n4 = sq(sq(ndh)), n16 = sq(sq(n4)), n64 = sq(sq(n16));
                const float glint = n64 * n16 * sample(pl.water, s) * (1.0f - cl) * day * 0.75f;
                lit.r += glint;
                lit.g += glint * 0.9f;
                lit.b += glint * 0.75f;
            }
            // Bright haze toward the limb.
            lit = lerp_rgb(lit, scale(atmosphere, 1.12f), 0.72f * e.haze);
        }
        Rgb dark{};
        if (day < 1.0f) {
            // Moonlight keeps seas, land and cloud apart; the towns glow gold
            // and light the haze around them.
            const float li = std::min(1.15f, sample(pl.lights, s) * 2.1f) * (1.0f - 0.80f * cl);
            const float dusk = smoothstep(-0.30f, -0.04f, ndl), cloudGlow = cl * (nightClouds + 0.55f * relief + 0.12f * dusk);
            dark = {0.020f + ground.r * 0.085f + moonlit.r * cloudGlow, 0.030f + ground.g * 0.125f + moonlit.g * cloudGlow,
                    0.075f + ground.b * 0.270f + moonlit.b * cloudGlow};
            dark = {dark.r + city.r * li + 0.10f * dusk, dark.g + city.g * li + 0.025f * dusk, dark.b + city.b * li + 0.045f * dusk};
            const float rim = edge * edge * 0.34f;
            dark.r += 0.20f * rim;
            dark.g += 0.45f * rim;
            dark.b += 0.90f * rim;
        }
        const Rgb out = lerp_rgb(dark, lit, day);
        float* p = &cv_.px[static_cast<size_t>(e.index) * 3];
        p[0] += (out.r - p[0]) * e.cover;
        p[1] += (out.g - p[1]) * e.cover;
        p[2] += (out.b - p[2]) * e.cover;
    }
    sunlit_ = earth_.empty() ? 0.0f : daySum / static_cast<float>(earth_.size());
}

void SpaceStationWindowScene::draw_limb(const float sun[3], float dt)
{
    // Aurora: now and then a band of curtains wakes up along the night-side limb.
    auroraWait_ -= dt;
    if (auroraTarget_ > 0.0f) {
        auroraTime_ -= dt;
        if (auroraTime_ <= 0.0f) {
            auroraTarget_ = 0.0f;
            auroraWait_ = (env().night > 0.5f ? 15.0f : 30.0f) + 30.0f * rnd();
        }
    }
    else if (auroraWait_ <= 0.0f) {
        auroraTarget_ = 0.6f + 0.4f * rnd();
        auroraTime_ = 18.0f + 18.0f * rnd();
        auroraCenter_ = -0.5f * kPi + (rnd() - 0.5f) * 0.7f;
        auroraWidth_ = 0.2f + 0.15f * rnd();
    }
    aurora_ += (auroraTarget_ - aurora_) * std::min(1.0f, dt * 0.25f);
    auroraCenter_ += dt * 0.004f;

    const Rgb blue{0.30f, 0.55f, 1.0f}, orange{1.0f, 0.45f, 0.15f}, airglow{0.3f, 0.9f, 0.4f};
    const Rgb green{0.2f, 1.0f, 0.45f}, violet{0.7f, 0.3f, 0.9f};
    const bool aurora = aurora_ > 0.01f;
    for (const auto& l : limb_) {
        const float ndl = l.nx * sun[0] + l.ny * sun[1];
        const float dayside = smoothstep(-0.25f, 0.2f, ndl);
        const float d = l.d;
        Rgb add{};
        if (d > -0.5f) {
            const float sunset = smoothstep(-0.3f, -0.05f, ndl) * (1.0f - smoothstep(-0.05f, 0.25f, ndl));
            const float band = l.band * dayside, red = l.red * sunset, glow = l.airglow * (1.0f - dayside);
            add = {blue.r * band + orange.r * red + airglow.r * glow, blue.g * band + orange.g * red + airglow.g * glow,
                   blue.b * band + orange.b * red + airglow.b * glow};
        }
        if (aurora) {
            // Curtains fold along the limb and reach different heights.
            const float a0 = l.angle;
            const float fold = 0.12f * std::sin(a0 * 5.0f + t_ * 0.15f);
            const float top = 0.55f + 0.45f * (0.5f + 0.5f * std::sin(a0 * 21.0f + t_ * 0.2f + 1.3f * std::sin(a0 * 8.0f)));
            const float v = (d + 2.5f) / 16.0f + fold;  // 0 at the curtain's foot .. 1 at its top
            if (v > 0.0f && v < top) {
                const float spread = (a0 - auroraCenter_) / auroraWidth_;
                const float r1 = 0.5f + 0.5f * std::sin(a0 * 47.0f + 2.3f * std::sin(a0 * 13.0f + t_ * 0.3f) + t_ * 0.5f);
                const float r2 = 0.5f + 0.5f * std::sin(a0 * 83.0f - t_ * 0.4f + 1.7f * std::sin(a0 * 7.0f - t_ * 0.1f));
                const float rays = 0.4f + 0.6f * r1 * (0.4f + 0.6f * r2);
                const float a = aurora_ * (1.0f - smoothstep(-0.4f, -0.12f, ndl)) * std::exp(-spread * spread) * rays *
                                smoothstep(0.0f, 0.12f, v) * (1.0f - smoothstep(0.3f * top, top, v)) * 0.95f;
                const Rgb c = lerp_rgb(green, violet, smoothstep(0.35f, 0.95f, v / top));
                add.r += c.r * a;
                add.g += c.g * a;
                add.b += c.b * a;
            }
        }
        float* p = &cv_.px[static_cast<size_t>(l.index) * 3];
        p[0] += add.r;
        p[1] += add.g;
        p[2] += add.b;
    }
}

void SpaceStationWindowScene::draw_satellite(float dt, float sunlit)
{
    const float k = scale_;
    if (satLife_ <= 0.0f) {
        satWait_ -= dt;
        if (satWait_ > 0.0f)
            return;
        const bool fromLeft = rnd() < 0.5f;
        satX_ = fromLeft ? -2.0f : cv_.w + 2.0f;
        satY_ = (14.0f + 26.0f * rnd()) * k;
        const float speed = (4.0f + 3.0f * rnd()) * k;
        satVx_ = fromLeft ? speed : -speed;
        satVy_ = (rnd() - 0.5f) * 0.4f * speed;
        satLife_ = (cv_.w + 4.0f) / speed;
        satFlare_ = rnd() < 0.4f ? (0.3f + 0.4f * rnd()) * satLife_ : -1.0f;
        satWait_ = 18.0f + 30.0f * rnd();
    }
    satLife_ -= dt;
    if (satFlare_ > 0.0f)
        satFlare_ -= dt;
    satX_ += satVx_ * dt;
    satY_ += satVy_ * dt;
    const float dx = (satX_ - cx_) / radius_, dy = (satY_ - cy_) / radius_;
    if (dx * dx + dy * dy < 1.0f)
        return;  // behind the planet
    const float flare = satFlare_ > -1.0f ? std::exp(-sq(satFlare_ / 0.8f)) : 0.0f;
    const float progress = std::clamp(satLife_ * std::abs(satVx_) / (cv_.w + 4.0f), 0.0f, 1.0f);
    const float b = (0.35f + 0.12f * sunlit) * std::sin(kPi * progress) + 1.0f * flare;
    const int x = static_cast<int>(satX_), y = static_cast<int>(satY_);
    if (x < 0 || y < 0 || x >= cv_.w || y >= cv_.h)
        return;
    cv_.add(x, y, Rgb{1.0f, 0.97f, 0.9f}, b);
    if (flare > 0.05f)
        cv_.glow(satX_, satY_, 2.5f * k, Rgb{1.0f, 0.97f, 0.9f}, flare * 0.7f);
}

void SpaceStationWindowScene::draw_lightning(float dt, const float sun[3])
{
    flashWait_ -= dt;
    if (flashWait_ <= 0.0f && !earth_.empty()) {
        flashWait_ = 1.5f + 4.0f * rnd();
        // Look for a cloudy spot on the night side.
        const float drift = (spin_ + cloudDrift_) * Planet::W;
        for (int tries = 0; tries < 12; ++tries) {
            const auto& e = earth_[static_cast<size_t>(rnd() * (earth_.size() - 1))];
            const float ndl = e.nx * sun[0] + e.ny * sun[1] + e.nz * sun[2];
            if (ndl > -0.12f || e.nz < 0.25f || sample(planet_->clouds, tap(e.tx + drift, e.ty)) < 0.45f)
                continue;
            const float x = static_cast<float>(e.index % cv_.w) + 0.5f, y = static_cast<float>(e.index / cv_.w) + 0.5f;
            const int strikes = 1 + static_cast<int>(rnd() * 3.0f);
            for (int s = 0; s < strikes; ++s)
                flashes_.push_back({x + (rnd() - 0.5f) * 4 * scale_, y + (rnd() - 0.5f) * 2 * scale_, -0.25f * s - 0.1f * rnd(),
                                    (1.8f + 1.8f * rnd()) * scale_ * e.nz});
            break;
        }
    }
    for (auto& f : flashes_) {
        f.life += dt;
        if (f.life < 0.0f || f.life > 0.35f)
            continue;
        const float flicker = (std::sin(f.life * 90.0f) > -0.2f ? 1.0f : 0.3f) * (1.0f - f.life / 0.35f);
        cv_.glow(f.x, f.y, f.size + 1.5f, Rgb{0.8f, 0.87f, 1.0f}, 0.9f * flicker);
    }
    std::erase_if(flashes_, [](const Flash& f) { return f.life > 0.35f; });
}

void SpaceStationWindowScene::draw_frame(float earthshine)
{
    const Rgb shine = lerp_rgb(Rgb{0.24f, 0.30f, 0.52f}, Rgb{0.45f, 0.6f, 0.85f}, sunlit_);
    // Cabin lights: bright by day, a warm half-light in the crew's evening.
    const float day = 0.72f + 0.28f * env().daylight;
    const Rgb cabin{day * 1.0f, day * (0.90f + 0.10f * env().daylight), day * (0.88f + 0.14f * env().daylight)};
    for (const size_t i : opaque_) {
        const float g = glass_[i];
        float* p = &cv_.px[i * 3];
        const float lift = rimLight_[i] * earthshine;
        p[0] = p[0] * g + (frame_[i * 3] * cabin.r + shine.r * lift) * (1.0f - g);
        p[1] = p[1] * g + (frame_[i * 3 + 1] * cabin.g + shine.g * lift) * (1.0f - g);
        p[2] = p[2] * g + (frame_[i * 3 + 2] * cabin.b + shine.b * lift) * (1.0f - g);
    }
    // Lit switches, a blinking one among them, and needles that tremble.
    for (uint32_t i = 0; i < 21; ++i) {
        const float pick = hash01(i * 17u + 3u);
        if (pick < 0.45f)
            continue;
        const int x = 37 + 4 * static_cast<int>(i % 7), y = ShelfY + 8 + 4 * static_cast<int>(i / 7);
        const Rgb c = pick < 0.65f ? Rgb{0.24f, 1.0f, 0.50f} : pick < 0.85f ? Rgb{1.0f, 0.66f, 0.16f} : Rgb{0.36f, 0.76f, 1.0f};
        const float on = i % 5 == 2 ? (std::fmod(t_ + i, 3.0f) < 1.4f ? 1.0f : 0.25f) : 0.85f;
        for (int k = 0; k < 4; ++k) cv_.blend(x + (k & 1), y + (k >> 1), c, on * (k ? 0.75f : 1.0f));
    }
    for (int i = 0; i < 2; ++i) {
        const float a = -kPi * 0.5f + (i ? 0.7f : -0.4f) + 0.22f * std::sin(t_ * 0.7f + i * 2.0f) + 0.05f * std::sin(t_ * 5.0f + i);
        const float gx = 71.5f + 13.0f * i, gy = ShelfY + 13.5f;
        cv_.capsule(gx, gy, 0.4f, gx + 3.0f * std::cos(a), gy + 3.0f * std::sin(a), 0.3f, {1.0f, 0.90f, 0.72f});
    }
    // The station's own place on the laptop's map.
    const int at = ScreenX0 + static_cast<int>(std::fmod(t_ * 0.55f + 6.0f, static_cast<float>(ScreenX1 - ScreenX0 + 1)));
    const float blink = 0.65f + 0.35f * std::sin(t_ * 3.0f);
    for (int back = 1; back < 6; ++back)
        if (at - back >= ScreenX0)
            cv_.blend(at - back, track_row(at - back), {1.0f, 0.62f, 0.24f}, 0.8f - 0.13f * back);
    for (int k = 0; k < 4; ++k) cv_.blend(at + (k & 1), track_row(at) + (k >> 1), {1.0f, 0.88f, 0.50f}, blink);
}

// A rubber duck that slipped its tether turns slowly in front of the glass.
void SpaceStationWindowScene::draw_duck()
{
    const float x = 60.0f + 15.0f * std::sin(t_ * 0.071f + 0.4f), y = 83.0f + 5.5f * std::sin(t_ * 0.113f + 1.0f),
                a = 0.45f * std::sin(t_ * 0.09f);
    const float ca = std::cos(a), sa = std::sin(a);
    const auto oval = [&](float u, float v, float rx, float ry, Rgb c, float alpha = 1.0f) {
        cv_.ellipse(x + u * ca - v * sa, y + u * sa + v * ca, rx, ry, a, c, alpha);
    };
    const Rgb shade{0.80f, 0.46f, 0.08f}, yellow{1.0f, 0.76f, 0.14f}, light{1.0f, 0.93f, 0.52f};
    oval(-5.4f, -0.6f, 1.6f, 2.0f, yellow);
    oval(0.0f, 1.6f, 5.6f, 3.6f, shade);
    oval(0.0f, 0.9f, 5.4f, 3.2f, yellow);
    oval(3.2f, -3.6f, 3.2f, 3.0f, shade);
    oval(3.1f, -4.0f, 3.0f, 2.7f, yellow);
    oval(6.6f, -3.2f, 1.7f, 0.9f, {1.0f, 0.42f, 0.12f});
    oval(-1.4f, 0.6f, 2.8f, 1.6f, shade, 0.8f);
    oval(-1.4f, 0.0f, 2.6f, 1.3f, light, 0.8f);
    oval(2.4f, -5.2f, 1.2f, 0.8f, light, 0.9f);
    cv_.set(static_cast<int>(x + 4.2f * ca + 4.6f * sa), static_cast<int>(y + 4.2f * sa - 4.6f * ca), {0.08f, 0.06f, 0.10f});
}

bool SpaceStationWindowScene::render(rgb_matrix::FrameCanvas* canvas)
{
    float dt = 0.0f;
    begin_frame(dt);
    const float raw = std::clamp(static_cast<float>(frame_context().delta_seconds), 0.0f, 0.1f);
    if (!planet_)
        planet_ = planet_future().get();
    const auto& L = env();
    spin_ = fract(spin_ + dt * SpinRate);
    cloudDrift_ = fract(cloudDrift_ + dt * CloudRate);

    // Where the sun is: the local time of day sets how far the view is from
    // the terminator (day: all sunlit, dusk/dawn: the terminator crosses the
    // middle, night: the dark side). The terminator also sways slowly.
    const float angle = std::clamp(90.0f - 1.8f * L.sun_elevation + 3.0f * std::sin(t_ * 0.02f), 0.0f, 180.0f) * kPi / 180.0f;
    const float phi = std::clamp((L.sun_x - 0.5f) * 4.0f, -1.0f, 1.0f) * 0.5f * kPi;
    float side[3] = {std::sin(phi) * 0.819f, std::sin(phi) * 0.573f - std::cos(phi) * 0.958f, -std::cos(phi) * 0.287f};
    const float along = side[0] * view_[0] + side[1] * view_[1] + side[2] * view_[2];
    for (int k = 0; k < 3; ++k) side[k] -= along * view_[k];
    normalize3(side);
    float sun[3];
    for (int k = 0; k < 3; ++k) sun[k] = view_[k] * std::cos(angle) + side[k] * std::sin(angle);

    // Sunlight on the planet washes the Milky Way out a little.
    const float faint = 1.0f - 0.45f * sunlit_;
    for (size_t i = 0; i < 82 * 128 * 3; ++i) cv_.px[i] = space_[i] * faint;
    std::fill(cv_.px.begin() + 82 * 128 * 3, cv_.px.end(), 0.0f);
    draw_stars();
    draw_earth(sun);
    draw_limb(sun, raw);
    draw_lightning(raw, sun);
    draw_satellite(raw, sunlit_);
    draw_wing();
    draw_frame(0.2f + 0.5f * sunlit_);
    draw_duck();
    present(canvas);
    wait_until_next_frame();
    return true;
}

Scenes::SceneDescriptor SpaceStationWindowScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "orbit";
    d.tags = {"scenery", "space", "earth", "calm", "fits:dawn", "fits:day", "fits:dusk", "fits:night"};
    d.intensity = 0.12f;
    d.motion = 0.12f;
    d.music_affinity = 0.05f;
    d.performance_cost = 0.25f;
    environment_->add_variants(d);
    return d;
}

}  // namespace Hobbies
