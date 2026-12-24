// Act three: the morning of the bottles, everybody else, the raft; and then
// further and further out, until the whole lit planet stands in one small bottle.

#include <array>

#include "Stage.h"

namespace SongScenes::Miab56 {

namespace {

V3 sway(float t, float amount)
{
    return {amount * std::sin(t * 1.1f), amount * 0.6f * std::sin(t * 1.7f + 1.0f), amount * 0.5f * std::sin(t * 0.8f + 2.0f)};
}

Glass bottle(const V3& pos, const M3& rot, float size, float glow_power, float letter = 1.0f)
{
    Glass g;
    g.pos = pos;
    g.rot = rot;
    g.size = size;
    g.letter = letter;
    g.glow = ember(glow_power);
    return g;
}

/// A floating thing's position and tilt on the waves.
struct Ride {
    V3 pos;
    M3 rot;
};
Ride ride(const World& w, float x, float z, float yaw, float reach, float follow = 1.0f)
{
    const M3 r = rot_y(yaw);
    const float h = w.sea_height(x, z, 4);
    const float fore = w.sea_height(x + r.z.x * reach, z + r.z.z * reach, 4), aft = w.sea_height(x - r.z.x * reach, z - r.z.z * reach, 4);
    const float left = w.sea_height(x + r.x.x * reach, z + r.x.z * reach, 4), right = w.sea_height(x - r.x.x * reach, z - r.x.z * reach, 4);
    const float pitch = std::atan2(aft - fore, 2 * reach) * follow, roll = std::atan2(left - right, 2 * reach) * follow;
    return {{x, mix(h, 0.25f * (fore + aft + left + right), 0.5f), z}, r * rot_x(pitch) * rot_z(roll)};
}

/// The letters of the 25 calls of the outro, seconds: three offbeats each.
constexpr std::array<Letters, 25> Calls{{
    {211.47f, 211.87f, 212.26f}, {214.63f, 215.03f, 215.42f}, {217.80f, 218.19f, 218.59f}, {220.96f, 221.36f, 221.75f},
    {224.12f, 224.52f, 224.92f}, {227.30f, 227.70f, 228.09f}, {230.47f, 230.87f, 231.27f}, {233.67f, 234.07f, 234.46f},
    {236.85f, 237.25f, 237.65f}, {240.05f, 240.45f, 240.85f}, {243.25f, 243.65f, 244.05f}, {246.43f, 246.82f, 247.20f},
    {249.56f, 249.96f, 250.36f}, {252.77f, 253.16f, 253.56f}, {255.94f, 256.33f, 256.73f}, {259.12f, 259.51f, 259.91f},
    {262.28f, 262.67f, 263.07f}, {265.46f, 265.86f, 266.27f}, {268.65f, 269.04f, 269.44f}, {271.82f, 272.22f, 272.62f},
    {275.01f, 275.40f, 275.80f}, {278.18f, 278.58f, 278.98f}, {281.36f, 281.76f, 282.15f}, {284.54f, 284.93f, 285.33f},
    {287.71f, 288.11f, 288.51f},
}};

/// Index of the latest call that has begun by t, or -1.
int call_index(float t)
{
    int i = -1;
    while (i + 1 < static_cast<int>(Calls.size()) && Calls[static_cast<size_t>(i + 1)].s1 <= t) ++i;
    return i;
}
float outro_light(float t)
{
    const int i = call_index(t);
    return i < 0 ? 0.0f : call_light(Calls[static_cast<size_t>(i)], t);
}
void outro_rings(World& w, float t, float x, float z, float speed, const V3& color, float width, int back = 2)
{
    const int i = call_index(t);
    for (int k = std::max(0, i - back + 1); k <= i; ++k) call_rings(w, Calls[static_cast<size_t>(k)], t, x, z, speed, color, width);
}

/// Lamps of the scattered islands as glows on top of the picture.
void isle_lamps(Stage& s, float power, float radius, float range, float delay_per_metre, const std::function<float(float)>& light)
{
    const auto& f = s.w.isles;
    const int n = static_cast<int>(range / f.cell);
    const int ox = ifloor(f.clear_x / f.cell), oz = ifloor(f.clear_z / f.cell);
    for (int iz = oz - n; iz <= oz + n; ++iz)
        for (int ix = ox - n; ix <= ox + n; ++ix) {
            IsleField::Item it;
            if (!f.item(ix, iz, it) || !f.is_lit(it))
                continue;
            const float d = len2(it.x - f.clear_x, it.z - f.clear_z);
            const float call = light(s.t - d * delay_per_metre);
            const V3 p{it.x - 0.3f * it.r + 0.4f, 1.6f, it.z - 0.25f * it.r - 0.3f};
            const V3 tone = mix(rgb(0xff9a3c), rgb(0xffd488), it.hue);
            glow3(s.f, s.cam, p, radius * (1.0f + 0.7f * call), tone * (power * (0.55f + 1.6f * call)));
        }
}

// 2:11  He comes out and stretches. An ordinary morning.
void morning(Stage& s)
{
    dawn(s.w, s.t, 0.75f + 0.25f * s.u);
    s.w.sky.sun_dir = norm(V3{0.75f, 0.42f, -0.35f});
    s.w.sky.sun = {};
    s.w.sky.halo = {};
    home(s, s.w, s.t);
    s.put<Camp>(Camp::Kind::LeanTo, on_ground(s.w, -1.4f, 0.9f), Pi, 1.0f);
    const float walk = prog(s.local, 0.05f, 1.35f);
    const float stretch = smooth(prog(s.local, 1.35f, 0.4f)) * (1.0f - smooth(prog(s.local, 2.2f, 0.35f)));
    Pose arms = Poses::wave(0.0f);
    arms.lean = -10;
    arms.nod = -18;
    const Pose p = mix(walk < 1.0f ? Poses::walk(s.t * 7.9f) : Poses::stand(s.t), arms, stretch);
    s.put<Person>(p, Cast::castaway(1), on_ground(s.w, mix(-1.6f, -0.7f, walk), mix(-0.4f, -3.0f, walk)), Pi + 0.15f);
    s.cam = Camera::look(V3{0.3f, 1.5f, -8.3f} + sway(s.t, 0.02f), {-0.75f, 1.65f, -1.0f}, 40);
    s.shoot();
}

// 2:13  Close: he blinks, twice. It is still there. All of it shines in his eyes.
void disbelief(Stage& s)
{
    dawn(s.w, s.t, 1.0f);
    s.w.sky.sun_dir = norm(V3{0.65f, 0.45f, -0.55f});
    s.w.sky.sun = {};
    s.w.sky.halo = {};
    s.w.prepare();
    const float blink = std::max(pulse(s.t, 134.20f, 0.07f), pulse(s.t, 134.62f, 0.07f));
    const float wide = ease_back(prog(s.t, 135.20f, 0.35f));
    const V3 glitter = mix(rgb(0x40e0b0), rgb(0xffb040), 0.5f + 0.5f * std::sin(s.t * 5.0f));
    const Face face{.open = mix(0.85f, 1.28f, wide) * (1.0f - 0.95f * blink),
                    .look_x = 0.25f * std::sin(s.t * 2.6f),
                    .look_y = -0.15f,
                    .mouth = 0.85f * wide,
                    .smile = 0.0f,
                    .brow = mix(0.0f, 1.9f, wide),
                    .detail = 1.0f,
                    .shine = glitter * (0.25f + 0.65f * wide)};
    Pose p = Poses::stand(s.t);
    p.nod = mix(4.0f, -5.0f, wide);
    p.lean = mix(2.0f, 7.0f, wide);
    s.put<Person>(p, Cast::castaway(1), V3{0, 0.5f, 0}, Pi + 0.12f, 1.0f, face);
    const std::array<V3, 4> Tones{rgb(0x2fae7a), rgb(0xd98a2b), rgb(0x37b7b0), rgb(0x3f7fd6)};
    for (int i = 0; i < 4; ++i) {
        const float a = s.t * 1.7f + static_cast<float>(i) * 1.6f;
        s.w.lights.push_back({{0.7f * std::sin(a), 1.4f, -0.9f}, Tones[static_cast<size_t>(i)] * (0.9f * wide), 0.8f, false});
    }
    const V3 h{0.0f, 2.06f, -0.05f};
    const float push = ease_io(prog(s.t, 135.0f, 1.8f));
    s.cam =
        Camera::look(h + V3{0.12f, 0.02f, mix(-1.75f, -1.18f, push)}, h + V3{0, mix(-0.02f, 0.02f, push), 0}, 38, 0.02f * std::sin(s.t));
    s.shoot();
    for (std::uint32_t i = 0; i < 26; ++i) {
        const float k = std::sin(s.t * (3.0f + 4.0f * hash1(i * 3u)) + static_cast<float>(i));
        if (k > 0.35f)
            glow(s.f, 128.0f * hash1(i * 5u), 70.0f + 58.0f * hash1(i * 7u), 1.4f, Tones[i % 4] * (0.8f * wide * (k - 0.35f)));
    }
}

void bottles_everywhere(World& w, float t, float glow_power)
{
    w.bottles.on = true;
    w.bottles.time = t;
    w.bottles.cell = 0.95f;
    w.bottles.size = 0.62f;
    w.bottles.density = 0.86f;
    w.bottles.glow = glow_power;
    w.bottles.clear_x = 0.0f;
    w.bottles.clear_z = 0.4f;
    w.bottles.clear_r = 4.5f;
}

// 2:16  And the camera rises: bottles, to the horizon.
void sea_of_glass(Stage& s)
{
    dawn(s.w, s.t, 1.0f);
    s.w.sky.sun_dir = norm(V3{0.35f, 0.40f, 0.9f});
    s.w.sky.sun_r = 0.09f;
    s.w.sea.deep = rgb(0x126a9a);
    s.w.sea.body = rgb(0x2aa0bc);
    s.w.sea.amp = 0.13f;
    s.w.fog_at = 420.0f;
    home(s, s.w, s.t);
    bottles_everywhere(s.w, s.t, 0.0f);
    Pose p = Poses::stand(s.t);
    const float arms = smooth(prog(s.t, 137.9f, 0.5f));
    p.arm_l = {mix(6.0f, 60.0f, arms), mix(10.0f, 62.0f, arms), 12};
    p.arm_r = {mix(6.0f, 60.0f, arms), mix(10.0f, 62.0f, arms), 12};
    p.turn = 30 * std::sin(s.local * 1.8f);
    s.put<Person>(p, Cast::castaway(1), on_ground(s.w, -0.2f, 3.4f), 0.0f);
    const float up = ease_io(prog(s.local, 0.35f, 2.7f));
    s.cam = Camera::look({mix(-0.5f, -2.5f, up), mix(2.1f, 15.5f, up), mix(-0.6f, -11.5f, up)},
                         {mix(-0.1f, 0.0f, up), mix(1.75f, 0.0f, up), mix(8.0f, 11.0f, up)}, mix(42, 50, up));
    s.shoot();
    // Sunlight jumps from glass to glass.
    for (std::uint32_t i = 0; i < 46; ++i) {
        const float k = std::sin(s.t * (4.0f + 5.0f * hash1(i * 3u)) + static_cast<float>(i) * 2.0f);
        if (k < 0.6f)
            continue;
        const V3 q{(hash1(i * 5u) - 0.5f) * 50.0f, 0.3f, 6.0f + 50.0f * hash1(i * 7u)};
        glow3(s.f, s.cam, q, 0.25f, V3{1.0f, 0.95f, 0.8f} * ((k - 0.6f) * 4.0f));
    }
}

// 2:20  Each wave brings the next load.
void next_load(Stage& s)
{
    dawn(s.w, s.t, 1.0f);
    auto& w = s.w;
    w.sky.sun_dir = norm(V3{-0.35f, 0.5f, 0.85f});
    w.sky.sun = {};
    w.sea.deep = rgb(0x126a9a);
    w.sea.body = rgb(0x2aa0bc);
    w.land.beach = true;
    w.land.slope = 0.055f;
    w.land.rough = 0.4f;
    // One long wave in, timed to land on the last word.
    const float surge = ease_io(prog(s.t, 140.15f, 1.35f)) - 0.55f * ease_io(prog(s.t, 142.0f, 1.7f));
    w.land.shore_z = 4.2f;
    w.sea.level = -0.08f + 0.50f * surge;
    w.sea.amp = 0.12f;
    w.prepare();
    bottles_everywhere(w, s.t, 0.0f);
    w.bottles.clear_r = 0.0f;
    const float ride_in = ease_out(prog(s.t, 140.15f, 1.7f));
    w.bottles.shift_z = 7.6f * (1.0f - ride_in);
    w.bottles.near_z = mix(4.4f, -3.3f, ride_in);
    w.bottles.size = 0.72f;
    Pose p = Poses::wave(s.t * 7.0f);
    p.lift = 0.12f * std::fabs(std::sin(s.m.beat * Pi));
    s.put<Person>(p, Cast::castaway(1), on_ground(w, -0.45f, 0.9f), Pi + 0.5f * std::sin(s.t * 2.0f), 1.0f,
                  Face{.open = 1.1f, .look_x = 0, .look_y = 0, .mouth = 0.7f, .smile = 0.8f, .brow = 1.0f, .detail = 0.0f, .shine = {}});
    s.cam = Camera::look(V3{1.9f - 0.7f * s.u, 0.95f + 0.75f * s.u, -5.2f} + sway(s.t, 0.03f), {-0.15f, 0.95f, 1.5f}, 46);
    s.shoot();
    for (std::uint32_t i = 0; i < 40; ++i) {
        const float k = std::sin(s.t * (4.0f + 5.0f * hash1(i * 3u)) + static_cast<float>(i) * 2.0f);
        if (k > 0.6f)
            glow3(s.f, s.cam, {(hash1(i * 5u) - 0.5f) * 22.0f, 0.35f, 3.0f + 24.0f * hash1(i * 7u)}, 0.12f,
                  V3{1.0f, 0.95f, 0.8f} * ((k - 0.6f) * 4.0f));
    }
}

/// The other castaway's evening island, as a small world.
Glass her_island(Stage& s, float size, const V3& at, float wobble, float turn, float joy)
{
    World& in = s.inner();
    sunset(in, s.t, 0.15f);
    in.sky.sun_dir = norm(V3{0.45f, 0.24f, 1.0f});
    in.sky.sun_r = 0.12f;
    in.sky.cumulus = 0.24f;
    in.fog_at = 140.0f;
    in.sea.amp = 0.14f;
    in.sea.deep = rgb(0x2a4a9a);
    in.sea.body = rgb(0x5a6ab0);
    in.sea.shallow = rgb(0xf0a08a);
    in.land.isles[0] = {0, 0, 6.0f, 1.0f};
    in.land.isles[1] = {3.6f, 2.2f, 2.6f, 1.7f};
    in.land.count = 2;
    in.land.sand = rgb(0xf4c08a);
    in.ambient = rgb(0xb0a0d8) * 0.5f;
    in.prepare();
    s.put_in<Palm>(in, on_ground(in, 2.4f, 1.6f), 3.8f, 0.6f, 2.7f, 0.0f, s.t);
    s.put_in<Palm>(in, on_ground(in, 3.6f, 2.2f), 4.4f, 0.35f, 0.1f, 0.0f, s.t + 2);
    s.w.lights.reserve(8);
    in.lights.push_back({on_ground(in, -1.3f, -3.6f) + V3{-0.9f, 1.3f, -1.4f}, rgb(0xffd0a0) * 1.0f, 2.2f, false});
    Pose p = mix(Poses::sit_edge(s.t), Poses::stand(s.t), 1.0f);
    Pose wave = Poses::wave(s.m.beat * Pi);
    wave.lift = 0.14f * std::fabs(std::sin(s.m.beat * Pi)) * joy;
    p = mix(p, wave, joy);
    s.put_in<Person>(
        in, p, Cast::sailor_woman(), on_ground(in, -1.3f, -2.7f), mix(0.2f, Pi + 0.1f, turn), 1.3f,
        Face{.open = 1.0f, .look_x = 0, .look_y = 0, .mouth = 0.5f * joy, .smile = joy, .brow = 0.8f * turn, .detail = 0.0f, .shine = {}});
    Glass g;
    g.pos = at;
    g.size = size;
    g.rot = rot_z(rad(-80.0f) + wobble);
    g.inner = &in;
    g.inner_scale = 0.042f;
    g.inner_rot = rot_z(rad(80.0f));
    g.inner_offset = g.inner_rot.to_world({0.0f, -0.085f, 0.0f});
    g.tint = rgb(0xffd8b8);
    return g;
}

// 2:23  He lifts one to his eyes. There is someone in it, and she turns round.
void inside_one(Stage& s)
{
    dawn(s.w, s.t, 1.0f);
    s.w.sky.sun_dir = norm(V3{0.6f, 0.5f, -0.6f});
    s.w.sky.sun = {};
    s.w.sky.halo = {};
    home(s, s.w, s.t);
    bottles_everywhere(s.w, s.t, 0.0f);
    s.w.bottles.clear_z = 0.0f;
    const float raise = ease_io(prog(s.t, 143.8f, 0.75f));
    const float in = ease_io(prog(s.t, 144.9f, 1.55f));
    Pose p = Poses::stand(s.t);
    const Pose arms = Poses::hold(mix(0.0f, 0.20f, raise));
    p.arm_l = arms.arm_l;
    p.arm_r = arms.arm_r;
    p.arm_l.spread = p.arm_r.spread = 12;
    p.nod = 16;
    const Face face{.open = 1.1f,
                    .look_x = 0.0f,
                    .look_y = -0.5f,
                    .mouth = 0.35f * raise,
                    .smile = 0.6f,
                    .brow = 1.2f,
                    .detail = 1.0f,
                    .shine = rgb(0xffc080) * 0.5f};
    const auto& man = s.put<Person>(p, Cast::castaway(1), on_ground(s.w, -0.4f, -2.6f), Pi, 1.0f, face);
    Glass g = her_island(s, 0.80f, man.hands() + V3{0.05f, 0.02f, -0.26f}, 0.03f * std::sin(s.t * 1.5f) * (1.0f - in),
                         ease_io(prog(s.t, 146.25f, 0.55f)), smooth(prog(s.t, 146.95f, 0.45f)));
    g.inner_air = mix(0.75f, 1.0f, in);
    s.w.glasses.push_back(g);
    const V3 eye =
        g.pos + g.rot.to_world(g.inner_offset +
                               g.inner_rot.to_world(V3{-2.2f, 1.9f, -8.6f + 0.35f * std::max(0.0f, s.t - 146.4f)} * g.inner_scale)) *
                    g.size;
    const V3 aim = g.pos + g.rot.to_world(g.inner_offset + g.inner_rot.to_world(V3{-0.7f, 2.0f, -1.5f} * g.inner_scale)) * g.size;
    const V3 out = man.head() + V3{-0.5f, 0.36f, -2.75f};
    s.cam = Camera::look(mix(out, eye, in), mix(man.head() + V3{0.06f, -0.26f, 0}, aim, smooth(in * 1.3f)), mix(36.0f, 44.0f, in));
    s.shoot();
}

// 2:29  Island after island, somebody on every one. Evening; they light their lamps.
void everybody(Stage& s)
{
    const float eve = smooth(prog(s.t, 151.2f, 3.4f));
    World a, b;
    sunset(a, s.t, 0.1f);
    a.sea.deep = rgb(0x1f5aa0);
    a.sea.body = rgb(0x4a86b8);
    a.sea.shallow = rgb(0x8ae0d0);
    dusk(b, s.t);
    s.w.sea = a.sea;
    blend_weather(s.w, a, b, eve);
    s.w.sky.sun_dir = norm(V3{0.1f, mix(0.22f, 0.02f, eve), 1.0f});
    s.w.fog_at = 420.0f;
    s.w.sea.glitter = 0.6f;
    auto& f = s.w.isles;
    f.on = true;
    f.cell = 21.0f;
    f.density = 0.9f;
    f.time = s.t;
    // The lamps go on in a rush around the word that ends the verse.
    f.lit = 0.25f * smooth(prog(s.t, 151.6f, 1.2f)) + 0.8f * smooth(prog(s.t, 153.7f, 1.0f));
    f.glow = 0.9f;
    s.w.prepare();
    const float z = -40.0f + 10.5f * s.local;
    const float up = ease_io(prog(s.local, 0.0f, 5.5f));
    s.cam = Camera::look({6.0f + 5.0f * std::sin(s.local * 0.35f), mix(5.5f, 27.0f, up), z},
                         {8.0f, mix(3.0f, 0.0f, up), z + mix(26.0f, 42.0f, up)}, 48, 0.06f * std::sin(s.local * 0.7f));
    s.shoot();
    stars(s.f, s.cam, 0.9f * eve, s.t);
    f.clear_z = z + 40.0f;
    isle_lamps(s, 0.75f, 1.2f, 240.0f, 0.0f, [](float) { return 0.0f; });
}

// 2:36  And everybody calls at once.
constexpr Letters Call5{157.47f, 157.87f, 158.26f};
void all_at_once(Stage& s)
{
    night(s.w, s.t, 0.3f, 0.7f, 0.05f);
    s.w.sea.glitter = 0.0f;
    s.w.sky.sun = {};  // no moon mirrored among the lamps
    s.w.sky.halo = {};
    s.w.fog_at = 520.0f;
    s.w.sky.cumulus = 0.0f;
    const float call = call_light(Call5, s.t);
    auto& f = s.w.isles;
    f.on = true;
    f.cell = 30.0f;
    f.density = 0.95f;
    f.time = s.t;
    f.lit = 1.0f;
    f.glow = 0.8f + 2.2f * call;
    float since = s.t - Call5.s2;
    if (since < 0)
        since = s.t - (s.t >= Call5.o ? Call5.o : Call5.s1);
    if (s.t >= Call5.s1) {
        f.ring_r = 3.5f + 9.0f * since;
        f.ring_w = 0.7f + 0.8f * since;
        f.ring_color = ember(1.2f * std::exp(-since * 1.4f));
    }
    s.w.prepare();
    s.cam = Camera::look({10.0f + 3.0f * s.local, 47.0f + 5.0f * s.local, -52.0f}, {10.0f + 3.0f * s.local, 0, 14.0f}, 50,
                         -0.12f + 0.05f * s.local);
    s.shoot();
    isle_lamps(s, 0.7f, 1.7f, 260.0f, 0.0f, [](float t) { return call_light(Call5, t); });
}

// 2:39  Down on his beach the whole sea of glass answers the light in his hand.
constexpr Letters Call6{160.61f, 161.00f, 161.39f};
void the_sea_answers(Stage& s)
{
    night(s.w, s.t, -0.3f, 0.34f, 0.08f);
    s.w.fog_at = 340.0f;
    home(s, s.w, s.t);
    const float call = call_light(Call6, s.t);
    bottles_everywhere(s.w, s.t, 0.30f);
    s.w.bottles.pulse = 0.75f * call_light(Call6, s.t - 0.08f);
    s.w.bottles.glow = 0.22f;
    s.w.sun_light = s.w.sun_light * 0.7f;
    const Pose arms = Poses::hold(1.0f);
    Pose p = Poses::stand(s.t);
    p.arm_l = arms.arm_l;
    p.arm_r = arms.arm_r;
    p.nod = -16;
    const auto& man = s.put<Person>(p, Cast::castaway(1), on_ground(s.w, -0.3f, 2.4f), 0.15f);
    const V3 b = man.hands() + V3{0, 0.14f, 0};
    s.w.glasses.push_back(bottle(b, rot_z(0.15f), 0.42f, 0.9f + 1.6f * call));
    s.w.lights.push_back({b, ember(1.2f + 2.2f * call), 2.6f});
    call_rings(s.w, Call6, s.t, 0, 2.4f, 13.0f, ember(0.9f), 0.7f);
    s.cam = Camera::look({mix(-2.2f, -1.3f, s.u), 3.1f + 0.5f * s.u, -4.0f}, {0.3f, 2.0f, 9.0f}, 48);
    s.shoot();
    stars(s.f, s.cam, 1.1f, s.t);
    glow3(s.f, s.cam, b, 0.55f + 0.6f * call, ember(0.22f + 0.5f * call));
}

/// Light held up by one of the others.
void their_light(Stage& s, const Person& who, float power)
{
    const V3 b = who.hands() + V3{0, 0.14f, 0};
    s.w.glasses.push_back(bottle(b, rot_z(0.2f), 0.46f, 0.9f * power));
    s.w.lights.push_back({b + V3{0, 0, -0.25f}, ember(1.7f * power), 2.4f});
    glow3(s.f, s.cam, b, 0.5f, ember(0.2f * power));
}

// 2:42  Someone on the ice.
void on_the_ice(Stage& s)
{
    night(s.w, s.t, 1.6f, 0.4f, 0.06f);
    auto& w = s.w;
    w.sky.top = rgb(0x060a26);
    w.sky.mid = rgb(0x0c2648);
    w.sky.low = rgb(0x246a80);
    w.sky.aurora = 1.0f + 0.35f * s.m.snare;
    w.sky.cumulus = 0.0f;
    w.ambient = rgb(0x5ad0c0) * 0.34f;
    w.rim = rgb(0x7affd0) * 0.7f;
    w.sea.amp = 0.05f;
    w.sea.mirror = 0.3f;
    w.sea.body = rgb(0x0c4058);
    w.prepare();
    s.put<Floe>(V3{0.3f, 0, 1.0f}, 0.1f, 1.0f);
    s.put<Floe>(V3{-9.0f, 0, 13.0f}, 1.9f, 1.6f);
    s.put<Floe>(V3{10.0f, 0, 17.0f}, 0.7f, 2.0f);
    const float flap = 0.5f + 0.5f * std::sin(s.m.beat * Tau);
    s.put<Penguin>(V3{1.35f, 0.43f, -0.6f}, Pi + 0.3f, 1.1f, flap);
    s.put<Penguin>(V3{2.1f, 0.43f, -0.1f}, Pi + 0.1f, 0.95f, 1.0f - flap);
    s.put<Penguin>(V3{-1.7f, 0.43f, -0.3f}, Pi - 0.4f, 1.0f, flap);
    Pose p = Poses::stand(s.t);
    const Pose arms = Poses::hold(0.94f + 0.06f * std::sin(s.m.beat * Pi));
    p.arm_l = arms.arm_l;
    p.arm_r = arms.arm_r;
    p.nod = -14;
    const auto& who = s.put<Person>(p, Cast::polar(), V3{-0.35f, 0.43f, -0.4f}, Pi - 0.15f);
    their_light(s, who, 0.8f + 0.5f * s.m.snare);
    s.cam = Camera::look({mix(-1.8f, -0.6f, s.u), 1.25f, -5.6f}, {0.1f, 1.55f, 0}, 46);
    s.shoot();
    stars(s.f, s.cam, 1.2f, s.t);
}

// 2:45  Someone in a lighthouse.
void in_the_lighthouse(Stage& s)
{
    storm(s.w, s.t, 0.0f);
    auto& w = s.w;
    w.sky.top = rgb(0x0a1228);
    w.sky.mid = rgb(0x182a44);
    w.sky.low = rgb(0x345868);
    w.sea.amp = 1.3f;
    w.fog = rgb(0x24404e);
    w.prepare();
    auto& tower = s.put<Lighthouse>(V3{0, 0, 0}, 1.0f, 0.8f + 0.4f * s.m.snare);
    Pose p = Poses::stand(s.t);
    const Pose arms = Poses::hold(0.85f + 0.10f * std::sin(s.m.beat * Pi));
    p.arm_l = arms.arm_l;
    p.arm_r = arms.arm_r;
    p.nod = -8;
    const auto& who = s.put<Person>(p, Cast::keeper(), tower.gallery() + V3{-0.4f, -0.05f, -0.1f}, Pi - 0.1f, 1.15f);
    their_light(s, who, 1.1f);
    const float k = ease_io(s.u);
    s.cam = Camera::look({mix(-6.0f, -3.0f, k), mix(4.0f, 7.8f, k), mix(-16.0f, -8.6f, k)}, {mix(0.0f, -0.2f, k), mix(5.6f, 8.6f, k), 0},
                         46, 0.04f * std::sin(s.t * 1.5f));
    s.shoot();
    // Two beams turning once every two bars.
    const float a = s.m.beat * Pi * 0.25f;
    float x = 0, y = 0, z = 0;
    if (s.cam.project(tower.lamp(), s.f.w, s.f.h, x, y, z)) {
        for (int side = 0; side < 2; ++side) {
            const float dir = a + static_cast<float>(side) * Pi;
            const V3 d{std::sin(dir), -0.03f, std::cos(dir)};
            for (int k2 = 0; k2 < 46; ++k2) {
                const float r = 0.8f * std::pow(1.085f, static_cast<float>(k2));
                glow3(s.f, s.cam, tower.lamp() + d * r, 0.25f + 0.075f * r, rgb(0xffe2a0) * (0.16f / (1.0f + 0.06f * r)));
            }
        }
        glow(s.f, x, y, 5.0f + 2.0f * s.m.snare, rgb(0xffd890) * 0.6f);
    }
    rain(s.f, 0.7f, s.t, rgb(0xb8d8e4) * 0.4f, 0.4f);
}

// 2:49  Someone in the middle of a city.
void in_the_city(Stage& s)
{
    night(s.w, s.t, 0.5f, 0.3f, 0.09f);
    auto& w = s.w;
    w.sky.top = rgb(0x0a0828);
    w.sky.mid = rgb(0x2c1a58);
    w.sky.low = rgb(0xa84a7a);
    w.sky.halo = rgb(0xff80a0) * 0.12f;
    w.sky.cumulus = 0.0f;
    w.fog = rgb(0x5a2a62);
    w.fog_at = 90.0f;
    w.ambient = rgb(0x8a70c0) * 0.42f;
    w.rim = rgb(0xff90b8) * 0.10f;
    w.sea.on = false;
    s.put<City>(30.0f, s.t, 0.42f + 0.10f * s.m.snare);
    Pose p = Poses::sit_edge(s.t);
    p.lift = -0.29f;
    p.arm_l = {42, 10, 42};
    p.arm_r = {42, 10, 42};
    p.nod = 4;
    const V3 seat{-0.6f, 30.65f, -3.28f};
    const auto& who = s.put<Person>(p, Cast::city(), seat, Pi + 0.05f, 1.15f);
    const V3 b = who.hands() + V3{0, 0.08f, -0.08f};
    const float power = 0.9f + 0.5f * s.m.snare;
    s.w.glasses.push_back(bottle(b, rot_z(0.2f), 0.52f, power));
    s.w.lights.push_back({b + V3{0, 0.1f, -0.3f}, ember(1.7f * power), 2.0f});
    s.w.lights.push_back({b + V3{-0.5f, 0.75f, -1.3f}, ember(1.1f), 2.4f});
    const float back = ease_io(s.u);
    s.cam = Camera::look({mix(-1.9f, -4.0f, back), mix(31.8f, 34.2f, back), mix(-7.4f, -14.5f, back)},
                         {mix(-0.6f, 0.2f, back), mix(31.2f, 29.8f, back), 0}, 46);
    s.shoot();
    stars(s.f, s.cam, 0.6f, s.t);
    glow3(s.f, s.cam, b, 0.7f, ember(0.24f * power));
}

// 2:52  The picture, four times over: everybody's island, side by side on one sea.
void side_by_side(Stage& s)
{
    dusk(s.w, s.t);
    s.w.sea.amp = 0.10f;
    s.w.prepare();
    const float along = ease_io(prog(s.local, 0.2f, s.len - 0.6f));
    const float x = mix(-0.3f, 8.9f, along);
    const auto glass_at = [&](int i) {
        const float px = 3.0f * static_cast<float>(i);
        Glass g;
        g.size = 2.0f;
        g.pos = {px, 0.34f + 0.7f * s.w.sea_height(px, 0, 3), 0.15f * static_cast<float>(i % 2)};
        g.rot = rot_z(rad(i % 2 ? 80.0f : -80.0f) + 0.06f * std::sin(s.t * 1.7f + static_cast<float>(i)));
        g.inner_rot = rot_z(rad(i % 2 ? -80.0f : 80.0f));
        g.inner_scale = 0.042f;
        g.inner_offset = g.inner_rot.to_world({0.0f, -0.085f, 0.0f});
        g.inner_air = 0.85f;
        g.tint = rgb(0xb8e0e8);
        return g;
    };
    const auto near = [&](int i) { return std::fabs(3.0f * static_cast<float>(i) - x) < 3.6f; };
    if (near(0)) {
        World& in = s.inner();
        noon(in, s.t);
        in.sky.cumulus = 0.26f;
        in.fog_at = 120.0f;
        home(s, in, s.t);
        s.put_in<Person>(in, Poses::wave(s.m.beat * Pi), Cast::castaway(1), on_ground(in, -1.5f, -2.7f), Pi + 0.1f, 1.35f);
        Glass g = glass_at(0);
        g.inner = &in;
        s.w.glasses.push_back(g);
    }
    if (near(1)) {
        World& in = s.inner();
        night(in, s.t, 1.6f, 0.4f, 0.06f);
        in.sky.aurora = 1.2f;
        in.sky.cumulus = 0.0f;
        in.ambient = rgb(0x6ad8d0) * 0.55f;
        in.rim = rgb(0x7affd0) * 0.7f;
        in.sea.amp = 0.06f;
        in.sea.mirror = 0.3f;
        in.sea.body = rgb(0x0c5068);
        in.prepare();
        s.put_in<Floe>(in, V3{0, 0, 0.6f}, 0.1f, 1.35f);
        s.put_in<Person>(in, Poses::wave(s.m.beat * Pi), Cast::polar(), V3{-1.2f, 0.58f, -1.0f}, Pi, 1.4f);
        s.put_in<Penguin>(in, V3{1.4f, 0.58f, -0.8f}, Pi, 1.6f, 0.5f + 0.5f * std::sin(s.m.beat * Tau));
        in.lights.push_back({{-0.3f, 2.4f, -2.2f}, ember(1.6f), 2.4f, false});
        Glass g = glass_at(1);
        g.inner = &in;
        s.w.glasses.push_back(g);
    }
    if (near(2)) {
        World& in = s.inner();
        storm(in, s.t, s.m.snare > 0.6f && s.m.snare_index % 2 == 0 ? s.m.snare : 0.0f);
        in.sea.amp = 0.8f;
        in.sea.scale = 1.4f;
        in.sky.mid = in.sky.top = rgb(0x141f38);
        in.fog_at = 90.0f;
        in.prepare();
        const auto& l = s.put_in<Lighthouse>(in, V3{0, 0, 0}, 1.0f, 1.0f);
        in.lights.push_back({l.lamp() + V3{0, 0, -2.0f}, rgb(0xffd890) * 3.0f, 5.0f, false});
        Glass g = glass_at(2);
        g.inner = &in;
        g.inner_scale = 0.029f;
        s.w.glasses.push_back(g);
    }
    if (near(3))
        s.w.glasses.push_back(
            her_island(s, 2.0f, {9.0f, 0.34f + 0.7f * s.w.sea_height(9.0f, 0, 3), 0.1f}, 0.06f * std::sin(s.t * 1.7f + 3.0f), 1.0f, 1.0f));
    s.w.lights.push_back({{x, 0.9f, -1.0f}, rgb(0xffd8c0) * 0.7f, 1.8f});
    s.cam = Camera::look({x - 0.25f + 0.5f * along, 1.0f, -3.7f + 0.25f * std::sin(along * Pi)}, {x, 0.43f, 0}, 38);
    s.shoot();
    stars(s.f, s.cam, 1.0f, s.t);
}

// 2:58  So he builds. A bottle lands on every beat.
void building(Stage& s)
{
    noon(s.w, s.t);
    s.w.sky.sun_dir = norm(V3{-0.55f, 0.6f, -0.55f});
    s.w.sky.sun = {};
    home(s, s.w, s.t);
    bottles_everywhere(s.w, s.t, 0.0f);
    s.w.bottles.clear_r = 5.6f;
    s.w.bottles.density = 0.7f;
    const float built = clamp01(prog(s.local, 0.1f, 5.2f));
    const V3 at = on_ground(s.w, 0.6f, -3.4f) + V3{0, 0.12f, 0};
    const float bump = 0.03f * s.m.kick;
    s.put<Raft>(at + V3{0, bump, 0}, rot_y(0.75f) * rot_x(-0.10f), 0.10f + 0.16f * built, built * 1.02f, 0.05f);
    // He carries, hammers, hoists.
    const float side = std::fmod(s.m.beat * 0.25f, 1.0f);
    const float to = 0.5f - 0.5f * std::cos(side * Tau);
    Pose p = side < 0.5f ? Poses::walk(s.t * 13.0f) : Poses::kneel(0.45f);
    if (side >= 0.5f)
        p.arm_r = {130.0f - 80.0f * std::fabs(std::sin(s.m.beat * Pi)), 6, 24};
    if (built > 0.8f) {
        p = Poses::stand(s.t);
        const float pull = std::sin(s.m.beat * Pi);
        p.arm_l = {128 + 26 * pull, 4, 24};
        p.arm_r = {128 - 26 * pull, 4, 24};
        p.lean = -6;
    }
    s.put<Person>(p, Cast::castaway(1),
                  on_ground(s.w, mix(-2.6f, -1.05f, built > 0.8f ? 0.75f : to), mix(-1.6f, -4.0f, built > 0.8f ? 0.8f : to)),
                  built > 0.8f ? 1.2f : (side < 0.25f ? Pi - 0.6f : 1.3f));
    // Bottles in flight.
    for (int k = 0; k < 2 && built < 0.75f; ++k) {
        const float b = s.m.beat + static_cast<float>(k) * 0.5f;
        const float f = b - std::floor(b);
        const auto id = static_cast<std::uint32_t>(std::floor(b)) * 2u + static_cast<std::uint32_t>(k);
        const V3 from{-5.0f + 10.0f * hash1(id * 3u), 0.3f, -6.6f + 1.5f * hash1(id * 5u)};
        const V3 q = mix(from, at + V3{0, 0.3f, 0}, f) + V3{0, 5.2f * f * (1 - f), 0};
        Glass g = bottle(q, rot_z(s.t * 9.0f + static_cast<float>(k)) * rot_x(0.6f), 0.62f, 0.0f, 0.8f);
        g.tint = k ? rgb(0xe0a050) : rgb(0x5ad0a0);
        s.w.glasses.push_back(g);
    }
    s.cam = Camera::look(V3{mix(-3.4f, 0.4f, s.u), 2.0f + 0.3f * s.u, -11.4f} + sway(s.t, 0.02f), {-0.3f, 1.75f, -2.6f}, 43);
    s.shoot();
}

/// Sailor on a raft: standing with a hand on the mast or both arms up.
Person& aboard(Stage& s, const Raft& raft, const Ride& r, const Outfit& who, float x, float z, float turn, const Pose& pose, float yaw,
               const Face& face = {})
{
    (void)r;
    return s.put<Person>(pose, who, raft.deck(x, z), yaw + turn, 1.0f, face);
}

// 3:04  Off the beach, through the glass, into the evening.
void setting_sail(Stage& s)
{
    sunset(s.w, s.t, 0.25f);
    s.w.sky.sun_dir = norm(V3{0.12f, 0.17f, 1.0f});
    s.w.sea.amp = 0.16f;
    s.w.sea.deep = rgb(0x24408a);
    s.w.sea.body = rgb(0x6a5a9a);
    home(s, s.w, s.t);
    bottles_everywhere(s.w, s.t, 0.12f);
    const float z = mix(5.4f, 19.0f, ease_in(s.local / s.len * 0.75f) / 0.5625f);
    s.w.bottles.density = 0.62f;
    const Ride r = ride(s.w, 0.4f, z, 0.05f, 1.2f);
    const auto& raft = s.put<Raft>(r.pos + V3{0, 0.08f, 0}, r.rot, 0.38f, 1.0f, 0.5f);
    Pose p = Poses::stand(s.t);
    p.arm_r = {110, 10, 30};
    const Pose back = Poses::call(s.m.beat * Pi);
    const float wave = smooth(prog(s.local, 2.2f, 0.4f));
    aboard(s, raft, r, Cast::castaway(1), -0.55f, -0.45f, mix(0.0f, Pi, wave), mix(p, back, wave), 0.05f);
    s.w.lights.push_back({raft.lantern(), ember(1.4f), 2.2f});
    s.cam = Camera::look({mix(-2.6f, -1.2f, s.u), mix(1.9f, 3.6f, s.u), mix(-1.2f, 5.0f, ease_io(s.u))}, {0.35f, 1.4f, z}, 46);
    s.shoot();
    glow3(s.f, s.cam, raft.lantern(), 0.4f, ember(0.4f));
}

// 3:10  The island gets small behind him.
void leaving_home(Stage& s)
{
    sunset(s.w, s.t, 0.65f);
    s.w.sky.sun_dir = norm(V3{0.5f, 0.12f, -1.0f});
    s.w.sky.sun = {};
    s.w.sky.halo = {};
    s.w.sky.cumulus = 0.34f;
    s.w.sea.amp = 0.22f;
    const float away = 14.0f + 9.5f * s.local;
    // The raft stays near the origin; the island drifts off.
    s.w.land.isles[0] = {-3.5f, away, 6.0f, 0.95f};
    s.w.land.count = 1;
    s.w.prepare();
    s.put<Palm>(on_ground(s.w, -1.9f, away + 1.4f), 5.0f, 0.28f, -0.5f, 0.0f, s.t);
    s.w.bottles.on = true;
    s.w.bottles.time = s.t;
    s.w.bottles.density = 0.45f;
    s.w.bottles.size = 0.6f;
    s.w.bottles.glow = 0.12f;
    s.w.bottles.shift_z = std::fmod(9.5f * s.local, 0.0f + 64.0f);
    s.w.bottles.clear_r = 2.6f;
    const Ride r = ride(s.w, 0, 0, Pi, 1.2f);
    const auto& raft = s.put<Raft>(r.pos + V3{0, 0.08f, 0}, r.rot, 0.40f, 1.0f, 0.6f);
    const float turn = ease_io(prog(s.local, 2.9f, 0.7f));
    Pose look_back = Poses::stand(s.t);
    look_back.arm_l = {8, 10, 10};
    Pose ahead = Poses::stand(s.t);
    ahead.arm_r = {118, 20, 10};
    ahead.nod = -6;
    ahead.lean = 5;
    aboard(s, raft, r, Cast::castaway(1), -0.75f, 0.55f, mix(Pi, 0.0f, turn), mix(look_back, ahead, turn), Pi,
           Face{.open = 1.0f, .look_x = 0, .look_y = 0, .mouth = 0, .smile = turn, .brow = 0.5f, .detail = 0.0f, .shine = {}});
    s.w.lights.push_back({raft.lantern(), ember(1.6f), 2.2f});
    s.w.lights.push_back({{0.8f, 2.4f, -3.4f}, rgb(0xffb080) * 0.8f, 3.0f, false});
    s.cam = Camera::look(V3{2.3f - 0.8f * s.u, 1.75f, -5.2f} + sway(s.t, 0.05f), {0.05f, 1.55f, 1.0f}, 46, 0.03f * std::sin(s.t * 1.4f));
    s.shoot();
    glow3(s.f, s.cam, raft.lantern(), 0.4f, ember(0.35f));
}

// 3:17  The riff again, and he rides it: big blue swells, a whale alongside.
void on_the_swell(Stage& s)
{
    noon(s.w, s.t);
    s.w.sea.amp = 1.15f;
    s.w.sea.scale = 2.6f;
    s.w.sea.spread = 0.5f;
    s.w.sea.crest = 0.42f;
    s.w.sea.time = s.t * 1.35f;
    s.w.sea.glitter = 0.4f;
    s.w.sky.sun_dir = norm(V3{-0.6f, 0.6f, -0.35f});
    s.w.sky.sun = {};
    s.w.prepare();
    const float x = 7.0f * s.local;
    const Ride r = ride(s.w, x, 0, Pi * 0.5f, 1.3f, 1.1f);
    const auto& raft = s.put<Raft>(r.pos + V3{0, 0.08f, 0}, r.rot, 0.46f, 1.0f, 0.1f);
    Pose p = Poses::wave(s.m.beat * Pi * 0.5f);
    p.arm_l = {95, 8, 20};
    p.lean = 6 + 6 * std::sin(s.t * 1.7f);
    aboard(s, raft, r, Cast::castaway(1), 0.1f, -0.75f, 0.0f, p, Pi * 0.5f);
    const float dive = s.local * 1.25f + 0.4f;
    const float wx = x + 3.4f, wz = 6.4f;
    s.put<Whale>(V3{wx, s.w.sea_height(wx, wz, 3) - 0.9f + 1.25f * std::sin(dive), wz}, rot_y(Pi * 0.5f) * rot_x(-0.42f * std::cos(dive)),
                 0.75f, s.t * 3.0f);
    s.cam = Camera::look({x - 1.6f + 2.4f * s.u, std::max(1.7f + r.pos.y * 0.7f, s.w.sea_height(x - 1.0f, -6.4f, 4) + 0.7f), -6.6f},
                         {x + 0.7f, r.pos.y * 0.8f + 1.25f, 0.6f}, 50, 0.06f * std::sin(s.t * 1.3f));
    s.shoot();
    for (std::uint32_t i = 0; i < 40; ++i) {
        // Bow spray, one burst per guitar note.
        const float age = s.m.guitar_since + 0.05f * hash1(i * 3u);
        const V3 q = r.pos + r.rot.to_world({(hash1(i * 5u) - 0.5f) * 2.0f, 0.1f, 1.4f}) +
                     V3{(1.2f * hash1(i * 7u) - 0.3f) * age * 3.0f, (2.2f + 2.0f * hash1(i * 9u)) * age - 5.0f * age * age,
                        (hash1(i * 11u) - 0.6f) * 3.0f * age};
        dot3(s.f, s.cam, q, V3{0.9f, 1.0f, 1.0f} * std::max(0.0f, 0.9f - age * 1.3f));
    }
    if (std::sin(dive) > 0.6f) {
        const V3 blow{wx + 1.4f, s.w.sea_height(wx, wz, 3) + 0.5f, wz};
        for (std::uint32_t i = 0; i < 26; ++i)
            dot3(s.f, s.cam, blow + V3{(hash1(i * 3u) - 0.5f) * 1.2f, 2.2f * hash1(i * 5u), 0}, V3{0.8f, 0.9f, 1.0f} * 0.5f, false);
    }
}

// 3:23  One small sail against the whole sun, and every note a light on the water.
void across_the_sun(Stage& s)
{
    sunset(s.w, s.t, 0.6f);
    s.w.sky.sun_dir = norm(V3{0.0f, mix(0.25f, 0.10f, s.u), 1.0f});
    s.w.sky.sun_r = 0.34f;
    s.w.sky.sun = V3{1.0f, 0.34f, 0.07f} * 1.15f;
    s.w.sky.halo = rgb(0xff7040) * 0.22f;
    s.w.sea.deep = rgb(0x2a1450);
    s.w.sea.body = rgb(0x6a2058);
    s.w.sky.cumulus = 0.12f;
    s.w.sea.amp = 0.35f;
    s.w.sea.scale = 1.8f;
    s.w.sea.glitter = 0.35f;
    s.w.prepare();
    const float x = mix(-7.5f, 7.0f, s.u);
    const Ride r = ride(s.w, x, 9.0f, Pi * 0.5f, 1.2f);
    const auto& raft = s.put<Raft>(r.pos + V3{0, 0.08f, 0}, r.rot, 0.42f, 1.0f, 0.35f);
    Pose p = Poses::stand(s.t);
    p.arm_r = {104, 6, 6};
    p.lean = 6;
    aboard(s, raft, r, Cast::castaway(1), 0.0f, -0.7f, 0.0f, p, Pi * 0.5f);
    s.w.lights.push_back({raft.lantern(), ember(2.0f), 2.6f});
    for (int k = 0; k < 8; ++k) {
        const int i = s.m.guitar_index - k;
        if (i < 1)
            break;
        const float at = static_cast<float>(Timing::Guitar[i]) * 0.001f, age = s.t - at;
        const float then = mix(-7.5f, 7.0f, (at - (s.t - s.local)) / s.len);
        const auto id = static_cast<std::uint32_t>(i);
        s.w.rings.push_back({then - 0.6f, 6.5f - 3.6f * hash1(id * 3u), 0.2f + 2.2f * age, 0.14f + 0.16f * age,
                             rgb(0xffe090) * (2.6f * std::exp(-age * 1.8f))});
    }
    s.cam = Camera::look({x * 0.45f, 1.5f, -5.0f}, {x * 0.62f, 2.7f, 9.0f}, 44);
    s.shoot();
    glow3(s.f, s.cam, raft.lantern(), 0.5f, ember(0.6f));
    for (int i = 0; i < 5; ++i) {
        const float k = static_cast<float>(i);
        gull(s.f, 30.0f + 15.0f * k + 9.0f * s.u + 4.0f * std::sin(s.t + k),
             26.0f + 6.0f * std::fabs(k - 2.0f) + 2.0f * std::sin(s.t * 1.3f + k), 4.0f, s.t * 8.0f + k * 1.3f, rgb(0x3a1430));
    }
}

void outro_night(World& w, float t)
{
    night(w, t, -0.55f, 0.42f, 0.06f);
    w.sky.cumulus = 0.0f;
    w.sky.low = rgb(0x1c4a7a);
    w.fog = rgb(0x1c4a7a) * 0.8f;
    w.sea.glitter = 0.35f;
    w.sea.amp = 0.16f;
}

// 3:29  Night. His lantern calls: short, long, short. The second time, one answers.
void one_answers(Stage& s)
{
    outro_night(s.w, s.t);
    s.w.prepare();
    const float call = outro_light(s.t);
    const Ride r = ride(s.w, 0, 0, 0.0f, 1.2f);
    const auto& raft = s.put<Raft>(r.pos + V3{0, 0.08f, 0}, r.rot, 0.30f, 1.0f, 0.45f + 0.9f * call);
    const float seen = smooth(prog(s.t, 215.45f, 0.35f));
    Pose p = Poses::stand(s.t);
    p.arm_r = {mix(12.0f, 88.0f, seen), 6, 6};
    p.lean = 4;
    aboard(s, raft, r, Cast::castaway(1), 0.62f, 0.15f, 0.12f, p, 0.0f);
    s.w.lights.push_back({raft.lantern(), ember(1.5f + 3.2f * call), 3.2f});
    outro_rings(s.w, s.t, 0, 1.0f, 9.0f, ember(1.0f), 0.5f);
    // The answer, a letter behind.
    const float reply = s.t > 214.7f ? call_light(Calls[1], s.t - 0.42f) : 0.0f;
    const V3 far{36.0f, 1.2f, 88.0f};  // open water, clear of the sail
    s.w.lights.push_back({far, ember(12.0f * reply), 10.0f});
    s.cam = Camera::look(V3{-1.4f + 0.9f * s.u, 2.35f, -6.4f} + sway(s.t, 0.04f), {0.45f, 1.85f, 3.0f}, 45, 0.03f * std::sin(s.t));
    s.shoot();
    stars(s.f, s.cam, 1.5f, s.t);
    glow3(s.f, s.cam, raft.lantern(), 0.45f + 0.6f * call, ember(0.4f + 0.7f * call));
    glow3(s.f, s.cam, far, 1.0f + 1.6f * reply, ember(0.25f * smooth(prog(s.t, 215.0f, 0.4f)) + 2.2f * reply), false);
}

// 3:36  It is her.
void it_is_her(Stage& s)
{
    outro_night(s.w, s.t);
    auto& w = s.w;
    w.land.isles[0] = {4.2f, 6.5f, 5.0f, 0.9f};
    w.land.isles[1] = {6.8f, 8.6f, 2.8f, 1.7f};
    w.land.count = 2;
    w.prepare();
    s.put<Palm>(on_ground(w, 5.8f, 8.0f), 3.8f, 0.6f, 2.7f, 0.0f, s.t);
    s.put<Palm>(on_ground(w, 7.0f, 8.6f), 4.6f, 0.35f, 0.1f, 0.0f, s.t + 2);
    const float call = outro_light(s.t);
    const float near = ease_out(s.local / s.len);
    const float x = mix(-6.5f, -1.6f, near);
    const Ride r = ride(w, x, 4.2f, Pi * 0.5f, 1.2f);
    const auto& raft = s.put<Raft>(r.pos + V3{0, 0.08f, 0}, r.rot, 0.28f * (1.0f - 0.6f * near), 1.0f, 0.4f + 0.7f * call);
    aboard(s, raft, r, Cast::castaway(1), -0.45f, 0.75f, 0.0f, Poses::call(s.m.beat * Pi), Pi * 0.5f);
    s.w.lights.push_back({raft.lantern(), ember(1.3f + 2.0f * call), 2.8f});
    const float reply = outro_light(s.t - 0.2f);
    const V3 feet = on_ground(w, mix(3.0f, 1.0f, near), 4.4f);
    Pose p = Poses::hold(0.92f + 0.08f * std::sin(s.m.beat * Pi));
    p.lift = 0.08f * std::fabs(std::sin(s.m.beat * Pi));
    const auto& she = s.put<Person>(
        p, Cast::sailor_woman(), feet, -Pi * 0.5f - 0.35f, 1.05f,
        Face{.open = 1.0f, .look_x = 0, .look_y = 0, .mouth = 0.4f, .smile = 1.0f, .brow = 0.6f, .detail = 0.0f, .shine = {}});
    const V3 b = she.hands() + V3{0, 0.14f, 0};
    w.glasses.push_back(bottle(b, rot_z(-0.1f), 0.46f, 0.8f + 1.0f * reply));
    w.lights.push_back({b + V3{-0.2f, 0, -0.2f}, ember(1.4f + 2.0f * reply), 2.6f});
    outro_rings(w, s.t, x + 1.0f, 4.2f, 7.0f, ember(0.8f), 0.4f);
    outro_rings(w, s.t - 0.2f, 1.0f, 3.6f, 7.0f, rgb(0xffd070) * 0.7f, 0.4f);
    s.cam = Camera::look({mix(-3.6f, -1.2f, s.u), 2.0f, mix(-8.0f, -5.6f, s.u)}, {mix(-0.9f, 0.1f, s.u), 1.75f, 4.6f}, 48);
    s.shoot();
    stars(s.f, s.cam, 1.4f, s.t);
    glow3(s.f, s.cam, raft.lantern(), 0.4f + 0.4f * call, ember(0.35f + 0.5f * call));
    glow3(s.f, s.cam, b, 0.4f + 0.4f * reply, ember(0.3f + 0.5f * reply));
}

// 3:42  Two on the raft now, and behind them the horizon starts to blink.
void two_aboard(Stage& s)
{
    outro_night(s.w, s.t);
    s.w.prepare();
    const float call = outro_light(s.t);
    const Ride r = ride(s.w, 0, 0, Pi, 1.2f, 0.7f);
    const auto& raft = s.put<Raft>(r.pos + V3{0, 0.08f, 0}, r.rot, 0.30f, 1.0f, 0.4f + 0.7f * call);
    const Face happy{.open = 1.0f,
                     .look_x = 0.0f,
                     .look_y = 0.1f,
                     .mouth = 0.25f * s.m.voice,
                     .smile = 0.9f,
                     .brow = 0.6f,
                     .detail = 1.0f,
                     .shine = ember(0.4f + 0.6f * call)};
    Pose a = Poses::stand(s.t), b = Poses::stand(s.t + 1.0f);
    a.side = -5 + 3 * std::sin(s.m.beat * Pi);
    b.side = 5 + 3 * std::sin(s.m.beat * Pi);
    a.turn = mix(-26.0f, 6.0f, smooth(prog(s.local, 2.2f, 0.7f)));
    b.turn = mix(26.0f, -6.0f, smooth(prog(s.local, 2.2f, 0.7f)));
    a.arm_l = {20, 34, 10};
    const float lift = smooth(prog(s.t, 226.6f, 0.6f));
    b.arm_r = {mix(10.0f, 160.0f, lift), 20, 8};
    a.arm_r = {mix(10.0f, 160.0f, lift), 24, 8};
    aboard(s, raft, r, Cast::castaway(1), 0.36f, 0.92f, 0.0f, a, Pi, happy);
    aboard(s, raft, r, Cast::sailor_woman(), -0.36f, 0.92f, 0.0f, b, Pi, happy);
    const V3 lamp = raft.lantern() + V3{0, 0, -0.1f};
    s.w.lights.push_back({lamp + V3{0, -0.25f, -0.9f}, ember(1.1f + 0.8f * call), 2.0f});
    s.cam = Camera::look(V3{0.3f * std::sin(s.t * 0.5f), 1.85f, mix(-4.6f, -3.9f, s.u)}, {0, 1.55f, 0}, 42, 0.02f * std::sin(s.t * 1.2f));
    s.shoot();
    stars(s.f, s.cam, 1.4f, s.t);
    glow3(s.f, s.cam, lamp, 0.35f + 0.3f * call, ember(0.3f + 0.4f * call));
    for (std::uint32_t i = 0; i < 16; ++i) {
        const float on = smooth(prog(s.t, 223.2f + 0.32f * static_cast<float>(i), 0.3f));
        const float reply = outro_light(s.t - 0.25f - 0.35f * hash1(i * 5u));
        const V3 q{-70.0f + 140.0f * (static_cast<float>(i) + hash1(i * 3u)) / 16.0f, 1.0f, 90.0f + 30.0f * hash1(i * 7u)};
        glow3(s.f, s.cam, q, 0.9f + 0.9f * reply, ember(on * (0.45f + 1.4f * reply)));
    }
}

// 3:48  Past the rock: the keeper swings the big light round for them.
void past_the_lighthouse(Stage& s)
{
    outro_night(s.w, s.t);
    s.w.sea.amp = 0.26f;
    s.w.prepare();
    const float call = outro_light(s.t);
    auto& tower = s.put<Lighthouse>(V3{5.4f, 0, 16.0f}, 1.0f, 0.4f + 1.0f * call);
    s.put<Person>(Poses::wave(s.m.beat * Pi), Cast::keeper(), tower.gallery() + V3{0, -0.05f, -0.1f}, Pi + 0.3f, 1.3f);
    const float x = mix(-6.0f, 3.5f, s.u);
    const Ride r = ride(s.w, x, 3.0f, Pi * 0.5f, 1.2f);
    const auto& raft = s.put<Raft>(r.pos + V3{0, 0.08f, 0}, r.rot, 0.36f, 1.0f, 0.4f + 0.7f * call);
    aboard(s, raft, r, Cast::castaway(1), -0.4f, 0.75f, 0.6f, Poses::call(s.m.beat * Pi), Pi * 0.5f);
    aboard(s, raft, r, Cast::sailor_woman(), 0.4f, -0.75f, -0.9f, Poses::wave(s.m.beat * Pi + 1.0f), Pi * 0.5f);
    s.w.lights.push_back({raft.lantern(), ember(1.4f + 2.2f * call), 2.8f});
    s.w.lights.push_back({tower.lamp() + V3{-1.6f, 0, -2.0f}, rgb(0xffe0a0) * (2.0f + 7.0f * call), 6.0f});
    outro_rings(s.w, s.t, 5.4f, 16.0f, 15.0f, rgb(0xffd890) * 0.9f, 0.8f);
    s.cam = Camera::look({mix(-3.0f, 0.4f, s.u), 1.7f, -5.4f}, {mix(0.2f, 3.4f, s.u), mix(3.2f, 4.2f, s.u), 9.0f}, 54);
    s.shoot();
    stars(s.f, s.cam, 1.3f, s.t);
    glow3(s.f, s.cam, raft.lantern(), 0.4f + 0.4f * call, ember(0.35f + 0.5f * call));
    const float a = s.m.beat * Pi * 0.25f + 0.6f;
    for (int side = 0; side < 2; ++side) {
        const float dir = a + static_cast<float>(side) * Pi;
        const V3 d{std::sin(dir), -0.04f, std::cos(dir)};
        for (int k = 0; k < 48; ++k) {
            const float q = 0.8f * std::pow(1.09f, static_cast<float>(k));
            glow3(s.f, s.cam, tower.lamp() + d * q, 0.25f + 0.07f * q, rgb(0xffe2a0) * ((0.10f + 0.16f * call) / (1.0f + 0.05f * q)));
        }
    }
    glow3(s.f, s.cam, tower.lamp(), 1.6f + 2.4f * call, rgb(0xffd890) * (0.35f + 0.9f * call));
}

// 3:55  Rafts from every side fall in.
void flotilla(Stage& s)
{
    outro_night(s.w, s.t);
    s.w.sea.amp = 0.20f;
    s.w.sea.glitter = 0.0f;
    s.w.sky.sun = {};
    s.w.sky.halo = {};
    s.w.fog_at = 420.0f;
    s.w.prepare();
    const float call = outro_light(s.t);
    struct Boat {
        float x, z, from;
        int who;
    };
    constexpr std::array<Boat, 8> Boats{{{0, 0, 0, 0},
                                         {-4.8f, 4.5f, -9, 1},
                                         {4.9f, 3.6f, 9, 2},
                                         {-8.6f, 11.0f, -14, 3},
                                         {1.6f, 10.5f, 5, 1},
                                         {9.6f, 11.5f, 14, 0},
                                         {-3.0f, 18.0f, -8, 2},
                                         {6.0f, 20.0f, 9, 3}}};
    const float up = ease_io(s.u);
    for (size_t i = 0; i < Boats.size(); ++i) {
        const auto& b = Boats[i];
        const float arrive = 1.0f - ease_out(prog(s.local, 0.35f * static_cast<float>(i), 3.2f));
        const float x = b.x + b.from * arrive, z = b.z + 5.0f * arrive;
        const Ride r = ride(s.w, x, z, Pi + 0.18f * std::sin(static_cast<float>(i) * 2.1f), 1.2f);
        const auto& raft =
            s.put<Raft>(r.pos + V3{0, 0.08f, 0}, r.rot, 0.34f, 1.0f, 0.45f + 0.8f * outro_light(s.t - 0.06f * static_cast<float>(i)));
        const Pose p = Poses::wave(s.m.beat * Pi + static_cast<float>(i));
        const std::array<Outfit, 4> who{Cast::castaway(1), Cast::polar(), Cast::keeper(), Cast::city()};
        aboard(s, raft, r, who[static_cast<size_t>(b.who)], 0.55f, 0.8f, 0.0f, p, Pi);
        if (i == 0)
            aboard(s, raft, r, Cast::sailor_woman(), -0.5f, 0.8f, 0.0f, Poses::wave(s.m.beat * Pi + 1.0f), Pi);
        s.w.lights.push_back({raft.lantern(), ember(1.2f + 2.0f * call), 2.6f});
    }
    s.cam = Camera::look({mix(-2.5f, 1.5f, s.u), mix(1.9f, 8.5f, up), mix(-6.5f, -11.0f, up)},
                         {0, mix(1.9f, 1.0f, up), mix(4.0f, 7.0f, up)}, 50);
    outro_rings(s.w, s.t, 0, 2.0f, 10.0f, ember(0.7f), 0.5f);
    s.shoot();
    stars(s.f, s.cam, 1.3f, s.t);
    for (size_t i = 0; i < Boats.size(); ++i) glow3(s.f, s.cam, s.w.lights[i].pos, 0.4f + 0.45f * call, ember(0.35f + 0.55f * call));
}

// 4:01  Up. The light spreads from island to island, one more circle with each call.
void it_spreads(Stage& s)
{
    outro_night(s.w, s.t);
    s.w.sea.glitter = 0.0f;
    s.w.sky.sun = {};
    s.w.sky.halo = {};
    s.w.sea.deep = rgb(0x030d2c);
    s.w.sea.body = rgb(0x0a2850);
    s.w.fog_at = 900.0f;
    s.w.fog = rgb(0x0e2c58);
    auto& f = s.w.isles;
    f.on = true;
    f.cell = 30.0f;
    f.density = 0.95f;
    f.time = s.t;
    f.clear_r = 16.0f;
    f.lit = 1.0f;
    const float rise = s.u;
    // The circle widens with every call.
    const int n = call_index(s.t);
    float reach = 24.0f;
    for (int i = 9; i <= n; ++i)
        reach += 62.0f * ease_out(prog(s.t, Calls[static_cast<size_t>(i)].s1, 1.6f)) * (0.8f + 0.5f * static_cast<float>(i - 9));
    f.lit_r = reach;
    f.glow = 0.9f;
    s.w.prepare();
    outro_rings(s.w, s.t, 0, 0, 78.0f, ember(0.55f), 5.0f, 2);
    const float h = 15.0f * std::pow(19.0f, ease_io(rise * 0.94f + 0.03f));
    const float el = mix(0.62f, 1.18f, smooth(rise));
    const float az = 0.5f * rise;
    s.cam = Camera::look(V3{std::sin(az) * std::cos(el), std::sin(el), -std::cos(az) * std::cos(el)} * h, {0, 0, 0}, 50);
    s.shoot();
    // The flotilla itself.
    for (std::uint32_t i = 0; i < 26; ++i) {
        const float a = static_cast<float>(i) * 2.399f + s.t * 0.05f, r = 1.9f * std::sqrt(static_cast<float>(i));
        glow3(s.f, s.cam, {std::sin(a) * r, 1.2f, std::cos(a) * r}, 0.16f + 0.011f * h, ember(0.35f + 0.8f * outro_light(s.t)));
    }
    isle_lamps(s, 0.55f, 0.8f + 0.0055f * h, 560.0f, 0.0035f, [](float t) { return outro_light(t); });
}

void deep_space(World& w, float t)
{
    auto& s = w.sky;
    s.kind = Sky::Kind::Space;
    s.top = rgb(0x05051a);
    s.mid = rgb(0x070720);
    s.low = rgb(0x0a0826);
    s.sun_dir = norm(V3{-0.85f, 0.45f, 0.55f});
    s.sun = {};
    s.halo = {};
    s.time = t;
    w.sea.on = false;
    w.sun_light = V3{1.0f, 0.95f, 0.9f} * 1.0f;
    w.ambient = rgb(0x3a5aa0) * 0.10f;
    w.bounce = rgb(0x203060) * 0.10f;
    w.rim = rgb(0x5aa8ff) * 1.4f;
    w.fog = {};
    w.fog_at = 1e7f;
}

std::array<Planet::Wave, 6> planet_waves(float t)
{
    std::array<Planet::Wave, 6> out{};
    const int i = call_index(t);
    size_t k = 0;
    for (int c = std::max(0, i - 1); c <= i && i >= 0; ++c) {
        const auto& l = Calls[static_cast<size_t>(c)];
        out[k++] = {t - l.s1, 0.8f};
        out[k++] = {t - l.o, 1.35f};
        out[k++] = {t - l.s2, 0.8f};
    }
    return out;
}

/// Stars in every direction.
void deep_stars(Stage& s, float amount, float turn)
{
    for (std::uint32_t i = 0; i < 620; ++i) {
        const float y = hash1(i * 5u + 11u) * 2 - 1, a = hash1(i * 5u + 12u) * Tau + turn, r = std::sqrt(1 - y * y);
        const float m = hash1(i * 5u + 13u);
        float px = 0, py = 0, pz = 0;
        if (!s.cam.project(s.cam.pos + V3{std::sin(a) * r, y, std::cos(a) * r} * 1000.0f, s.f.w, s.f.h, px, py, pz) ||
            !s.f.inside(static_cast<int>(px), static_cast<int>(py)))
            continue;
        if (s.f.depth[s.f.at(static_cast<int>(px), static_cast<int>(py))] < Far * 0.5f)
            continue;
        dot_at(s.f, px, py,
               mix(rgb(0xa8c8ff), rgb(0xffe0c0), hash1(i * 7u)) *
                   (amount * (0.15f + 1.0f * pow4(m)) * (0.8f + 0.2f * fsin(s.t * 3.0f + static_cast<float>(i)))));
    }
}

/// Air glow around a sphere, by how closely each ray passes it.
void atmosphere(Stage& s, const V3& c, float r, float power)
{
    const V3 oc = c - s.cam.pos;
    const V3 sun = s.w.sky.sun_dir;
    static const V3 Air = rgb(0x3f9cff);
    for (int y = 0; y < s.f.h; ++y)
        for (int x = 0; x < s.f.w; ++x) {
            const V3 rd = s.cam.ray(static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f, s.f.w, s.f.h);
            const V3 near = rd * dot(oc, rd) - oc;
            const float miss = length(near) / r;
            const float q = (miss - 1.0f) / 0.075f;
            if (q < -1.2f || q > 6.0f)
                continue;
            const float side = 0.30f + 0.70f * clamp01(0.5f + 0.6f * dot(norm(near), sun));
            s.f.px[s.f.at(x, y)] += Air * (power * side * (q < 0.0f ? std::exp(q * 2.2f) : std::exp(-q * 1.0f)));
        }
}

// 4:11  A whole planet of it. The call goes round the world.
void the_planet(Stage& s)
{
    deep_space(s.w, s.t);
    const float out = ease_io(s.u);
    const float lit = mix(0.35f, 1.0f, smooth(s.u * 1.6f));
    s.put<Planet>(V3{0, 0, 0}, 1.0f, -0.35f + 0.05f * s.local, lit, s.t, planet_waves(s.t));
    const float d = mix(1.75f, 3.5f, out);
    s.cam = Camera::look({mix(0.0f, -0.4f, out), mix(1.05f, 0.35f, out), -d}, {0, mix(0.75f, 0.0f, ease_out(s.u * 1.4f)), 0}, 46,
                         mix(0.30f, 0.0f, out));
    s.shoot();
    deep_stars(s, 2.6f, 0.01f * s.local);
    atmosphere(s, {0, 0, 0}, 1.0f, 0.75f);
    s.look.bloom = 0.55f;
}

// 4:24  And the planet is in a bottle.
void planet_in_a_bottle(Stage& s)
{
    deep_space(s.w, s.t);
    s.w.ambient = rgb(0x6a9ae0) * 0.42f;
    World& in = s.inner();
    deep_space(in, s.t);
    s.put_in<Planet>(in, V3{0, 0, 0}, 1.0f, 0.28f + 0.05f * s.local, 1.0f, s.t, planet_waves(s.t));
    const float out = 0.70f * ease_io(prog(s.local, 0.0f, 7.0f)) + 0.30f * s.u;
    const float roll = 0.32f * ease_io(prog(s.local, 2.0f, 9.0f));
    Glass g;
    g.size = 5.2f;
    g.rot = rot_z(-0.42f + roll) * rot_x(0.12f);
    g.pos = {0, 0, 0};
    g.inner = &in;
    g.inner_scale = 1.0f / g.size;
    g.inner_rot = M3{g.rot.to_local({1, 0, 0}), g.rot.to_local({0, 1, 0}), g.rot.to_local({0, 0, 1})};
    g.inner_air = 0.12f;
    g.tint = rgb(0x9ad8f0);
    s.w.glasses.push_back(g);
    const float d = mix(3.5f, 13.5f, out);
    s.cam = Camera::look({-0.4f * (1.0f - out), 0.35f + 0.9f * out, -d}, {0.0f, 0.75f * out, 0}, 46);
    s.shoot();
    deep_stars(s, 2.6f, 0.01f * s.local + 0.12f);
    atmosphere(s, {0, 0, 0}, 1.0f, 0.75f * (1.0f - 0.4f * out));
    s.look.bloom = 0.5f;
}

// 4:33  And that bottle is one of very many.
void galaxy(Stage& s)
{
    deep_space(s.w, s.t);
    s.w.ambient = rgb(0x6a9ae0) * 0.35f;
    const float out = ease_io(s.u * 0.96f);
    const float d = mix(13.5f, 128.0f, out);
    const float el = mix(0.092f, 0.92f, smooth(s.u * 1.1f));
    s.cam = Camera::look({0, std::sin(el) * d, -std::cos(el) * d}, {0, mix(0.8f, 0.0f, out), 0}, 46, 0.22f * smooth(s.u));
    const float call = outro_light(s.t);
    const float spin = 0.05f * s.local;
    // Real glass near the camera's path, light further out.
    for (std::uint32_t i = 0; i < 34; ++i) {
        const float r = i == 0 ? 0.0f : 7.5f + 1.25f * static_cast<float>(i);
        const float a = static_cast<float>(i) * 2.399f + spin * (18.0f / (r + 9.0f)) * 2.0f;
        Glass g = bottle({std::sin(a) * r, (hash1(i * 3u) - 0.5f) * 4.0f * (i ? 1.0f : 0.0f), -std::cos(a) * r},
                         rot_z(-0.1f + (i ? s.t * 0.25f + static_cast<float>(i) : 0.0f)) * rot_x(i ? static_cast<float>(i) * 0.9f : 0.12f),
                         i ? 2.4f + 1.4f * hash1(i * 5u) : 5.2f, 0.8f + 1.0f * outro_light(s.t - 0.012f * r), 0.0f);
        g.tint = mix(rgb(0x9ad8f0), rgb(0xa0f0c8), hash1(i * 7u));
        if (i == 0) {
            World& in = s.inner();
            deep_space(in, s.t);
            s.put_in<Planet>(in, V3{0, 0, 0}, 1.0f, 0.76f + 0.05f * s.local, 1.0f, s.t, planet_waves(s.t));
            g.inner = &in;
            g.inner_scale = 1.0f / g.size;
            g.inner_rot = M3{g.rot.to_local({1, 0, 0}), g.rot.to_local({0, 1, 0}), g.rot.to_local({0, 0, 1})};
            g.inner_air = 0.12f;
            g.glow = ember(0.06f + 0.10f * call);
            g.tint = rgb(0x9ad8f0);
        }
        else
            g.glow = g.glow * smooth(s.u * 3.0f);
        s.w.glasses.push_back(g);
    }
    s.shoot();
    for (std::uint32_t i = 0; i < 5200; ++i) {
        const float k = hash1(i * 7u + 1u);
        const float r = 9.0f + 62.0f * std::pow(k, 0.8f);
        const float arm = static_cast<float>(i % 2u) * Pi;
        const float loose = (hash1(i * 7u + 2u) + hash1(i * 7u + 3u) + hash1(i * 7u + 4u) - 1.5f) * (i % 5u == 0u ? 2.4f : 0.85f);
        const float a = arm + 2.6f * std::log(r) + loose + spin * (18.0f / (r + 9.0f)) * 2.0f;
        const float y = (hash1(i * 7u + 5u) + hash1(i * 7u + 6u) - 1.0f) * 5.0f * std::exp(-r / 45.0f);
        const float wave = outro_light(s.t - 0.012f * r);
        const V3 tone = mix(rgb(0xffb050), rgb(0x8ad0ff), clamp01(r / 60.0f + 0.4f * (hash1(i * 11u) - 0.5f)));
        dot3(s.f, s.cam, {std::sin(a) * r, y, -std::cos(a) * r},
             tone * ((0.16f + 0.75f * pow4(hash1(i * 13u))) * (1.0f + 1.6f * wave) * smooth(s.u * 3.0f)));
    }
    glow3(s.f, s.cam, {0, 0, 0}, 9.0f, ember((0.30f + 0.35f * call) * smooth(s.u * 1.6f - 0.4f)), false);
    deep_stars(s, mix(2.6f, 0.9f, s.u), 0.216f);
    s.look.bloom = 0.5f;
}

// 4:42  A dark beach. One bottle at your feet, still calling.
void your_shore(Stage& s)
{
    night(s.w, s.t, 0.5f, 0.45f, 0.05f);
    auto& w = s.w;
    w.sky.top = rgb(0x05051a);
    w.sky.mid = rgb(0x0b1034);
    w.sky.low = rgb(0x1a2c58);
    w.sky.sun = {};
    w.sky.halo = {};
    w.sky.cumulus = 0.0f;
    w.fog = rgb(0x1a2c58);
    w.sea.glitter = 0.0f;
    w.sea.amp = 0.07f;
    w.land.beach = true;
    w.land.shore_z = 1.4f;
    w.land.rough = 0.5f;
    w.sun_light = w.sun_light * 0.6f;
    w.prepare();
    const float call = outro_light(s.t);
    const V3 b = on_ground(w, 0.25f, -0.5f) + V3{0, 0.19f, 0};
    const float glow_now = 0.35f + 1.5f * call;
    w.glasses.push_back(bottle(b, rot_y(0.6f) * rot_z(-1.42f), 0.8f, glow_now));
    w.lights.push_back({b + V3{0, 0.4f, -0.25f}, ember(0.6f + 2.3f * call), 1.7f});
    s.cam = Camera::look({-0.7f + 0.25f * s.u, 1.0f, -4.3f + 0.35f * s.u}, {0.15f, 0.95f, 1.5f}, 46);
    s.shoot();
    stars(s.f, s.cam, 1.3f, s.t);
    for (std::uint32_t i = 0; i < 2200; ++i) {
        // The same spiral, hanging over the water.
        const float r = 4.0f + 60.0f * std::pow(hash1(i * 7u + 1u), 0.8f);
        const float a = static_cast<float>(i % 2u) * Pi + 2.6f * std::log(r) +
                        (hash1(i * 7u + 2u) + hash1(i * 7u + 3u) + hash1(i * 7u + 4u) - 1.5f) * 0.85f + 0.02f * s.local;
        const V3 q{std::sin(a) * r * 0.95f + 6.0f, 46.0f + std::cos(a) * r * 0.36f + std::sin(a) * r * 0.22f, 150.0f};
        dot3(s.f, s.cam, q, mix(rgb(0xffb868), rgb(0x9ad0ff), clamp01(r / 50.0f)) * (0.16f + 0.45f * pow4(hash1(i * 13u))));
    }
    glow3(s.f, s.cam, b, 0.45f + 0.45f * call, ember(0.12f + 0.40f * call));
    s.look.fade = 1.0f - smooth(prog(s.t, 287.4f, 2.0f));
}

constexpr std::array Shots{
    Shot{131.03f, morning},
    Shot{133.81f, disbelief},
    Shot{136.995f, sea_of_glass},
    Shot{140.17f, next_load},
    Shot{143.78f, inside_one},
    Shot{149.755f, everybody},
    Shot{156.125f, all_at_once, Shot::In::Fade, 0.35f},
    Shot{159.455f, the_sea_answers},
    Shot{162.58f, on_the_ice},
    Shot{165.705f, in_the_lighthouse},
    Shot{168.85f, in_the_city},
    Shot{171.805f, side_by_side, Shot::In::Flash, 0.35f},
    Shot{178.13f, building},
    Shot{184.245f, setting_sail},
    Shot{190.81f, leaving_home},
    Shot{197.065f, on_the_swell},
    Shot{203.275f, across_the_sun},
    Shot{209.89f, one_answers, Shot::In::Fade, 0.5f},
    Shot{216.195f, it_is_her},
    Shot{222.53f, two_aboard},
    Shot{228.91f, past_the_lighthouse},
    Shot{235.255f, flotilla},
    Shot{241.68f, it_spreads, Shot::In::Fade, 0.7f},
    Shot{251.17f, the_planet, Shot::In::Fade, 0.9f},
    Shot{263.87f, planet_in_a_bottle},
    Shot{273.44f, galaxy, Shot::In::Fade, 0.8f},
    Shot{282.995f, your_shore, Shot::In::Fade, 1.2f},
};

}  // namespace

std::span<const Shot> act_three()
{
    return Shots;
}

}  // namespace SongScenes::Miab56
