#pragma once

// The film's renderer: a small CPU ray marcher for one stylised world of sea,
// sand, sky, glass and distance-field figures, sized for a 128x128 panel.
// A shot fills a World, points a Camera at it, calls render() and then paints
// particles and glows on top; finish() blooms, tone-maps and grades.

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

#include "Core.h"

namespace SongScenes::Miab56 {

constexpr float Far = 1e6f;

struct Camera {
    V3 pos{0, 2, -10};
    V3 right{1, 0, 0}, up{0, 1, 0}, fwd{0, 0, 1};
    float tan_half = 0.5f;  ///< tangent of half the vertical field of view

    static Camera look(const V3& from, const V3& target, float fov_deg, float roll = 0.0f);
    [[nodiscard]] V3 ray(float px, float py, int w, int h) const;
    /// World point to pixel; false when it is behind the camera.
    bool project(const V3& p, int w, int h, float& x, float& y, float& z) const;
};

/// Linear HDR picture plus depth along each pixel's ray.
struct Frame {
    int w = 0, h = 0;
    std::vector<V3> px;
    std::vector<float> depth;
    void resize(int width, int height);
    void fill(const V3& c);
    [[nodiscard]] bool inside(int x, int y) const { return x >= 0 && y >= 0 && x < w && y < h; }
    [[nodiscard]] size_t at(int x, int y) const { return static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x); }
    void add(int x, int y, const V3& c)
    {
        if (inside(x, y))
            px[at(x, y)] += c;
    }
    void blend(int x, int y, const V3& c, float a)
    {
        if (inside(x, y))
            px[at(x, y)] = mix(px[at(x, y)], c, clamp01(a));
    }
};

// ---- the world -------------------------------------------------------------------

struct Sky {
    enum class Kind { Air, Under, Space };
    Kind kind = Kind::Air;
    V3 top, mid, low;           ///< zenith, middle, horizon
    float mid_at = 0.25f;       ///< elevation (sine) where `mid` sits
    V3 sun_dir{0, 0.5f, 0.8f};  ///< also the moon
    V3 sun;                     ///< disc colour (0 = none)
    float sun_r = 0.09f;        ///< disc radius, radians
    V3 halo;                    ///< glow around the disc
    float halo_r = 0.5f;
    bool moon = false;     ///< craters on the disc
    float cumulus = 0.0f;  ///< height of the cloud bank above the horizon, radians
    V3 cloud_lit, cloud_dark;
    float cloud_seed = 0.0f, cloud_drift = 0.0f;
    float overcast = 0.0f;  ///< storm ceiling, 0..1
    float aurora = 0.0f;
    float time = 0.0f;
    float shafts = 0.0f;  ///< underwater light shafts
};

struct Sea {
    bool on = true;
    float level = 0.0f;
    float amp = 0.12f;    ///< wave height, metres
    float scale = 1.0f;   ///< wave length multiplier
    float wind = 0.6f;    ///< direction, radians
    float spread = 0.9f;  ///< directional spread
    float time = 0.0f;
    V3 deep, body, shallow, foam{0.9f, 0.95f, 1.0f};
    float crest = 0.0f;    ///< white caps, 0..1
    float glitter = 1.0f;  ///< sun or moon sparkle
    float mirror = 0.0f;   ///< extra reflectivity for glassy calm
    float shore_foam = 1.0f;
};

struct Isle {
    float x = 0, z = 0, r = 6, h = 1.0f;
};

/// Marks drawn on the sand: returns depth 0..1 of a groove and its glow.
struct SandMark {
    float groove = 0.0f;
    V3 glow;
};
using SandFn = std::function<SandMark(float x, float z)>;

struct Land {
    std::array<Isle, 4> isles{};
    int count = 0;
    bool beach = false;  ///< endless beach: dry for z < shore_z
    float shore_z = 0.0f;
    float slope = 0.09f;
    V3 sand, wet;
    float rough = 1.0f;
    const SandFn* marks = nullptr;
};

struct Light {
    V3 pos;
    V3 color;
    float reach = 3.0f;  ///< distance at which it has fallen to a quarter
    bool streak = true;  ///< reflection on the water
};

/// A band of light on the water around a centre.
struct Ring {
    float x = 0, z = 0, r = 0, width = 0.5f;
    V3 color;
};

struct Surf {
    V3 albedo{0.5f, 0.5f, 0.5f};
    V3 emit;
    float gloss = 0.0f;
};

/// Opaque solid, given as a signed distance in world space.
class Solid {
public:
    Solid() = default;
    Solid(const Solid&) = default;
    Solid& operator=(const Solid&) = default;
    virtual ~Solid() = default;
    [[nodiscard]] virtual float dist(const V3& p) const = 0;
    [[nodiscard]] virtual Surf surf(const V3& p, const V3& n) const = 0;
    V3 center;
    float radius = 1.0f;  ///< bounding sphere
    float step = 0.9f;    ///< marching safety factor
    bool shadow = true;
};

struct World;

/// A glass bottle: see-through, optionally with a light, a letter or a whole
/// small world inside. Local y is the bottle's axis, neck up; body radius 0.3,
/// total height 1.3, centred on the body.
struct Glass {
    V3 pos;
    M3 rot;
    float size = 1.0f;
    V3 tint{0.45f, 0.8f, 0.7f};
    V3 glow;              ///< light of the message inside
    float letter = 0.0f;  ///< 0..1 how solid the rolled letter is
    bool cork = true;
    const World* inner = nullptr;  ///< world inside, scaled by inner_scale
    float inner_scale = 0.045f;    ///< bottle units per inner metre
    V3 inner_offset;               ///< bottle-local (after inner_rot) position of the inner origin
    M3 inner_rot;                  ///< inner axes in bottle-local coordinates
    float inner_air = 0.6f;        ///< how much of the inner sky veils what is behind
};

/// Bottles strewn over the water and the sand, one per grid cell at most.
struct BottleField {
    bool on = false;
    float cell = 1.0f;
    float size = 0.55f;
    float density = 0.8f;
    float glow = 0.0f;
    float pulse = 0.0f;
    float clear_x = 0, clear_z = 0, clear_r = 0;  ///< kept free around a point
    float front_z = 1e9f;                         ///< bottles only for z below this
    float near_z = -1e9f;                         ///< and above this
    float shift_x = 0, shift_z = 0;               ///< drift of the whole field
    float time = 0.0f;
};

/// Small inhabited islands scattered over the sea, one per grid cell at most.
struct IsleField {
    bool on = false;
    float cell = 46.0f;
    float density = 0.75f;
    float clear_x = 0, clear_z = 0, clear_r = 0;
    float ring_r = -1.0f;  ///< light ring around each island, metres
    float ring_w = 1.0f;
    V3 ring_color;
    float lit = 0.0f;   ///< share of islands whose light is on
    float glow = 0.0f;  ///< brightness of their lights
    float time = 0.0f;
    struct Item {
        float x = 0, z = 0, r = 3, palm = 4, lean = 0, hue = 0, lit_at = 0;
    };
    float lit_r = 1e9f;  ///< lights are on up to this far from (clear_x, clear_z)
    bool item(int ix, int iz, Item& out) const;
    [[nodiscard]] bool is_lit(const Item& i) const { return i.lit_at < lit && len2(i.x - clear_x, i.z - clear_z) < lit_r; }
};

struct World {
    Sky sky;
    Sea sea;
    Land land;
    V3 sun_light;           ///< direct light colour
    V3 ambient;             ///< light from above
    V3 bounce;              ///< light from below
    V3 rim;                 ///< back light on figures
    V3 fog;                 ///< colour distance fades to
    float fog_at = 200.0f;  ///< distance at which fog reaches 63 %
    float water_y = 0.0f;   ///< underwater: height of the surface seen from below
    bool reflect_solids = false;
    std::vector<const Solid*> solids;
    std::vector<Glass> glasses;
    std::vector<Light> lights;
    std::vector<Ring> rings;
    BottleField bottles;
    IsleField isles;

    /// Must be called after the sea is set up and before anything asks for heights.
    void prepare();
    [[nodiscard]] float sea_height(float x, float z, int waves = 6) const;
    [[nodiscard]] V3 sea_normal(float x, float z, float eps, int waves = 9) const;
    [[nodiscard]] float land_height(float x, float z) const;
    [[nodiscard]] float ground(float x, float z) const { return std::max(sea_height(x, z), land_height(x, z)); }

private:
    struct Wave {
        float dx = 0, dz = 0, freq = 1, speed = 1, weight = 1;
    };
    std::array<Wave, 10> waves_{};
    std::array<float, 11> totals_{};
};

/// Colour of the sky in a direction (no stars; those are particles).
V3 sky_color(const World& w, const V3& rd, bool simple = false);

/// Render the world into the frame (colour and depth), anti-aliased.
void render(const World& world, const Camera& cam, Frame& frame);

/// Run fn(row) for every row on the film's worker threads.
void parallel_rows(int rows, const std::function<void(int)>& fn);

// ---- painting on top ---------------------------------------------------------------

/// Soft light at a pixel position.
void glow(Frame& f, float x, float y, float r, const V3& c);
/// Sub-pixel point.
void dot_at(Frame& f, float x, float y, const V3& c);
void streak(Frame& f, float x0, float y0, float x1, float y1, float width, const V3& c, bool additive = true);
/// Glow at a world point, hidden behind nearer solids. Radius in metres.
void glow3(Frame& f, const Camera& cam, const V3& p, float radius, const V3& c, bool occlude = true);
/// Point at a world position.
void dot3(Frame& f, const Camera& cam, const V3& p, const V3& c, bool occlude = true);
/// Star field; `mirror` also puts the stars into the sea.
void stars(Frame& f, const Camera& cam, float amount, float time, float turn = 0.0f, float mirror = 0.0f);
void rain(Frame& f, float amount, float time, const V3& c, float slant = 0.25f);
/// Burning fire standing on p, `size` metres high.
void fire(Frame& f, const Camera& cam, const V3& p, float size, float time, float power = 1.0f);

struct Look {
    float exposure = 1.0f;
    float saturation = 1.12f;
    float contrast = 1.06f;
    float vignette = 0.18f;
    float bloom = 0.35f;
    float bloom_from = 0.8f;
    V3 tint{1, 1, 1};
    float fade = 1.0f;  ///< 0 = black
    V3 flash;           ///< added light over the whole picture
};

/// Bloom, tone map and grade in place; the result is linear 0..1.
void finish(Frame& f, const Look& look);

}  // namespace SongScenes::Miab56
