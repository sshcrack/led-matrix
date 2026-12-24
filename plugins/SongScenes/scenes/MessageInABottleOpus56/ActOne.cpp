// Act one: a man washes up on a tiny island, waits, breaks, and sends a light
// out to sea in a bottle.

#include <array>

#include "Stage.h"

namespace SongScenes::Miab56 {

namespace {

V3 sway(float t, float amount)
{
    return {amount * std::sin(t * 1.1f), amount * 0.6f * std::sin(t * 1.7f + 1.0f), amount * 0.5f * std::sin(t * 0.8f + 2.0f)};
}

/// Birds circling a point, far away.
void birds(Stage& s, const V3& around, float spread, int count, const V3& c)
{
    for (int i = 0; i < count; ++i) {
        const float k = static_cast<float>(i);
        const float a = s.t * (0.35f + 0.05f * k) + k * 2.1f;
        const V3 p = around + V3{std::cos(a) * spread, std::sin(a * 1.7f) * spread * 0.18f + k * 0.4f, std::sin(a) * spread};
        float x = 0, y = 0, z = 0;
        if (s.cam.project(p, s.f.w, s.f.h, x, y, z))
            gull(s.f, x, y, std::clamp(95.0f / z, 2.2f, 9.0f), s.t * 7.0f + k, c);
    }
}

// 0:00  Over dark water at first light, every guitar note a skipping light;
// the island rises out of the sun.
void approach(Stage& s)
{
    dawn(s.w, s.t, 0.10f + 0.55f * smooth(s.t / 6.6f));
    const float z = -128.0f + 17.5f * s.t;
    home(s, s.w, s.t);
    s.cam = Camera::look({0.6f * std::sin(s.t * 0.9f), 1.15f + 0.02f * s.t * s.t, z}, {0, 2.2f + 0.10f * s.t, z + 30.0f}, 52,
                         0.05f * std::sin(s.t * 1.1f));
    for (int k = 0; k < 9; ++k) {
        const int i = s.m.guitar_index - k;
        if (i < 1)
            break;
        const float at = static_cast<float>(Timing::Guitar[i]) * 0.001f;
        const float age = s.t - at;
        const auto id = static_cast<std::uint32_t>(i);
        const float x = (i % 2 ? 1.0f : -1.0f) * (1.2f + 3.4f * hash1(id * 3u));
        const float rz = -128.0f + 17.5f * at + 17.0f + 6.0f * hash1(id * 5u);
        const V3 tone = mix(rgb(0xffc05a), rgb(0xff7a4a), hash1(id * 7u));
        s.w.rings.push_back({x, rz, 0.3f + 3.6f * age, 0.22f + 0.3f * age, tone * (2.2f * std::exp(-age * 2.2f))});
        s.w.lights.push_back({{x, 0.3f, rz}, tone * (3.0f * std::exp(-age * 5.0f)), 2.0f});
    }
    s.shoot();
    stars(s.f, s.cam, 0.9f * (1.0f - s.u), s.t);
    for (int k = 0; k < 4; ++k) {
        const int i = s.m.guitar_index - k;
        if (i < 1)
            break;
        const float at = static_cast<float>(Timing::Guitar[i]) * 0.001f;
        const auto id = static_cast<std::uint32_t>(i);
        const float x = (i % 2 ? 1.0f : -1.0f) * (1.2f + 3.4f * hash1(id * 3u));
        const float rz = -128.0f + 17.5f * at + 17.0f + 6.0f * hash1(id * 5u);
        glow3(s.f, s.cam, {x, 0.35f, rz}, 0.45f, rgb(0xffd080) * (1.6f * std::exp(-(s.t - at) * 6.0f)));
    }
    s.look.fade = smooth(s.t / 0.35f);
    s.look.exposure = 1.0f;
}

// 0:06  The band comes in: noon, and somebody washed up in the shallows.
void washed_up(Stage& s)
{
    noon(s.w, s.t);
    home(s, s.w, s.t);
    s.w.sea.level = 0.03f * std::sin(s.t * 2.0f);
    const float up = ease_io(prog(s.local, 1.05f, 0.9f)), stand = ease_io(prog(s.local, 2.0f, 0.8f));
    Pose flat = Poses::kneel(0.2f);
    flat.lean = 0;
    flat.leg_l = flat.leg_r = {-4, 9, 8};
    flat.arm_l = {150, 28, 20};
    flat.arm_r = {164, 22, 50};
    flat.nod = -18;
    flat.roll = 86;
    flat.lift = -0.62f;
    Pose knees = Poses::kneel(0.45f);
    knees.nod = -24;
    const Pose p = mix(mix(flat, knees, up), Poses::stand(s.t), stand);
    s.put<Person>(p, Cast::castaway(0), on_ground(s.w, -1.4f, -4.7f), rad(28));
    const float a = mix(-0.55f, 0.15f, ease_io(s.u));
    s.cam = Camera::look(V3{-1.4f + 4.6f * std::sin(a), 0.85f + 0.5f * s.u, -4.7f - 4.4f * std::cos(a)} + sway(s.t, 0.02f),
                         {-0.9f, 1.0f + 0.6f * s.u, -3.6f}, 44);
    s.shoot();
    s.look.flash = V3{1, 0.95f, 0.8f} * (0.5f * std::exp(-s.local * 6.0f));
}

// 0:09  The crane goes up and up: how small, how far from anything.
void crane_up(Stage& s)
{
    noon(s.w, s.t);
    home(s, s.w, s.t);
    s.w.sea.amp = 0.16f;
    Pose p = Poses::stand(s.t);
    p.turn = 50 * std::sin(s.local * 1.6f);
    p.nod = -8;
    s.put<Person>(p, Cast::castaway(0), on_ground(s.w, -1.2f, -2.4f), Pi + 0.3f);
    const float k = ease_io(s.u * 0.96f + 0.02f);
    const float r = 7.0f * std::pow(26.0f, k);
    const float el = mix(0.18f, 0.88f, smooth(k * 1.2f));
    const float az = 0.4f + 0.9f * s.u;
    s.cam = Camera::look(V3{std::sin(az) * std::cos(el), std::sin(el), -std::cos(az) * std::cos(el)} * r + V3{mix(-1.2f, 0.0f, k), 1.0f, 0},
                         {mix(-1.0f, 0.0f, k), mix(1.7f, 0.0f, k), mix(-1.6f, 0.0f, k)}, 40, 0.10f * s.u);
    s.w.fog_at = 700.0f;
    s.w.sea.glitter = 0.30f;
    s.shoot();
    birds(s, {0, 9, 0}, 13.0f, 4, rgb(0xffffff));
}

// 0:13  A day seen from above: the palm's shadow sweeps the island like a clock
// hand while he walks his circle.
void sundial(Stage& s)
{
    noon(s.w, s.t);
    const float day = s.u;
    const float az = mix(-1.5f, 1.35f, day);
    s.w.sky.sun_dir = norm(V3{std::sin(az), 0.30f + 0.55f * std::cos(az * 0.95f), -0.55f * std::cos(az)});
    const float low = pow2(std::fabs(day * 2 - 1));
    s.w.sun_light = mix(V3{1.0f, 0.93f, 0.78f}, V3{1.0f, 0.60f, 0.34f}, low) * 1.05f;
    s.w.ambient = mix(rgb(0x9fd4f7) * 0.42f, rgb(0x8a86c8) * 0.42f, low);
    s.w.sky.sun = {};
    const float walk = -0.6f + s.local * 1.7f;
    constexpr float Track = 4.0f;
    const SandFn prints = [walk](float x, float z) {
        SandMark m;
        const float r = len2(x, z), a = std::atan2(x, -z);
        float back = walk - a;
        back -= Tau * std::floor(back / Tau);
        // Older laps have already worn a path.
        m.groove = 0.42f * smoothstep(0.42f, 0.2f, std::fabs(r - Track));
        if (back < 3.6f) {
            const float step = a * Track / 0.42f;
            const float foot = std::fabs(step - std::floor(step) - 0.5f);
            const float side = std::fmod(std::fabs(std::floor(step)), 2.0f) > 0.5f ? 0.16f : -0.16f;
            m.groove = std::max(m.groove, 0.95f * smoothstep(0.13f, 0.07f, std::fabs(r - Track - side)) * smoothstep(0.36f, 0.26f, foot) *
                                              (1.0f - back / 3.6f));
        }
        return m;
    };
    s.w.land.marks = &prints;
    home(s, s.w, s.t, 0.0f, 4.6f);
    const V3 at = on_ground(s.w, std::sin(walk) * Track, -std::cos(walk) * Track);
    s.put<Person>(Poses::walk(s.t * 7.9f), Cast::castaway(0), at, Pi * 0.5f - walk, 1.25f);
    s.cam = Camera::look({0.4f, 24.5f - 2.0f * s.u, -7.5f}, {0.2f, 0, 0.0f}, 40, 0.12f - 0.24f * s.u);
    s.shoot();
}

// 0:16  Nobody to wave to but his own reflection, which waves back.
void reflection(Stage& s)
{
    noon(s.w, s.t);
    auto& w = s.w;
    w.sky.top = rgb(0x2a7ad0);
    w.sky.mid = rgb(0x7ac8f0);
    w.sky.low = rgb(0xffeec0);
    w.sky.cumulus = 0.30f;
    w.sky.sun_dir = norm(V3{-0.6f, 0.55f, -0.5f});
    w.sky.sun = {};
    w.sea.amp = 0.018f;
    w.sea.mirror = 0.62f;
    w.sea.glitter = 0;
    w.reflect_solids = true;
    home(s, w, s.t);
    const float greet = smooth(prog(s.local, 0.55f, 0.35f)) * (1.0f - smooth(prog(s.local, 2.35f, 0.5f)));
    Pose down = Poses::stand(s.t);
    down.nod = mix(6.0f, 26.0f, smooth(prog(s.local, 2.4f, 0.6f)));
    down.lean = mix(2.0f, 12.0f, smooth(prog(s.local, 2.4f, 0.6f)));
    s.put<Person>(mix(down, Poses::call(s.m.beat * Pi), greet), Cast::castaway(0), on_ground(w, -0.6f, -5.25f), Pi + 0.12f);
    s.cam = Camera::look(V3{-1.1f + 0.4f * s.u, 1.25f, -13.2f + 0.5f * s.u}, {-0.5f, 0.02f, -5.0f}, 38);
    s.shoot();
}

// 0:20  The sun is enormous and he is not. It goes down, and the dark is bigger.
void alone_with_the_sun(Stage& s)
{
    const float down = smooth(s.local / 4.4f);
    const float dark = smooth(prog(s.local, 2.5f, 3.2f));
    World a, b;
    sunset(a, s.t, down);
    a.sky.sun_dir = norm(V3{0, std::sin(mix(0.24f, -0.17f, down)), 1.0f});
    a.sky.sun_r = 0.30f;
    a.sky.cumulus = 0.0f;
    night(b, s.t, 0.0f, 0.1f);
    b.sky.cumulus = 0.0f;
    b.sky.sun = a.sky.sun;
    b.sky.sun_r = a.sky.sun_r;
    b.sky.sun_dir = a.sky.sun_dir;
    b.sky.top = rgb(0x040720);
    s.w.sky = a.sky;
    s.w.sea = a.sea;
    blend_weather(s.w, a, b, dark);
    s.w.sky.moon = false;
    home(s, s.w, s.t);
    Pose p = Poses::sit(s.t);
    p.nod += 14 * dark;
    s.put<Person>(p, Cast::castaway(0), on_ground(s.w, 0.0f, -2.6f), 0.0f);
    const float back = ease_io(s.u);
    s.cam = Camera::look({mix(0.25f, 1.6f, back), mix(1.35f, 4.4f, back), mix(-6.6f, -23.0f, back)},
                         {mix(0.1f, 0.6f, back), mix(1.95f, 6.4f, back), 2.0f}, 40);
    s.shoot();
    stars(s.f, s.cam, 1.6f * dark, s.t, 0.02f * s.local);
}

// 0:26  Lights on the horizon: a liner. He runs, he jumps, it does not turn.
void liner_passes(Stage& s)
{
    dusk(s.w, s.t);
    s.w.sky.cumulus = 0.2f;
    home(s, s.w, s.t);
    const float x = mix(-52.0f, 62.0f, s.u);
    const auto& ship = s.put<Liner>(V3{x, 0, 128}, 0.0f, 1.0f, 1.0f);
    const float run = smooth(prog(s.local, 0.0f, 0.55f));
    const float px = mix(-2.6f, 0.4f, ease_out(s.local / 0.9f));
    const Pose p = mix(Poses::run(s.t * 15.0f), Poses::wave(s.m.beat * Pi * 2.0f), smooth(prog(s.local, 0.55f, 0.3f)));
    s.put<Person>(p, Cast::castaway(0), on_ground(s.w, px, 2.2f + 0.7f * run) + V3{0, 0.10f * std::fabs(std::sin(s.m.beat * Pi)), 0},
                  mix(1.2f, 0.0f, smooth(prog(s.local, 0.5f, 0.3f))));
    s.cam = Camera::look(V3{0.4f + 0.7f * s.u, 1.75f, -3.6f} + sway(s.t, 0.03f), {1.2f + 1.2f * s.u, 2.35f, 5.0f}, 46);
    s.shoot();
    stars(s.f, s.cam, 0.5f, s.t);
    for (int i = 0; i < 2; ++i)
        for (int k = 0; k < 8; ++k) {
            const float age = std::fmod(s.t * 0.7f + static_cast<float>(k) * 0.125f * 3.0f, 3.0f);
            const V3 q = ship.funnel(i) + V3{-6.0f * age, 2.4f * age, 0};
            float fx = 0, fy = 0, fz = 0;
            if (s.cam.project(q, s.f.w, s.f.h, fx, fy, fz))
                for (int d = -1; d <= 1; ++d)
                    s.f.blend(static_cast<int>(fx) + d, static_cast<int>(fy), rgb(0x3a2850), 0.35f * (1.0f - age / 3.0f));
        }
}

// 0:28  It is gone. His knees give way.
void gives_way(Stage& s)
{
    dusk(s.w, s.t);
    s.w.sky.top = rgb(0x0a0c34);
    s.w.sky.mid = rgb(0x3a2268);
    s.w.sky.cumulus = 0.16f;
    home(s, s.w, s.t);
    s.put<Liner>(V3{74.0f + 9.0f * s.local, 0, 240}, 0.5f, 1.0f, 1.0f);
    const float fall = ease_in(prog(s.local, 0.1f, 0.5f));
    const float slump = smooth(prog(s.local, 0.55f, 0.6f));
    s.put<Person>(mix(Poses::stand(s.t), Poses::kneel(slump), fall), Cast::castaway(0), on_ground(s.w, 0.2f, 2.8f), 0.35f);
    s.cam = Camera::look({-0.5f, 1.15f, -1.4f + 0.3f * s.u}, {0.9f, 1.25f, 4.6f}, 42);
    s.shoot();
    stars(s.f, s.cam, 0.8f, s.t);
}

// 0:30  And down he goes, out of the light. Something glints past him.
void the_fall(Stage& s)
{
    const float deep = smooth(s.u);
    under(s.w, s.t, 0.12f + 0.75f * deep);
    s.w.sky.sun_dir = norm(V3{0.1f, 1.0f, -0.25f});
    const float glint = smooth(prog(s.local, 1.05f, 0.8f));
    Pose p = Poses::sink(s.t);
    p.roll = -38.0f + 12.0f * std::sin(s.t * 0.8f);
    p.arm_r = {mix(p.arm_r.pitch, 172.0f, glint), mix(p.arm_r.spread, 26.0f, glint), mix(22.0f, 6.0f, glint)};
    const V3 at{0.0f, 1.1f - 0.55f * s.local, 0};
    const auto& man = s.put<Person>(p, Cast::castaway(0), at, Pi - 0.75f);
    Glass g;
    g.size = 0.52f;
    g.pos = V3{-1.02f + 0.16f * std::sin(s.t * 1.6f), 3.95f - 0.98f * s.local, 0.15f};
    g.rot = rot_z(0.7f + 0.6f * std::sin(s.t * 1.1f)) * rot_x(s.t * 0.9f);
    g.glow = ember(0.7f * glint * (0.7f + 0.3f * s.m.voice));
    s.w.glasses.push_back(g);
    s.w.lights.push_back({g.pos, ember(1.8f * glint), 1.3f, false});
    s.cam = Camera::look({0.3f, 0.75f - 0.42f * s.local, -4.3f}, {-0.15f, 1.75f - 0.52f * s.local, 0}, 44, 0.12f * std::sin(s.t * 0.7f));
    s.shoot();
    for (std::uint32_t i = 0; i < 46; ++i) {
        const float rise = std::fmod(s.t * (0.8f + 0.7f * hash1(i * 3u)) + 4.0f * hash1(i * 3u + 1u), 4.0f);
        const V3 b = man.head() + V3{(hash1(i * 7u) - 0.5f) * 1.5f + 0.12f * std::sin(s.t * 4.0f + static_cast<float>(i)), rise - 0.4f,
                                     (hash1(i * 11u) - 0.5f) * 1.2f};
        glow3(s.f, s.cam, b, 0.02f + 0.03f * hash1(i * 13u), rgb(0xc8ffff) * 0.55f);
    }
    glow3(s.f, s.cam, g.pos, 0.5f, ember(0.35f * glint));
}

// 0:32  Night. The light goes into the bottle: short, long, short.
constexpr Letters Call1{33.58f, 33.98f, 34.37f};
void lights_the_bottle(Stage& s)
{
    night(s.w, s.t, 0.42f, 0.33f, 0.10f);
    home(s, s.w, s.t);
    const float call = call_light(Call1, s.t);
    const float on = smooth(prog(s.local, 0.05f, 0.7f));
    const float raise = ease_io(prog(s.t, 34.75f, 0.6f));
    Pose p = mix(Poses::kneel(0.05f), Poses::hold(1.0f), raise);
    const Pose arms = Poses::hold(0.25f + 0.75f * raise);
    p.arm_l = arms.arm_l;
    p.arm_r = arms.arm_r;
    p.nod = mix(16.0f, -22.0f, raise);
    const auto& actor = s.put<Person>(p, Cast::castaway(0), on_ground(s.w, -1.2f, -3.0f), Pi + 0.45f);
    Glass g;
    g.size = 0.40f;
    g.pos = actor.hands() + V3{0, 0.04f, 0} + actor.frame().z * 0.07f;
    g.rot = rot_y(0.4f) * rot_z(0.18f);
    g.letter = on;
    g.glow = ember(on * (0.40f + 1.1f * call));
    s.w.glasses.push_back(g);
    s.w.lights.push_back({g.pos + actor.frame().z * 0.25f, ember(on * (0.7f + 1.9f * call)), 1.8f});
    call_rings(s.w, Call1, s.t, -1.2f, -3.0f, 9.0f, ember(1.2f), 0.6f);
    s.cam =
        Camera::look(V3{-2.0f, 1.45f + 0.35f * raise, -6.6f - 0.5f * raise} + sway(s.t, 0.02f), {-1.0f, 1.45f + 0.55f * raise, -3.0f}, 37);
    s.shoot();
    stars(s.f, s.cam, 1.2f, s.t);
    glow3(s.f, s.cam, g.pos, 0.35f + 0.45f * call, ember(on * (0.10f + 0.38f * call)));
}

// 0:35  The throw, across the moon.
constexpr Letters Call2{36.71f, 37.10f, 37.48f};
void the_throw(Stage& s)
{
    night(s.w, s.t, 0.0f, 0.30f, 0.21f);
    s.w.sky.sun = rgb(0x8fb4d8) * 0.75f;
    s.w.sea.glitter = 0.9f;
    s.w.sky.cumulus = 0.0f;
    s.w.sea.level = -0.05f;
    home(s, s.w, s.t);
    s.w.solids.clear();  // the palm would stand in the moon
    constexpr float Release = 36.42f, Land = 38.22f;
    const float wind = ease_io(prog(s.t, 35.62f, 0.45f)),
                go = ease_in(prog(s.t, 36.12f, 0.32f)) * 0.62f + 0.38f * ease_out(prog(s.t, 36.44f, 0.4f));
    Pose hold = Poses::stand(s.t);
    hold.arm_r = {60, 6, 50};
    const V3 feet = on_ground(s.w, -4.4f, 0.0f);
    const auto& man = s.put<Person>(mix(hold, Poses::throw_at(go), wind), Cast::castaway(0), feet, Pi * 0.5f, 1.15f);
    const float call = call_light(Call2, s.t);
    const float fly = prog(s.t, Release, Land - Release);
    const V3 from = feet + V3{0.75f, 2.0f, 0}, to{10.0f, 0.05f, -2.5f};
    Glass g;
    g.size = 0.62f;
    if (s.t < Release) {
        g.pos = man.right_hand() + V3{0, 0.1f, 0};
        g.rot = rot_z(0.6f * wind);
        g.size = 0.45f;
    }
    else {
        g.pos = mix(from, to, fly) + V3{0, 4.9f * 4.0f * fly * (1.0f - fly), 0};
        g.rot = rot_z(0.6f - 9.0f * fly) * rot_x(0.4f);
        g.size = mix(0.45f, 0.75f, smooth(fly * 3));
    }
    g.letter = 1;
    g.glow = ember(0.8f + 2.8f * call);
    if (fly < 1.0f)
        s.w.glasses.push_back(g);
    s.w.lights.push_back({g.pos, ember(1.6f + 5.0f * call), 2.4f});
    if (fly >= 1.0f)
        for (int k = 0; k < 3; ++k)
            s.w.rings.push_back(
                {to.x, to.z, 0.3f + 4.0f * std::max(0.0f, s.t - Land - 0.12f * static_cast<float>(k)), 0.25f, rgb(0xbfe0ff) * 0.8f});
    const float follow = ease_io(prog(s.t, Release - 0.1f, 1.3f));
    s.cam = Camera::look({mix(-3.2f, 6.6f, follow), mix(1.4f, 2.4f, follow), mix(-7.8f, -14.5f, follow)},
                         {mix(-2.9f, 7.4f, follow), mix(2.0f, 3.3f, follow), 0}, 46);
    s.shoot();
    stars(s.f, s.cam, 1.1f, s.t);
    if (s.t > Release && fly < 1.0f)
        for (int k = 1; k < 16; ++k) {
            const float q = std::max(0.0f, fly - 0.012f * static_cast<float>(k));
            const V3 p = mix(from, to, q) + V3{0, 19.6f * q * (1.0f - q), 0};
            glow3(s.f, s.cam, p, 0.10f, ember(0.55f * (1.0f - static_cast<float>(k) / 16.0f)));
        }
    glow3(s.f, s.cam, g.pos, 0.6f + 0.9f * call, ember((0.35f + 0.8f * call) * (fly < 1.0f ? 1.0f : 0.4f)));
    splash(s, to, s.t - Land, 1.5f, rgb(0xd8ecff) * 1.3f, 77u);
}

// 0:38  Alone on the water, carrying it.
void afloat(Stage& s)
{
    night(s.w, s.t, -0.35f, 0.42f, 0.085f);
    s.w.sea.amp = 0.20f;
    s.w.prepare();
    Glass g;
    g.size = 0.95f;
    const float h = s.w.sea_height(0, 0, 4);
    g.pos = {0, h + 0.10f, 0};
    g.rot = rot_y(0.5f + 0.35f * std::sin(s.t * 0.6f)) * rot_z(-0.95f + 0.16f * std::sin(s.t * 2.1f)) * rot_x(0.2f * std::sin(s.t * 1.6f));
    g.letter = 1;
    const float beat = 0.55f + 0.75f * s.m.snare;
    g.glow = ember(beat);
    s.w.glasses.push_back(g);
    s.w.lights.push_back({g.pos + V3{0, 0.25f, -0.2f}, ember(1.5f * beat), 1.5f});
    s.cam = Camera::look(V3{-1.6f + 1.4f * s.u, 0.62f + 0.1f * std::sin(s.t), -3.3f}, {0.15f, 0.52f, 0}, 40, 0.05f * std::sin(s.t * 1.3f));
    s.shoot();
    stars(s.f, s.cam, 1.5f, s.t);
    glow3(s.f, s.cam, g.pos + V3{0, 0.1f, 0}, 0.9f, ember(0.16f * beat));
}

// 0:41  From below: its light on the ceiling of the sea, and a whale under it.
void over_the_whale(Stage& s)
{
    under(s.w, s.t, 0.55f);
    s.w.water_y = 4.2f;
    s.w.sky.top = rgb(0x2a90c0);
    const V3 bottle{0.4f, 4.05f, 7.0f};
    const float x = mix(7.5f, -6.0f, s.u);
    s.put<Whale>(V3{x, -0.35f + 0.5f * std::sin(s.u * Pi), 9.0f}, rot_y(-Pi * 0.5f - 0.25f) * rot_x(-0.14f + 0.2f * s.u), 0.92f,
                 s.t * 2.6f);
    s.w.lights.push_back({bottle, ember(3.4f), 4.6f, false});
    Glass g;
    g.size = 0.9f;
    g.pos = bottle;
    g.rot = rot_z(-1.1f + 0.2f * std::sin(s.t * 1.8f));
    g.glow = ember(1.6f);
    s.w.glasses.push_back(g);
    s.cam = Camera::look({0.2f, -1.2f, -1.6f}, {mix(0.9f, -0.5f, s.u), 1.4f, 8.0f}, 56, 0.05f);
    s.shoot();
    glow3(s.f, s.cam, bottle, 1.3f, ember(0.55f), false);
    for (std::uint32_t i = 0; i < 60; ++i) {
        const V3 p{(hash1(i * 3u) - 0.5f) * 10.0f, -3.0f + std::fmod(hash1(i * 3u + 1u) * 7.0f + s.t * 0.25f, 7.0f),
                   2.0f + 8.0f * hash1(i * 3u + 2u)};
        dot3(s.f, s.cam, p, rgb(0x8ad8f0) * 0.25f);
    }
}

// 0:44  Weather.
void through_the_storm(Stage& s)
{
    const float bolt = s.m.cymbal;
    const float flash = bolt * smoothstep(0.35f, 0.75f, bolt);  // one flash that dies away, no strobing
    storm(s.w, s.t, 0.9f * flash);
    s.w.prepare();
    const float z = 5.0f * s.local;
    const float h = s.w.sea_height(0, z, 4), ahead = s.w.sea_height(0, z + 0.8f, 4);
    Glass g;
    g.size = 1.15f;
    g.pos = {0, h + 0.22f, z};
    g.rot = rot_x((ahead - h) * -0.9f) * rot_z(-0.7f + 0.5f * std::sin(s.t * 2.7f));
    g.letter = 1;
    g.glow = ember(1.7f);
    s.w.glasses.push_back(g);
    s.w.lights.push_back({g.pos + V3{0, 0.5f, -0.3f}, ember(3.4f), 2.6f});
    const float ch = std::max(s.w.sea_height(-1.6f, z - 6.4f, 4) + 1.0f, h + 0.9f);
    s.cam = Camera::look({-1.6f, ch, z - 6.4f}, {0.3f, h + 1.0f, z + 0.5f}, 50, 0.13f * std::sin(s.t * 1.9f));
    s.shoot();
    if (flash > 0.25f) {
        const auto seed = static_cast<std::uint32_t>(s.m.cymbal_index + 40);
        float x = 30.0f + 70.0f * hash1(seed), y = 0.0f;
        for (std::uint32_t i = 0; i < 9 && y < 52.0f; ++i) {
            const float nx = x + (hash1(seed * 31u + i) - 0.5f) * 17.0f, ny = y + 6.0f;
            streak(s.f, x, y, nx, ny, 1.4f, rgb(0xe6f2ff) * (2.4f * flash));
            x = nx;
            y = ny;
        }
    }
    rain(s.f, 0.8f, s.t, rgb(0xb8d8e4) * 0.5f, 0.35f);
    glow3(s.f, s.cam, g.pos, 0.9f, ember(0.3f));
}

// ---- the chorus picture: the island is inside the bottle ----------------------------

/// The island under glass. `seen` is where its castaway waves.
Glass island_in_glass(Stage& s, float size, const V3& at, float wobble, float beard)
{
    World& in = s.inner();
    noon(in, s.t);
    in.sky.cumulus = 0.26f;
    in.sea.amp = 0.16f;
    in.fog_at = 120.0f;
    home(s, in, s.t);
    s.put_in<Person>(in, Poses::wave(s.m.beat * Pi), Cast::castaway(beard), on_ground(in, -1.5f, -2.7f), Pi + 0.1f, 1.3f);
    Glass g;
    g.pos = at;
    g.size = size;
    g.rot = rot_z(rad(-80.0f) + wobble) * rot_x(0.0f);
    g.inner = &in;
    g.inner_scale = 0.042f;
    g.inner_rot = rot_z(rad(80.0f));
    g.inner_offset = g.inner_rot.to_world({0.0f, -0.085f, 0.0f});
    g.tint = rgb(0xa8ead8);
    return g;
}

// 0:47  In the bottle stands the man himself. The camera goes in to him.
void chorus_in(Stage& s)
{
    night(s.w, s.t, -0.22f, 0.44f, 0.09f);
    s.w.sea.amp = 0.12f;
    s.w.sea.glitter = 0.55f;
    s.w.prepare();
    const float in = ease_io(prog(s.local, 2.4f, s.len - 2.4f));
    const float h = 0.6f * s.w.sea_height(0, 0, 3);
    Glass g = island_in_glass(s, 2.0f, {0, 0.34f + h, 0}, 0.05f * std::sin(s.t * 1.7f) * (1.0f - in), 0.0f);
    g.inner_air = mix(0.72f, 1.0f, in);
    s.w.glasses.push_back(g);
    s.w.lights.push_back({{0, 0.9f, -0.5f}, rgb(0x9fe8ff) * 0.8f, 1.6f});
    const float slide = 0.5f * (1.0f - smooth(s.local / 3.0f));
    const V3 out{-0.35f - slide, 1.02f, -3.75f + 0.25f * s.local};
    // Inside, the camera stands seven metres in front of him.
    const V3 eye = g.pos + g.rot.to_world(g.inner_offset + g.inner_rot.to_world(V3{-2.2f, 2.1f, -8.4f} * g.inner_scale)) * g.size;
    const V3 aim = g.pos + g.rot.to_world(g.inner_offset + g.inner_rot.to_world(V3{-0.6f, 2.0f, -1.5f} * g.inner_scale)) * g.size;
    s.cam = Camera::look(mix(out, eye, in), mix(V3{0.12f, 0.42f, 0}, aim, smooth(in * 1.3f)), mix(37.0f, 44.0f, in));
    s.shoot();
    stars(s.f, s.cam, 1.3f * (1.0f - in), s.t);
}

// 0:54  And out again: he is holding it.
void chorus_out(Stage& s)
{
    night(s.w, s.t, 0.5f, 0.34f, 0.12f);
    home(s, s.w, s.t);
    const float out = ease_io(prog(s.local, 0.25f, 2.3f));
    Pose p = Poses::kneel(0.0f);
    const Pose arms = Poses::hold(0.10f + 0.03f * std::sin(s.t * 1.5f));
    p.arm_l = arms.arm_l;
    p.arm_r = arms.arm_r;
    p.arm_l.spread = 10;
    p.arm_r.spread = 10;
    p.nod = 20;
    const Face face{.open = 1.0f,
                    .look_x = 0.0f,
                    .look_y = -0.6f,
                    .mouth = 0.0f,
                    .smile = 0.7f,
                    .brow = 0.6f,
                    .detail = 1.0f,
                    .shine = rgb(0x60e0ff) * 0.5f};
    const V3 feet = on_ground(s.w, -0.6f, -3.2f);
    const auto& man = s.put<Person>(p, Cast::castaway(0), feet, Pi, 1.0f, face);
    Glass g = island_in_glass(s, 0.80f, man.hands() + V3{0.05f, -0.04f, -0.26f}, 0.03f * std::sin(s.t * 1.5f) * out, 0.0f);
    g.inner_air = mix(1.0f, 0.72f, out);
    s.w.glasses.push_back(g);
    s.w.lights.push_back({g.pos + V3{0, 0.25f, -0.35f}, rgb(0x9fe8ff) * 1.5f, 1.1f});
    const V3 eye = g.pos + g.rot.to_world(g.inner_offset + g.inner_rot.to_world(V3{-2.2f, 2.1f, -8.4f} * g.inner_scale)) * g.size;
    const V3 aim = g.pos + g.rot.to_world(g.inner_offset + g.inner_rot.to_world(V3{-0.6f, 2.0f, -1.5f} * g.inner_scale)) * g.size;
    s.cam = Camera::look(mix(eye, man.head() + V3{-0.5f, 0.42f, -2.75f}, out),
                         mix(aim, man.head() + V3{0.06f, -0.26f, 0}, smooth(out * 1.2f)), mix(44.0f, 36.0f, out));
    s.shoot();
    stars(s.f, s.cam, 1.2f * out, s.t);
}

// 0:57  The light gets smaller and smaller along the moon's road.
void drifting_off(Stage& s)
{
    night(s.w, s.t, 0.20f, mix(0.26f, 0.38f, s.u), 0.10f);
    s.w.sea.glitter = 0.8f;
    home(s, s.w, s.t);
    Pose p = Poses::stand(s.t);
    p.nod = -4;
    s.put<Person>(p, Cast::castaway(0), on_ground(s.w, -1.5f, 1.8f), 0.12f);
    const float z = 8.0f * std::pow(9.0f, s.u);
    const V3 b{0.2f + 0.19f * z + 0.3f * std::sin(s.t * 0.7f), 0.15f, z};
    const float k = 0.6f + 0.7f * s.m.snare;
    s.w.lights.push_back({b + V3{0, 0.2f, 0}, ember(4.0f * k), 3.0f + 0.05f * z});
    s.cam = Camera::look({-1.5f, 2.15f + 0.6f * s.u, -4.4f - 0.8f * s.u}, {-0.2f, 1.9f + 0.4f * s.u, 6.0f}, 42);
    s.shoot();
    stars(s.f, s.cam, 1.5f, s.t);
    glow3(s.f, s.cam, b, 0.4f + 0.008f * z, ember(1.6f * k), true);
}

constexpr std::array Shots{
    Shot{0.0f, approach},
    Shot{6.72f, washed_up},
    Shot{9.55f, crane_up, Shot::In::Cut, 0.0f},
    Shot{13.76f, sundial},
    Shot{16.345f, reflection},
    Shot{20.28f, alone_with_the_sun},
    Shot{26.25f, liner_passes},
    Shot{28.635f, gives_way},
    Shot{29.835f, the_fall, Shot::In::Fade, 0.35f},
    Shot{32.405f, lights_the_bottle},
    Shot{35.55f, the_throw},
    Shot{38.645f, afloat},
    Shot{41.74f, over_the_whale},
    Shot{44.855f, through_the_storm},
    Shot{47.785f, chorus_in, Shot::In::Flash, 0.35f},
    Shot{54.02f, chorus_out},
    Shot{57.28f, drifting_off, Shot::In::Fade, 0.4f},
};

}  // namespace

std::span<const Shot> act_one()
{
    return Shots;
}

}  // namespace SongScenes::Miab56
