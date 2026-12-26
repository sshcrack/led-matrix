#include <array>

#include "AmbientMusicScenes.h"
#include "kit/GenreVistaKit.h"
#include "kit/StreetKit.h"

// A river city at dusk, seen from the air. The buildings are solid bodies that
// are projected once into a map of walls, windows and streets; per frame only
// the lights in that map change.

namespace Scenes {
using namespace AudioKit;

namespace {
constexpr float Focal = 118.0f, HorizonY = 42.0f, EyeHeight = 170.0f;
constexpr float Shore = 385.0f;  // the city starts here, water in front
constexpr float CityX = 24.0f, CityZ = 690.0f, Yaw = 0.60f;
constexpr float RingSteps = 85.0f;  // table entries per 520 units around the main tower
uint8_t ring_at(float distance)
{
    return static_cast<uint8_t>(std::min(255.0f, distance / 520.0f * RingSteps));
}
enum Kind : uint8_t { Sky, Wall, Window, Street, Crown, Other };

struct Spot2 {
    float x, y;
};
struct Plane {
    float x, y, z, d;  // inside where x*px + y*py + z*pz <= d
};
struct Body {  // a convex solid
    std::array<Plane, 10> planes{};
    size_t count = 0;
    float cx = 0, cz = 0, radius = 0, y0 = 0, y1 = 0;
    float roof = 0;  // height of the whole building
    int tower = 0, style = 0;
    RGB wall;
};

// Prism with `sides` faces turned by `turn`; the top shrinks to `taper` of the foot.
Body prism(float cx, float cz, float hx, float hz, float y0, float y1, float turn, float taper, int sides)
{
    Body b;
    b.cx = cx, b.cz = cz, b.y0 = y0, b.y1 = y1;
    b.radius = sides == 4 ? len(hx, hz) : hx * 1.05f;
    for (int i = 0; i < sides; ++i) {
        const float a = turn + Tau * static_cast<float>(i) / static_cast<float>(sides), c = std::cos(a), s = std::sin(a);
        const float half = sides == 4 && i % 2 == 1 ? hz : hx, lean = half * (1.0f - taper) / (y1 - y0), n = 1.0f / len(1.0f, lean);
        b.planes[b.count++] = {c * n, lean * n, s * n, (cx * c + cz * s + half + lean * y0) * n};
    }
    b.planes[b.count++] = {0, 1, 0, y1};
    b.planes[b.count++] = {0, -1, 0, -y0};
    return b;
}
}  // namespace

void AudioSkylineScene::register_properties()
{
    add_property(sensitivity_);
    add_property(fireworks_);
    add_property(reflection_);
}

void AudioSkylineScene::build_city()
{
    towers_.clear();
    std::vector<Body> bodies;
    int style = 0;
    RGB wall;
    auto tower = [&](float roof, float music, int band, int tone) {
        towers_.push_back({0.0f, music, band, tone});
        return roof;
    };
    float roof = 0;
    auto add = [&](Body b) {
        b.tower = static_cast<int>(towers_.size()) - 1;
        b.style = style;
        b.wall = wall;
        b.roof = roof;
        bodies.push_back(b);
    };
    const float ca = std::cos(Yaw), sa = std::sin(Yaw);
    auto place = [&](float u, float v) { return Spot2{CityX + u * ca - v * sa, CityZ + u * sa + v * ca}; };

    // The main tower: set back step by step to a crown and a mast.
    {
        const auto p = place(0, 0);
        roof = tower(392, 1.0f, 2, 0);
        style = 2, wall = {206, 176, 172};
        add(prism(p.x, p.y, 46, 46, 0, 120, Yaw, 1, 4));
        add(prism(p.x, p.y, 36, 36, 120, 232, Yaw, 1, 4));
        add(prism(p.x, p.y, 26, 26, 232, 300, Yaw, 1, 4));
        style = 9;
        add(prism(p.x, p.y, 19, 19, 300, 322, Yaw, 0.9f, 4));
        add(prism(p.x, p.y, 13, 13, 322, 350, Yaw, 0.2f, 4));
        style = 8;
        add(prism(p.x, p.y, 2.6f, 2.6f, 350, 392, Yaw, 0.5f, 4));
    }
    // A round glass tower, a pyramid, a wedge and a slab with a hollow crown.
    {
        const auto p = place(-205, 60);
        roof = tower(292, 1.0f, 9, 1);
        style = 1, wall = {92, 128, 176};
        add(prism(p.x, p.y, 40, 40, 0, 274, 0.2f, 1, 8));
        style = 9;
        add(prism(p.x, p.y, 31, 31, 274, 292, 0.2f, 0.85f, 8));
    }
    {
        const auto p = place(195, -95);
        roof = tower(318, 1.0f, 15, 2);
        style = 0, wall = {214, 204, 214};
        add(prism(p.x, p.y, 50, 50, 0, 262, Yaw, 0.30f, 4));
        style = 9;
        add(prism(p.x, p.y, 15, 15, 262, 318, Yaw, 0.05f, 4));
    }
    {
        const auto p = place(105, 130);
        roof = tower(300, 1.0f, 21, 0);
        style = 1, wall = {112, 104, 158};
        auto b = prism(p.x, p.y, 38, 38, 0, 300, Yaw, 1, 4);
        b.planes[b.count++] = {-0.62f * ca, 0.785f, -0.62f * sa, 0.785f * 268 - 0.62f * (p.x * ca + p.y * sa)};  // slanted roof
        add(b);
    }
    {
        const auto p = place(-108, -112);
        roof = tower(216, 1.0f, 5, 2);
        style = 2, wall = {196, 122, 104};
        add(prism(p.x, p.y, 37, 37, 0, 168, Yaw, 1, 4));
        add(prism(p.x, p.y, 27, 27, 168, 200, Yaw, 1, 4));
        style = 9;
        add(prism(p.x, p.y, 21, 21, 200, 216, Yaw, 0.35f, 4));
    }
    // Ordinary blocks around them.
    static constexpr RGB Walls[] = {{190, 112, 96}, {150, 118, 140}, {112, 118, 164}, {206, 164, 134}, {128, 90, 124}, {98, 132, 152}};
    for (int j = -5; j <= 9; ++j)
        for (int i = -7; i <= 7; ++i) {
            const float u = i * 98.0f - 4.0f, v = j * 98.0f + 12.0f;
            const auto id = static_cast<uint32_t>((j + 20) * 64 + i + 20);
            const auto p = place(u, v);
            const float from = len(u, v), rise = std::exp(-from * from / (2.0f * 250.0f * 250.0f));
            float hx = 34.0f + 8.0f * hash(id * 3u), hz = 34.0f + 8.0f * hash(id * 5u);
            const bool shore = p.y - len(hx, hz) < Shore + 8.0f;
            if (shore)
                hx = hz = std::min(hx, (p.y - Shore - 8.0f) * 0.70f);
            if (hx < 10.0f || p.y > 1700.0f || std::fabs(p.x) > p.y * 0.68f + 60.0f)
                continue;
            bool taken = false;
            for (const auto& b : bodies) taken |= b.tower < 5 && len(b.cx - p.x, b.cz - p.y) < b.radius + 22.0f;
            if (taken)
                continue;
            float h = 26.0f + 52.0f * hash(id * 7u) + 170.0f * rise * hash(id * 11u) * hash(id * 11u) + 40.0f * rise;
            if (p.y < Shore + 120.0f)
                h = std::min(h, 34.0f + 30.0f * hash(id * 13u));  // low houses on the waterfront
            roof = tower(h, h > 120.0f ? 0.75f : 0.30f, static_cast<int>(hash(id * 17u) * 26.0f), static_cast<int>(hash(id * 19u) * 3.0f));
            style = static_cast<int>(hash(id * 23u) * 3.0f);
            wall = Walls[static_cast<size_t>(hash(id * 29u) * 5.99f)];
            const bool stepped = h > 90.0f && hash(id * 31u) > 0.4f;
            add(prism(p.x, p.y, hx, hz, 0, stepped ? h * 0.72f : h, Yaw, 1, 4));
            if (stepped)
                add(prism(p.x, p.y, hx * 0.68f, hz * 0.68f, h * 0.72f, h, Yaw, 1, 4));
            style = 8;  // lift houses and tanks on the roofs
            if (hash(id * 37u) > 0.35f)
                add(prism(p.x + 8, p.y - 6, 9, 9, h, h + 9, Yaw, 1, 4));
        }
    accents_.assign(towers_.size(), {});

    // --- sky -------------------------------------------------------------------------------
    using Painting::mix;
    using Painting::Rgb;
    Painting::Canvas sky;
    sky.resize(128, 128);
    for (int y = 0; y < 128; ++y)
        for (int x = 0; x < 128; ++x) {
            const float sun = std::exp(-((x - 14.0f) * (x - 14.0f)) / 2600.0f);
            const float v = std::min(1.0f, y / HorizonY + 0.05f * (Painting::grain(x, y, 1) - 0.5f) + 0.10f * sun);
            Rgb c = v < 0.45f  ? mix({0.07f, 0.10f, 0.32f}, {0.24f, 0.20f, 0.52f}, v / 0.45f)
                    : v < 0.8f ? mix({0.24f, 0.20f, 0.52f}, {0.86f, 0.38f, 0.50f}, (v - 0.45f) / 0.35f)
                               : mix({0.86f, 0.38f, 0.50f}, {1.0f, 0.70f, 0.42f}, (v - 0.8f) / 0.2f);
            sky.set(x, y, c);
        }
    for (int i = 0; i < 30; ++i)
        sky.set(static_cast<int>(hash(i * 7u + 1u) * 128), static_cast<int>(hash(i * 11u + 3u) * 20),
                Painting::scale({0.8f, 0.85f, 1.0f}, 0.4f + 0.6f * hash(i * 5u)));
    Painting::paint_cloud_bank(sky, 3, 30, 0.53f, {0.92f, 0.44f, 0.54f}, {0.28f, 0.20f, 0.50f}, 17, 0.8f);
    Painting::paint_cloud_bank(sky, 22, 44, 0.54f, {1.0f, 0.66f, 0.44f}, {0.66f, 0.28f, 0.48f}, 41, 0.75f);
    // The far shore fades into the haze.
    for (int x = 0; x < 128; ++x) {
        const int top = 40 - static_cast<int>(4.0f * Painting::soft_noise(x * 0.09f, 3.0f, 5) +
                                              (hash(static_cast<uint32_t>(x / 3) * 77u) > 0.6f ? 2.0f : 0.0f));
        for (int y = top; y < 60; ++y) sky.set(x, y, mix({0.62f, 0.32f, 0.52f}, {0.78f, 0.42f, 0.50f}, (y - top) / 8.0f));
    }

    // --- one ray per pixel, straight or mirrored in the water ---------------------------------------
    cells_.assign(128 * 128, {});
    std::vector<float> reach(128 * 128, 1e9f);
    std::vector<Spot2> rays(128 * 128);  // slopes; mirrored rays look up from below
    std::vector<uint8_t> wet(128 * 128, 0);
    for (int y = 0; y < 128; ++y)
        for (int x = 0; x < 128; ++x) {
            const size_t i = static_cast<size_t>(y * 128 + x);
            Spot2 r{(x + 0.5f - 64.0f) / Focal, (HorizonY - y - 0.5f) / Focal};
            auto& c = cells_[i];
            const float* s = sky.at(x, y);
            c.base = RGB{s[0], s[1], s[2]} * 255.0f;
            if (r.y < 0.0f) {
                const float z = -EyeHeight / r.y;
                if (z < Shore) {
                    wet[i] = 1;
                    const float wave = Painting::soft_noise(x * 0.16f + y * 0.05f, y * 1.1f, 9) - 0.5f;
                    r = {r.x + 0.035f * wave, -r.y * (1.0f + 0.42f * wave)};
                    const int sy = std::clamp(static_cast<int>(HorizonY - r.y * Focal), 0, 40);
                    const float* m = sky.at(x, sy);
                    c.base = RGB{m[0] * 0.44f + 0.02f, m[1] * 0.46f + 0.05f, m[2] * 0.52f + 0.09f} * 255.0f;
                }
                else {
                    // Streets between the blocks.
                    const float wx = r.x * z - CityX, wz = z - CityZ, u = wx * ca + wz * sa + 4.0f, v = -wx * sa + wz * ca - 12.0f;
                    const float du = std::fabs(std::remainder(u + 49.0f, 98.0f)), dv = std::fabs(std::remainder(v + 49.0f, 98.0f)),
                                d = std::min(du, dv);
                    const float haze = 1.0f - std::exp(-(z - Shore) / 900.0f);
                    c.kind = Street;
                    c.base = lerp(d < 9.0f ? RGB{72, 46, 78} : RGB{96, 66, 92}, RGB{196, 104, 124}, haze);
                    if (z < Shore + 14.0f)
                        c.base = RGB{150, 104, 112};  // the quay wall
                    c.lamp = RGB{255, 168, 76} * ((d < 9.0f ? 0.80f : 0.10f) * (1.0f - 0.75f * haze));
                    // Trees stand along the streets and the quay.
                    if (d > 9.0f && z < 760.0f && z > Shore + 5.0f &&
                        Painting::soft_noise(u * 0.09f, v * 0.09f, 4) + 0.5f * hash(static_cast<uint32_t>(i) * 7u) > 0.62f) {
                        const float leaf = hash(static_cast<uint32_t>(i) * 13u);
                        c.base = lerp(lerp(RGB{26, 62, 72}, RGB{84, 120, 82}, leaf), RGB{196, 104, 124}, 0.6f * haze);
                        c.lamp = {};
                    }
                    c.ring = ring_at(len(u, v));
                    c.chance = hash(static_cast<uint32_t>(i) * 31u);
                }
            }
            rays[i] = r;
        }
    for (const auto& b : bodies)
        for (const bool mirrored : {false, true}) {
            const float z0 = b.cz - b.radius, z1 = b.cz + b.radius, m = mirrored ? -1.0f : 1.0f;
            auto row = [&](float h, float z) { return HorizonY + (EyeHeight - m * h) * Focal / z; };
            const int top =
                std::max(0, static_cast<int>(std::min({row(b.y1, z0), row(b.y1, z1), row(b.y0, z0), row(b.y0, z1)})) - (mirrored ? 12 : 1));
            const int low = std::min(
                127, static_cast<int>(std::max({row(b.y1, z0), row(b.y1, z1), row(b.y0, z0), row(b.y0, z1)})) + (mirrored ? 12 : 1));
            const int left = std::max(0, static_cast<int>(64.0f + std::min((b.cx - b.radius) / z0, (b.cx - b.radius) / z1) * Focal) - 3);
            const int right = std::min(127, static_cast<int>(64.0f + std::max((b.cx + b.radius) / z0, (b.cx + b.radius) / z1) * Focal) + 3);
            for (int y = top; y <= low; ++y)
                for (int x = left; x <= right; ++x) {
                    const size_t i = static_cast<size_t>(y * 128 + x);
                    if ((wet[i] != 0) != mirrored)
                        continue;
                    const Spot2 r = rays[i];
                    const float eye = mirrored ? -EyeHeight : EyeHeight;
                    float enter = 0.0f, leave = 1e9f;
                    const Plane* face = nullptr;
                    for (size_t k = 0; k < b.count; ++k) {
                        const auto& p = b.planes[k];
                        const float along = p.x * r.x + p.y * r.y + p.z, start = p.d - p.y * eye;
                        if (std::fabs(along) < 1e-7f) {
                            if (start < 0.0f)
                                leave = -1.0f;
                            continue;
                        }
                        const float t = start / along;
                        if (along < 0.0f) {
                            if (t > enter)
                                enter = t, face = &p;
                        }
                        else
                            leave = std::min(leave, t);
                    }
                    if (!face || enter >= leave || enter >= reach[i])
                        continue;
                    reach[i] = enter;
                    Cell c;
                    const float h = eye + r.y * enter;
                    const auto id = static_cast<uint32_t>(b.tower);
                    c.tower = static_cast<uint8_t>(std::min(b.tower, 254));
                    c.kind = Wall;
                    c.height = std::clamp(h / b.roof, 0.0f, 1.0f);
                    c.ring = ring_at(len(r.x * enter - CityX, enter - CityZ));
                    // The sunset lights the faces turned to the left, best near the roofs.
                    const bool roof_face = face->y > 0.75f;
                    const float sun = std::clamp(-face->x * 1.15f - face->z * 0.25f + 0.1f, 0.0f, 1.0f),
                                high = std::clamp((h - 10.0f) / 190.0f, 0.0f, 1.0f);
                    const RGB shadow{0.30f, 0.27f, 0.50f}, glow{1.02f, 0.62f, 0.50f};
                    const float warm = roof_face ? 0.30f : sun * (0.35f + 0.65f * high);
                    c.base = RGB{b.wall.r * (shadow.r + (glow.r - shadow.r) * warm), b.wall.g * (shadow.g + (glow.g - shadow.g) * warm),
                                 b.wall.b * (shadow.b + (glow.b - shadow.b) * warm)};
                    const float unit = b.cz / Focal;  // one pixel at this distance
                    const int line = static_cast<int>((b.y1 - h) / unit);
                    if (b.style == 9) {
                        c.kind = Crown;
                        c.base = c.base * 0.7f;
                        c.lamp = RGB{1, 1, 1} * (0.45f + 0.75f * sun);
                    }
                    else if (!roof_face && b.style != 8 && line > 0) {
                        const bool open = b.style == 0   ? x % 2 == 0 && line % 3 != 0
                                          : b.style == 1 ? line % 3 == 1
                                                         : x % 3 != 0 && line % 2 == 0;
                        if (open && h > 5.0f) {
                            c.kind = Window;
                            const auto room = static_cast<uint32_t>((b.style == 1 ? x / 3 : x) * 131 + line * 7919) + id * 104729u +
                                              (sun > 0.3f ? 5u : 0u);
                            c.chance = hash(room);
                            c.lamp = hash(room * 3u) > 0.22f ? RGB{255, 196, 104} : RGB{170, 216, 255};
                            c.base = c.base * 0.66f;
                        }
                    }
                    if (roof_face && line < 1)
                        c.base = c.base * 1.25f;
                    const float haze = 0.92f * (1.0f - std::exp(-std::max(0.0f, enter - 430.0f) / 1050.0f));
                    c.base = lerp(c.base, RGB{206, 108, 128}, haze);
                    c.lamp = c.lamp * (1.0f - 0.5f * haze);
                    if (mirrored) {
                        c.base = RGB{c.base.r * 0.50f, c.base.g * 0.54f + 6.0f, c.base.b * 0.62f + 14.0f};
                        c.lamp = c.lamp * 0.62f;
                    }
                    cells_[i] = c;
                }
        }
    build_bridge();
}

// A suspension bridge comes in from the left; its lamps follow the spectrum.
void AudioSkylineScene::build_bridge()
{
    beads_.clear();
    struct Spot3 {
        float x, y, z;
    };
    auto project = [](const Spot3& p) { return Spot2{64.0f + p.x * Focal / p.z, HorizonY + (EyeHeight - p.y) * Focal / p.z}; };
    auto dot = [&](float fx, float fy, const RGB& c, float cover = 1.0f) {
        const int x = static_cast<int>(fx), y = static_cast<int>(fy);
        if (x < 0 || y < 0 || x > 127 || y > 127)
            return;
        auto& cell = cells_[static_cast<size_t>(y * 128 + x)];
        cell.base = lerp(cell.base, c, cover);
        cell.lamp = cell.lamp * (1.0f - cover);
        if (cover >= 1.0f)
            cell.kind = Other;
    };
    auto line = [&](Spot2 a, Spot2 b, float width, const RGB& c, float cover = 1.0f) {
        const int n = static_cast<int>(std::max(std::fabs(b.x - a.x), std::fabs(b.y - a.y)) * 1.5f) + 1;
        for (int i = 0; i <= n; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(n);
            for (float w = -width * 0.5f + 0.5f; w <= width * 0.5f; w += 1.0f)
                std::fabs(b.y - a.y) > std::fabs(b.x - a.x) ? dot(a.x + (b.x - a.x) * t + w, a.y + (b.y - a.y) * t, c, cover)
                                                            : dot(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t + w, c, cover);
        }
    };
    const Spot3 land{-52, 30, 404}, end{-226, 30, 236};  // the deck between city and picture edge
    auto deck = [&](float t, float h) { return Spot3{land.x + (end.x - land.x) * t, h, land.z + (end.z - land.z) * t}; };
    constexpr float TowerAt = 0.44f, TowerH = 146.0f;
    const RGB steel{214, 88, 74}, dark{104, 40, 66};
    // Broken reflection first.
    for (float t = 0.0f; t < 1.0f; t += 0.012f) {
        const auto p = project(deck(t, -30.0f));
        dot(p.x, p.y, RGB{60, 24, 56}, 0.6f);
        dot(p.x, p.y + 1, RGB{60, 24, 56}, 0.4f);
    }
    for (float h = 0.0f; h < TowerH; h += 1.2f)
        for (const float side : {-9.0f, 9.0f}) {
            auto q = deck(TowerAt, -h);
            q.x += side;
            const auto p = project(q);
            if (hash(static_cast<uint32_t>(p.y) * 5u) > 0.25f)
                dot(p.x + (static_cast<int>(p.y) % 3 == 0 ? 1.0f : 0.0f), p.y, RGB{124, 48, 74}, 0.55f);
        }
    // Tower: two legs with cross beams.
    for (const float side : {9.0f, -9.0f}) {
        auto a = deck(TowerAt, 0), b = deck(TowerAt, TowerH);
        a.x += side, b.x += side;
        line(project(a), project(b), 2.2f, side < 0 ? steel : dark);
    }
    for (const float h : {62.0f, 104.0f, 143.0f}) {
        auto a = deck(TowerAt, h), b = a;
        a.x -= 9, b.x += 9;
        line(project(a), project(b), 1.6f, lerp(dark, steel, 0.5f));
    }
    auto cable = [&](float t) {
        const float span = t < TowerAt ? (TowerAt - t) / TowerAt : (t - TowerAt) / 0.92f;
        const float sag = t < TowerAt ? 1.0f - span : (1.0f - span) * (1.0f - span);
        return 36.0f + (TowerH - 36.0f) * (t < TowerAt ? std::pow(sag, 1.35f) : sag);
    };
    for (float t = 0.04f; t < 1.0f; t += 0.045f) line(project(deck(t, 30)), project(deck(t, cable(t))), 1.0f, RGB{150, 70, 84}, 0.55f);
    for (float t = 0.0f; t < 0.99f; t += 0.01f) line(project(deck(t, cable(t))), project(deck(t + 0.01f, cable(t + 0.01f))), 1.0f, steel);
    line(project(deck(0, 27)), project(deck(1, 27)), 3.0f, dark);
    line(project(deck(0, 32)), project(deck(1, 32)), 1.0f, RGB{240, 128, 88});
    int n = 0;
    for (float t = 0.05f; t < 1.0f; t += 0.055f, ++n) {
        const auto p = project(deck(t, cable(t) + 2.0f)), m = project(deck(t, -cable(t)));
        beads_.push_back({p.x, p.y, m.y, (n * 3) % 27});
    }
}

void AudioSkylineScene::firework(float x, float y, float hue, int count)
{
    // A sphere of sparks in one colour around a core in a second one.
    const float speed = 27.0f + 10.0f * rnd(), core = hue + 60.0f + 120.0f * rnd();
    count = static_cast<int>(static_cast<float>(count) * render_quality_scale());
    for (int i = 0; i < count; ++i) {
        const bool inner = i % 4 == 0;
        const float a = rnd() * Tau, z = 2.0f * rnd() - 1.0f, s = speed * std::sqrt(1.0f - z * z) * (inner ? 0.45f : 0.94f + 0.12f * rnd());
        sparks_.push_back({x, y, std::cos(a) * s, std::sin(a) * s, 0, 1.3f + rnd() * 0.8f, inner ? core : hue});
    }
    burst_.hit();
}

bool AudioSkylineScene::render(rgb_matrix::FrameCanvas* canvas)
{
    AudioState::Snapshot audio;
    float dt = 0;
    canvas->Clear();
    if (!begin_frame(audio, dt))
        return false;
    if (cells_.empty()) {
        build_city();
        trail_.resize(128, 128);
        sparks_.reserve(512);
    }
    spectrum_.update(audio, dt, 0.05f, 0.25f);
    const float kick = feature(audio, AudioProtocol::Feature::Kick), loud = feature(audio, AudioProtocol::Feature::LoudnessFast);
    if (events_.beatHit) {
        beat_.hit(0.5f + 0.5f * kick);
        rings_[nextRing_++ % rings_.size()] = 0.0f;  // a wave of light runs through the streets
    }
    if (events_.dropHit) {
        drop_.hit();
        if (fireworks_->get())
            for (int i = 0; i < 3; ++i) firework(24.0f + 40.0f * static_cast<float>(i), 13.0f + 12.0f * rnd(), rnd() * 360.0f, 80);
    }
    if (fireworks_->get() && events_.beatHit && audio.beat_counter % 8 == 0 && loud > 0.55f)
        firework(14.0f + 100.0f * rnd(), 12.0f + 12.0f * rnd(), rnd() * 360.0f, 55);
    if (events_.sectionHit || events_.dropHit)
        palette_.next();
    palette_.update(dt, 1.2f);
    beat_.decay(dt, 0.25f);
    drop_.decay(dt, 1.6f);
    burst_.decay(dt, 0.9f);
    for (auto& r : rings_) r = std::min(9.0f, r + dt * 1.35f);

    const std::array<RGB, 3> tones{hsv(palette_.value, 0.78f, 1.0f), hsv(palette_.value + 52.0f, 0.80f, 1.0f),
                                   hsv(palette_.value + 150.0f, 0.72f, 1.0f)};
    for (size_t i = 0; i < towers_.size(); ++i) {
        auto& t = towers_[i];
        const float target = std::min(1.0f, 1.25f * spectrum_.value[static_cast<size_t>(t.band)]);
        t.level += (target - t.level) * (1.0f - std::exp(-dt / (target > t.level ? 0.10f : 0.45f)));
        accents_[i] = tones[static_cast<size_t>(t.tone)];
    }
    // Fireworks light the walls a little.
    const RGB burst = hsv(palette_.value + 20.0f, 0.4f, 1.0f) * (0.16f * burst_.v / 255.0f);
    const bool river = reflection_->get();
    const int shoreY = static_cast<int>(HorizonY + EyeHeight * Focal / Shore);

    // Brightness of the running waves by distance from the main tower.
    std::array<float, 256> waves{};
    for (size_t i = 0; i < waves.size(); ++i)
        for (const float ring : rings_) {
            const float d = (static_cast<float>(i) / RingSteps - ring) * 7.0f;
            if (d > -1.0f && d < 1.0f)
                waves[i] = std::max(waves[i], (1.0f - d * d) * (1.0f - 0.55f * std::min(1.0f, ring)));
        }

    // --- lights of the city ----------------------------------------------------------------
    for (int y = 0; y < 128; ++y) {
        const bool water = y >= shoreY;
        // Swell: rows of the mirror image slide a pixel to either side.
        const int shift = water ? static_cast<int>(std::lround(1.1f * std::sin(static_cast<float>(y) * 1.9f + time_ * 1.1f))) : 0;
        for (int x = 0; x < 128; ++x) {
            const auto at = static_cast<size_t>(y * 128 + x);
            const Cell* c = &cells_[at];
            if (water && c->kind != Other) {
                const Cell* side = &cells_[static_cast<size_t>(y * 128 + std::clamp(x + shift, 0, 127))];
                if (side->kind != Other)
                    c = side;
            }
            RGB out = c->base;
            if (c->kind == Window || c->kind == Street || c->kind == Crown) {
                const float ring = waves[c->ring];
                const Tower& t = towers_[c->tower];
                if (c->kind == Window) {
                    // Rooms light up floor by floor with the band of the building.
                    const float fill = std::clamp((t.level - c->height) * 9.0f, 0.0f, 1.0f) * t.music * (c->chance < 0.90f ? 1.0f : 0.35f);
                    const float home = c->chance < 0.40f ? 0.62f + 0.9f * c->chance : 0.0f;
                    const RGB& a = accents_[c->tower];
                    const float dim = c->lamp.r * (1.0f / 255.0f) > 0.8f ? 1.0f : 0.9f;
                    out = lerp(out, c->lamp, home * (1.0f - fill));
                    const float k = std::min(1.0f, fill + 0.65f * ring * (0.4f + 0.6f * c->chance)) * (water ? 0.60f : 1.0f) * dim;
                    out = lerp(out, a, k);
                }
                else if (c->kind == Street)
                    out = out + c->lamp * (0.30f + 0.35f * c->chance + 0.75f * ring);
                else {
                    const RGB& a = accents_[c->tower];
                    const float k = c->lamp.r * (0.60f + 0.35f * t.level + 0.35f * beat_.v);
                    out = {out.r + a.r * k, out.g + a.g * k, out.b + a.b * k};
                }
            }
            if (burst_.v > 0.02f && c->kind != Sky)
                out = {out.r * (1.0f + burst.r), out.g * (1.0f + burst.g), out.b * (1.0f + burst.b)};
            if (water && !river && c->kind != Other)
                out = lerp(RGB{26, 34, 74}, RGB{66, 44, 92}, static_cast<float>(127 - y) / 32.0f);
            buf_.at(x, y) = out;
        }
    }
    // --- fireworks behind the towers, with their fading trails --------------------------------
    if (!sparks_.empty())
        trailLife_ = 2.5f;
    for (auto& s : sparks_) {
        s.life += dt;
        s.vy += 14.0f * dt;
        const float drag = 1.0f - 1.2f * dt;
        s.vx *= drag;
        s.vy *= drag;
        s.x += s.vx * dt;
        s.y += s.vy * dt;
        const float f = std::clamp(1.0f - s.life / s.maxLife, 0.0f, 1.0f);
        trail_.splat(s.x, s.y,
                     lerp(hsv(s.hue, 0.80f, 1.0f), RGB{255, 245, 225}, std::max(0.0f, f - 0.8f) * 3.0f) *
                         (24.0f * dt * f * std::min(1.0f, 0.15f + s.life * 3.0f)));
    }
    std::erase_if(sparks_, [](const Spark& s) { return s.life >= s.maxLife; });
    if (trailLife_ > 0.0f) {
        trailLife_ -= dt;
        const float keep = std::exp(-dt / 0.34f);
        for (int y = 0; y < 62; ++y)
            for (int x = 0; x < 128; ++x) {
                RGB& t = trail_.at(x, y);
                const float most = std::max({t.r, t.g, t.b});
                if (most > 215.0f)  // a young burst stays coloured instead of burning out
                    t = t * (215.0f / most);
                if (cells_[static_cast<size_t>(y * 128 + x)].kind == Sky)
                    buf_.at(x, y) = buf_.at(x, y) + t;
                t = t * keep;
            }
    }
    // --- bridge lamps, traffic and a ferry ----------------------------------------------------
    for (const auto& b : beads_) {
        const float v = 0.40f + 0.75f * spectrum_.value[static_cast<size_t>(b.band)];
        const RGB c = lerp(RGB{255, 214, 140}, tones[0], 0.35f) * v;
        buf_.set(static_cast<int>(b.x), static_cast<int>(b.y), c);
        glow(buf_, b.x, b.y, 3.6f, c * 0.35f);
        if (river && b.mirror > static_cast<float>(shoreY))
            buf_.add(static_cast<int>(b.x + std::sin(time_ * 1.8f + b.mirror)), static_cast<int>(b.mirror), c * 0.35f);
    }
    for (int i = 0; i < 12; ++i) {
        const bool away = i % 2 == 0;
        const float t = fract(static_cast<float>(i) / 12.0f + 0.03f * hash(static_cast<uint32_t>(i)) + (away ? -0.075f : 0.06f) * time_);
        const float z = 404.0f - 168.0f * t, x = 64.0f + (-52.0f - 174.0f * t + (away ? 4.0f : -4.0f)) * Focal / z,
                    y = HorizonY + 136.0f * Focal / z;
        buf_.set(static_cast<int>(x), static_cast<int>(y), away ? RGB{255, 60, 50} : RGB{255, 246, 210});
    }
    {
        const float x = 146.0f - std::fmod(time_ * 2.2f + 50.0f, 170.0f), y = 113.0f + 0.5f * std::sin(time_ * 1.3f);
        const int ix = static_cast<int>(x), iy = static_cast<int>(y);
        rect(buf_, ix, iy, ix + 15, iy + 2, RGB{236, 226, 220});
        rect(buf_, ix + 1, iy + 2, ix + 14, iy + 3, RGB{186, 60, 70});
        rect(buf_, ix + 3, iy - 3, ix + 13, iy, RGB{120, 90, 116});
        for (int i = 0; i < 5; ++i) rect(buf_, ix + 3 + i * 2, iy - 2, ix + 4 + i * 2, iy - 1, RGB{255, 214, 120});
        rect(buf_, ix + 7, iy - 6, ix + 9, iy - 3, RGB{214, 84, 74});
        for (int i = 0; i < 5; ++i) buf_.add(ix + 3 + i * 2 + (static_cast<int>(time_ * 2.0f + i) % 2), iy + 5 + i % 2, RGB{110, 84, 40});
        for (int i = 0; i < 14; ++i) buf_.add(ix + 15 + i, iy + 3 + i / 5, RGB{70, 70, 84} * (1.0f - static_cast<float>(i) / 14.0f));
    }
    present_picture(canvas);
    return true;
}

SceneDescriptor AudioSkylineScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "skyline";
    d.tags = {"music", "city", "night", "fits:dusk", "fits:night", "spectrum", "audio-reactive", "music-showcase", "style:hiphop", "style:party", "style:edm", "drop-reactive"};
    d.intensity = 0.55f;
    d.motion = 0.5f;
    d.music_affinity = 1.0f;
    d.performance_cost = 0.3f;
    return d;
}
}  // namespace Scenes
