#include "BlackHoleSunScene.h"

#include <shared/matrix/environment/paint.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace SongScenes {
namespace {

using AudioKit::Buffer;
using AudioKit::hash;
using AudioKit::len;
using AudioKit::lerp;
using AudioKit::Pi;
using AudioKit::RGB;
using AudioKit::smoothstep;
using AudioKit::Tau;

constexpr int stage_size = 128;
constexpr float song_seconds = 318.586f;
constexpr float lead = 0.34f;
constexpr int tones = 32;

enum class Art {
    Street,
    Window,
    Eye,
    Mask,
    Snake,
    Exposure,
    Heat,
    Sky,
    Signal,
    Scream,
    Frost,
    Lantern,
    Watch,
    Mirror,
    Shoes,
    Child,
    Gates,
    Mic,
    Chorus,
    Runoff,
    Door,
    Neighbor,
    SunkenRoom,
    Roof,
    Raft,
    Shutter,
    Wave,
    Bell,
    Stairs,
    Reach,
    Sluice,
    Dive,
    Solo,
    Underwater,
    Rescue,
    Pier,
    Ebb,
    Home,
    Wick,
    Repair,
    Relight,
    Rest,
    CalmEye,
    SharedWindow,
};

struct Edit {
    Shot shot;
    Art art;
    float cue;
    float second;
    int variation;
    bool vocal;
};

constexpr Edit make_edit(float time, std::string_view id, Art art, Transition transition, float second, int variation, float duration,
                         bool vocal)
{
    // Eye returns to centre before the push into its pupil.
    return {{time - (vocal ? lead : 0.0f), id, transition, duration, 64.0f, 60.0f, 8.0f}, art, time, second, variation, vocal};
}

constexpr Edit edit[] = {
    make_edit(0.00f, "street", Art::Street, Transition::Cut, -1.00f, 0, 0.72f, false),
    make_edit(7.85f, "window", Art::Window, Transition::Authored, -1.00f, 0, 0.72f, false),
    make_edit(15.56f, "eye", Art::Eye, Transition::Authored, 17.88f, 0, 0.72f, true),
    make_edit(20.28f, "mask", Art::Mask, Transition::ZoomThrough, 24.33f, 0, 0.88f, true),
    make_edit(26.50f, "serpent", Art::Snake, Transition::Authored, -1.00f, 0, 0.72f, true),
    make_edit(29.23f, "exposure", Art::Exposure, Transition::Authored, -1.00f, 0, 0.72f, true),
    make_edit(33.80f, "hothouse", Art::Heat, Transition::Morph, 36.02f, 0, 0.72f, true),
    make_edit(38.54f, "power_lines", Art::Sky, Transition::WipeDown, -1.00f, 0, 0.72f, true),
    make_edit(42.54f, "signal", Art::Signal, Transition::Authored, 44.74f, 0, 0.72f, true),
    make_edit(47.21f, "scream", Art::Scream, Transition::Morph, -1.00f, 0, 0.72f, true),
    make_edit(52.95f, "first_rim", Art::Chorus, Transition::Authored, 54.16f, 0, 0.72f, false),
    make_edit(59.36f, "first_runoff", Art::Runoff, Transition::Cut, -1.00f, 0, 0.64f, true),
    make_edit(63.19f, "open_door", Art::Door, Transition::Authored, 65.47f, 0, 0.64f, true),
    make_edit(67.75f, "knock", Art::Neighbor, Transition::Authored, 70.39f, 0, 0.64f, true),
    make_edit(74.84f, "frozen_glass", Art::Frost, Transition::Glitch, 77.02f, 0, 0.72f, true),
    make_edit(79.52f, "lantern", Art::Lantern, Transition::Authored, -1.00f, 0, 0.72f, true),
    make_edit(83.58f, "watch", Art::Watch, Transition::Authored, -1.00f, 0, 0.72f, true),
    make_edit(85.67f, "mirror", Art::Mirror, Transition::Authored, 88.24f, 0, 0.72f, true),
    make_edit(93.06f, "shoes", Art::Shoes, Transition::WipeDown, 95.35f, 0, 0.72f, true),
    make_edit(97.84f, "child", Art::Child, Transition::Authored, -1.00f, 0, 0.72f, true),
    make_edit(101.90f, "gates", Art::Gates, Transition::Authored, 104.16f, 0, 0.72f, true),
    make_edit(106.31f, "microphone", Art::Mic, Transition::LumaKey, -1.00f, 0, 0.72f, true),
    make_edit(112.47f, "flood_reveal", Art::Chorus, Transition::Authored, 113.27f, 1, 0.72f, false),
    make_edit(118.78f, "sunken_room", Art::SunkenRoom, Transition::Authored, -1.00f, 0, 0.64f, true),
    make_edit(122.41f, "roof_gap", Art::Roof, Transition::Authored, 124.74f, 0, 0.64f, true),
    make_edit(127.02f, "loose_shutter", Art::Raft, Transition::Cut, -1.00f, 0, 0.64f, true),
    make_edit(131.71f, "flooded_avenue", Art::Chorus, Transition::Authored, -1.00f, 2, 0.64f, true),
    make_edit(133.56f, "stuck_shutter", Art::Shutter, Transition::Authored, -1.00f, 0, 0.64f, true),
    make_edit(136.86f, "breaking_wave", Art::Wave, Transition::Authored, -1.00f, 0, 0.64f, true),
    make_edit(140.55f, "bell", Art::Bell, Transition::Authored, 142.81f, 0, 0.64f, true),
    make_edit(145.07f, "tower_stairs", Art::Stairs, Transition::Authored, -1.00f, 0, 0.64f, true),
    make_edit(151.72f, "window_reach", Art::Reach, Transition::Authored, -1.00f, 0, 0.64f, true),
    make_edit(158.50f, "sluice_gate", Art::Sluice, Transition::Authored, -1.00f, 0, 0.64f, true),
    make_edit(161.10f, "overflow_channel", Art::Sluice, Transition::Authored, -1.00f, 1, 0.70f, false),
    make_edit(165.23f, "choose_to_dive", Art::Dive, Transition::Authored, -1.00f, 0, 0.64f, true),
    make_edit(172.07f, "solo_funnel", Art::Solo, Transition::Authored, -1.00f, 0, 1.05f, false),
    make_edit(177.07f, "solo_crust", Art::Solo, Transition::Morph, -1.00f, 1, 0.72f, false),
    make_edit(182.07f, "solo_arcs", Art::Solo, Transition::Authored, -1.00f, 2, 0.72f, false),
    make_edit(187.07f, "solo_fragments", Art::Solo, Transition::Authored, -1.00f, 3, 0.72f, false),
    make_edit(192.07f, "solo_fault", Art::Solo, Transition::Morph, -1.00f, 4, 0.72f, false),
    make_edit(197.07f, "solo_fall", Art::Solo, Transition::Authored, -1.00f, 5, 0.72f, false),
    make_edit(202.07f, "water_break", Art::Solo, Transition::Morph, -1.00f, 6, 0.72f, false),
    make_edit(206.32f, "underwater_bow", Art::Underwater, Transition::Authored, -1.00f, 0, 0.64f, true),
    make_edit(208.87f, "release_mask", Art::Underwater, Transition::Authored, -1.00f, 1, 0.64f, true),
    make_edit(211.29f, "look_up", Art::Underwater, Transition::Authored, -1.00f, 2, 0.64f, true),
    make_edit(216.81f, "surface_reveal", Art::Chorus, Transition::Authored, 217.40f, 3, 0.70f, false),
    make_edit(219.71f, "swim_to_child", Art::Rescue, Transition::Authored, 222.92f, 0, 0.64f, true),
    make_edit(226.42f, "pier_ladder", Art::Pier, Transition::Authored, 228.80f, 0, 0.64f, true),
    make_edit(230.99f, "pull_onto_pier", Art::Pier, Transition::Authored, -1.00f, 1, 0.64f, true),
    make_edit(235.46f, "sea_reveal", Art::Chorus, Transition::Authored, -1.00f, 4, 0.64f, true),
    make_edit(237.86f, "ebb", Art::Ebb, Transition::Authored, 240.84f, 0, 0.64f, true),
    make_edit(244.51f, "home_door", Art::Door, Transition::Authored, 246.87f, 1, 0.64f, true),
    make_edit(248.91f, "home_table", Art::Home, Transition::Authored, -1.00f, 0, 0.64f, true),
    make_edit(255.62f, "light_wick", Art::Wick, Transition::Authored, -1.00f, 0, 0.64f, true),
    make_edit(262.34f, "repair_shutter", Art::Repair, Transition::Authored, -1.00f, 0, 0.64f, true),
    make_edit(268.94f, "street_relight", Art::Relight, Transition::Authored, -1.00f, 0, 0.64f, true),
    make_edit(275.61f, "last_fragment", Art::Runoff, Transition::Authored, -1.00f, 1, 0.64f, true),
    make_edit(282.15f, "rest", Art::Rest, Transition::Authored, -1.00f, 0, 0.64f, true),
    make_edit(288.88f, "unmasked_eye", Art::CalmEye, Transition::Authored, -1.00f, 0, 0.64f, true),
    make_edit(295.43f, "shared_window", Art::SharedWindow, Transition::Authored, -1.00f, 0, 0.64f, true),
    make_edit(300.98f, "porch_reflection", Art::Relight, Transition::Authored, -1.00f, 1, 0.90f, false),
    make_edit(306.23f, "coda_street", Art::Street, Transition::Authored, -1.00f, 1, 1.25f, false),
    make_edit(312.40f, "coda_window", Art::Street, Transition::Crossfade, -1.00f, 2, 1.20f, false),
};

ShotList make_shots()
{
    std::vector<Shot> shots;
    shots.reserve(std::size(edit));
    for (const auto& entry : edit) shots.push_back(entry.shot);
    return ShotList(song_seconds, std::move(shots));
}

Storyboard make_storyboard()
{
    std::vector<Cue> cues;
    for (const auto& entry : edit) {
        if (entry.vocal)
            cues.push_back({entry.cue, 0.75f, entry.shot.id});
        if (entry.variation == 0 && entry.art == Art::Chorus)
            cues.push_back({56.38f, 0.75f, entry.shot.id});
        if (entry.variation == 1 && entry.art == Art::Chorus)
            cues.push_back({115.63f, 0.75f, entry.shot.id});
        if (entry.second >= 0.0f)
            cues.push_back({entry.second, 0.75f, entry.shot.id});
    }
    return Storyboard(song_seconds,
                      {{0.0f, "intro", 0.30f},
                       {15.30f, "verse", 0.43f},
                       {52.95f, "chorus", 0.77f},
                       {72.36f, "cold_verse", 0.49f},
                       {112.47f, "chorus", 0.81f},
                       {130.56f, "chorus", 0.87f},
                       {145.50f, "chant", 0.87f},
                       {172.07f, "solo", 0.95f},
                       {205.50f, "last_verse", 0.42f},
                       {216.81f, "chorus", 0.88f},
                       {234.85f, "chorus", 0.92f},
                       {249.25f, "chant", 0.92f},
                       {301.23f, "coda", 0.72f}},
                      std::move(cues),
                      {{0.0f, 105.3f, 4},
                       {15.30f, 106.3f, 4},
                       {33.06f, 105.2f, 4},
                       {52.95f, 105.8f, 4},
                       {72.36f, 105.6f, 4},
                       {92.46f, 105.5f, 4},
                       {112.47f, 106.1f, 4},
                       {130.56f, 106.8f, 4},
                       {145.18f, 107.1f, 12},
                       {172.07f, 108.0f, 9},
                       {202.07f, 105.0f, 4},
                       {205.50f, 107.3f, 4},
                       {216.81f, 106.4f, 4},
                       {234.85f, 107.5f, 4},
                       {248.76f, 108.0f, 12},
                       {275.25f, 108.9f, 12},
                       {301.23f, 108.0f, 9},
                       {306.23f, 106.0f, 4}});
}

struct Point {
    float x, y;
};

constexpr RGB ink{10, 11, 24};
constexpr RGB soot{28, 24, 42};
constexpr RGB cream{255, 227, 177};
constexpr RGB copper{242, 109, 67};
constexpr RGB rust{130, 53, 59};
constexpr RGB rose{207, 135, 120};
constexpr RGB plum{81, 46, 77};
constexpr RGB violet{152, 108, 187};
constexpr RGB navy{23, 41, 69};
constexpr RGB blue{67, 117, 153};
constexpr RGB ice{153, 216, 218};
constexpr RGB olive{82, 122, 91};
constexpr RGB lime{185, 215, 132};
constexpr RGB coat{181, 56, 49};
constexpr RGB coat_light{245, 131, 77};
constexpr RGB scarf{103, 210, 224};

float fract(float x)
{
    return x - std::floor(x);
}

float progress(float t, float duration)
{
    return window(t, 0.0f, duration, Ease::smooth);
}

float accent(float t, float attack = 0.18f, float decay = 0.9f)
{
    return progress(t, attack) * (1.0f - progress(t - attack, decay));
}

float grit(int x, int y)
{
    return hash(static_cast<uint32_t>(x) * 15731u + static_cast<uint32_t>(y) * 789221u);
}

Camera camera(float x, float y, float zoom, float angle = 0.0f)
{
    return Camera{x, y, zoom, angle};
}

template <typename Paint>
void field(Buffer& b, const Camera& cam, Paint paint)
{
    for (int y = 0; y < stage_size; ++y)
        for (int x = 0; x < stage_size; ++x) {
            const auto [wx, wy] = cam.to_world(x + 0.5f, y + 0.5f);
            b.at(x, y) = paint(wx, wy, grit(x, y));
        }
}

void poly(Buffer& b, std::initializer_list<Point> points, RGB color)
{
    const auto* vertices = points.begin();
    for (int y = 0; y < stage_size; ++y) {
        const float row = y + 0.5f;
        std::array<float, 32> hits;
        size_t count = 0;
        for (size_t j = 0, i = points.size() - 1; j < points.size(); i = j++) {
            const auto a = vertices[i], c = vertices[j];
            if ((a.y > row) != (c.y > row))
                hits[count++] = std::lerp(a.x, c.x, (row - a.y) / (c.y - a.y));
        }
        // Few intersections per row; insertion sort keeps the scratch on the stack.
        for (size_t i = 1; i < count; ++i) {
            const float edge = hits[i];
            size_t j = i;
            while (j > 0 && hits[j - 1] > edge) {
                hits[j] = hits[j - 1];
                --j;
            }
            hits[j] = edge;
        }
        for (size_t i = 0; i + 1 < count; i += 2) {
            const int left = std::max(0, static_cast<int>(std::ceil(hits[i] - 0.5f)));
            const int right = std::min(stage_size, static_cast<int>(std::ceil(hits[i + 1] - 0.5f)));
            for (int x = left; x < right; ++x) b.at(x, y) = color;
        }
    }
}

void oval(Buffer& b, float cx, float cy, float rx, float ry, RGB color, float alpha = 1.0f)
{
    const int top = std::max(0, static_cast<int>(std::floor(cy - ry)));
    const int bottom = std::min(stage_size, static_cast<int>(std::ceil(cy + ry)));
    for (int y = top; y < bottom; ++y) {
        const float depth = (y + 0.5f - cy) / std::max(ry, 0.5f);
        const float half = rx * std::sqrt(std::max(0.0f, 1.0f - depth * depth));
        const int left = std::max(0, static_cast<int>(std::ceil(cx - half - 0.5f)));
        const int right = std::min(stage_size, static_cast<int>(std::ceil(cx + half - 0.5f)));
        for (int x = left; x < right; ++x) b.mix(x, y, color, alpha);
    }
}

void arc(Buffer& b, Point c, float rx, float ry, float begin, float end, RGB color, float width = 1.0f, float tilt = 0.0f)
{
    const float cs = std::cos(tilt), sn = std::sin(tilt);
    Point last{};
    constexpr int steps = 42;
    for (int i = 0; i <= steps; ++i) {
        const float t = std::lerp(begin, end, i / static_cast<float>(steps));
        const float x = rx * std::cos(t), y = ry * std::sin(t);
        const Point current{c.x + x * cs - y * sn, c.y + x * sn + y * cs};
        if (i > 0)
            line(b, last.x, last.y, current.x, current.y, color, width);
        last = current;
    }
}

void paper(Buffer& b, RGB top, RGB bottom, float t, float slant = 0.2f)
{
    field(b, camera(64, 64, 1), [&](float x, float y, float grain) {
        const float bands = std::sin((y + slant * x) * 0.29f + 0.58f * std::sin(x * 0.085f + t * 0.72f));
        const float tone = std::floor((y / 128.0f + bands * 0.048f) * 18.0f) / 18.0f;
        return lerp(top, bottom, tone) * (0.91f + 0.14f * grain);
    });
}

void dust(Buffer& b, float t, RGB color, int count, float speed, bool rising = false)
{
    for (int i = 0; i < count; ++i) {
        const auto seed = static_cast<uint32_t>(i) * 29u;
        const float z = 0.3f + hash(seed + 3u);
        const float x = 128.0f * fract(hash(seed + 9u) + t * speed * 0.004f * z);
        const float h = fract(hash(seed) + t * speed * 0.008f * z);
        const float y = 128.0f * (rising ? 1.0f - h : h);
        b.splat(x, y, color * (z * 0.52f));
    }
}

void wake(Buffer& b, Point center, float t, RGB color, float aspect = 0.54f)
{
    if (t <= 0.0f)
        return;
    for (int i = 0; i < 4; ++i) {
        const float age = t - i * 0.17f;
        if (age <= 0.0f || age >= 1.95f)
            continue;
        const float r = 9.0f + age * 57.0f;
        const RGB tint = color * (1.0f - age / 2.0f);
        arc(b, center, r, r * aspect, 0.0f, Tau, tint, 1.9f - age * 0.55f);
    }
}

float lane_center(float y)
{
    const float depth = std::max(0.0f, (y - 87.0f) / 41.0f);
    return 66.0f + 12.0f * depth - 22.0f * depth * depth;
}

float lane_width(float y)
{
    const float depth = std::max(0.0f, (y - 87.0f) / 41.0f);
    return 0.5f + 25.0f * depth * depth;
}

struct House {
    float x, roof, width, eave, base;
    bool right_lit;
    int window;
};

constexpr House houses[] = {{82, 77, 16, 85, 94, false, 2}, {20, 70, 30, 84, 102, true, 0}, {110, 65, 35, 81, 103, false, 1}};

void eclipse(Buffer& b, Point c, float radius, float t, RGB rim, float flare, float cover = 1.0f)
{
    struct Ray {
        float length, light, knot;
    };
    std::array<Ray, 256> rays;
    for (size_t i = 0; i < rays.size(); ++i) {
        const float a = Tau * i / rays.size();
        const float flame = 0.5f + 0.5f * std::sin(a * 13.0f + t * 1.6f + 0.9f * std::sin(a * 7 - t * 0.65f));
        const float streak = 0.5f + 0.5f * std::sin(a * 53.0f - t * 1.7f + std::sin(a * 31));
        const float knot = std::pow(std::max(0.0f, std::cos(a - 2.37f)), 12.0f);
        rays[i] = {5.0f + 12.0f * flame * flame + 11.0f * knot, 0.46f + 0.22f * flame + 0.25f * streak, knot};
    }

    const float falloff = radius + 33.0f;
    const int top = std::max(0, static_cast<int>(c.y - falloff));
    const int bottom = std::min(stage_size, static_cast<int>(std::ceil(c.y + falloff)));
    const int left = std::max(0, static_cast<int>(c.x - falloff));
    const int right = std::min(stage_size, static_cast<int>(std::ceil(c.x + falloff)));
    for (int y = top; y < bottom; ++y)
        for (int x = left; x < right; ++x) {
            const float dx = x + 0.5f - c.x, dy = y + 0.5f - c.y;
            const float edge = len(dx, dy) - radius;
            if (edge > 33.0f)
                continue;
            const auto& ray = rays[static_cast<size_t>(fract(std::atan2(dy, dx) / Tau + 1.0f) * rays.size())];
            if (edge < 0.6f) {
                const float uncovered =
                    Ease::clamp01(len(dx - (1.0f - cover) * radius * 2.3f, dy + (1.0f - cover) * radius * 0.46f) - radius + 0.35f);
                const RGB surface = cream * (0.63f + 0.16f * grit(x, y));
                b.mix(x, y, lerp(RGB{5, 6, 14}, surface, uncovered), Ease::clamp01(0.6f - edge));
            }
            if (edge < -2.0f)
                continue;
            const float ray_edge = std::max(0.0f, edge);
            const float haze = 1.0f - ray_edge / 33.0f;
            const float fire = Ease::clamp01(1.0f - ray_edge / ray.length);
            const float wick = Ease::clamp01(1.0f - std::abs(edge - 0.55f) / (1.45f + ray.knot * (1.0f + flare)));
            b.add(x, y, rim * (haze * haze * 0.14f + fire * fire * ray.light * (0.32f + flare * 0.26f)));
            b.add(x, y, lerp(cream, ice, rim.b / 400.0f) * (wick * ray.light * (0.64f + ray.knot + flare * 0.47f)));
        }
}

void rain(Buffer& b, Point target, float t, float amount, float pull, RGB color, float angle = 0.0f, float curl = 1.36f)
{
    const int drops = static_cast<int>(amount * 176.0f);
    for (int i = 0; i < drops; ++i) {
        const uint32_t seed = i * 31u;
        const float depth = 0.31f + hash(seed + 11u);
        const float age = fract(hash(seed + 7u) + t * depth * 0.54f);
        const float x = 156.0f * fract(hash(seed) + t * 0.016f * depth) - 13.0f;
        const float y = age * 160.0f - 18.0f;
        const float dx = target.x - x, dy = target.y - y;
        const float sweep = pull * (0.15f + 0.60f * age);
        const float rot = sweep * curl;
        const float curl_x = dx * std::cos(rot) - dy * std::sin(rot);
        const float curl_y = dx * std::sin(rot) + dy * std::cos(rot);
        const float rx = x + curl_x * sweep, ry = y + curl_y * sweep;
        const float fall_x = std::lerp(2.2f + angle * 9.0f, curl_x * 0.23f, pull) * depth;
        const float fall_y = std::lerp(-8.0f, curl_y * 0.23f, pull) * depth;
        line(b, rx, ry, rx + fall_x, ry + fall_y, color * (0.23f + 0.60f * depth), 0.6f + depth * 0.7f, true);
    }
}

void window_shot(Buffer& b, float t)
{
    const float approach = Ease::out_cubic(t / 7.7f);
    paper(b, soot, rust, t);
    const int side = static_cast<int>(16.0f - 16.0f * approach);
    const int top = static_cast<int>(17.0f - 17.0f * approach);
    fill_rect(b, side, top, 128 - side * 2, 128 - top * 2, ink);
    const int inside = side + 5;
    for (int y = top + 5; y < 123 - top; ++y)
        for (int x = inside; x < 128 - inside; ++x) {
            const float bands = std::sin((x + 2.0f * y + t * 8.0f) * 0.052f);
            b.at(x, y) = lerp(rust, cream, 0.32f + 0.32f * bands + y * 0.0015f) * (0.91f + grit(x, y) * 0.15f);
        }
    const float x = 38.0f + approach * 25.0f;
    const float y = 86.0f - approach * 27.0f;
    oval(b, x, y, 13 + approach * 10, 17 + approach * 12, soot);
    oval(b, x + 2, y + 43, 26 + approach * 13, 31 + approach * 15, coat * 0.61f);
    arc(b, {x, y}, 13 + approach * 10, 17 + approach * 12, 3.4f, 5.6f, coat_light * 0.73f, 2.3f);
    fill_rect(b, 61, top, 5, 128 - top * 2, ink);
    fill_rect(b, side, 77 - static_cast<int>(approach * 18), 128 - side * 2, 5, ink);
    line(b, static_cast<float>(inside), top + 5.0f, 124.0f - inside, top + 5.0f, copper, 1.2f);
    rain(b, {64, 59}, t, 0.38f, 0, RGB{56, 83, 91});
}

void eye_shot(Buffer& b, float t, float second, bool calm = false)
{
    const float open = calm ? 0.88f - 0.69f * accent(t - 0.10f, 0.15f, 0.40f) : progress(t, 0.29f);
    const float tired = progress(second, 0.50f);
    const float blink = accent(second, 0.18f, 0.24f);
    const float lid = 1.4f + open * (23.0f - tired * 6.0f - blink * 13.0f);
    const float scanning = calm ? 10.0f * progress(t, 0.8f) - 5.0f * progress(t - 1.8f, 1.35f)
                                : 11.0f * std::sin(t * 2.4f) * progress(t, 0.25f) * (1.0f - progress(second, 0.81f));
    const float recoil = accent(second, 0.13f, 0.54f);
    const float px = 64.0f + scanning + recoil * 8.0f;
    const float py = 60.0f + 3.0f * std::sin(t * 1.6f) * (1.0f - tired) + recoil * 3.0f;
    const auto cam = camera(64, 60 + 4.0f / (1 + open * 0.14f), 1.0f + open * 0.14f);
    field(b, cam, [&](float x, float y, float grain) {
        const float u = (x - 64.0f) / 55.0f;
        const float shape = std::max(0.0f, 1.0f - u * u);
        const float v = y - 60.0f + 3.8f * u;
        const float abyss = len(x - px, y - py);
        const float creases = std::sin((y + std::abs(u) * 14.0f) * 0.43f + 0.6f * std::sin(x * 0.10f));
        const float skin = 0.19f + 0.48f * (1.0f - std::min(1.0f, len(u * 0.67f, (y - 53.0f) / 76.0f)));
        RGB color = lerp(soot, rose, skin + 0.08f * creases + 0.06f * grain);
        if (std::abs(v - 17.0f) < 1.8f && std::abs(u) < 0.94f)
            color = color + rose * 0.17f;
        if (v < -34.0f * shape - 2.0f && v > -40.0f * shape - 4.5f && std::abs(u) < 0.8f)
            color = ink;
        if (std::abs(u) >= 1.0f || v > lid * 0.61f * shape + 1.7f || v < -lid * shape - 2.9f)
            return color;
        if (v < -lid * shape + 0.6f || v > lid * 0.61f * shape)
            return ink;
        if (abyss < 7.7f)
            return RGB{6, 12, 19};
        if (abyss < 15.8f) {
            const float a = std::atan2(y - py, x - px);
            const float threads = 0.5f + 0.5f * std::sin(a * 29.0f + std::sin(a * 13.0f));
            if (len(x - px + 5.5f, y - py + 6.0f) < 2.8f)
                return cream;
            return lerp(ink, calm ? copper : ice, threads * 0.72f + 0.1f) * (1.0f - 0.43f * smoothstep(13.0f, 16.0f, abyss));
        }
        return lerp(rose, cream, 0.86f - 0.42f * std::abs(u) - 0.26f * std::abs(v) / lid + 0.06f * grain);
    });
    for (int i = 0; i < 10; ++i) {
        const float u = (i - 4.5f) * 0.19f;
        const float x = 64.0f + 55.0f * u;
        const float y = 60.0f - 3.8f * u - lid * (1.0f - u * u);
        const auto [sx, sy] = cam.to_screen(x, y);
        line(b, sx, sy, sx + 10.0f * u, sy - 2.0f - 4.0f * open * std::abs(u), ink, 1.3f);
    }
    if (tired > 0) {
        const float tear = progress(second - 0.22f, 1.32f);
        const auto [x, y] = cam.to_screen(104.0f + tear * 5, 65.0f + tear * tear * 31);
        line(b, x - 2, y - 3 - 13 * tear, x, y, blue * (0.65f + 0.24f * tired), 2.2f);
        oval(b, x, y, 1.7f + 0.85f * tear, 2.5f + 1.4f * tear, ice, 0.88f * tired);
    }
}

void portrait(Buffer& b, float x, float y, float scale, RGB skin, float jaw, float collar, float tilt = 0.0f, float gaze = 0.0f)
{
    const Camera pose{0, 0, scale, tilt, x, y, 0, 0};
    const auto p = [&](float px, float py) {
        const auto [sx, sy] = pose.to_screen(px, py);
        return Point{sx, sy};
    };
    poly(b, {p(-59, 57), p(-52, 33), p(-26, 19), p(-14, 14), p(-17, -19), p(12, -24), p(21, 19), p(45, 28), p(57, 57)}, ink);
    poly(b, {p(-34, -28), p(-23, -48), p(12, -53), p(33, -38), p(36, -4), p(25, 16), p(11, 28), p(-14, 31), p(-33, 6)}, soot);
    poly(b, {p(-24, -23), p(-10, -37), p(11, -39), p(26, -27), p(28, -3), p(23, 12), p(9, 23), p(-7, 23), p(-22, 7)}, skin);
    poly(b, {p(7, -39), p(26, -27), p(28, -3), p(23, 12), p(9, 23), p(1, 21), p(13, 3), p(9, -5)}, skin * 0.64f);
    poly(b, {p(-20, -14), p(-8, -16), p(-3, -13), p(-10, -10), p(-20, -10)}, ink);
    poly(b, {p(12, -14), p(24, -17), p(24, -12), p(15, -10)}, ink);
    if (gaze > 0) {
        const Point left = p(-11 + gaze * 4, -12.8f - gaze * 0.6f);
        const Point right = p(17 + gaze * 4, -13.2f - gaze * 0.8f);
        oval(b, left.x, left.y, 1.65f * scale, 1.25f * scale, ice, gaze);
        oval(b, right.x, right.y, 1.65f * scale, 1.25f * scale, ice, gaze);
    }
    poly(b, {p(3, -14), p(-2, 1), p(7, 3), p(10, -1), p(5, -2)}, skin * 0.49f);
    const Point mouth = p(5, 9.5f + jaw * 4.0f);
    oval(b, mouth.x, mouth.y, (5.0f + 8.0f * jaw) * scale, (1.4f + 13.0f * jaw) * scale, ink);
    if (jaw > 0.37f) {
        const Point tongue = p(5, 8.5f + jaw * 10.0f);
        oval(b, tongue.x, tongue.y, jaw * 8.3f * scale, jaw * 4.0f * scale, rust);
    }
    poly(b,
         {p(-51, 42), p(-36, 16 - collar * 24), p(-15, 23 - collar * 24), p(20, 25 - collar * 26), p(34, 17 - collar * 24), p(51, 39),
          p(55, 59), p(-54, 59)},
         coat * 0.75f);
    poly(b, {p(-51, 42), p(-36, 16 - collar * 24), p(-33, 18 - collar * 24), p(-40, 42), p(-23, 59), p(-54, 59)}, coat_light * 0.66f);
}

void stroke(Buffer& b, Point a, Point c, RGB color, float width)
{
    line(b, a.x, a.y, c.x, c.y, color, width);
}

void porcelain(Buffer& b, Point c, float z, float tilt, float intact)
{
    const Camera pose{0, 0, z, tilt, c.x, c.y, 0, 0};
    const auto p = [&](float x, float y) {
        const auto [sx, sy] = pose.to_screen(x, y);
        return Point{sx, sy};
    };
    poly(b, {p(-29, -17), p(-18, -27), p(15, -29), p(27, -16), p(27, 4), p(14, 16), p(-5, 21), p(-20, 10)}, ink);
    poly(b, {p(-27, -17), p(-17, -25), p(15, -27), p(25, -16), p(25, 4), p(13, 14), p(-5, 19), p(-19, 9)}, cream);
    poly(b, {p(9, -26), p(25, -16), p(25, 4), p(13, 14), p(-5, 19), p(10, 10), p(15, -4)}, rose);
    poly(b, {p(-24, -12), p(-10, -9), p(-5, -3), p(-18, -4)}, soot);
    poly(b, {p(8, -5), p(20, -12), p(21, -6), p(13, -2)}, soot);
    stroke(b, p(-10, 13), p(7, 11), rust, 1.6f * z);
    stroke(b, p(-18, -22), p(12, -26), cream + RGB{4, 17, 26}, 1.4f * z);
    if (intact < 0.99f) {
        stroke(b, p(12, -27), p(5, -18), rust, (2.0f - intact) * z);
        stroke(b, p(5, -18), p(9, -12), rust, 1.6f * z);
        stroke(b, p(9, -12), p(1, 0), rust, 1.4f * z);
    }
}

void mask_shot(Buffer& b, float t, float second)
{
    paper(b, navy, plum, t, -0.46f);
    const float lift = progress(second, 0.38f);
    const float arrive = progress(t + 0.17f, 0.48f);
    const float zoom = 0.93f + 0.18f * progress(t, 4.0f);
    oval(b, 64, 55, 50, 49, rust, 0.67f);
    portrait(b, 64, 67, zoom, rose, 0, lift);
    const float x = 64.0f + (1.0f - arrive) * 26.0f - lift * 4.0f;
    const float y = 55.0f + (1.0f - arrive) * 34.0f - lift * 7.0f;
    porcelain(b, {x, y}, 1.03f, 0.13f * (1 - arrive), 1.0f);
    if (arrive < 0.99f) {
        line(b, x + 17, y + 9, x + 33, y + 37, coat, 9.0f);
        oval(b, x + 16, y + 10, 4.7f, 5.2f, rose);
    }
    const float hand = 120.0f - 39.0f * lift;
    poly(b,
         {{103, hand + 41},
          {90, hand + 11},
          {77, hand + 6},
          {78, hand - 1},
          {89, hand - 1},
          {87, hand - 12},
          {93, hand - 12},
          {106, hand - 1},
          {114, hand + 27},
          {125, hand + 41}},
         soot);
    line(b, 90, hand + 1, 102, hand + 6, rose, 2.1f);
    dust(b, t, rose, 30, 0.8f);
}

void snake_shot(Buffer& b, float t)
{
    paper(b, soot, olive * 0.78f, t, -0.24f);
    const float advance = Ease::out_cubic((t + 0.2f) / 1.5f);
    const Point head{74.0f - (1.0f - advance) * 93.0f, 52.0f + 4.0f * std::sin(t * 2.5f)};
    const auto spine = [&](float u) {
        return Point{head.x - u * 91.0f + 29.0f * std::sin(u * 10.5f + t * 2.6f) * std::sin(Pi * u),
                     head.y + u * 67.0f + 17.0f * std::sin(u * 11.4f - t * 2.3f) * std::sin(Pi * u)};
    };
    for (int i = 85; i >= 0; --i) {
        const float u = i / 85.0f;
        const auto p = spine(u);
        const float w = 3.0f + (1 - u) * 13.0f;
        oval(b, p.x + 3, p.y + 10, w + 3, w * 0.7f, soot);
    }
    for (int i = 85; i >= 0; --i) {
        const float u = i / 85.0f;
        const auto p = spine(u);
        const float w = 3.0f + (1 - u) * 13.0f;
        oval(b, p.x, p.y, w, w * 0.82f, ink);
        oval(b, p.x, p.y - 2, w - 1.5f, w * 0.62f, lerp(olive, lime, 0.27f + 0.26f * std::sin(u * 93.0f)));
        if (i % 5 == 0)
            line(b, p.x - w * 0.44f, p.y - w * 0.45f, p.x + w * 0.12f, p.y - w * 0.52f, lime, 1.1f);
    }
    const float x = head.x, y = head.y;
    poly(b, {{x - 14, y - 13}, {x + 5, y - 17}, {x + 24, y - 5}, {x + 21, y + 6}, {x + 6, y + 12}, {x - 12, y + 7}}, olive);
    poly(b, {{x - 14, y - 13}, {x + 5, y - 17}, {x + 24, y - 5}, {x + 10, y - 4}, {x + 2, y - 9}, {x - 14, y - 3}}, lime);
    line(b, x + 7, y + 6, x + 22, y + 1, ink, 1.5f);
    const float flick = accent(t - 0.51f, 0.10f, 0.20f) + accent(t - 1.76f, 0.1f, 0.23f);
    if (flick > 0) {
        line(b, x + 20, y + 2, x + 24 + flick * 12, y + 4, copper, 1.3f);
        line(b, x + 24 + flick * 12, y + 4, x + 24 + flick * 17, y + 2, copper);
        line(b, x + 24 + flick * 12, y + 4, x + 24 + flick * 17, y + 7, copper);
    }
    oval(b, x + 8, y - 6, 6.2f, 5.1f, ink);
    oval(b, x + 8, y - 6, 4.8f, 4.3f, cream);
    oval(b, x + 9, y - 6, 1.4f, 3.6f, rust);
    b.set(static_cast<int>(x + 6), static_cast<int>(y - 8), {255, 249, 221});
}

void exposure_shot(Buffer& b, float t)
{
    const float burn = progress(t, 0.38f);
    paper(b, lerp(plum, copper, burn * 0.66f), cream, t, 0.04f);
    const float x = 82.0f - 11.0f * progress(t, 3.4f), y = 45.0f;
    eclipse(b, {x, y}, 10.0f + 17.0f * burn, t, copper, 0.52f + 0.42f * accent(t), 0.12f + 0.10f * progress(t, 3.5f));
    const float horizon = 83.0f - 7.0f * progress(t, 3.4f);
    poly(b, {{0, horizon + 7}, {25, horizon - 2}, {53, horizon + 2}, {79, horizon - 3}, {128, horizon + 3}, {128, 128}, {0, 128}}, rust);
    poly(b, {{0, horizon + 16}, {52, horizon + 6}, {128, horizon + 12}, {128, 128}, {0, 128}}, rose * 0.83f);
    const float person = 60.0f - 4.0f * progress(t, 3.2f);
    poly(b, {{person - 6, 103}, {person + 5, 103}, {person + 11 + 42 * burn, 128}, {person - 10 + 30 * burn, 128}}, soot);
    oval(b, person, 86, 4.2f, 5.0f, ink);
    poly(b, {{person - 4, 90}, {person + 4, 90}, {person + 6, 101}, {person + 4, 105}, {person - 4, 105}, {person - 6, 101}}, ink);
    line(b, person - 1, 103, person - 4, 109, ink, 2.4f);
    line(b, person + 1, 103, person + 4, 109, ink, 2.4f);
    dust(b, t, cream, 35, 1.6f, true);
}

void heat_shot(Buffer& b, float t, float second)
{
    const float wilt = progress(t, 1.1f);
    const float stink = progress(second, 0.68f);
    field(b, camera(64, 64, 1 + 0.09f * progress(t, 3.8f)), [&](float x, float y, float grain) {
        const float mirage = std::sin(y * 0.54f - t * 7.0f) * std::sin(x * 0.055f + t * 2.1f);
        const float yy = y + mirage * (1.0f + wilt * 5.0f);
        RGB tint = lerp(copper, cream, std::floor(yy * 0.19f) / 24.0f);
        if (yy > 79 + 4.0f * std::sin(x * 0.092f))
            tint = lerp(rust, soot, (yy - 79) * 0.019f + grain * 0.13f);
        return tint * (0.91f + grain * 0.13f);
    });
    const float x = 66 + wilt * 23.0f, y = 37 + wilt * 33.0f + std::sin(t * 4.0f) * 1.5f;
    line(b, 61, 119, 63, 92, ink, 5.5f);
    line(b, 63, 93, x, y + 2, olive * 0.75f, 5.0f);
    poly(b, {{63, 95}, {48, 82}, {32, 79}, {40, 92}, {53, 98}}, olive);
    poly(b, {{65, 98}, {82, 87}, {92, 86}, {87, 96}, {76, 101}}, olive * 0.75f);
    for (int i = 0; i < 10; ++i) {
        const float a = i * Tau / 10 + wilt * 0.23f;
        const float droop = wilt * (6.0f + 4.0f * hash(i * 29u));
        const float fall = progress(second - i * 0.14f, 1.1f) * (i % 3 == 0 ? 37.0f : 0.0f);
        const float px = x + std::cos(a) * (15.0f - wilt * 1.9f) + fall * 0.24f;
        const float py = y + std::sin(a) * (14.0f - wilt * 4.0f) + droop + fall;
        if (fall < 1.0f)
            line(b, x, y, px, py, lerp(rust, soot, wilt * 0.7f), 3.4f);
        oval(b, px, py, 6.4f, 4.6f + wilt * 2.1f, rust);
        oval(b, px - 0.6f, py - 1.2f, 5.2f, 3.2f + wilt * 1.9f, lerp(cream, copper, wilt));
    }
    oval(b, x, y, 9.0f, 8.0f, soot);
    oval(b, x - 1, y - 2, 6.8f, 5.0f, rust);
    for (int i = 0; i < 8; ++i) {
        const float seed = i * 0.77f;
        const float age = fract(seed + second * 0.47f);
        const float px = x + 14.0f * std::sin(t * 2.7f + seed * 3.0f) * (0.4f + age);
        const float py = y - age * 60.0f;
        oval(b, px, py, 3.5f + 10.0f * age, 2.2f + 6.0f * age, soot, stink * (1 - age) * 0.43f);
        if (stink > 0.12f) {
            const float fx = x + std::cos(t * 6.8f + seed) * (18.0f + 5.0f * i);
            const float fy = y + std::sin(t * 9.3f + seed * 3.1f) * (10.0f + i * 2.2f) - 9.0f;
            oval(b, fx, fy, 1.6f, 1.0f, ink, stink);
        }
    }
}

void dead_sky(Buffer& b, float t)
{
    const RGB leaden{117, 132, 142};
    const float cover = progress(t, 0.72f);
    field(b, camera(64, 64, 1), [&](float x, float y, float grain) {
        const float cloud = y + 9.0f * std::sin(x * 0.055f + t * 0.61f) + 4.0f * std::sin(x * 0.14f - t * 0.9f);
        const float lower = 18.0f + 66.0f * cover;
        RGB color = lerp(RGB{46, 50, 62}, leaden, std::floor(cloud * 0.18f) / 22.0f);
        return lerp(color, rose * 0.76f, smoothstep(lower - 1, lower + 4, cloud) * 0.45f * (1.0f - cover)) * (0.88f + grain * 0.18f);
    });
    poly(b, {{0, 94}, {26, 91}, {61, 99}, {85, 94}, {128, 101}, {128, 128}, {0, 128}}, soot);
    for (int i = 0; i < 4; ++i) {
        const float z = 1.0f / (1.0f + i * 0.71f);
        const float x = 25.0f + i * 30.0f - t * 6.0f * z, y = 34.0f + i * 13.0f;
        line(b, x, y, x - 5 * z, 108, ink, 4.8f * z);
        line(b, x - 12 * z, y + 7 * z, x + 17 * z, y + 7 * z, ink, 3.2f * z);
        line(b, x + 10 * z, y + 7 * z, x + 10 * z, y + 2 * z, ink, 2.1f * z);
        const float next_z = 1.0f / (1.0f + (i + 1) * 0.71f);
        const float end = 55.0f + i * 30.0f - t * 6.0f * next_z;
        for (int step = 0; step < 9; ++step) {
            const float u = step / 9.0f, v = (step + 1) / 9.0f;
            const auto sag = [=](float s) { return y + std::lerp(6.0f * z, 13.0f + 6.0f * next_z, s) + 10.0f * z * s * (1 - s); };
            line(b, std::lerp(x, end, u), sag(u), std::lerp(x, end, v), sag(v), ink, 0.9f);
        }
    }
}

void sleeve_hand(Buffer& b, Point wrist, float z, float tilt, RGB cloth, bool leftward, float open)
{
    const Camera pose{0, 0, z, tilt, wrist.x, wrist.y, 0, 0};
    const auto p = [&](float x, float y) {
        const auto [sx, sy] = pose.to_screen(leftward ? -x : x, y);
        return Point{sx, sy};
    };
    poly(b, {p(-117, -12), p(-5, -12), p(1, -8), p(1, 9), p(-7, 12), p(-117, 18)}, cloth * 0.78f);
    poly(b, {p(-117, -11), p(-5, -11), p(0, -7), p(-5, -3), p(-117, 0)}, cloth);
    stroke(b, p(-9, -10), p(-7, 10), ink, 2 * z);
    poly(b,
         {p(-1, -8), p(8, -9), p(12, -16 * open - 5), p(17, -15 * open - 4), p(15, -7), p(29, -7 - 3 * open),
          p(34 + 6 * open, -3 - 3 * open), p(33 + 5 * open, 1 - 2 * open), p(22, 7), p(11, 12), p(-1, 9)},
         rose);
    stroke(b, p(9, -5), p(25 + 9 * open, -5 - 2 * open), cream * 0.67f, 1.6f * z);
    stroke(b, p(14, 2), p(30 + 4 * open, -1), rust, 1.6f * z);
    stroke(b, p(12, 8), p(24, 4), rust, 1.4f * z);
}

void signal_shot(Buffer& b, float t, float second)
{
    paper(b, plum, rose, t, -0.35f);
    const int y = 41;
    const float tune = progress(t - 0.02f, 0.67f);
    const Point emitter{54, y + 31.0f};
    const float cream_level = progress(second, 0.96f);
    wake(b, emitter, t, cream, 0.82f);
    wake(b, emitter, t - 0.8f, copper, 0.7f);
    poly(b, {{16, y + 12.0f}, {29, y + 2.0f}, {105, y + 2.0f}, {115, y + 13.0f}, {115, y + 57.0f}, {101, y + 64.0f}, {17, y + 62.0f}}, ink);
    fill_rect(b, 19, y + 13, 91, 44, rust);
    fill_rect(b, 24, y + 17, 54, 34, soot);
    for (int i = 0; i < 9; ++i) line(b, 28, y + 19.0f + i * 3.7f, 73, y + 19.0f + i * 3.7f, i % 2 == 0 ? blue : plum, 1.25f);
    oval(b, 95, y + 38, 10, 10, ink);
    oval(b, 95, y + 38, 7.8f, 7.8f, rose);
    line(b, 95, y + 38.0f, 98 + 3.0f * tune, y + 32.0f + 8.0f * tune, cream, 1.9f);
    fill_rect(b, 88, y + 19, 13, 5, lerp(rust, cream, 0.48f + 0.49f * accent(t)));
    line(b, 31, y + 7.0f, 76, y - 32.0f, cream, 2.1f);
    const float listen = progress(t + 0.11f, 0.74f);
    const Point head{-12 + listen * 24, 45 + listen * 4};
    oval(b, head.x, head.y, 23, 30, soot);
    arc(b, head, 20, 27, -2.42f, -0.07f, coat_light * 0.79f, 2.4f);
    oval(b, head.x + 14, head.y + 3, 5.3f, 9.0f, rose * 0.82f);
    arc(b, {head.x + 14, head.y + 3}, 2.3f, 5.3f, 2.02f, 5.1f, rust, 1.4f);
    poly(b, {{0, 68}, {head.x + 6, 74}, {30, 95}, {38, 128}, {0, 128}}, coat * 0.64f);
    sleeve_hand(b, {141 - 29 * tune, 95 - 6 * tune}, 0.58f, 0.54f, coat_light, true, 0.61f - 0.36f * tune);
    for (int py = 0; py < stage_size; ++py)
        for (int x = 0; x < stage_size; ++x) {
            const float edge = py - (123.0f - cream_level * 119.0f + 8.0f * std::sin(x * 0.078f + second * 2.6f));
            if (edge > 0.0f)
                b.mix(x, py, lerp(cream, rose, 0.12f + 0.18f * std::sin(edge * 0.52f)) * (0.94f + 0.11f * grit(x, py)),
                      Ease::clamp01(edge * 0.22f));
        }
}

Point scream_center()
{
    return {68.0f, 83.0f};
}

void scream_shot(Buffer& b, float t)
{
    const float rise = Ease::out_cubic((t + 0.15f) / 0.67f);
    const float jaw = progress(t, 0.36f) * (0.86f + 0.14f * std::sin(t * 7.7f));
    const Point mouth = scream_center();
    paper(b, rose, cream, t, 0.16f);
    wake(b, mouth, t - 0.14f, rust, 0.85f);
    wake(b, mouth, t - 1.10f, plum, 0.65f);
    wake(b, mouth, t - 2.27f, copper, 0.9f);
    portrait(b, 64, 70 + (1 - rise) * 36, 1.0f + 0.11f * accent(t, 0.21f, 1.9f), cream, jaw, 0);
    for (int i = 0; i < 19; ++i) {
        const float a = Tau * hash(i * 15u);
        const float distance = 25 + fract(hash(i * 27u) + std::max(0.0f, t) * 0.8f) * 67;
        const float x = mouth.x + std::cos(a) * distance, y = mouth.y + std::sin(a) * distance * 0.73f;
        line(b, x, y, x + std::cos(a) * 9, y + std::sin(a) * 6, rust * 0.85f, 1.2f);
    }
}

void frost_shot(Buffer& b, float t, float second)
{
    const float skipped = std::floor(std::max(t, 0.0f) * 7.0f);
    const float rattle = (hash(static_cast<uint32_t>(skipped)) * 2.0f - 1.0f) * 8.0f * (1 - progress(t, 1.3f));
    const float wet = progress(second, 0.48f);
    paper(b, navy, blue, t);
    const float x = 59.0f + rattle + 10.0f * progress(t, 0.6f),
                y = 68.0f - 12.0f * accent(t, 0.09f, 0.22f) - 10.0f * accent(t - 0.42f, 0.08f, 0.21f);
    poly(b,
         {{x - 29, y + 64},
          {x - 34, y + 19},
          {x - 30, y + 7},
          {x - 19, y + 9},
          {x - 17, y - 15},
          {x - 8, y - 18},
          {x - 3, y - 9},
          {x + 1, y - 20},
          {x + 11, y - 21},
          {x + 18, y - 12},
          {x + 24, y - 12},
          {x + 31, y},
          {x + 36, y + 11},
          {x + 30, y + 35},
          {x + 17, y + 64}},
         soot);
    line(b, x - 18, y + 11, x - 20, y + 35, blue, 2.4f);
    line(b, x - 9, y - 9, x - 8, y + 13, ice * 0.49f, 2.1f);
    line(b, x + 8, y - 12, x + 11, y + 12, ice * 0.43f, 2.0f);
    line(b, x + 22, y - 4, x + 24, y + 17, ice * 0.42f, 2.0f);
    fill_rect(b, 0, 9, 128, 5, ink);
    fill_rect(b, 91, 0, 7, 128, ink);
    line(b, 99, 0, 99, 128, ice * 0.64f, 1.1f);
    rain(b, {48, 58}, t, 0.24f + wet * 0.62f, 0, ice * (0.62f + wet * 0.54f), -0.35f);
    for (int i = 0; i < 35; ++i) {
        const float u = hash(i * 41u), v = hash(i * 53u);
        const float corner = i % 2 == 0 ? 0.0f : 128.0f;
        const float magnitude = wet * (0.3f + 0.7f * u);
        const float xend = corner + (64 - corner) * magnitude;
        const float yend = 17.0f + v * 113.0f;
        if (magnitude > 0.08f)
            line(b, corner, yend - 25.0f * u, xend, yend, ice * (0.28f + 0.40f * v), 0.7f + u * 0.7f);
    }
}

void lantern_shot(Buffer& b, float t)
{
    paper(b, navy, blue * 0.88f, t, 0.41f);
    const float fade = progress(t - 0.52f, 0.92f);
    const float move = progress(t, 3.8f);
    const float x = 56.0f + 7.0f * move, y = 67.0f - 3.0f * move;
    const float person_x = 99.0f + move * 23.0f, person_y = 61.0f - move * 7.0f;
    oval(b, person_x, person_y, 16.0f - move * 5.0f, 19.0f - move * 5.0f, soot);
    poly(b,
         {{person_x - 40, 126},
          {person_x - 27, person_y + 22},
          {person_x - 8, person_y + 13},
          {person_x + 28, person_y + 27},
          {person_x + 42, 128}},
         ink);
    oval(b, x, y, 38, 35, cream, 0.34f * (1 - fade));
    const RGB glass = lerp(blue * 0.50f, copper, 1 - fade);
    oval(b, x, y - 28, 15, 12, ink);
    oval(b, x, y - 27, 11, 8, blue * 0.68f);
    poly(b, {{x - 23, y - 21}, {x + 20, y - 21}, {x + 15, y - 12}, {x - 17, y - 12}}, soot);
    poly(b, {{x - 15, y - 13}, {x + 15, y - 13}, {x + 18, y + 20}, {x - 18, y + 20}}, glass);
    line(b, x - 14, y - 14, x - 17, y + 20, ink, 3.1f);
    line(b, x + 15, y - 14, x + 17, y + 20, ink, 3.1f);
    line(b, x - 20, y + 21, x + 20, y + 21, ink, 5.0f);
    line(b, x - 19, y + 24, x + 18, y + 24, ice * 0.47f, 1.7f);
    if (fade < 0.99f) {
        const float wind = 5.0f + 18.0f * progress(t, 0.48f) + 4.0f * std::sin(t * 17.0f);
        poly(b, {{x - 7, y + 16}, {x - 6, y + 4}, {x + wind, y - 8 + fade * 13}, {x + wind * 0.61f, y + 11}, {x + 3, y + 17}},
             lerp(glass, cream, 1 - fade));
    }
    rain(b, {x, y}, t, 0.42f, 0, blue, 1.0f);
    dust(b, t, lerp(blue, copper, 1 - fade), 29, 1.6f, true);
}

void watch_shot(Buffer& b, float t)
{
    paper(b, plum, rust, t);
    const float z = 1.0f + 0.17f * progress(t, 1.8f);
    const float x = 63, y = 65;
    oval(b, x, y, 43 * z, 43 * z, ink);
    oval(b, x, y, 40 * z, 40 * z, copper);
    oval(b, x, y, 36 * z, 36 * z, rust);
    oval(b, x, y, 33 * z, 33 * z, cream);
    oval(b, x - 7, y - 9, 24 * z, 20 * z, RGB{255, 242, 205}, 0.58f);
    oval(b, x, y - 47 * z, 7 * z, 6 * z, cream);
    for (int i = 0; i < 12; ++i) {
        const float a = i * Tau / 12;
        line(b, x + std::cos(a) * 31 * z, y + std::sin(a) * 31 * z, x + std::cos(a) * 26 * z, y + std::sin(a) * 26 * z, soot,
             i % 3 == 0 ? 2.45f : 1.55f);
    }
    const float spin = Ease::out_cubic(t / 1.53f);
    const float a = spin * Tau * 2.7f, c = 0.82f + a * 0.39f;
    line(b, x, y, x + std::cos(a) * 25 * z, y + std::sin(a) * 25 * z, ink, 2.6f);
    line(b, x, y, x + std::cos(c) * 17 * z, y + std::sin(c) * 17 * z, rust, 3.9f);
    oval(b, x, y, 3.0f, 3.0f, ink);
    arc(b, {x, y}, 38 * z, 38 * z, 3.63f, 4.77f, cream, 1.6f);
}

void mirror_shot(Buffer& b, float t, float second)
{
    const float fracture = progress(t - 0.42f, 1.35f);
    const float reptile = progress(second, 0.62f);
    paper(b, soot, lerp(blue, olive, reptile), t);
    oval(b, 65, 58, 43, 51, ink);
    oval(b, 65, 58, 39, 47, ice * 0.47f);
    portrait(b, 65 - 4.0f * fracture, 65, 0.72f, lerp(rose, olive, reptile), 0, 0.10f, 0, 0.8f * (1 - reptile));
    for (int i = 0; i < 10 && fracture > 0.02f; ++i) {
        const float a = i * Tau / 10.0f + 0.17f, z = hash(i * 53u);
        const float cx = 64 + std::cos(a) * fracture * (5 + 19 * z), cy = 58 + std::sin(a) * fracture * (5 + 20 * z);
        const float reach = std::min(fracture * (1.4f + 0.32f * z), 1.0f);
        const float ox = std::cos(a) * 39 * reach, oy = std::sin(a) * 45 * reach;
        if (i % 2 == 0 && fracture > 0.35f) {
            poly(b, {{cx, cy}, {cx + ox, cy + oy}, {cx + ox * 0.76f - oy * 0.31f, cy + oy * 0.76f + ox * 0.31f}},
                 lerp(blue * 0.55f, olive, reptile * (0.58f + 0.25f * z)));
            if (reptile > 0.04f) {
                for (int j = 1; j < 5; ++j) {
                    const float u = j * 0.17f, shift = 2.8f * std::sin(second * 8.0f + j);
                    line(b, cx + ox * u, cy + oy * u + shift, cx + ox * u - oy * u * 0.28f, cy + oy * u + ox * u * 0.28f + shift,
                         lerp(olive, lime, reptile * (0.45f + 0.40f * std::sin(second * 9.0f + i + j))), 1.7f);
                }
            }
        }
        line(b, cx, cy, cx + ox, cy + oy, ink, 0.9f + fracture * 1.35f);
        line(b, cx + 1, cy - 1, cx + ox + 1, cy + oy - 1, ice * (0.32f + 0.26f * z), 0.92f);
    }
    if (reptile < 0.35f) {
        const float lift = progress(t + 0.05f, 0.39f);
        const Point c{100 + 17 * (1 - lift) + 35 * progress(t - 0.55f, 1.9f), 99 + 11 * progress(t - 0.55f, 1.9f)};
        porcelain(b, c, 0.50f, -0.34f, 0.35f);
        sleeve_hand(b, {c.x + 23, c.y + 10}, 0.51f, 0.05f, coat_light, true, 0.3f);
    }
    if (reptile > 0.02f) {
        const float head = -18.0f + 160.0f * Ease::out_cubic(second / 2.8f);
        for (int i = 23; i >= 0; --i) {
            const float x = head - i * 2.7f;
            const float y = 93.0f + 11.0f * std::sin(i * 0.23f + second * 3.2f);
            const float r = 5.3f - i * 0.16f;
            oval(b, x, y + 1.4f, r + 0.9f, r * 0.82f, ink, reptile);
            oval(b, x, y, r, r * 0.67f, lerp(olive, lime, i % 4 == 0 ? 0.47f : 0.19f), reptile);
        }
        oval(b, head + 1.0f, 92.3f + 11.0f * std::sin(second * 3.2f), 1.7f, 1.6f, cream, reptile);
    }
}

void shoes_shot(Buffer& b, float t, float second)
{
    const float walker = progress(second, 0.48f);
    field(b, camera(64, 64, 1), [&](float x, float y, float grain) {
        const float z = std::max(0.0f, y - 9.0f) * 0.007f;
        const float depth = std::sqrt(z);
        const float tile_y = fract(depth * 9.0f - t * (0.24f + walker * 0.43f));
        const float tile_x = fract((x - 64.0f) / (8.0f + depth * 54.0f) + 0.4f * std::floor(depth * 9.0f - t * 0.65f));
        const RGB pavement = lerp(navy, blue, depth * 0.8f);
        return (tile_y < 0.043f || tile_x < 0.039f ? ink : pavement) * (0.86f + grain * 0.25f);
    });
    for (int i = 0; i < 2; ++i) {
        const float phase = t * 3.1f + i * Pi;
        const float settle = 1 - Ease::out_bounce((t - i * 0.17f) / 0.42f);
        const float rise = walker * (0.5f + 0.5f * std::cos(phase));
        const float x = 33.0f + i * 58.0f, y = 87.0f + 14.0f * i - 55.0f * settle - 29.0f * rise;
        oval(b, x + 3, 101.0f + 12 * i, 23.0f, 8.0f, soot, 0.58f);
        poly(b, {{x - 15, 0}, {x + 14, 0}, {x + 11, y + 7}, {x - 13, y + 8}}, soot);
        line(b, x + 11, 5, x + 9, y + 6, blue * 0.72f, 2.6f);
        poly(b, {{x - 14, y - 3}, {x + 11, y - 7}, {x + 12, y + 5}, {x + 25, y + 11}, {x + 25, y + 17}, {x + 19, y + 23}, {x - 13, y + 20}},
             ink);
        poly(b, {{x - 9, y + 5}, {x + 10, y - 4}, {x + 12, y + 5}, {x + 23, y + 11}, {x + 17, y + 14}, {x - 9, y + 11}},
             lerp(blue, plum, 0.44f));
        line(b, x - 13, y + 17, x + 23, y + 18, rose, 2.0f);
        line(b, x + 5, y + 5, x + 14, y + 3, ice * 0.78f, 1.2f);
        line(b, x + 9, y + 8, x + 19, y + 6, ice * 0.67f, 1.2f);
        wake(b, {x + 4, 112.0f + i * 7.0f}, t - 0.20f - i * 0.20f, ice * 0.7f, 0.23f);
    }
}

constexpr std::string_view child_sprite[] = {
    ".......hh......", "......hsss.....", ".....hsssh.....", ".....hssshs....", "......hshss....",
    ".......ssss....", "......cccs.s...", ".....ccccc.s...", "....ccccccs....", "....ccccc......",
    "...ccccc.......", "...cccccc......", "...ccccccc.....", "....cc..cc.....", "....cccccccc...",
};

void child_shot(Buffer& b, float t)
{
    paper(b, ink, navy, t);
    const float approach = progress(t, 3.4f);
    const int left = static_cast<int>(35 - 13 * approach), top = static_cast<int>(13 - 8 * approach);
    fill_rect(b, left - 4, top - 4, 128 - left * 2 + 8, 78 + top, soot);
    fill_rect(b, left, top, 128 - left * 2, 76, blue);
    oval(b, 77, 32, 12 + approach * 3, 12 + approach * 3, cream);
    fill_rect(b, 60, top, 4, 76, navy);
    fill_rect(b, left, top + 36, 128 - left * 2, 4, navy);
    poly(b, {{10, 127}, {left + 8.0f, top + 76.0f}, {120.0f - left, top + 76.0f}, {126, 127}}, blue * 0.71f);
    poly(b, {{0, 91}, {25, 84}, {38, 96}, {38, 105}, {0, 111}}, soot);
    fill_rect(b, 0, 105, 38, 5, rose * 0.63f);
    const float kneel = Ease::out_cubic(t / 0.48f);
    const float x = 26.0f + approach * 4, y = 41.0f + kneel * 8;
    oval(b, 64, 86, 39, 38, blue, 0.30f);
    draw_sprite(b, child_sprite, {{'h', ink}, {'s', cream}, {'c', RGB{42, 94, 135}}}, x, y, 5);
    line(b, x + 24, y + 34, x + 55, y + 31, scarf, 4.5f);
    const float raise = progress(t - 0.06f, 0.44f);
    line(b, x + 43, y + 47, x + 57, y + 44 - 17 * raise, cream, 3.8f);
    dust(b, t, ice, 35, 0.66f, true);
}

void gates_shot(Buffer& b, float t, float second)
{
    const float open = Ease::out_cubic(t / 0.68f), seal = progress(second, 0.57f);
    paper(b, blue, rose, t);
    for (int i = 0; i < 9; ++i) {
        const float z = hash(i * 11u);
        oval(b, 15.0f * i + std::sin(t * 0.65f + i) * 12, 35.0f + z * 38, 36.0f + z * 9.0f, 13.0f + z * 8, lerp(ice, cream, z), 0.37f);
    }
    poly(b, {{32, 78}, {32, 33}, {40, 14}, {64, 5}, {88, 14}, {96, 33}, {96, 78}}, soot);
    poly(b, {{38, 76}, {38, 35}, {46, 18}, {64, 10}, {82, 18}, {90, 35}, {90, 76}}, cream);
    poly(b, {{39, 36}, {47 - open * 22, 19 - open * 6}, {64 - open * 34, 13 - open * 5}, {64 - open * 34, 76 + open * 10}, {39, 76}}, rust);
    poly(b, {{89, 36}, {81 + open * 22, 19 - open * 6}, {64 + open * 34, 13 - open * 5}, {64 + open * 34, 76 + open * 10}, {89, 76}}, rose);
    const float r = 32.0f * (1 - seal);
    poly(b, {{0, 105}, {28, 88}, {56, 90}, {68, 81}, {94, 93}, {128, 94}, {128, 128}, {0, 128}}, ink);
    poly(b, {{64 - r, 111}, {61 - r * 0.82f, 102}, {65, 99}, {68 + r, 94}, {72 + r * 0.38f, 106}, {67 + r * 0.88f, 121}, {63, 116}},
         copper * (1 - seal));
    const float crack = 34 * seal;
    poly(b, {{0, 110}, {32 + crack, 100}, {26 + crack, 106}, {35 + crack, 111}, {32 + crack, 116}, {41 + crack, 128}, {0, 128}}, soot);
    poly(b, {{128, 96}, {100 - crack, 93}, {103 - crack, 101}, {92 - crack, 110}, {100 - crack, 116}, {90 - crack, 128}, {128, 128}}, soot);
    line(b, 15, 107, 30 + crack, 102, plum, 1.4f);
    line(b, 115, 96, 104 - crack, 94, plum, 1.4f);
    for (int i = 0; i < 5; ++i) line(b, 64, 32 + i * 8, 35 - open * 28, 49.0f + i * 10, cream * (0.33f + open * 0.2f), 1.25f);
    dust(b, t, cream, 42, 1.05f, true);
}

void mic_shot(Buffer& b, float t)
{
    const float fade = progress(t - 0.64f, 3.9f);
    const float light = 1.0f - 0.69f * fade;
    const Point c{63, 51};
    paper(b, ink, lerp(plum, navy, fade), t, 0.07f);
    wake(b, c, t, violet, 0.93f);
    wake(b, c, t - 0.95f, violet * 0.79f, 0.78f);
    wake(b, c, t - 2.0f, blue * 0.8f, 0.66f);
    poly(b, {{50, 73}, {78, 73}, {72, 110}, {68, 122}, {55, 122}, {52, 108}}, soot);
    line(b, 58, 77, 59, 114, blue * light, 3.1f);
    oval(b, c.x, c.y, 26, 27, ink);
    oval(b, c.x, c.y, 23, 24, lerp(blue, ice, light * 0.59f));
    for (int y = 30; y <= 72; ++y)
        for (int x = 42; x <= 84; ++x) {
            if (len(x - c.x, (y - c.y) * 0.93f) > 21.4f)
                continue;
            const float holes = static_cast<float>((x + 2 * y) % 5 != 0 && (2 * x + y) % 5 != 1);
            b.at(x, y) = lerp(ink, lerp(blue, ice, 1.0f - (x - 42) * 0.019f), holes * light);
        }
    line(b, 41, 58, 84, 58, ink, 2);
    arc(b, c, 24, 25, 3.37f, 5.37f, ice * light, 1.5f);
    dust(b, t, violet * light, 30, 0.6f);
}

struct EclipsePose {
    Point center;
    float radius;
    float approach;
    float flare;
    float cover;
};

constexpr Point eclipse_centers[] = {{64, 44}, {65, 36}, {65, 38}, {64, 44}, {64, 39}};
constexpr float eclipse_radii[] = {23, 24, 28, 19, 26};

EclipsePose refrain_pose(const Edit& entry, float time)
{
    const int place = entry.variation;
    const float approach = place < 2 ? progress(time - (place == 0 ? 56.38f : 115.63f), 1.06f) : 0.0f;
    const float title = entry.second >= 0.0f ? entry.second : entry.cue;
    const float flare = accent(time - title, 0.17f, 1.12f);
    const float cover = 0.89f + 0.11f * progress(time - title + 0.08f, 0.59f);
    Point center = eclipse_centers[place];
    center.y += approach * 3.0f;
    return {center, eclipse_radii[place] + approach * 8.0f + flare * 1.65f, approach, flare, cover};
}

void water(Buffer& b, Point sun, float horizon, float t, RGB light, float surge, bool reflection)
{
    for (int y = std::max(0, static_cast<int>(horizon)); y < stage_size; ++y)
        for (int x = 0; x < stage_size; ++x) {
            const float depth = (y - horizon) / std::max(1.0f, 128.0f - horizon);
            const float wave = std::sin(y * (0.66f - depth * 0.27f) - t * (4.4f + surge * 2.0f) + std::sin(x * 0.072f + t * 1.9f) * 1.32f);
            const float choppy = std::sin(x * 0.28f + y * 0.91f + t * 1.8f) * std::sin(x * 0.053f - y * 0.18f);
            const float zig = std::sin(y * 0.59f - t * 3.1f) * (2.0f + depth * 12.0f);
            const float beam = 1.0f - Ease::clamp01(std::abs(x - sun.x + zig) / (7.0f + depth * 51.0f + surge * 15.0f));
            const float pool = smoothstep(0.13f, 0.9f, wave + choppy * 0.33f) * beam;
            RGB color = lerp(navy, blue, 0.21f + 0.29f * wave + depth * 0.1f) * (0.74f + 0.22f * grit(x, y));
            color = color + light * (pool * (0.3f + surge * 0.26f));
            if (reflection) {
                const int sy = std::clamp(static_cast<int>(2.0f * horizon - y + wave * 2.6f), 0, static_cast<int>(horizon) - 1);
                const int sx = std::clamp(static_cast<int>(x + zig), 0, 127);
                color = lerp(color, b.at(sx, sy), 0.50f + wave * 0.19f - depth * 0.16f);
            }
            b.at(x, y) = color;
        }
}

void rooftop(Buffer& b, float x, float y, float z, RGB walls, float light)
{
    poly(b,
         {{x - 29 * z, y + 7 * z},
          {x - 17 * z, y - 12 * z},
          {x + 12 * z, y - 17 * z},
          {x + 30 * z, y + 3 * z},
          {x + 23 * z, y + 12 * z},
          {x - 23 * z, y + 16 * z}},
         ink);
    poly(b, {{x - 26 * z, y + 6 * z}, {x - 17 * z, y - 9 * z}, {x + 12 * z, y - 14 * z}, {x + 5 * z, y + 4 * z}}, walls);
    poly(b, {{x + 5 * z, y + 4 * z}, {x + 12 * z, y - 14 * z}, {x + 27 * z, y + 3 * z}, {x + 21 * z, y + 9 * z}, {x - 22 * z, y + 13 * z}},
         walls * 0.63f);
    line(b, x - 18 * z, y - 9 * z, x + 12 * z, y - 14 * z, rose * 0.7f, 1.1f * z);
    line(b, x - 17 * z, y + 10 * z, x - 10 * z, y + 9 * z, cream * (0.24f + light * 0.69f), 2.6f * z);
}

// The raincoat and the scarf remain legible in silhouettes and in the water.
void traveler(Buffer& b, Point feet, float z, bool child, float t, float stride = 0.0f, float lean = 0.0f, float reach = 0.0f,
              bool right = true, bool hood = true)
{
    const float direction = right ? 1.0f : -1.0f;
    const auto p = [&](float x, float y) { return Point{feet.x + direction * (x - y * lean) * z, feet.y + y * z}; };
    const RGB cloth = child ? RGB{47, 105, 145} : coat;
    const RGB lit = child ? scarf : coat_light;
    const float step = std::sin(t * 11.0f) * stride;
    const auto foot_a = p(-4 + step * 7, -std::max(step, 0.0f) * 5);
    const auto foot_b = p(5 - step * 7, std::min(step, 0.0f) * 5);
    stroke(b, p(-4, -15), foot_a, ink, 5.2f * z);
    stroke(b, p(4, -15), foot_b, soot, 6.0f * z);
    line(b, foot_a.x, foot_a.y, foot_a.x + direction * 4 * z, foot_a.y, ink, 3.8f * z);
    line(b, foot_b.x, foot_b.y, foot_b.x + direction * 4 * z, foot_b.y, ink, 3.8f * z);
    poly(b, {p(-12, -16), p(-10, -33), p(-6, -41), p(6, -41), p(10, -32), p(12, -16), p(4, -11), p(-10, -12)}, ink);
    poly(b, {p(-10, -17), p(-8, -34), p(-3, -41), p(5, -40), p(8, -32), p(10, -17), p(4, -14), p(-8, -14)}, cloth);
    poly(b, {p(-9, -18), p(-8, -33), p(-4, -39), p(0, -38), p(-4, -27), p(-4, -17)}, lit * 0.84f);
    stroke(b, p(4, -29), p(5, -17), ink, 1.1f * z);
    const auto head = p(1, -46);
    oval(b, head.x, head.y, 9.5f * z, 10.1f * z, ink);
    oval(b, head.x, head.y - 0.45f * z, 7.7f * z, 8.3f * z, hood && !child ? cloth : RGB{67, 43, 46});
    const auto face = p(5, -45);
    oval(b, face.x, face.y, 4.2f * z, 5.7f * z, rose);
    stroke(b, p(-6, -50), p(-1, -54), lit, 1.5f * z);
    stroke(b, p(5, -47), p(8, -47), soot, 1.5f * z);
    const auto hand = p(8 + 22 * reach, -25 - 22 * reach + step * (1 - reach) * 3);
    const auto shoulder = p(1, -35);
    const auto elbow = p(7 + 7 * reach, -25 - 11 * reach);
    stroke(b, shoulder, elbow, ink, 7.4f * z);
    stroke(b, elbow, hand, cloth, 5.8f * z);
    stroke(b, shoulder, elbow, lit * 0.78f, 4.1f * z);
    oval(b, hand.x, hand.y, 2.7f * z, 2.4f * z, rose);
    if (child) {
        const float wave = 2.9f * std::sin(t * 4.7f);
        poly(b, {p(7, -41), p(-8, -41), p(-22, -38 + wave), p(-21, -33 + wave), p(-9, -37), p(5, -38)}, scarf);
        stroke(b, p(5, -41), p(-8, -40), ice, 1.6f * z);
    }
}

void runoff_shot(Buffer& b, float t, bool fragment)
{
    const float surge = progress(t, 0.77f);
    paper(b, soot, navy, t);
    poly(b, {{0, 0}, {128, 0}, {128, 32}, {0, 83}}, RGB{102, 82, 88});
    poly(b, {{0, 78}, {128, 27}, {128, 40}, {0, 94}}, plum);
    line(b, 0, 78, 128, 27, fragment ? rose : ice, 2.1f);
    for (int i = 0; i < 10; ++i) {
        const float x = 14.0f * i;
        line(b, x, 72 - x * 0.39f, x - 23, 0, soot, 1.8f);
    }
    const float gather = progress(t - 1.63f, 0.51f);
    const float lift = progress(t - 2.12f, 0.80f);
    const Point c{fragment ? 47.0f + 10 * std::max(t, 0.0f) : 73.0f - 9 * surge + 27 * lift,
                  fragment ? 69.0f + 3 * std::max(t, 0.0f) : 86.0f - 35 * lift};
    const float ripple = std::sin(t * 5.2f);
    if (fragment) {
        poly(b,
             {{c.x - 16, c.y - 3},
              {c.x - 7, c.y - 12},
              {c.x + 12, c.y - 14},
              {c.x + 18, c.y - 8},
              {c.x + 10, c.y - 5},
              {c.x + 13, c.y + 2},
              {c.x + 4, c.y + 11},
              {c.x - 9, c.y + 7}},
             cream);
        poly(b, {{c.x - 12, c.y - 5}, {c.x - 1, c.y - 6}, {c.x + 4, c.y - 1}, {c.x - 8, c.y + 1}}, soot);
        line(b, c.x + 4, c.y + 11, c.x + 9, c.y + 4, rose, 2.2f);
    }
    else {
        porcelain(b, c, 0.68f, -0.15f - 0.34f * surge + 0.59f * lift, 1 - surge);
        if (gather > 0.01f)
            sleeve_hand(b, {139 - 37 * gather + 26 * lift, c.y + 16 - 9 * gather}, 0.73f, 0.41f, coat_light, true, 1 - lift);
        poly(b, {{5, 18}, {25, 13}, {35, 54}, {28, 62}, {40, 73}, {40, 80}, {11, 86}, {5, 78}}, ink);
        poly(b, {{3, 0}, {27, 0}, {33, 40}, {8, 53}}, coat * 0.74f);
        line(b, 10, 79, 39, 72, blue, 2.6f);
    }
    if (!fragment) {
        for (int i = 0; i < 8; ++i) {
            const auto seed = static_cast<uint32_t>(i) * 151u;
            const float age = t - 0.08f - hash(seed + 13u) * 0.50f;
            if (age <= 0.0f || age > 1.72f)
                continue;
            const float x = c.x + 14 + age * (22 + hash(seed) * 16);
            const float y = c.y - 7 + hash(seed + 17u) * 20 - age * (6 + hash(seed + 37u) * 9);
            poly(b, {{x - 1, y - 2}, {x + 2, y}, {x, y + 1}}, cream * (0.86f - 0.41f * age));
        }
    }
    for (int i = 0; i < 44; ++i) {
        const auto seed = static_cast<uint32_t>(i);
        const float x = 160.0f * fract(hash(seed * 13u) + t * (0.15f + 0.22f * surge)) - 15.0f;
        const float y = 81.0f - x * 0.35f + hash(seed * 57u) * 73.0f;
        line(b, x, y, x + 5.0f + 15.0f * surge * hash(seed * 97u), y - 2.0f, (fragment ? rose : ice) * (0.32f + grit(i, 2) * 0.53f),
             1.0f + 0.7f * ripple);
    }
}

void boards(Buffer& b, int left, int top, int right, int bottom, int spacing, RGB top_color, RGB bottom_color)
{
    for (int y = std::max(top, 0); y < std::min(bottom, stage_size); ++y) {
        const float depth = Ease::clamp01(static_cast<float>(y - top) / std::max(1, bottom - top));
        const RGB wood = lerp(top_color, bottom_color, depth);
        const int row = (y - top) % spacing;
        for (int x = std::max(0, left); x < std::min(right, stage_size); ++x) {
            const float grain = grit(x / 4, y);
            b.at(x, y) = wood * (row == 0 ? 0.51f : row == 1 ? 1.18f : 0.86f + 0.22f * grain);
        }
    }
}

void door_shot(Buffer& b, float t, float second, bool arriving)
{
    const float touch = progress(t, 0.49f);
    const float open = progress(second, 0.88f);
    const float light = 0.16f + 0.76f * progress(t + 0.15f, 0.50f);
    const float edge = 94.0f - open * 36.0f;
    boards(b, 0, 0, 128, 128, 10, arriving ? blue * 0.76f : rust * 0.65f, ink);
    poly(b, {{19, 103}, {95, 98}, {128, 118}, {128, 128}, {0, 128}, {0, 117}}, soot);
    poly(b, {{30, 104}, {39, 100}, {91, 98}, {91 + open * 24, 125}, {27 - 26 * open, 128}}, lerp(soot, copper, 0.22f + 0.73f * open));
    fill_rect(b, 28, 10, 72, 94, ink);
    fill_rect(b, 33, 16, 62, 84, lerp(copper, cream, 0.44f * light));
    if (open > 0) {
        line(b, 34, 79, 96, 79, rose, 2.0f);
        poly(b, {{56, 76}, {76, 62}, {90, 73}, {90, 80}, {56, 80}}, rust * 0.67f);
        for (int i = 0; i < 10; ++i) {
            const float y = 81.0f + i * 2.0f;
            line(b, 53 + i * 2.0f, y, 92, y, rust * 0.62f, 1.1f);
        }
    }
    const RGB wood = arriving ? RGB{50, 69, 84} : RGB{91, 49, 56};
    poly(b, {{34, 16}, {edge, 18 + 7 * open}, {edge, 99 - 7 * open}, {34, 101}}, wood);
    for (int i = 1; i < 5; ++i) {
        const float x = std::lerp(34.0f, edge, i / 5.0f);
        line(b, x, 19, x, 98, ink, 1.4f);
    }
    line(b, edge - 1.0f, 21 + 7.0f * open, edge - 1.0f, 98 - 7.0f * open, copper * light, 1.4f);
    oval(b, edge - 7, 68 - open * 2, 3.5f, 3.0f, ink);
    oval(b, edge - 6, 67 - open * 2, 2.1f, 1.6f, cream);
    if (arriving) {
        traveler(b, {31 + 7 * open, 119 - 11 * open}, 1.0f, false, t, open * 0.63f, 0.10f, 0.14f);
        traveler(b, {64 + 14 * open, 116 - 12 * open}, 0.78f, true, t, open * 0.51f, 0.11f, touch * (1 - open));
    }
    else
        traveler(b, {56 + 23 * open, 116 - 14 * open}, 1.13f - 0.21f * open, false, t, accent(second, 0.21f, 1.4f), 0.05f,
                 0.96f * touch * (1 - open));
    // Moving water catches the seam light while the figure waits at the latch.
    for (int i = 0; i < 16; ++i) {
        const auto seed = static_cast<uint32_t>(i) * 157u;
        const float u = fract(hash(seed + 11u) + t * (0.25f + hash(seed) * 0.21f));
        const float x = 25.0f + hash(seed + 23u) * 79.0f + 4.0f * u;
        const float y = 104.0f + 23.0f * u;
        line(b, x, y, x + 3.0f + 5.0f * u, y + 0.6f, (arriving ? rose : copper) * (0.21f + 0.44f * u) * light, 1.0f);
    }
}

void neighbor_shot(Buffer& b, float t, float second)
{
    const float step = progress(t, 0.75f);
    const float respond = progress(second, 0.47f);
    boards(b, 0, 0, 128, 128, 11, RGB{77, 69, 106}, navy);
    fill_rect(b, 59, 12, 59, 88, ink);
    fill_rect(b, 64, 18, 49, 72, blue);
    oval(b, 89, 49, 23, 28, ice, 0.38f);
    traveler(b, {100, 89}, 0.93f, true, t, 0, 0.04f, 0.88f * respond, false);
    fill_rect(b, 88, 18, 3, 71, navy, 0.7f);
    fill_rect(b, 61, 58, 55, 3, navy, 0.73f);
    line(b, 59, 98, 119, 98, ice * 0.62f, 4.3f);
    traveler(b, {34 + 9 * step, 124}, 1.6f, false, t, 0.9f * accent(t, 0.20f, 0.60f), 0.07f, step * (0.86f + 0.12f * std::sin(t * 9.6f)));
    rain(b, {87, 47}, t, 0.48f, 0, blue);
}

void waves_in_room(Buffer& b, float t)
{
    const float rush = progress(t, 1.10f);
    paper(b, RGB{22, 43, 68}, RGB{55, 114, 125}, t, -0.26f);
    const auto p = [&](float x, float y) {
        const Camera room{0, 0, 1, -0.15f - 0.13f * rush, 64, 64, 0, 0};
        const auto [sx, sy] = room.to_screen(x - 64, y - 64);
        return Point{sx, sy};
    };
    poly(b, {p(0, -25), p(107, -20), p(87, 89), p(-40, 110)}, RGB{51, 82, 112});
    poly(b, {p(107, -20), p(159, 19), p(159, 127), p(87, 89)}, navy);
    poly(b, {p(-40, 110), p(87, 89), p(159, 127), p(144, 157), p(-32, 152)}, blue * 0.69f);
    for (int i = 0; i < 10; ++i) {
        const float x = 12.0f * i;
        stroke(b, p(x, 0), p(x - 8, 99 - i * 2.2f), RGB{41, 69, 96}, 1.4f);
    }
    poly(b, {p(17, 15), p(77, 15), p(75, 58), p(14, 58)}, ink);
    poly(b, {p(21, 20), p(71, 20), p(69, 53), p(18, 53)}, scarf * 0.88f);
    const Point light = p(48, 36);
    oval(b, light.x, light.y, 17, 10, cream, 0.30f);
    stroke(b, p(44, 18), p(42, 55), blue, 3);
    stroke(b, p(19, 37), p(71, 37), blue, 3);
    const float table = 28.0f * rush;
    poly(b,
         {p(25 + table, 73 - table * 0.43f), p(62 + table, 71 - table * 0.43f), p(72 + table, 81 - table * 0.43f),
          p(31 + table, 86 - table * 0.43f)},
         rose * 0.63f);
    stroke(b, p(31 + table, 85 - table * 0.43f), p(29 + table, 114 - table), soot, 4);
    stroke(b, p(68 + table, 80 - table * 0.43f), p(62 + table, 108 - table), soot, 4);
    const Point frame = p(91 + 15 * rush, 46 - 27 * rush);
    poly(b, {{frame.x - 10, frame.y + 11}, {frame.x + 7, frame.y + 15}, {frame.x + 11, frame.y - 4}, {frame.x - 6, frame.y - 9}},
         copper * 0.74f);
    line(b, frame.x - 6, frame.y + 6, frame.x + 5, frame.y + 9, navy, 3.8f);
    for (int i = 0; i < 50; ++i) {
        const auto seed = static_cast<uint32_t>(i) * 111u;
        const float x = 135 * fract(hash(seed) + t * 0.08f);
        const float y = 124 * (1 - fract(hash(seed + 13u) + t * (0.22f + 0.4f * rush)));
        line(b, x, y, x + 3 + 9 * rush, y - 5 * rush, ice * (0.28f + hash(seed + 72u) * 0.54f), 0.9f);
    }
}

void flooded_roof(Buffer& b, float t, float second)
{
    const float climb = progress(t, 0.90f);
    const float answer = progress(second, 0.46f);
    paper(b, rust * 0.67f, rose, t, -0.16f);
    water(b, {75, 40}, 45.0f, t, rose, 0.53f, true);
    rooftop(b, 103, 55, 0.80f, plum * 1.28f, answer);
    traveler(b, {101, 48}, 0.64f, true, t, 0.16f, 0.05f, answer, false);
    poly(b, {{-16, 98}, {29, 65}, {67, 91}, {40, 128}, {0, 128}}, soot);
    poly(b, {{-16, 97}, {29, 65}, {65, 89}, {15, 128}, {0, 126}}, RGB{111, 68, 80});
    for (int i = 0; i < 8; ++i) line(b, 29 - i * 7.0f, 66 + i * 5.4f, 65 - i * 6.4f, 89 + i * 4.8f, rust * 0.63f, 1.9f);
    line(b, 30, 66, 65, 89, coat_light, 1.8f);
    traveler(b, {23 + 15 * climb, 124 - 35 * climb}, 0.99f, false, t, 0.93f * accent(t, 0.25f, 1.30f), 0.28f * (1 - climb), 0.34f * answer);
    rain(b, {66, 63}, t, 0.39f, 0, ice, 0.68f);
}

void shutter_raft(Buffer& b, Point c, float z, float t, bool rider = true)
{
    const float bob = std::sin(t * 3.7f) * z * 2.0f;
    const auto p = [&](float x, float y) { return Point{c.x + x * z, c.y + y * z + bob}; };
    poly(b, {p(-28, 0), p(18, -4), p(29, 3), p(23, 9), p(-22, 11), p(-28, 6)}, ink);
    poly(b, {p(-27, 0), p(18, -4), p(28, 2), p(-20, 8)}, RGB{128, 89, 77});
    for (int i = 0; i < 4; ++i) stroke(b, p(-23 + i * 2, i * 2.0f), p(18 + i * 2, -3 + i * 1.8f), i % 2 == 0 ? rose : soot, z);
    if (rider) {
        traveler(b, p(0, 3), z * 0.7f, false, t, 0.0f, 0.23f, 0.32f);
        stroke(b, p(16, 14), p(1 + 8.0f * std::sin(t * 3.5f), -33), coat_light, z * 2.5f);
        stroke(b, p(16, 14), p(13, 23), rust, z * 5.0f);
    }
}

void launch_shot(Buffer& b, float t)
{
    const float push = progress(t, 1.49f);
    paper(b, plum, rose, t, -0.32f);
    water(b, {102, 38}, 38, t, ice, 0.60f, true);
    poly(b, {{0, 79}, {21, 54}, {41, 64}, {41, 82}, {0, 112}}, soot);
    line(b, 0, 76, 22, 54, copper * 0.84f, 2.2f);
    shutter_raft(b, {40 + 49 * push, 94 - 28 * push}, 1.35f - 0.30f * push, t);
    wake(b, {25 + 38 * push, 103 - 17 * push}, t - 0.20f, ice, 0.22f);
}

void stuck_shutter(Buffer& b, float t)
{
    const float shove = accent(t + 0.04f, 0.32f, 0.70f) + 0.5f * accent(t - 1.13f, 0.30f, 0.74f);
    boards(b, 0, 0, 128, 128, 12, RGB{89, 63, 72}, navy);
    fill_rect(b, 14, 17, 89, 89, ink);
    fill_rect(b, 21, 24, 76, 72, RGB{168, 130, 102});
    oval(b, 66, 56, 33, 29, copper, 0.51f);
    traveler(b, {50, 96}, 1.38f, true, t, 0, shove * 0.18f, 0.64f + shove * 0.31f);
    const int edge = static_cast<int>(70 - 7 * shove);
    boards(b, edge, 24, 98, 98, 7, soot, navy);
    line(b, edge, 25, edge, 96, ice * 0.72f, 2.5f);
    line(b, 12, 104, 104, 104, rose * 0.86f, 4.5f);
    rain(b, {70, 50}, t, 0.50f, 0, ice * 0.92f, 0.6f);
}

void wave_shot(Buffer& b, float t)
{
    const float roll = progress(t, 1.13f);
    paper(b, navy, blue, t, -0.41f);
    water(b, {95, 52}, 59, t, ice, 0.78f, false);
    const float land = progress(t - 0.48f, 0.88f);
    shutter_raft(b, {76 + roll * 29, 100 + roll * 26}, 0.82f, t, land < 0.11f);
    const float head = 40 + roll * 75 - 18 * progress(t - 1.2f, 1.6f);
    const float lip = 26 - roll * 25 + 62 * progress(t - 1.08f, 1.25f);
    poly(b,
         {{-20, 124},
          {-15, 76},
          {head - 57, lip + 34},
          {head - 38, lip + 13},
          {head - 13, lip},
          {head + 11, lip + 3},
          {head + 26, lip + 18},
          {head + 23, lip + 28},
          {head + 9, lip + 22},
          {head - 4, lip + 41},
          {head + 8, 122},
          {128, 128},
          {-20, 128}},
         RGB{35, 101, 137});
    poly(b,
         {{-18, lip + 77},
          {head - 46, lip + 26},
          {head - 25, lip + 4},
          {head - 8, lip - 1},
          {head + 15, lip + 5},
          {head + 27, lip + 18},
          {head + 25, lip + 27},
          {head + 11, lip + 18},
          {head - 5, lip + 18},
          {head - 30, lip + 35}},
         ice);
    line(b, head - 44, lip + 34, head - 14, lip + 16, cream, 2.6f);
    for (int i = 0; i < 42; ++i) {
        const auto seed = static_cast<uint32_t>(i) * 73u;
        const float cycle = fract(hash(seed) + t * 1.10f);
        const float x = head + 11 + hash(seed + 3u) * 29 * cycle;
        const float y = lip + 6 + 17 * cycle + (hash(seed + 4u) - 0.5f) * 43 * cycle;
        b.splat(x, y, ice * (1.0f - cycle * 0.63f));
    }
    poly(b, {{103, 128}, {111, 63}, {128, 54}, {128, 128}}, soot);
    line(b, 111, 63, 128, 54, rose * 0.73f, 2.1f);
    line(b, 103, 128, 111, 63, blue * 0.78f, 2.7f);
    if (land >= 0.11f)
        traveler(b, {76 + 43 * land, 102 - 43 * land - 19 * std::sin(Pi * land)}, 0.61f, false, t, 0.45f * (1 - land), 0.26f,
                 0.53f + land * 0.32f);
}

void bell_shot(Buffer& b, float t, float second)
{
    const float strike = accent(second, 0.13f, 0.85f);
    const float swing = std::sin(t * 3.4f) * (0.14f + 0.22f * accent(t, 0.28f, 0.94f) + 0.23f * strike);
    paper(b, navy, lerp(blue, rose, strike * 0.79f), t, -0.12f);
    poly(b, {{0, 0}, {128, 0}, {128, 128}, {108, 128}, {108, 52}, {94, 31}, {63, 13}, {35, 28}, {17, 51}, {17, 128}, {0, 128}}, soot);
    line(b, 17, 51, 35, 28, blue, 2.5f);
    line(b, 94, 31, 108, 52, blue, 2.5f);
    for (int i = 0; i < 9; ++i) {
        const float y = 16.0f * i;
        line(b, 0, y, 14, y, navy, 1.5f);
        line(b, 109, y + 7, 128, y + 7, navy, 1.5f);
    }
    const auto p = [&](float x, float y) {
        const Camera pivot{0, 0, 1, swing, 63, 20, 0, 0};
        const auto [sx, sy] = pivot.to_screen(x, y);
        return Point{sx, sy};
    };
    poly(b,
         {p(-10, 1), p(10, 1), p(17, 17), p(24, 25), p(27, 50), p(39, 63), p(38, 72), p(-38, 72), p(-40, 63), p(-27, 49), p(-25, 25),
          p(-17, 16)},
         ink);
    poly(b,
         {p(-8, 5), p(8, 5), p(14, 19), p(22, 27), p(24, 50), p(36, 63), p(35, 67), p(-34, 67), p(-36, 63), p(-24, 49), p(-22, 27),
          p(-14, 18)},
         RGB{146, 83, 68});
    poly(b, {p(-13, 20), p(-5, 21), p(-11, 52), p(-20, 64), p(-33, 64), p(-23, 49), p(-21, 26)}, copper);
    stroke(b, p(-34, 65), p(33, 65), lerp(rose, cream, strike), 3.7f);
    const float light = 0.35f + 0.65f * accent(t, 0.24f, 1.8f);
    const Point reflection = p(-11, 42);
    oval(b, reflection.x, reflection.y, 11, 8, copper, 0.86f * light);
    oval(b, reflection.x, reflection.y, 8.5f, 6, rust * 0.49f, 0.89f * light);
    arc(b, reflection, 9.5f, 7.0f, 2.67f, 5.45f, cream * (0.32f + 0.56f * light), 1.5f, swing);

    const Point clapper = p(12 * std::sin(second * 6.5f) * strike, 76);
    oval(b, clapper.x, clapper.y, 6, 5, rust);
    stroke(b, clapper, {clapper.x - 8, 128}, coat_light * 0.75f, 1.8f);
    traveler(b, {101, 127}, 0.60f, false, t, strike, 0.11f, strike, false);
    rain(b, {65, 66}, t, 0.29f, 0, ice, 0.66f);
}

void stairs_shot(Buffer& b, float t)
{
    const float up = progress(t, 4.8f);
    const float step = 9.0f * fract(t * 2.4f);
    boards(b, 0, 0, 128, 128, 17, RGB{70, 59, 84}, RGB{27, 23, 45});
    poly(b, {{80, 10}, {118, 10}, {118, 59}, {80, 59}}, ink);
    fill_rect(b, 84, 15, 29, 39, rose);
    traveler(b, {101, 54}, 0.48f, true, t, 0, 0.08f, progress(t - 1.18f, 0.35f), false);
    for (int i = 0; i < 9; ++i) {
        const float x = -6.0f + 12.0f * i, y = 125.0f - 8.0f * i;
        poly(b, {{x, y}, {x + 37, y}, {x + 51, y - 6}, {x + 12, y - 6}}, lerp(plum, rose, i * 0.069f));
        line(b, x, y, x + 37, y, ink, 3.7f);
    }
    traveler(b, {20 + 61 * up, 121 - 59 * up - 0.27f * step}, 1.08f - 0.17f * up, false, t, 1 - up, 0.14f, up * 0.24f);
    line(b, 9, 97, 104, 29, ink, 4.8f);
    line(b, 9, 95, 104, 27, rose * 0.82f, 1.8f);
    line(b, 18, 90, 18, 127, ink, 3.5f);
    line(b, 77, 47, 77, 86, ink, 3.1f);
}

void reach_shot(Buffer& b, float t)
{
    const float stretch = progress(t, 0.62f);
    const float answer = progress(t - 1.18f, 0.41f);
    boards(b, 0, 0, 128, 128, 13, plum, navy);
    fill_rect(b, 49, 5, 73, 110, ink);
    fill_rect(b, 54, 11, 61, 93, blue);
    oval(b, 79, 45, 28, 16, ice, 0.42f);
    rain(b, {77, 50}, t, 0.55f, 0, ice, 0.70f);
    line(b, 44, 107, 128, 107, rose, 4.7f);
    sleeve_hand(b, {27 + stretch * 12, 82 - stretch * 13}, 1.06f, -0.21f, coat_light, false, stretch);
    sleeve_hand(b, {116 - answer * 12, 37 + answer * 17}, 0.83f, -0.33f, scarf, true, answer);
    poly(b, {{118, 49}, {126, 50}, {128, 62}, {109, 67 + 7 * std::sin(t * 3.2f)}, {113, 56}}, scarf * (0.66f + 0.24f * answer));
}

void sluice_shot(Buffer& b, float t)
{
    const float drop = progress(t + 0.12f, 0.62f);
    const float slip = progress(t - 1.18f, 0.80f);
    paper(b, RGB{22, 44, 59}, RGB{62, 122, 103}, t, -0.22f);
    water(b, {67, 25}, 99, t, ice, 0.51f, false);
    sleeve_hand(b, {16, 95 - 22 * drop}, 1.02f, -0.30f, coat_light, false, 1);
    fill_rect(b, 10, 0, 8, 128, ink);
    fill_rect(b, 115, 0, 9, 128, ink);
    const float edge = 2 + 77 * drop;
    for (int i = 0; i < 7; ++i) {
        const float x = 20 + i * 15.0f;
        line(b, x, 0, x, edge, ink, 6.0f);
        line(b, x - 1, 0, x - 1, edge, blue * 0.68f, 1.7f);
        poly(b, {{x - 3, edge - 2}, {x + 3, edge - 2}, {x, edge + 6}}, soot);
    }
    line(b, 15, edge - 5, 115, edge - 5, soot, 6.8f);
    line(b, 17, edge - 7, 115, edge - 7, blue * 0.61f, 1.7f);
    sleeve_hand(b, {112 - 5 * slip, 58 + 75 * slip}, 0.88f, 0.54f - 0.27f * slip, scarf, true, 1 - slip);
    const float ribbon = 19 * std::sin(t * 4.1f) * slip;
    poly(b,
         {{98, 70 + 54 * slip}, {122, 69 + 57 * slip}, {121, 76 + 58 * slip}, {88 + ribbon, 92 + 41 * slip}, {84 + ribbon, 84 + 42 * slip}},
         scarf * 0.86f);
    wake(b, {88, 105}, t - 1.70f, ice, 0.23f);
}

void loose_scarf(Buffer& b, Point center, float z, float tilt, float t, float light)
{
    const Camera pose{0, 0, z, tilt, center.x, center.y, 0, 0};
    const auto p = [&](float x, float y) {
        const auto [sx, sy] = pose.to_screen(x, y);
        return Point{sx, sy};
    };
    const float curl = 5.0f * std::sin(t * 3.6f);
    poly(b,
         {p(-24, -4 + curl), p(-12, -9), p(0, -6), p(12, -6 - curl), p(23, -10 - curl), p(21, 1 - curl), p(10, 4 - curl), p(0, 3),
          p(-11, 2), p(-23, 7 + curl)},
         scarf * light);
    stroke(b, p(-23, -3 + curl), p(-10, -7), ice * light, 1.8f * z);
    stroke(b, p(2, 1), p(19, -1 - curl), blue * light, 1.7f * z);
}

void canal_drop(Buffer& b, float t)
{
    const float fall = progress(t + 0.10f, 0.93f);
    paper(b, RGB{22, 38, 63}, RGB{56, 83, 106}, t);
    water(b, {88, 52}, 66, t, ice, 0.83f, false);
    poly(b, {{0, 33}, {49, 28}, {62, 49}, {52, 69}, {0, 99}}, soot);
    line(b, 0, 53, 56, 40, rose, 2.1f);
    for (int i = 0; i < 5; ++i) {
        const float y = 58 + i * 7.0f;
        line(b, 0, y, 49 - i * 10, y - 10, blue * 0.69f, 1.3f);
    }
    const Point drop{80 + 14 * fall, 47 + 55 * fall};
    traveler(b, {24, 53}, 0.74f, false, t, 0, 0.21f, 0.74f);
    if (fall < 0.96f)
        traveler(b, drop, 0.64f - 0.11f * fall, true, t, 0, -0.46f * fall, 0.62f, false);
    const float wash = progress(t - 0.78f, 1.62f);
    if (wash > 0)
        loose_scarf(b, {89 + 12 * wash, 99 + 15 * wash}, 0.59f, 0.37f, t, 0.77f);
    wake(b, {93, 101}, t - 0.72f, ice, 0.33f);
    // The grating sits in front of the window and over the spillway.
    fill_rect(b, 52, 0, 67, 8, ink);
    for (int i = 0; i < 6; ++i) {
        const float x = 55 + i * 12.0f;
        line(b, x, 0, x - 5, 63, ink, 4.8f);
        line(b, x - 1, 8, x - 5, 63, blue * 0.77f, 1.3f);
    }
    line(b, 47, 64, 116, 64, soot, 6);
    rain(b, {89, 84}, t, 0.35f, 0, ice, 0.7f);
}

void dive_shot(Buffer& b, float t, float drive)
{
    const float jump = progress(t - 1.05f, 1.52f);
    const float push = progress(t - 3.0f, 4.0f);
    const Point pool{79 - 16 * push, 94 - 8 * push};
    const float radius = 23 + 53 * push;
    paper(b, navy, RGB{85, 78, 105}, t, -0.18f);
    water(b, pool, 61 - 19 * push, t, copper, 0.79f, false);
    poly(b, {{0, 69}, {38 - 42 * push, 61}, {51 - 45 * push, 72}, {38 - 42 * push, 88}, {0, 112}}, soot);
    line(b, 0, 69, 39 - 43 * push, 61, copper * 0.80f, 2.7f);
    oval(b, pool.x, pool.y, radius, 0.34f * radius, RGB{11, 24, 41});
    arc(b, pool, radius, 0.34f * radius, 0, Tau, ice * 0.7f, 1.8f);
    wake(b, pool, t - 2.16f, cream, 0.34f);
    for (int i = 0; i < 4; ++i) {
        const float r = radius * (1.0f - i * 0.16f);
        const float a = t * 1.83f + i * 2.1f;
        arc(b, pool, r, r * 0.31f, a, a + 1.91f, lerp(copper, rose, i * 0.23f) * (0.64f + drive * 0.27f), 1.5f);
    }
    if (jump < 0.97f)
        traveler(b, {31 + 34 * jump, 67 + 42 * jump}, 0.90f - jump * 0.28f, false, t, 0, 0.14f + jump * 1.06f, 0.15f + jump * 0.82f);
    const float drift = progress(t, 4.6f);
    loose_scarf(b, {pool.x + 11.0f - 12.0f * drift, pool.y - 3 + 3 * std::sin(t * 2.8f)}, 0.68f - 0.26f * push, -0.48f + 1.0f * drift, t,
                0.84f - 0.30f * push);
}

void underwater_shot(Buffer& b, float song_time, int part)
{
    const float t = song_time - 206.32f;
    const float bow = progress(t, 0.73f);
    const float release = progress(song_time - 208.87f, 0.54f);
    const float lose = progress(song_time - 211.29f, 1.33f);
    const float turn = progress(song_time - 211.6f, 0.68f);
    paper(b, RGB{22, 63, 91}, RGB{10, 27, 44}, t, -0.20f);
    for (int i = 0; i < 5; ++i) {
        const float x = 8.0f + i * 23.0f + 4.0f * std::sin(t + i);
        poly(b, {{x, 0}, {x + 7, 0}, {x - 11, 108}, {x - 25, 122}}, RGB{27, 61, 79} * (0.83f + 0.16f * grit(i, 2)));
    }
    if (part != 1) {
        const float scale = part == 0 ? 1.08f : 0.86f;
        const float x = part == 0 ? 51 - bow * 10 : 41 + turn * 6;
        const float y = part == 0 ? 78 + bow * 14 : 106 - turn * 14;
        const float tilt = part == 0 ? 0.23f * bow : 0.18f - 0.62f * turn;
        portrait(b, x, y, scale, lerp(blue, rose, 0.70f), 0.04f + 0.075f * bow, 0.0f, tilt, 0.42f + 0.58f * turn);
        const Camera hood{0, 0, scale, tilt, x, y, 0, 0};
        const auto p = [&](float px, float py) {
            const auto [sx, sy] = hood.to_screen(px, py);
            return Point{sx, sy};
        };
        poly(b, {p(-36, -25), p(-25, -49), p(7, -54), p(20, -49), p(-20, -37), p(-30, 3)}, coat * 0.77f);
        stroke(b, p(-28, -34), p(-11, -47), coat_light * 0.67f, 2.5f);
    }
    if (part == 0)
        porcelain(b, {99, 104}, 0.58f, -0.31f, 0.40f);
    if (part == 1) {
        sleeve_hand(b, {26, 55 - release * 8}, 1.18f, 0.17f - release * 0.30f, coat_light * 0.73f, false, release);
        porcelain(b, {72 + 15 * release, 60 + 22 * release + 12 * progress(t - 3.1f, 1.8f)}, 0.86f - 0.07f * release,
                  0.08f + 0.38f * release, 1 - release);
    }
    if (part == 2) {
        if (lose < 0.99f)
            porcelain(b, {91 + 6 * lose, 92 + 58 * lose}, 0.60f - 0.32f * lose, 0.36f + lose * 0.5f, 0);
        const float y = 31 + 3 * std::sin(t * 2.5f) - turn * 10;
        poly(b, {{93, y}, {107, y - 6}, {112, y - 2}, {99, y + 7}, {85, y + 6 - turn * 3}}, scarf * (0.68f + turn * 0.30f));
        line(b, 98, y + 3, 108, y - 4, ice * turn, 1.8f);
        for (int i = 0; i < 13; ++i) {
            const float ox = 56 + hash(i * 83u) * 70;
            const float oy = 77 + hash(i * 63u) * 42;
            if (grit(i, 17) > lose)
                line(b, ox, oy, ox + 7, oy + 2, blue * 0.56f, 1.7f);
        }
    }
    for (int i = 0; i < 28; ++i) {
        const float x = 53 + hash(i * 47u) * 45;
        const float y = 108 - 128 * fract(hash(i * 17u) + t * (0.19f + hash(i * 23u) * 0.10f));
        const float r = 0.8f + 1.7f * hash(i * 13u);
        oval(b, x + 3 * std::sin(y * 0.13f + i), y, r, r, ice, 0.22f + 0.48f * release);
    }
}

// Crop the submerged bodies at the waterline and connect the arms to their shoulders.
void swimmer(Buffer& b, Point shoulder, Point fingers, float z, bool child, float t)
{
    const float dir = child ? -1.0f : 1.0f;
    const auto p = [&](float x, float y) { return Point{shoulder.x + dir * x * z, shoulder.y + y * z}; };
    const RGB cloth = child ? blue : coat;
    const RGB highlight = child ? scarf : coat_light;
    const Point head = p(-4, -13);
    oval(b, head.x, head.y, 10.2f * z, 11.6f * z, ink);
    oval(b, head.x, head.y - 0.6f, 8.6f * z, 9.2f * z, child ? RGB{78, 50, 56} : cloth);
    const Point face = p(0, -13);
    oval(b, face.x, face.y, 5.4f * z, 6.7f * z, rose);
    stroke(b, p(0, -15), p(4, -15), ink, 1.6f * z);
    poly(b, {p(-8, -6), p(2, -4), p(5, 4), p(-4, 17), p(-17, 18), p(-17, 7)}, cloth);
    const Point elbow{std::lerp(shoulder.x, fingers.x, 0.54f), std::lerp(shoulder.y, fingers.y, 0.54f) + 3.2f * z};
    const Point cuff{std::lerp(shoulder.x, fingers.x, 0.82f), std::lerp(shoulder.y, fingers.y, 0.82f) + 2.0f * z};
    stroke(b, shoulder, elbow, ink, 10.0f * z);
    stroke(b, shoulder, elbow, highlight * 0.76f, 7.5f * z);
    stroke(b, elbow, cuff, highlight, 6.3f * z);
    stroke(b, cuff, fingers, rose, 4.6f * z);
    const auto neck = p(-4, -5);
    if (child) {
        const auto tail = p(-23, -1.5f + 2.5f * std::sin(t * 6.2f));
        stroke(b, neck, tail, scarf, 4.1f * z);
        stroke(b, p(0, -5), p(-8, -3), ice, 2.0f * z);
    }
}

void rescue_shot(Buffer& b, float t, float second)
{
    const float swim = progress(t, 1.07f);
    const float grip = progress(second, 0.45f);
    const float bob = std::sin(t * 4.4f) * 2.5f;
    paper(b, RGB{66, 66, 106}, RGB{162, 116, 113}, t, -0.41f);
    const float horizon = 50 + 4 * grip;
    water(b, {64, 46}, horizon, t, ice, 0.64f, true);
    swimmer(b, {27 + 8 * swim, 77 + bob}, {41 + 12 * swim + 11 * grip, 75 + bob * (1 - grip)}, 1.33f, false, t);
    swimmer(b, {105 - 10 * grip, 79 - 0.38f * bob}, {88 - 24 * grip, 74 - 0.38f * bob * (1 - grip)}, 1.06f, true, t);
    const float wash = accent(second, 0.38f, 1.03f);
    poly(b, {{0, 95}, {25, 92 + bob}, {47, 96 - 7 * wash}, {70, 95 - 12 * wash}, {98, 93 - bob}, {128, 96}, {128, 128}, {0, 128}},
         RGB{28, 62, 92});
    for (int i = 0; i < 17; ++i) {
        const auto seed = static_cast<uint32_t>(i) * 91u;
        const float z = hash(seed + 26u);
        const float y = 93 + z * 34.0f - 15.0f * wash * (1 - z);
        const float x = 170 * fract(hash(seed + 11u) + t * (0.18f + z * 0.11f)) - 21.0f;
        const float length = 11 + z * 16 + 34 * wash * (1 - z);
        line(b, x, y, x + length, y - 1.0f, lerp(blue, ice, (0.32f + z * 0.29f + 0.33f * wash)), 0.9f + 1.0f * z);
    }
}

void pier_shot(Buffer& b, float t, float second, bool top)
{
    const float climb = top ? progress(t, 1.13f) : progress(second, 1.20f);
    if (top) {
        paper(b, navy, RGB{131, 117, 133}, t, -0.12f);
        water(b, {79, 48}, 50, t, rose, 0.39f, true);
        poly(b, {{37, 65}, {85, 65}, {124, 128}, {0, 128}}, soot);
        for (int i = 0; i < 12; ++i) {
            const float y = 65 + i * i * 0.54f;
            const float widen = (y - 65) * 0.66f;
            line(b, 39 - widen, y, 83 + widen, y, rose * 0.76f, 1.8f);
        }
        const float adult = progress(t - 0.55f, 1.14f);
        traveler(b, {53 - 2 * adult, 168 - 77 * adult}, 1.03f - 0.32f * adult, false, t, adult, 0.24f - 0.11f * adult, 0.30f * (1 - adult),
                 false);
        traveler(b, {68 + 12 * climb, 143 - 65 * climb}, 0.85f - 0.32f * climb, true, t, 0.52f * climb, 0.33f - 0.18f * climb,
                 0.33f * (1 - climb));
        if (climb < 0.97f) {
            const float grab = progress(t, 0.25f);
            sleeve_hand(b, {78 + 48 * climb, 143 - 23 * grab + 29 * climb}, 0.62f, -1.05f - climb * 0.42f, scarf, false,
                        0.82f - 0.65f * grab);
        }
        line(b, 1, 91, 40, 52, blue * 0.68f, 3.1f);
        line(b, 82, 52, 126, 89, blue * 0.75f, 3.1f);
        line(b, 22, 68, 22, 99, ink, 2.6f);
        line(b, 104, 69, 104, 101, ink, 2.6f);
        return;
    }
    const float glint = accent(t + 0.05f, 0.29f, 1.05f);
    paper(b, plum, rose, t);
    const Point sun{101, 41};
    eclipse(b, sun, 9.8f, t, copper, glint * 0.55f);
    water(b, sun, 66, t, copper, 0.53f + 0.5f * glint, true);
    poly(b, {{0, 0}, {128, 0}, {128, 18}, {0, 50}}, soot);
    line(b, 0, 48, 128, 18, copper * (0.36f + glint * 0.57f), 2.5f);
    for (int i = 0; i < 4; ++i) {
        const float x = i * 36.0f;
        line(b, x, 42 - i * 7.0f, x - 6, 95 + (4 - i) * 7.0f, ink, 9 - i * 1.2f);
        line(b, x + 3, 49 - i * 7.0f, x - 2, 96 + (4 - i) * 7.0f, rust, 2.2f);
    }
    line(b, 51, 30, 43, 107, soot, 4.6f);
    line(b, 78, 25, 77, 106, soot, 4.6f);
    for (int i = 0; i < 7; ++i) {
        const float y = 38 + i * 10.0f;
        line(b, 50 - i * 0.9f, y, 77, y - 4, rose * 0.74f, 2.3f);
    }
    traveler(b, {32, 132}, 0.71f, false, t, 0, 0.13f, climb * 0.95f);
    traveler(b, {65, 110 - 53 * climb}, 0.77f, true, t, 0.81f * accent(second, 0.22f, 1.50f), 0.18f, 0.68f);
}

void ebb_shot(Buffer& b, float t, float second)
{
    const float clear = progress(t, 0.90f);
    const float foam = progress(second, 1.18f);
    const float level = 69 + 26 * clear + 28 * foam;
    paper(b, RGB{54, 59, 94}, RGB{152, 122, 127}, t, -0.15f);
    poly(b, {{0, 87}, {28, 72}, {51, 78}, {67, 73}, {105, 74}, {128, 85}, {128, 128}, {0, 128}}, RGB{74, 84, 105});
    poly(b, {{58, 76}, {70, 76}, {113, 128}, {19, 128}}, RGB{105, 98, 105});
    line(b, 58, 76, 19, 128, rose * 0.77f, 2.1f);
    line(b, 70, 76, 113, 128, blue * 0.81f, 2.1f);
    rooftop(b, 25, 75, 0.67f, plum * 1.20f, 0.15f);
    rooftop(b, 107, 80, 0.79f, plum * 1.20f, 0.15f);
    if (level < 127)
        water(b, {68, 55}, level, t, rose, 0.63f, true);
    traveler(b, {53 + 7 * clear, 127 - 17 * clear - 19 * foam}, 0.98f - 0.23f * clear, false, t, 0.84f * clear, 0.12f, 0, false);
    const float follow = progress(second + 0.02f, 0.90f);
    traveler(b, {90 - 18 * follow, 123 - 17 * follow}, 0.72f, true, t, 0.87f * follow, 0.09f, 0.1f, false);
    if (level < 127)
        line(b, 0, level, 127, level - 3, ice * 0.82f, 2.0f);
}

void lamp(Buffer& b, Point c, float z, float t, float flame)
{
    const auto p = [&](float x, float y) { return Point{c.x + x * z, c.y + y * z}; };
    if (flame > 0) {
        oval(b, c.x, c.y - 20 * z, 32 * z, 27 * z, copper, 0.37f * flame);
        oval(b, c.x, c.y - 18 * z, 15 * z, 19 * z, cream, 0.48f * flame);
    }
    poly(b, {p(-14, 0), p(-11, -7), p(-5, -9), p(5, -9), p(13, -5), p(15, 0), p(12, 5), p(-13, 5)}, soot);
    stroke(b, p(-12, -1), p(12, -1), lerp(rust, copper, flame), 3 * z);
    stroke(b, p(-7, -9), p(-9, -28), lerp(blue, rose, flame), 1.4f * z);
    stroke(b, p(7, -9), p(9, -28), lerp(blue, rose, flame), 1.4f * z);
    stroke(b, p(-9, -28), p(9, -28), ink, 2.7f * z);
    if (flame > 0) {
        const float drift = std::sin(t * 13.0f) * 2.0f;
        poly(b, {p(-4, -11), p(-4, -17), p(drift, -17 - 8 * flame), p(5 + drift * 0.6f, -16), p(3, -11)}, cream * (0.71f + 0.29f * flame));
    }
}

void room(Buffer& b, float t, float glow)
{
    boards(b, 0, 0, 128, 128, 12, lerp(RGB{70, 61, 79}, RGB{128, 68, 59}, glow), soot);
    fill_rect(b, 78, 13, 40, 50, ink);
    fill_rect(b, 83, 18, 30, 39, RGB{68, 104, 137});
    line(b, 98, 18, 98, 57, navy, 2.1f);
    line(b, 83, 37, 113, 37, navy, 2.1f);
    for (int i = 0; i < 9; ++i) {
        const float x = 85 + hash(i * 17u) * 27;
        const float y = 18 + 34 * fract(hash(i * 57u) + t * 0.55f);
        line(b, x, y, x + 1, y + 4, ice * 0.48f, 0.8f);
    }
    fill_rect(b, 0, 102, 128, 26, RGB{52, 44, 56});
    line(b, 0, 101, 128, 101, ink, 3);
    oval(b, 61, 75, 65, 43, copper, 0.20f * glow);
}

void home_shot(Buffer& b, float t)
{
    const float shake = accent(t + 0.08f, 0.18f, 1.30f);
    const float place = progress(t - 1.18f, 0.73f);
    room(b, t, 0.16f + 0.28f * place);
    traveler(b, {29, 119}, 1.55f, false, t, 0, 0.09f, 0.46f + 0.30f * place);
    traveler(b, {94 + 3.8f * shake * std::sin(15 * t), 122}, 1.20f, true, t, shake * 0.36f, shake * 0.16f, 0.39f, false);
    poly(b, {{39, 84}, {84, 82}, {98, 94}, {33, 99}}, RGB{111, 77, 72});
    line(b, 34, 98, 97, 94, rust, 4.1f);
    line(b, 39, 100, 39, 127, soot, 5.2f);
    line(b, 92, 96, 93, 125, soot, 5.2f);
    lamp(b, {57 + 8 * place, 82 + 7 * place}, 0.86f, t, 0.0f);
    for (int i = 0; i < 15; ++i) {
        const float u = hash(i * 37u), age = t - hash(i * 47u) * 0.57f;
        if (age > 0 && age < 1.3f)
            b.splat(88 + (u - 0.69f) * age * 50, 77 - age * 19 + age * age * 40, ice * (1 - age * 0.65f));
    }
}

void wick_shot(Buffer& b, float t)
{
    const float try_wick = progress(t, 0.52f);
    const float shield = progress(t - 1.18f, 0.38f);
    const float flare = progress(t - 1.50f, 0.42f);
    paper(b, lerp(navy, plum, flare), lerp(plum, rust, flare), t);
    boards(b, 0, 97, 128, 128, 9, lerp(plum, rose, flare * 0.76f), soot);
    lamp(b, {64, 96}, 2.0f, t, flare + 0.19f * accent(t - 0.34f, 0.20f, 0.38f));
    sleeve_hand(b, {21 + 12 * try_wick - 10 * flare, 76 - 21 * try_wick}, 0.9f, 0.06f, coat_light, false, 0.40f);
    sleeve_hand(b, {121 - 23 * shield, 63 - 13 * shield}, 1.11f, -0.52f, scarf, true, shield);
}

void repair_shot(Buffer& b, float t)
{
    const float raise = progress(t, 0.74f);
    const float catch_edge = progress(t - 1.18f, 0.48f);
    boards(b, 0, 0, 128, 128, 12, plum, navy);
    fill_rect(b, 23, 12, 84, 89, ink);
    fill_rect(b, 28, 17, 74, 82, RGB{204, 139, 94});
    oval(b, 70, 61, 32, 31, cream, 0.37f);
    line(b, 63, 17, 63, 99, rust, 3.6f);
    line(b, 28, 51, 103, 51, rust, 3.6f);
    const float y = 76 - 59 * raise;
    const float tilt = (1 - catch_edge) * 16;
    poly(b, {{35, y}, {94, y + tilt}, {94, y + tilt + 75}, {35, y + 75}}, soot);
    for (int i = 1; i < 10; ++i) {
        const float yy = y + i * 7.3f;
        line(b, 38, yy, 91, yy + tilt, lerp(RGB{72, 81, 103}, rose, i * 0.046f), 4.9f);
    }
    line(b, 29, 99, 106, 99, copper * 0.78f, 3.1f);
    sleeve_hand(b, {7, 114 - 50 * raise}, 0.87f, -0.35f, coat_light, false, 0.58f);
    sleeve_hand(b, {133 - 15 * catch_edge, 117 - 46 * catch_edge}, 0.82f, 0.42f, scarf, true, catch_edge);
}

void rest_shot(Buffer& b, float t)
{
    const float sit = progress(t, 0.86f);
    const float lower = progress(t - 1.18f, 0.66f);
    room(b, t, 0.91f);
    traveler(b, {93, 122 - 8 * sit}, 1.65f, true, t, 0, -0.16f * sit, 0, false);
    poly(b, {{60, 83}, {100, 87}, {120, 115}, {94, 123}, {54, 111}}, blue);
    poly(b, {{63, 83}, {99, 86}, {110, 93}, {66, 104}, {54, 97}}, scarf * 0.74f);
    line(b, 59, 97, 111, 91, ice * 0.55f, 1.75f);
    portrait(b, 33 + 2 * lower, 89 - 3 * lower, 0.77f, lerp(rose, cream, 0.18f), 0, 0.10f);
    const float hood = lower * 38;
    poly(b,
         {{12, 77 + hood},
          {11 - 7 * lower, 65 + hood},
          {25 - 9 * lower, 49 + hood},
          {45 - 22 * lower, 50 + hood},
          {56 - 21 * lower, 59 + hood},
          {24 - 8 * lower, 59 + hood},
          {18, 74 + hood}},
         coat * (0.80f - 0.35f * lower));
    if (lower > 0.64f)
        line(b, 22, 60, 42, 57, rose * 0.50f, 1.8f);
}

void shared_window(Buffer& b, float t)
{
    const float approach = progress(t, 5.0f);
    const int left = static_cast<int>(22 + 7 * approach);
    const int top = static_cast<int>(12 + 4 * approach);
    const int right = 128 - left;
    boards(b, 0, 0, 128, 128, 11, RGB{83, 79, 105}, RGB{49, 47, 68});
    fill_rect(b, left - 4, top - 4, right - left + 8, 93, ink);
    fill_rect(b, left, top, right - left, 83, RGB{218, 136, 89});
    const float approach_window = progress(t, 0.70f);
    const float lean = progress(t - 0.55f, 1.09f);
    oval(b, 69, 50, 24, 24, cream, 0.48f + 0.035f * std::sin(t * 8.2f));
    traveler(b, {left + 11.0f + 7.0f * approach_window, top + 81.0f}, 1.05f, false, t, accent(t, 0.24f, 0.66f), 0.04f, 0.04f + 0.34f * lean,
             true, false);
    traveler(b, {right - 12.0f - 5.0f * lean, top + 82.0f}, 0.83f, true, t, accent(t - 0.44f, 0.20f, 0.71f), 0.04f + 0.07f * lean,
             0.08f + 0.11f * lean, false);
    fill_rect(b, 62, top, 4, 83, soot);
    fill_rect(b, left, top + 38, right - left, 4, soot);
    line(b, left - 6, top + 85, right + 6, top + 85, rose, 3.9f);
    for (int i = 0; i < 22; ++i) {
        const auto seed = static_cast<uint32_t>(i) * 101u;
        const float z = hash(seed + 11u);
        const float x = left - 9 + (right - left + 18) * hash(seed);
        const float y = 125.0f * fract(hash(seed + 2u) + (0.15f + z * 0.17f) * t);
        line(b, x, y, x + 0.9f, y + 3 + z * 5, ice * (0.37f + z * 0.35f) * (1 - 0.52f * approach), 0.9f);
    }
}

void flooded_refrain(Buffer& b, const Edit& entry, const EclipsePose& pose, float t, float drive)
{
    const int place = entry.variation;
    const bool sea = place == 4;
    const bool surface = place == 3;
    const float horizon = surface ? 69.0f : sea ? 75.0f : 69.0f - pose.approach * 13.0f;
    paper(b, surface ? navy : plum, surface ? rose : rust, t, -0.09f);
    for (int i = 0; i < 6; ++i) {
        const float age = fract(hash(i * 19u) + t * 0.018f * (i + 1));
        oval(b, age * 186 - 30, 55.0f + hash(i * 41u) * 32.0f, 34 + hash(i * 54u) * 29, 3.8f + i * 0.59f, rose, 0.12f + 0.035f * i);
    }
    eclipse(b, pose.center, pose.radius, t, copper, pose.flare + drive * 0.52f, pose.cover);
    water(b, pose.center, horizon, t, copper, 0.35f + pose.approach * 0.75f, true);
    if (place == 1) {
        const float submerge = pose.approach * 18;
        rooftop(b, 86, 78 + submerge, 0.44f, plum * 1.25f, pose.flare);
        rooftop(b, 29, 93 + submerge, 0.74f, plum * 1.25f, pose.flare);
        rooftop(b, 110, 117 + submerge, 1.19f, plum * 1.25f, pose.flare);
    }
    if (place == 2) {
        rooftop(b, 5, 85, 0.65f, plum, pose.flare);
        rooftop(b, 128, 113, 1.2f, plum * 1.18f, pose.flare);
        const float cross = progress(t - entry.cue, 2.26f);
        shutter_raft(b, {33 + cross * 45, 98 - cross * 16}, 0.58f, t);
    }
    if (surface) {
        const float rise = progress(t - 217.36f, 0.60f);
        sleeve_hand(b, {40, 118 - 24 * rise}, 0.64f, -1.12f, coat_light, false, rise);
        line(b, 29, 107 - 9 * rise, 62, 107 - 9 * rise, ice, 1.6f);
    }
    if (sea) {
        poly(b, {{0, 100}, {26, 91}, {78, 93}, {108, 104}, {128, 128}, {0, 128}}, soot);
        line(b, 3, 100, 26, 91, copper * 0.63f, 1.6f);
        traveler(b, {40, 102}, 0.62f, false, t, 0, 0.03f, pose.flare * 0.58f);
        traveler(b, {83, 106}, 0.50f, true, t, 0, 0.08f, pose.flare * 0.75f, false);
    }
    rain(b, pose.center, t, sea ? 0.10f : 0.31f + 0.3f * pose.approach, 0.0f, blue, 0.43f);
}

void falling_coat(Buffer& b, Point center, float z, float tilt)
{
    const Camera pose{0, 0, z, tilt, center.x, center.y, 0, 0};
    const auto p = [&](float x, float y) {
        const auto [sx, sy] = pose.to_screen(x, y);
        return Point{sx, sy};
    };
    stroke(b, p(-4, 17), p(-15, 39), soot, z * 7.5f);
    stroke(b, p(4, 15), p(10, 36), ink, z * 8.0f);
    poly(b, {p(-10, -9), p(7, -13), p(12, 10), p(8, 24), p(-9, 23), p(-14, 8)}, coat);
    stroke(b, p(-10, -4), p(-24, -23), coat_light, z * 5.9f);
    stroke(b, p(6, -8), p(20, -25), coat_light, z * 5.6f);
    const Point head = p(1, -18), face = p(4, -19);
    oval(b, head.x, head.y, z * 9.7f, z * 10.1f, soot);
    oval(b, head.x, head.y, z * 8.3f, z * 8.3f, coat);
    oval(b, face.x, face.y, z * 4.5f, z * 4.8f, rose);
    stroke(b, p(-7, -8), p(-12, 16), coat_light, z * 2.1f);
}

void solo_shot(Buffer& b, float local, int part, const SongFrame& frame)
{
    const float beat = 1.0f - frame.beat.phase;
    const float sustain = 0.36f + frame.energy * 0.35f + std::max(frame.snare, frame.kick) * 0.26f;
    const float sweep = frame.beat.bar_phase * Tau;
    const float t = local;
    const Point c{64 + 15.0f * std::sin(sweep + part * 0.61f), 62 + 10.0f * std::cos(sweep)};
    if (part == 0) {
        field(b, camera(c.x, c.y, 1.0f + progress(t, 4.7f) * 0.49f, 0.19f * t), [&](float x, float y, float grain) {
            const float r = len(x - 64, y - 64);
            const float a = std::atan2(y - 64, x - 64);
            const float spiral = a * 2.0f + r * 0.17f - t * 5.2f;
            const float streak = std::pow(std::max(0.0f, std::sin(spiral)), 5.0f);
            RGB col = lerp(ink, plum, 0.30f + 0.35f * std::sin(spiral - 0.8f));
            col = col + lerp(copper, ice, 0.44f + 0.39f * std::sin(r * 0.051f + a)) * streak * sustain;
            return col * (0.72f + 0.31f * smoothstep(2, 27, r) + grain * 0.15f);
        });
    }
    else if (part == 1 || part == 4) {
        const auto cam = camera(62 + 9.0f * std::sin(t * 0.71f), 64, 1.0f + 0.21f * progress(t, 4.8f), 0.21f + part * 0.17f);
        field(b, cam, [&](float x, float y, float grain) {
            const float bend = y + 14.0f * std::sin(x * 0.07f - t * 0.83f) + 5.0f * std::sin(x * 0.19f + t * 2.6f);
            const float levels = fract(bend / (part == 4 ? 24.0f : 15.0f) + 0.35f * std::sin(y * 0.07f + x * 0.051f));
            const float fault = std::abs(bend - 64.0f - 5.0f * std::sin(x * 0.25f + t * 4.2f));
            const float cracks = smoothstep(0.80f, 1.0f, levels) * smoothstep(0.24f, 0.75f, std::sin(x * 0.16f - bend * 0.14f + t * 3.4f));
            RGB color = lerp(plum, rust, std::floor(levels * 4.0f) * 0.3f);
            color = color + lerp(copper, ice, part == 4 ? 0.61f : 0.17f) * (cracks * 0.87f + sustain * smoothstep(14, 0, fault));
            if (fault < 1.6f + beat * 1.2f)
                color = color + cream * 0.52f;
            return color * (0.82f + grain * 0.29f);
        });
    }
    else if (part == 2) {
        paper(b, navy, plum, t, 0.76f);
        for (int i = 0; i < 12; ++i) {
            const float a = t * (0.73f + i * 0.038f) + i * 0.52f;
            const float r = 29.0f + (i % 5) * 14 + beat * 4.0f;
            const RGB color = lerp(copper, ice, (i % 7) / 6.0f) * (0.56f + sustain * 0.56f);
            arc(b, c, r, r * (0.29f + (i % 4) * 0.09f), a, a + Pi * (0.86f + 0.19f * (i % 3)), color, 1.5f + beat, a * 0.66f);
        }
    }
    else if (part == 3) {
        paper(b, soot, navy, t, 0.51f);
        for (int i = 0; i < 31; ++i) {
            const float z = hash(i * 19u), a = t * (0.45f + z * 0.82f) + hash(i * 43u) * Tau;
            const float radius = 10 + z * 69 + beat * 5, size = 1.0f + z * z * 24;
            const float x = c.x + std::cos(a) * radius, y = c.y + std::sin(a) * radius * 0.73f;
            const RGB hot = lerp(copper, violet, std::sin(i * 2.0f + t * 2.0f) * 0.5f + 0.5f);
            poly(b,
                 {{x, y - size},
                  {x + size * 0.89f, y - size * 0.43f},
                  {x + size * 0.33f, y + size * 0.53f},
                  {x - size * 0.54f, y + size * 0.19f}},
                 ink);
            line(b, x, y - size, x + size * .87f, y - size * 0.43f, hot * (0.69f + sustain * 0.44f), 1.0f + z * 2.1f);
            line(b, x + size * .88f, y - size * 0.43f, x + size * .33f, y + size * .53f, ice * 0.53f, 1.0f + z);
        }
    }
    else {
        const bool calm = part == 6;
        const float horizon = calm ? 63.0f : 33.0f + 30.0f * progress(t, 4.3f);
        paper(b, navy, calm ? blue : plum, t, -0.10f);
        if (!calm) {
            for (int i = 0; i < 63; ++i) {
                const float z = hash(i * 43u);
                const float x = 128 * hash(i * 21u);
                const float t0 = fract(hash(i * 53u) + t * (0.45f + z * 0.69f));
                const float y = t0 * horizon;
                line(b, x, y, x + 15 * (1 - t0), y - 6.0f - z * 29, lerp(copper, ice, z) * (0.39f + sustain * 0.6f), 0.75f + z * 0.81f);
            }
        }
        water(b, c, horizon, t, ice, calm ? 0.19f : 0.72f, false);
        oval(b, 64, horizon, 28.0f + 19.0f * beat, 0.75f + 1.1f * beat, ice, 0.50f + sustain * 0.33f);
        if (calm)
            dust(b, t, ice, 39, 1.17f, true);
    }
    if (part == 0) {
        const float sink = progress(t, 3.1f);
        const Point diver{std::lerp(81.0f, 55.0f, sink) + 7.0f * std::sin(t * 2.7f), std::lerp(21.0f, 69.0f, sink)};
        if (sink < 0.99f)
            falling_coat(b, diver, 1.24f - 1.15f * sink, 2.05f + 2.40f * sink);
    }
    if (part == 3) {
        const float drift = progress(t, 3.08f);
        const Camera frame_pane{0, 0, 0.87f - 0.54f * drift, 0.3f + drift * 1.15f, 145 - 137 * drift, 57 + 31 * drift, 0, 0};
        const auto p = [&](float x, float y) {
            const auto [sx, sy] = frame_pane.to_screen(x, y);
            return Point{sx, sy};
        };
        poly(b, {p(-24, -28), p(24, -28), p(24, 28), p(-24, 28)}, navy);
        poly(b, {p(-20, -24), p(20, -24), p(20, 24), p(-20, 24)}, blue);
        stroke(b, p(-1, -24), p(-1, 24), ink, 3.0f);
        stroke(b, p(-20, -2), p(20, -2), ink, 3.0f);
        stroke(b, p(-21, -25), p(21, -25), cream * 0.65f, 1.7f);
    }
    if (part == 0 || part == 5) {
        const float drift = progress(t, 4.3f);
        const Point ribbon{part == 0 ? 140 - 80 * drift : 37 + 68 * drift, part == 0 ? 46 + 18 * drift : 70 + 18 * drift};
        loose_scarf(b, ribbon, 0.60f - 0.27f * drift, -0.45f + 2.0f * drift, t, 0.83f - 0.28f * drift);
    }
    if (part < 6)
        rain(b, c, frame.t, 0.27f + 0.28f * sustain, 0.67f, lerp(violet, ice, 0.64f), std::sin(t * 3.0f));
}

}  // namespace

BlackHoleSunScene::BlackHoleSunScene()
    : SongScene({"song_black_hole_sun", "Soundgarden", "Black Hole Sun", {"2EoOZnxNgtmZaD8uUmz2nD"}, song_seconds}, make_storyboard(),
                make_shots())
{
}

void BlackHoleSunScene::initialize(int width, int height)
{
    SongScene::initialize(width, height);
    if (width != stage_size || height != stage_size)
        stage_.resize(stage_size, stage_size);
    build_street();
}

void BlackHoleSunScene::describe(Scenes::SceneDescriptor& descriptor) const
{
    descriptor.family = "eclipse";
    descriptor.intensity = 0.76f;
    descriptor.motion = 0.82f;
    descriptor.performance_cost = 0.60f;
}

void BlackHoleSunScene::build_street()
{
    street_.resize(stage_size * stage_size);

    // Rasterize the tree silhouettes once, then color their ink with the street.
    std::vector<float> branches(128 * 128 * 3);
    const Environment::Surface trees{branches.data(), 128, 128};
    Environment::Look winter;
    winter.winter = 1.0f;
    winter.summer = 0.0f;
    Environment::paint_tree(trees, winter, 40, 100, 28, 17, 0);
    Environment::paint_tree(trees, winter, 6, 112, 45, 37, 0);
    Environment::paint_tree(trees, winter, 96, 95, 19, 54, 0);

    for (int iy = 0; iy < stage_size; ++iy) {
        const float y = iy + 0.5f;
        for (int ix = 0; ix < stage_size; ++ix) {
            const float x = ix + 0.5f;
            const float grain = hash(static_cast<uint32_t>(iy * stage_size + ix));
            const float cloud = std::sin(y * 0.23f + x * 0.027f + 0.9f * std::sin(x * 0.081f - y * 0.045f));
            const float hatching = std::max(0.0f, std::sin(y * 0.54f - x * 0.048f + cloud)) * 0.026f;
            const float sky = y / 87.0f + 0.062f * cloud + hatching + 0.023f * grain;
            const float mist = std::max(0.0f, 1.0f - std::fabs(y - 87.0f + cloud * 3.3f) / 17.0f);
            const float ridge = 79.0f + 4.7f * std::sin(x * 0.066f - 0.7f) + 2.3f * std::sin(x * 0.15f + 1.3f);
            const float hill = 86.0f + 4.3f * std::sin(x * 0.039f - 1.0f) + 0.95f * std::sin(x * 0.18f);
            const float from_lane = std::fabs(x - lane_center(y));
            const float width = lane_width(y);
            Material material = Material::Sky;
            float tone = 0.0f;
            if (y >= ridge - grain * 1.2f) {
                material = Material::Ridge;
                tone = 0.66f + 0.15f * cloud - 0.031f * (y - ridge);
            }
            if (y >= hill + 0.8f * grain) {
                material = Material::Hill;
                tone = 0.52f + 0.23f * cloud - 0.025f * (y - hill);
            }
            if (y >= 91.0f + 1.2f * std::sin(x * 0.13f)) {
                material = Material::Grass;
                const float tufts = hash(static_cast<uint32_t>((ix / 2) * 823 + iy * 91));
                tone = 0.39f - 0.009f * (y - 96) + 0.22f * grain + 0.24f * tufts * tufts;
            }
            if (y >= 87 && from_lane < width + 1.3f) {
                material = from_lane < width ? Material::Road : Material::Gutter;
                tone = 0.45f + 0.22f * cloud + grain * 0.26f - 0.25f * from_lane / (width + 1);
            }

            for (const auto& house : houses) {
                const float hw = house.width * 0.5f;
                const float hx = x - house.x;
                if (std::fabs(hx) >= hw + 2 || y > house.base + 2)
                    continue;
                const float slope = house.roof + (house.eave - house.roof) * std::fabs(hx + hw * 0.15f) / hw;
                const bool body = y > house.eave - 2 && std::fabs(hx) < hw - 0.5f;
                if (body && y < house.base) {
                    const bool shaded = (hx > hw * 0.28f) == house.right_lit;
                    material = Material::Siding;
                    tone = (shaded ? 0.27f : 0.58f) - 0.018f * (y - house.eave) + 0.1f * grain;
                    if (fract((y - house.eave) / 2.5f) < 0.33f)
                        tone *= 0.69f;

                    const float window_y = house.eave + (house.window == 2 ? 1 : 3);
                    const float pane = house.window == 2 ? 1.65f : 2.6f;
                    const float main_window = hx + hw * 0.45f;
                    const float side_window = hx - hw * 0.54f;
                    const float wx = std::fabs(main_window) < std::fabs(side_window) ? main_window : side_window;
                    if (y >= window_y && y < window_y + pane * 1.85f && std::fabs(wx) < pane + 0.5f) {
                        material = Material::Glass;
                        tone = 0.33f;
                        if (std::fabs(wx) < pane && std::fabs(wx) > 0.39f && std::fabs(y - window_y - pane) > 0.43f) {
                            material = static_cast<Material>(static_cast<int>(Material::WindowLeft) + house.window);
                            tone = 0.84f + 0.14f * grain - 0.21f * (y - window_y) / pane;
                        }
                    }
                    if (std::fabs(hx - hw * 0.08f) < hw * 0.13f && y > house.base - house.width * 0.32f) {
                        material = Material::Glass;
                        tone = 0.24f + 0.26f * grain;
                    }
                    if (y > house.base - 1.2f) {
                        material = Material::Trim;
                        tone = 0.27f;
                    }
                }
                if (y >= slope && y <= house.eave + 0.5f) {
                    material = Material::Roof;
                    tone = 0.33f + 0.17f * grain + (hx > 0.0f ? 0.12f : 0.0f);
                    if (y < slope + 1.15f || y > house.eave - 0.4f) {
                        material = Material::Trim;
                        tone = y < slope + 1.15f ? 0.86f : 0.22f;
                    }
                }
                if (hx > hw * 0.40f && hx < hw * 0.60f && y > house.roof + 1 && y < slope) {
                    material = Material::Roof;
                    tone = 0.30f + 0.19f * grain;
                }
            }

            const int tx = static_cast<int>(x), ty = static_cast<int>(y);
            if (trees.inside(tx, ty)) {
                const float trunk = trees.get(tx, ty).r;
                if (trunk > 0.045f) {
                    material = Material::Tree;
                    tone = 0.34f * (1.0f - trunk) + 0.08f * grain;
                }
            }
            const auto quantize = [](float v) { return static_cast<uint8_t>(std::clamp(v, 0.0f, 1.0f) * (tones - 1)); };
            street_[static_cast<size_t>(iy) * stage_size + ix] = {
                mist,
                quantize(sky),
                quantize(tone),
                material,
            };
        }
    }
}

void BlackHoleSunScene::paint_street(Buffer& b, float t, float push, float pan, float warmth, float lights, float neighbor)
{
    const RGB zenith = lerp(navy, plum, warmth);
    const RGB sky = lerp(RGB{64, 83, 106}, rust, warmth);
    const RGB horizon = lerp(RGB{171, 150, 146}, rose, warmth);
    const RGB earth = lerp(RGB{68, 86, 102}, plum, warmth);
    const RGB wall = lerp(RGB{114, 110, 133}, rose, warmth);
    const RGB wet = lerp(blue, copper, warmth);
    const RGB lamp = lerp(cream, copper, 0.42f * warmth);
    const auto cam = camera(64 + pan, 65 + push * 7.0f, 1.0f + 0.29f * push);
    using Ramp = std::array<RGB, tones>;
    std::array<Ramp, static_cast<size_t>(Material::WindowFar) + 1> palette;
    for (int i = 0; i < tones; ++i) {
        const float u = i / static_cast<float>(tones - 1);
        palette[static_cast<size_t>(Material::Sky)][i] = lerp(lerp(zenith, sky, smoothstep(0, 0.72f, u)), horizon, smoothstep(0.56f, 1, u));
        palette[static_cast<size_t>(Material::Ridge)][i] = lerp(sky * 0.52f, horizon * 0.70f, u);
        palette[static_cast<size_t>(Material::Hill)][i] = lerp(ink, earth * 0.86f, 0.42f + 0.54f * u);
        palette[static_cast<size_t>(Material::Grass)][i] = lerp(ink, earth, u);
        palette[static_cast<size_t>(Material::Road)][i] = lerp(ink, wet, 0.14f + 0.46f * u);
        palette[static_cast<size_t>(Material::Gutter)][i] = lerp(ink, wall, 0.30f + u * 0.52f);
        palette[static_cast<size_t>(Material::Roof)][i] = lerp(ink, wall * 0.65f, u);
        palette[static_cast<size_t>(Material::Siding)][i] = lerp(ink, wall, u);
        palette[static_cast<size_t>(Material::Trim)][i] = lerp(ink, wall, u * 0.90f);
        palette[static_cast<size_t>(Material::Tree)][i] = lerp(ink, wall * 0.58f, u);
        palette[static_cast<size_t>(Material::Glass)][i] = lerp(ink * 0.56f, sky, u * 0.32f);
        for (size_t w = 0; w < std::size(houses); ++w)
            palette[static_cast<size_t>(Material::WindowLeft) + w][i] =
                lerp(ink, lamp, (w == 0 ? lights : lights * neighbor) * u * (0.86f + 0.13f * std::sin(t * 0.61f + w)));
    }
    for (int y = 0; y < stage_size; ++y) {
        const auto [world_left, wy] = cam.to_world(0.5f, y + 0.5f);
        const int iy = std::clamp(static_cast<int>(wy), 0, 127);
        const float shimmer = std::sin(wy * 0.66f - t * 2.7f) * std::sin(wy * 0.23f + t * 1.77f);
        const float lane = lane_center(wy) + shimmer * 1.45f;
        const float half_lane = lane_width(wy);
        const float glint = 0.28f + 0.27f * shimmer;
        const int cloud_tone =
            static_cast<int>(std::round(1.7f * std::sin(wy * 0.14f + t * 0.71f) + 1.4f * std::sin(t * 0.25f - wy * 0.13f)));
        for (int x = 0; x < stage_size; ++x) {
            const float wx = world_left + x / cam.zoom;
            const int ix = std::clamp(static_cast<int>(wx), 0, 127);
            const auto& cell = street_[static_cast<size_t>(iy) * stage_size + ix];
            RGB color = cell.material == Material::Sky ? palette[0][std::clamp(cell.sky + cloud_tone, 0, tones - 1)]
                                                       : palette[static_cast<size_t>(cell.material)][cell.tone];
            if (cell.material == Material::Road) {
                const float path = Ease::clamp01(1 - std::abs(wx - lane) / (1.0f + half_lane * 0.87f));
                color = color + wet * (glint * path * (0.59f + 0.41f * cell.tone / (tones - 1)));
            }
            b.at(x, y) = lerp(color, horizon, 0.14f * cell.mist * (0.67f + 0.33f * shimmer));
        }
    }
}

void BlackHoleSunScene::paint_shot(const SongFrame& frame, std::string_view shot, float local, float length, Buffer& target)
{
    const int index = frame.shot.index - (shot != frame.shot.shot->id ? 1 : 0);
    const Edit& entry = edit[index];
    const float t = local + entry.shot.start - entry.cue;
    const float second = entry.second >= 0 ? frame.t - entry.second : -1.0f;
    const float beat = 1.0f - frame.beat.phase;
    const float drive = beat * beat * frame.energy + frame.kick * 0.30f;
    const bool native = target.w == stage_size && target.h == stage_size;
    Buffer& b = native ? target : stage_;
    switch (entry.art) {
        case Art::Street: {
            const float drift = progress(local, length);
            const bool coda = entry.variation != 0;
            const float slow = progress(frame.t - 306.23f, song_seconds - 306.23f);
            const float push = coda ? 0.34f - 0.31f * slow : 0.21f + 0.37f * drift;
            const float pan = coda ? -7.0f * slow : -15.0f * drift;
            paint_street(b, frame.t, push, pan, coda ? 0.31f * (1 - slow) : 0.34f, coda ? 0.78f - 0.13f * slow : 0.91f,
                         coda ? 0.36f : 0.55f);
            const Point center{64.0f + (coda ? 0.0f : 2.6f * drift), 44.0f - 2.0f * (coda ? slow : drift)};
            const float r = coda ? 16.0f - 7.5f * slow : 13.0f + 2.0f * drift;
            eclipse(b, center, r, frame.t, coda ? blue : copper, (coda ? 0.2f : 0.34f) + drive * 0.46f, coda ? 0.96f : 0.74f);
            rain(b, center, frame.t, coda ? 0.08f : 0.17f, 0, blue * 0.63f);
            break;
        }
        case Art::Window:
            window_shot(b, t);
            break;
        case Art::Eye:
            eye_shot(b, t, second);
            break;
        case Art::Mask:
            mask_shot(b, t, second);
            break;
        case Art::Snake:
            snake_shot(b, t);
            break;
        case Art::Exposure:
            exposure_shot(b, t);
            break;
        case Art::Heat:
            heat_shot(b, t, second);
            break;
        case Art::Sky:
            dead_sky(b, t);
            break;
        case Art::Signal:
            signal_shot(b, t, second);
            break;
        case Art::Scream:
            scream_shot(b, t);
            break;
        case Art::Frost:
            frost_shot(b, t, second);
            break;
        case Art::Lantern:
            lantern_shot(b, t);
            break;
        case Art::Watch:
            watch_shot(b, t);
            break;
        case Art::Mirror:
            mirror_shot(b, t, second);
            break;
        case Art::Shoes:
            shoes_shot(b, t, second);
            break;
        case Art::Child:
            child_shot(b, t);
            break;
        case Art::Gates:
            gates_shot(b, t, second);
            break;
        case Art::Mic:
            mic_shot(b, t);
            break;
        case Art::Chorus: {
            const auto pose = refrain_pose(entry, frame.t);
            if (entry.variation == 0) {
                const float advance = 0.54f * pose.approach + 0.18f * progress(local, length);
                paint_street(b, frame.t, advance, -3.0f - 5.0f * pose.approach, 0.86f, 0.90f, 0.55f);
                eclipse(b, pose.center, pose.radius, frame.t, copper, pose.flare + drive * 0.49f, pose.cover);
                rain(b, pose.center, frame.t, 0.42f + 0.4f * pose.approach, 0.11f * pose.approach, blue);
            }
            else
                flooded_refrain(b, entry, pose, frame.t, drive);
            break;
        }
        case Art::Runoff:
            runoff_shot(b, t, entry.variation == 1);
            break;
        case Art::Door:
            door_shot(b, t, second, entry.variation == 1);
            break;
        case Art::Neighbor:
            neighbor_shot(b, t, second);
            break;
        case Art::SunkenRoom:
            waves_in_room(b, t);
            break;
        case Art::Roof:
            flooded_roof(b, t, second);
            break;
        case Art::Raft:
            launch_shot(b, t);
            break;
        case Art::Shutter:
            stuck_shutter(b, t);
            break;
        case Art::Wave:
            wave_shot(b, t);
            break;
        case Art::Bell:
            bell_shot(b, t, second);
            break;
        case Art::Stairs:
            stairs_shot(b, t);
            break;
        case Art::Reach:
            reach_shot(b, t);
            break;
        case Art::Sluice:
            if (entry.variation == 0)
                sluice_shot(b, t);
            else
                canal_drop(b, t);
            break;
        case Art::Dive:
            dive_shot(b, t, drive);
            break;
        case Art::Solo:
            solo_shot(b, local, entry.variation, frame);
            break;
        case Art::Underwater:
            underwater_shot(b, frame.t, entry.variation);
            break;
        case Art::Rescue:
            rescue_shot(b, t, second);
            break;
        case Art::Pier:
            pier_shot(b, t, second, entry.variation == 1);
            break;
        case Art::Ebb:
            ebb_shot(b, t, second);
            break;
        case Art::Home:
            home_shot(b, t);
            break;
        case Art::Wick:
            wick_shot(b, t);
            break;
        case Art::Repair:
            repair_shot(b, t);
            break;
        case Art::Relight: {
            const bool coda = entry.variation == 1;
            const float light = progress(t, 0.61f);
            const float answer = progress(t - 1.18f, 0.67f);
            paint_street(b, frame.t, 1.0f - 0.18f * progress(t, 5.0f), -9.0f + light * 3.0f, coda ? 0.06f : 0.26f,
                         coda ? 0.60f : 0.15f + 0.78f * light, coda ? 0.31f : answer);
            if (!coda) {
                oval(b, 27, 105, 18, 3.7f, copper, 0.33f * light);
                oval(b, 110, 97, 14, 3.0f, cream, 0.39f * answer);
                line(b, 19, 103, 31, 102, cream * (0.23f + 0.46f * light), 1.2f);
                line(b, 104, 96, 114, 96, copper * (0.15f + 0.63f * answer), 1.1f);
            }
            if (coda) {
                const Point pool{65, 111};
                const float still = progress(t - 1.89f, 2.9f);
                oval(b, pool.x, pool.y, 31, 11, navy, 0.87f);
                oval(b, pool.x, pool.y, 17, 5.0f, copper, 0.17f);
                const float chord = (1 - still) * drive;
                for (int i = 0; i < 7; ++i) {
                    const float u = static_cast<float>(i) / 6.0f;
                    const float wiggle = std::sin(i * 1.51f + t * 9.3f) * chord;
                    line(b, pool.x - 6 - 7 * u + 9 * wiggle, pool.y - 7 + 2.0f * i, pool.x + 5 + 6 * u, pool.y - 7 + 2.0f * i,
                         copper * (0.25f + 0.54f * chord + 0.10f * (1 - u)), 1.2f);
                }
            }
            break;
        }
        case Art::Rest:
            rest_shot(b, t);
            break;
        case Art::CalmEye:
            eye_shot(b, t, -1.0f, true);
            break;
        case Art::SharedWindow:
            shared_window(b, t);
            break;
    }

    if (!native) {
        const float scale = std::min(target.w, target.h) / static_cast<float>(stage_size);
        const float left = (target.w - stage_size * scale) * 0.5f;
        const float top = (target.h - stage_size * scale) * 0.5f;
        for (int y = 0; y < target.h; ++y)
            for (int x = 0; x < target.w; ++x) {
                const int ix = static_cast<int>(std::floor((x + 0.5f - left) / scale));
                const int iy = static_cast<int>(std::floor((y + 0.5f - top) / scale));
                target.at(x, y) = b.inside(ix, iy) ? b.at(ix, iy) : ink;
            }
    }
}

namespace {

struct Match {
    Point center;
    float radius;
};

// Circular subjects hold their screen position through a match. The outgoing
// and incoming pictures move around that shared silhouette.
Match match_for(const Edit& entry, float t)
{
    switch (entry.art) {
        case Art::Chorus: {
            const auto pose = refrain_pose(entry, t);
            return {pose.center, pose.radius};
        }
        case Art::Street:
            return {{64, 44}, 15};
        case Art::Snake:
            return {{82, 44}, 5};
        case Art::Exposure:
            return {{82, 45}, 10};
        case Art::Scream:
            return {scream_center(), 13};
        case Art::Lantern:
            return {{63, 64}, 16};
        case Art::Watch:
            return {{63, 65}, 39};
        case Art::Mirror:
            return {{65, 58}, 39};
        case Art::Mic:
            return {{63, 51}, 24};
        case Art::Signal:
            return {{54, 70}, 24};
        default:
            return {{64, 64}, 31};
    }
}

bool circular(Art art)
{
    switch (art) {
        case Art::Street:
        case Art::Chorus:
        case Art::Snake:
        case Art::Exposure:
        case Art::Scream:
        case Art::Lantern:
        case Art::Watch:
        case Art::Mirror:
        case Art::Mic:
            return true;
        default:
            return false;
    }
}

const RGB& sample(const Buffer& b, float x, float y)
{
    const int ix = std::clamp(static_cast<int>(std::floor(x)), 0, b.w - 1);
    const int iy = std::clamp(static_cast<int>(std::floor(y)), 0, b.h - 1);
    return b.px[static_cast<size_t>(iy) * b.w + ix];
}

}  // namespace

void BlackHoleSunScene::paint_transition(const SongFrame& frame, const ShotList::State& state, const Buffer& from, const Buffer& to,
                                         Buffer& out)
{
    const float scale = std::min(out.w, out.h) / static_cast<float>(stage_size);
    const auto on_panel = [&](Point point) { return Point{out.w * 0.5f + (point.x - 64) * scale, out.h * 0.5f + (point.y - 64) * scale}; };
    const Transition kind = state.shot->in;
    const Edit& incoming = edit[state.index];
    const Edit& outgoing = edit[state.index - 1];
    const float p = state.transition;
    if (kind == Transition::ZoomThrough || incoming.art == Art::Window || (incoming.art == Art::Solo && incoming.variation == 0) ||
        incoming.art == Art::Home || incoming.art == Art::Reach) {
        const Point focal = kind == Transition::ZoomThrough ? Point{state.shot->focus_x, state.shot->focus_y}
                            : incoming.art == Art::Window   ? Point{9, 94}
                            : incoming.art == Art::Home     ? Point{83, 62}
                            : incoming.art == Art::Reach    ? Point{98, 36}
                                                            : Point{63, 86};
        const auto [fx, fy] = on_panel(focal);
        const float radius = kind == Transition::ZoomThrough ? state.shot->focus_r : incoming.art == Art::Window ? 3.5f : 11.0f;
        zoom_through(out, from, to, fx, fy, radius * scale, p);
        return;
    }
    if (kind != Transition::Authored) {
        SongScene::paint_transition(frame, state, from, to, out);
        return;
    }

    const float move = Ease::in_out_quad(p);
    if (circular(outgoing.art) && circular(incoming.art) && incoming.art != Art::Snake) {
        auto [a, ar] = match_for(outgoing, frame.t);
        auto [b, br] = match_for(incoming, frame.t);
        a = on_panel(a);
        b = on_panel(b);
        ar *= scale;
        br *= scale;
        const Point c{std::lerp(a.x, b.x, move), std::lerp(a.y, b.y, move)};
        const float radius = std::lerp(ar, br, move);
        for (int y = 0; y < out.h; ++y)
            for (int x = 0; x < out.w; ++x) {
                const float dx = x + 0.5f - c.x, dy = y + 0.5f - c.y;
                const float distance = len(dx, dy);
                const float edge = std::abs(distance - radius) / std::max(1.0f, radius);
                const float take = Ease::smooth((p - std::min(0.56f, edge * 0.44f)) * (1.0f + std::min(1.3f, edge * 0.46f)));
                const float warp = 1.0f - smoothstep(radius, radius + 24.0f * scale, distance);
                const RGB ca =
                    sample(from, std::lerp(x + 0.5f, a.x + dx * ar / radius, warp), std::lerp(y + 0.5f, a.y + dy * ar / radius, warp));
                const RGB cb =
                    sample(to, std::lerp(x + 0.5f, b.x + dx * br / radius, warp), std::lerp(y + 0.5f, b.y + dy * br / radius, warp));
                const float blend = std::lerp(take, 1.0f, Ease::smooth((p - 0.60f) / 0.40f));
                out.at(x, y) = lerp(ca, cb, blend);
            }
        return;
    }

    if (incoming.art == Art::Pier && incoming.variation == 1) {
        // The near plank takes over the frame as the camera rises past the top rung.
        const float plank = std::lerp(151.0f, -23.0f, move);
        const float lift = std::sin(Pi * p) * 9.0f * scale;
        for (int y = 0; y < out.h; ++y)
            for (int x = 0; x < out.w; ++x) {
                const float wy = (y + 0.5f - out.h * 0.5f) / scale + 64.0f;
                const float edge = wy - plank;
                const RGB below = sample(from, x + 0.5f, y + 0.5f + lift);
                const RGB above = sample(to, x + 0.5f, y + 0.5f - lift);
                const RGB image = lerp(below, above, smoothstep(-1.5f, 1.5f, edge));
                out.at(x, y) = lerp(image, soot, smoothstep(5.5f, 1.8f, std::abs(edge)) * 0.94f);
            }
        return;
    }

    const bool submerge = incoming.art == Art::SunkenRoom || (incoming.art == Art::Underwater && incoming.variation == 0);
    const bool emerge = (incoming.art == Art::Chorus && incoming.variation == 3) || incoming.art == Art::Pier;
    const bool water_edge = submerge || emerge || incoming.art == Art::Ebb || incoming.art == Art::Rescue;
    if (water_edge) {
        const float surface = std::lerp(151.0f, -23.0f, move);
        const float swell = std::sin(Pi * p);
        for (int y = 0; y < out.h; ++y)
            for (int x = 0; x < out.w; ++x) {
                const float wx = (x + 0.5f - out.w * 0.5f) / scale + 64.0f;
                const float wy = (y + 0.5f - out.h * 0.5f) / scale + 64.0f;
                const float depth = emerge ? 128.0f - wy : wy;
                const float wave = 7.0f * std::sin(wx * 0.063f + 3.0f * p) + 2.4f * std::sin(wx * 0.16f - p * 3.5f);
                const float edge = depth - surface + wave * swell;
                const float mix = smoothstep(-8.0f, 8.0f, edge);
                const float refraction = swell * std::max(0.0f, 1.0f - std::abs(edge) / 26.0f);
                const RGB above = sample(from, x + 0.5f + wave * refraction * scale, y + 0.5f);
                const RGB below = sample(to, x + 0.5f - wave * refraction * scale * 0.55f, y + 0.5f);
                out.at(x, y) = lerp(above, below, mix) + ice * (0.32f * refraction * refraction);
            }
        return;
    }

    if (incoming.art == Art::Underwater || incoming.art == Art::Wick || incoming.art == Art::CalmEye || incoming.art == Art::SharedWindow ||
        incoming.art == Art::Relight || incoming.art == Art::Rest) {
        const Point direction = incoming.art == Art::Underwater ? Point{9, 11}
                                : incoming.art == Art::CalmEye  ? Point{-11, -7}
                                                                : Point{4, 5};
        const float push = incoming.art == Art::Wick || incoming.art == Art::CalmEye ? 0.30f : 0.07f;
        const Point focus = on_panel(incoming.art == Art::CalmEye ? Point{34, 73} : Point{64, 65});
        for (int y = 0; y < out.h; ++y)
            for (int x = 0; x < out.w; ++x) {
                const float dx = x + 0.5f - focus.x, dy = y + 0.5f - focus.y;
                const RGB ca = sample(from, focus.x + dx / (1 + push * move) + direction.x * scale * move,
                                      focus.y + dy / (1 + push * move) + direction.y * scale * move);
                const RGB cb = sample(to, x + 0.5f - direction.x * scale * (1 - move), y + 0.5f - direction.y * scale * (1 - move));
                out.at(x, y) = lerp(ca, cb, move);
            }
        return;
    }

    // Follow the moving edge of the object in the outgoing shot. The soft
    // band carries the outgoing picture with it as the new plane slides in.
    const bool horizontal = incoming.art == Art::Eye || incoming.art == Art::Gates;
    const float sweep = std::lerp(-38.0f, 169.0f, move);
    const float wobble = std::sin(Pi * p);
    for (int y = 0; y < out.h; ++y)
        for (int x = 0; x < out.w; ++x) {
            const float wx = (x - out.w * 0.5f) / scale + 64.0f, wy = (y - out.h * 0.5f) / scale + 64.0f;
            const float axis = horizontal ? std::abs(wy - 61.0f) * 1.6f : wx + (wy - 64) * 0.43f;
            const float edge = sweep - axis + 7 * wobble * std::sin(wy * 0.076f + p * 8.0f);
            const float take = smoothstep(-10.0f, 11.0f, edge);
            const float slide_x = smoothstep(0, 27, std::min(wx, 128 - wx)) * scale;
            const float slide_y = smoothstep(0, 15, std::min(wy, 128 - wy)) * scale;
            const RGB ca = sample(from, x + 0.5f + move * 18 * slide_x, y + 0.5f - move * 9 * slide_y);
            const RGB cb = sample(to, x + 0.5f - (1 - move) * 15 * slide_x, y + 0.5f + (1 - move) * 6 * slide_y);
            const float fringe = std::max(0.0f, 1.0f - std::abs(edge) * 0.17f) * wobble;
            out.at(x, y) = lerp(ca, cb, take) + lerp(violet, copper, 0.41f) * (fringe * 0.21f);
        }
}

}  // namespace SongScenes
