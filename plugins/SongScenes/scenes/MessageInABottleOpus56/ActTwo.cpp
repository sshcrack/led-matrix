// Act two: a year on the island, the storm, a heart in the sand; and the
// bottle's long way over the sea, to somebody else's shore.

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

// 1:01  Days fall like cards, one every second beat, and the beard grows.
void falling_days(Stage& s)
{
    const float day = 0.06f + (s.m.beat - 155.0f) * 0.5f;
    clock_weather(s.w, s.t, day);
    s.w.sky.cloud_drift = s.t * 1.4f;
    s.w.sea.time = s.t * 3.0f;
    s.w.sky.cumulus = 0.34f;
    home(s, s.w, s.t * 2.0f, 0.08f * std::sin(s.t * 5.0f));
    const float beard = smooth(s.u * 1.05f);
    Pose p = Poses::sit(s.t * 3.0f);
    p.nod = 2 + 7 * std::sin(s.t * 6.0f);
    p.turn = 22 * std::sin(s.t * 3.1f);
    s.put<Person>(p, Cast::castaway(beard), on_ground(s.w, -1.2f, -2.8f), Pi - 0.15f);
    s.cam = Camera::look({-0.9f - 0.6f * s.u, 1.7f, mix(-9.8f, -7.0f, s.u)}, {-0.3f, mix(2.4f, 1.9f, s.u), 0}, 42);
    s.shoot();
    const float el = std::sin((day - std::floor(day)) * Tau);
    stars(s.f, s.cam, 1.4f * smoothstep(0.0f, -0.35f, el), s.t, day * 2.0f);
}

// 1:04  A stroke for every day, a stroke for every beat.
void tally(Stage& s)
{
    noon(s.w, s.t);
    s.w.sky.sun_dir = norm(V3{-0.7f, 0.55f, -0.75f});
    s.w.sky.sun = {};
    home(s, s.w, s.t);
    const float strokes = 18.0f + 6.0f * std::floor((s.m.beat - 163.0f) * 1.0f + 0.1f) + 6.0f * std::min(1.0f, s.m.phase * 2.5f);
    s.put<Camp>(Camp::Kind::Slab, on_ground(s.w, 0.2f, -2.2f) + V3{0, 0.05f, 0}, Pi, 1.05f, 0.0f, std::min(strokes, 60.0f));
    Pose p = Poses::stand(s.t);
    const float scratch = std::sin(s.m.beat * Tau);
    p.arm_r = {112 + 16 * scratch, 4, 22};
    p.lean = 6;
    p.nod = 4;
    s.put<Person>(p, Cast::castaway(1), on_ground(s.w, -1.55f, -3.0f), 0.75f);
    s.cam = Camera::look(V3{0.5f, 1.75f, mix(-8.0f, -6.9f, s.u)} + sway(s.t, 0.02f), {-0.35f, 1.62f, -2.4f}, 38);
    s.shoot();
}

// 1:07  The sea brings a bottle. It is his own.
void it_comes_back(Stage& s)
{
    noon(s.w, s.t);
    World grey;
    storm(grey, s.t, 0.0f);
    World clear;
    noon(clear, s.t);
    blend_weather(s.w, clear, grey, 0.42f);
    s.w.sea.amp = 0.10f;
    s.w.sea.crest = 0.0f;
    s.w.sea.scale = 1.0f;
    s.w.sky.overcast = 0.75f;
    s.w.sky.sun = {};
    s.w.sky.cumulus = 0.0f;
    s.w.sky.sun_dir = norm(V3{-0.5f, 0.7f, -0.45f});
    home(s, s.w, s.t);
    const float in = ease_out(prog(s.local, 0.0f, 0.9f));
    const V3 lie = on_ground(s.w, 0.35f, -5.55f);
    const V3 b{mix(1.0f, lie.x, in), std::max(s.w.ground(mix(1.0f, 0.35f, in), mix(-8.0f, -5.55f, in)), 0.0f) + 0.16f,
               mix(-8.0f, lie.z, in)};
    const float reach = smooth(prog(s.t, 69.0f, 0.7f)), slump = smooth(prog(s.t, 70.0f, 0.7f));
    const float walk = prog(s.local, 0.1f, 1.25f);
    Pose near = Poses::kneel(mix(0.35f, 0.95f, slump));
    near.arm_l = {mix(40.0f, 62.0f, reach), 8, 10};
    near.arm_r = {mix(40.0f, 62.0f, reach), 8, 10};
    s.put<Person>(mix(Poses::run(s.t * 13.0f), near, smooth(prog(s.local, 1.1f, 0.4f))), Cast::castaway(1),
                  on_ground(s.w, mix(-2.4f, 0.0f, ease_out(walk)), mix(-0.5f, -4.75f, ease_out(walk))), Pi - 0.35f * (1.0f - walk));
    s.w.glasses.push_back(bottle(b, rot_y(0.6f + 1.4f * (1.0f - in)) * rot_z(-1.45f), 0.62f, 0.10f * (1.0f - slump)));
    s.cam = Camera::look({1.35f - 0.3f * s.u, 0.72f + 0.1f * s.u, -8.1f}, {0.15f, 0.85f, -5.0f}, 43);
    s.shoot();
    s.look.saturation = 0.95f;
}

// 1:11  First drops. Close on him.
void face_in_the_rain(Stage& s)
{
    storm(s.w, s.t, 0.0f);
    s.w.sea.amp = 0.3f;
    s.w.sea.scale = 1.0f;
    s.w.sea.crest = 0.2f;
    s.w.sky.sun_dir = norm(V3{-0.6f, 0.6f, -0.7f});
    s.w.prepare();
    const float up = smooth(prog(s.local, 1.45f, 0.55f));
    const float blink = std::max(pulse(s.local, 0.7f, 0.06f), pulse(s.local, 2.1f, 0.06f));
    const Face face{.open = mix(0.55f, 1.08f, up) * (1.0f - 0.9f * blink),
                    .look_x = 0.0f,
                    .look_y = mix(-0.9f, 0.5f, up),
                    .mouth = 0.0f,
                    .smile = -0.8f,
                    .brow = mix(0.9f, 1.3f, up),
                    .detail = 1.0f,
                    .shine = rgb(0x9fd0e0) * 0.25f};
    Pose p = Poses::stand(s.t);
    p.nod = mix(16.0f, -7.0f, up);
    const auto& man = s.put<Person>(p, Cast::castaway(1), V3{0, 0.6f, 0}, Pi + 0.30f, 1.0f, face);
    const V3 h{0.0f, 2.16f, 0.0f};
    (void)man;
    s.cam = Camera::look(h + V3{-0.05f, 0.05f, -1.75f + 0.25f * s.u}, h + V3{0.0f, -0.06f, 0}, 38, 0.03f * std::sin(s.t * 0.9f));
    s.shoot();
    rain(s.f, 0.25f + 0.55f * s.u, s.t, rgb(0xb8d8e4) * 0.55f, mix(0.05f, 0.35f, s.u));
}

// 1:14  The storm wants all of him. He holds on; so does the light on the trunk.
void holding_on(Stage& s)
{
    const float flash = s.m.snare > 0.55f && s.m.snare_index % 3 == 0 ? s.m.snare : 0.0f;
    storm(s.w, s.t, 0.75f * flash);
    s.w.sea.amp = 0.8f;
    s.w.sea.scale = 1.5f;
    s.w.sea.level = 0.05f + 0.22f * std::sin(s.t * 1.6f);
    Palm& palm = home(s, s.w, s.t, 0.95f, 4.6f);
    const V3 grip = palm.trunk(0.44f);
    Pose p = Poses::cling(s.t);
    p.roll = 72.0f + 9.0f * std::sin(s.t * 7.0f);
    p.arm_l = {176, 4, 6};
    p.arm_r = {168, 4, 10};
    p.nod = -30;
    p.lean = -6;
    // Streaming out to leeward from the trunk.
    const float yaw = Pi * 0.5f - 0.35f + Pi;
    const V3 hold = grip + V3{1.30f, -0.60f, -0.36f};
    s.put<Person>(p, Cast::castaway(1), hold, yaw, 1.0f);
    const float hope = 0.65f + 0.75f * s.m.voice;
    const V3 b = palm.trunk(0.60f) + V3{-0.12f, 0, -0.30f};
    s.w.glasses.push_back(bottle(b, rot_z(0.25f * std::sin(s.t * 8.0f) - 0.2f), 0.44f, 1.1f * hope));
    s.w.lights.push_back({b + V3{0.1f, 0, -0.35f}, ember(2.3f * hope), 2.0f});
    s.cam = Camera::look({mix(0.2f, 1.9f, s.u), 1.9f, mix(-6.6f, -5.4f, s.u)}, {2.35f, 2.55f, 1.0f}, 47, 0.07f * std::sin(s.t * 2.3f));
    s.shoot();
    glow3(s.f, s.cam, b, 0.7f, ember(0.30f * hope));
    rain(s.f, 1.0f, s.t * 1.3f, rgb(0xb8d8e4) * 0.45f, -1.5f);
    // Spray over the island on the downbeats.
    splash(s, on_ground(s.w, -3.0f, -3.5f), std::fmod(s.t - 74.05f, 1.59f), 2.2f, rgb(0xe0f4f8),
           5u + static_cast<std::uint32_t>(s.t / 1.59f));
}

// 1:17  It lets go. First sun on the sand, the bottle still alight in his arms.
void after_the_storm(Stage& s)
{
    dawn(s.w, s.t, 0.35f + 0.5f * s.u);
    s.w.sea.level = 0.02f;
    s.w.sky.sun_dir = norm(V3{0.22f, 0.10f + 0.12f * s.u, 1.0f});
    home(s, s.w, s.t);
    Pose p = Poses::sit(s.t);
    p.nod = mix(24.0f, -10.0f, smooth(prog(s.local, 0.7f, 1.0f)));
    const auto& man = s.put<Person>(p, Cast::castaway(1), on_ground(s.w, -0.7f, 1.6f), 0.35f);
    const V3 b = man.chest() + man.frame().z * 0.42f + V3{0.05f, -0.05f, 0};
    s.w.glasses.push_back(bottle(b, rot_z(0.5f), 0.40f, 0.9f));
    s.w.lights.push_back({b + V3{0.2f, 0.1f, 0.2f}, ember(1.0f), 1.2f});
    s.cam = Camera::look({2.7f - 0.4f * s.u, 1.55f, -2.0f}, {-0.2f, 1.6f, 2.2f}, 42);
    s.shoot();
    glow3(s.f, s.cam, b, 0.4f, ember(0.14f));
    s.look.flash = V3{1.0f, 0.8f, 0.6f} * (0.15f * std::exp(-s.local * 3.0f));
}

/// Signed distance to a heart, tip down, about 2 units tall.
float heart(float x, float y)
{
    x = std::fabs(x);
    y += 0.55f;
    if (y + x > 1.0f)
        return len2(x - 0.25f, y - 0.75f) - 0.35355f;
    const float a = x * x + pow2(y - 1.0f), m = 0.5f * std::max(x + y, 0.0f), b = pow2(x - m) + pow2(y - m);
    return std::sqrt(std::min(a, b)) * (x - y > 0 ? 1.0f : -1.0f);
}

// 1:20  He walks a heart into the wet sand and it glows. Then the wave.
void heart_in_the_sand(Stage& s)
{
    dawn(s.w, s.t, 0.1f);
    auto& w = s.w;
    w.land.sand = rgb(0x8a6480);
    w.land.wet = rgb(0x4e3a66);
    w.sea.deep = rgb(0x1c2a66);
    w.sea.shallow = rgb(0x5f86b8);
    w.sea.foam = rgb(0xffe4ec);
    w.sun_light = rgb(0xffa890) * 0.55f;
    w.sky.sun_dir = norm(V3{-0.75f, 0.42f, -0.2f});
    w.sky.sun = {};
    w.land.beach = true;
    w.land.slope = 0.10f;
    w.land.rough = 0.5f;
    w.land.shore_z = 5.2f;
    w.sea.amp = 0.05f;
    constexpr float Break = 83.61f;
    const float drawn = ease_io(prog(s.t, 80.32f, 1.75f));
    const float rip = ease_out(prog(s.t, Break, 0.35f));
    // The wave: gathers from 82.6, reaches the heart as it breaks, covers it, drains.
    const float wave =
        0.72f * smooth(prog(s.t, 82.35f, 1.4f)) + 0.52f * ease_io(prog(s.t, 83.85f, 0.7f)) - 1.15f * ease_io(prog(s.t, 84.95f, 1.35f));
    w.sea.level = -0.12f + 1.02f * wave;
    const float washed = prog(s.t, 84.3f, 0.35f);
    const float beat = 0.75f + 0.35f * s.m.kick;
    const SandFn marks = [=](float x, float z) {
        SandMark m;
        if (washed >= 1.0f)
            return m;
        // World to heart units: tip towards the sea.
        float hx = x / 3.1f, hy = -(z + 0.6f) / 3.1f + 0.05f;
        const float zig = 0.13f * (std::fabs(std::fmod(std::fabs(hy * 5.0f + 10.0f), 2.0f) - 1.0f) * 2 - 1);
        const float side = hx + zig * 0.6f > 0 ? 1.0f : -1.0f;
        const float gap = 0.17f * rip;
        const float seam = std::fabs(hx + zig * 0.6f) - gap;
        hx -= side * gap;
        hy += 0.05f * rip * side;
        const float d = heart(hx, hy);
        const float around = std::atan2(std::fabs(hx), -(hy + 0.05f)) / Pi;  // 0 tip .. 1 cleft
        const float there = smoothstep(drawn * 1.06f, drawn * 1.06f - 0.05f, around);
        const float lineW = smoothstep(0.085f, 0.045f, std::fabs(d));
        const float open = rip > 0.0f ? smoothstep(-0.02f, 0.02f, seam) : 1.0f;
        m.groove = lineW * there * open * (1.0f - washed);
        const float full = smooth(prog(drawn, 0.93f, 0.07f));
        const float fill = smoothstep(0.02f, -0.03f, d) * full * open;
        const V3 gold = mix(rgb(0xff5a3a), rgb(0x7a4a6a), rip);
        m.glow =
            (rgb(0xffb040) * (1.25f * lineW * there * open) + gold * (0.55f * fill * beat)) * ((1.0f - washed) * mix(1.0f, 0.45f, rip));
        if (rip > 0.0f && d < 0.05f)
            m.groove = std::max(m.groove, 0.9f * (1.0f - open) * (1.0f - washed));
        return m;
    };
    w.land.marks = &marks;
    w.prepare();
    // Two walkers' tracks meet at the cleft; he draws the left half and jumps back from the wave.
    const float a = std::min(drawn, 0.99f) * Pi;
    const float rx = 0.62f, back = ease_io(prog(s.t, 82.7f, 0.9f));
    const V3 at =
        on_ground(w, mix(-std::sin(a) * rx * 3.1f * 1.15f, -3.4f, back), mix((std::cos(a) * 0.62f - 0.10f) * 3.1f - 0.6f, -4.2f, back));
    const bool walking = drawn < 0.99f;
    const Pose pose = walking ? Poses::walk(s.t * 15.0f) : mix(Poses::stand(s.t), Poses::kneel(0.9f), smooth(prog(s.t, 83.9f, 0.5f)));
    s.put<Person>(back > 0.0f && back < 1.0f ? Poses::run(s.t * 15.0f) : pose, Cast::castaway(1), at,
                  walking ? Pi + a * 0.9f : (back < 1.0f ? Pi : 0.1f), 1.05f);
    if (s.t > 85.1f) {
        // What the wave leaves behind.
        const V3 b = on_ground(w, 0.35f, 0.2f) + V3{0, 0.16f, 0};
        const float k = smooth(prog(s.t, 85.3f, 0.6f));
        w.glasses.push_back(bottle(b, rot_y(0.8f) * rot_z(-1.5f), 1.1f, 1.1f * k));
        w.lights.push_back({b + V3{0, 0.5f, 0}, ember(1.6f * k), 1.8f});
    }
    s.cam = Camera::look({0.0f, 10.6f - 0.4f * s.u, 3.4f}, {0, 0, 0.35f}, 44, 0.03f * std::sin(s.t));
    s.shoot();
}

// 1:26  Now he shouts with fire.
constexpr Letters Call3{87.57f, 87.97f, 88.36f};
void bonfire(Stage& s)
{
    night(s.w, s.t, -0.5f, 0.45f, 0.06f);
    home(s, s.w, s.t);
    const float call = call_light(Call3, s.t);
    const V3 at = on_ground(s.w, 0.3f, -1.8f);
    s.put<Camp>(Camp::Kind::Logs, at, 0.3f, 1.35f, 1.0f + call);
    const float toss = prog(s.t, 86.75f, 0.75f);
    Pose p = mix(Poses::throw_at(ease_in(toss)), Poses::wave(s.m.beat * Pi), smooth(prog(s.t, 87.6f, 0.35f)));
    s.put<Person>(p, Cast::castaway(1), on_ground(s.w, -1.75f, -2.0f), Pi * 0.5f + 0.35f);
    const float flicker = 0.85f + 0.15f * std::sin(s.t * 23.0f) * std::sin(s.t * 13.0f);
    s.w.lights.push_back({at + V3{0, 1.3f, -0.4f}, rgb(0xff9040) * ((1.5f + 1.7f * call) * flicker), 3.4f});
    s.cam = Camera::look(V3{-0.9f + 0.6f * s.u, 1.05f, -7.4f + 0.4f * s.u} + sway(s.t, 0.03f), {-0.35f, 2.15f, -1.0f}, 45);
    s.shoot();
    stars(s.f, s.cam, 1.1f, s.t);
    fire(s.f, s.cam, at + V3{0, 0.15f, 0}, 1.7f + 1.5f * call, s.t, 1.0f);
    glow3(s.f, s.cam, at + V3{0, 1.2f, 0}, 2.0f, rgb(0xff8a34) * (0.10f + 0.28f * call));
    for (std::uint32_t i = 0; i < 70; ++i) {
        const float age = std::fmod(s.t * (0.5f + 0.5f * hash1(i * 3u)) + hash1(i * 3u + 1u) * 2.0f, 2.0f);
        const V3 q = at + V3{(hash1(i * 5u) - 0.5f) * (0.6f + age) + 0.25f * std::sin(s.t * 3.0f + static_cast<float>(i)),
                             0.8f + age * (2.0f + 1.2f * call), (hash1(i * 7u) - 0.5f) * 0.8f};
        dot3(s.f, s.cam, q, rgb(0xffa040) * (1.6f * (1.0f - age / 2.0f)));
    }
}

// 1:29  Up with the sparks: the call runs out over the whole dark sea.
constexpr Letters Call4{90.72f, 91.11f, 91.50f};
void rings_over_the_sea(Stage& s)
{
    night(s.w, s.t, 0.2f, 0.75f, 0.07f);
    s.w.sea.glitter = 0.15f;
    s.w.sea.deep = rgb(0x030d2c);
    s.w.sea.body = rgb(0x0a2c56);
    s.w.fog_at = 420.0f;
    home(s, s.w, s.t);
    const float call = call_light(Call4, s.t);
    const V3 at = on_ground(s.w, 0.3f, -1.8f);
    s.put<Camp>(Camp::Kind::Logs, at, 0.3f, 1.35f, 1.0f);
    s.put<Person>(Poses::wave(s.m.beat * Pi), Cast::castaway(1), on_ground(s.w, -1.75f, -2.0f), Pi);
    s.w.lights.push_back({at + V3{0, 2.0f, 0}, rgb(0xff9040) * (2.4f + 1.8f * call), 5.0f});
    call_rings(s.w, Call4, s.t, 0, 0, 34.0f, rgb(0xffa648) * 1.5f, 1.05f);
    const float k = ease_io(s.u);
    const float r = mix(24.0f, 105.0f, k), el = mix(0.75f, 1.12f, k), az = 0.5f + 0.5f * s.u;
    s.cam = Camera::look(V3{std::sin(az) * std::cos(el), std::sin(el), -std::cos(az) * std::cos(el)} * r, {0, 0, 0}, 44);
    s.shoot();
    fire(s.f, s.cam, at, 2.0f + 2.0f * call, s.t);
    glow3(s.f, s.cam, at + V3{0, 1.0f, 0}, 4.0f + 3.0f * call, rgb(0xff8a34) * (0.28f + 0.30f * call), false);
}

// 1:32  Under the northern lights, between the ice.
void northern(Stage& s)
{
    night(s.w, s.t, 1.4f, 0.4f, 0.06f);
    auto& w = s.w;
    w.sky.top = rgb(0x040a22);
    w.sky.mid = rgb(0x0a2a48);
    w.sky.low = rgb(0x1f6a78);
    w.sky.aurora = 0.95f + 0.3f * s.m.snare;
    w.sky.cumulus = 0.0f;
    w.ambient = rgb(0x4ad0a8) * 0.30f;
    w.rim = rgb(0x6affc0) * 0.5f;
    w.sea.amp = 0.06f;
    w.sea.mirror = 0.25f;
    w.sea.body = rgb(0x0c4058);
    w.prepare();
    s.put<Floe>(V3{-4.6f, 0, 6.5f}, 0.5f, 1.0f);
    s.put<Floe>(V3{5.2f, 0, 11.0f}, 2.3f, 1.35f);
    s.put<Floe>(V3{-8.5f, 0, 21.0f}, 1.2f, 2.2f);
    s.put<Penguin>(V3{-2.9f, 0.43f, 5.2f}, Pi + 0.2f + 0.5f * smooth(s.u * 2), 1.15f, 0.5f + 0.5f * std::sin(s.m.beat * Tau));
    s.put<Penguin>(V3{-3.8f, 0.43f, 5.6f}, Pi - 0.5f + 0.7f * smooth(s.u * 2), 1.0f, 0.2f);
    const V3 b{mix(-1.6f, 0.9f, s.u), s.w.sea_height(0, 0, 4) + 0.10f, mix(1.2f, 2.0f, s.u)};
    w.glasses.push_back(bottle(b, rot_y(0.4f * std::sin(s.t * 0.7f)) * rot_z(-1.0f + 0.1f * std::sin(s.t * 2.0f)), 0.75f, 1.0f));
    w.lights.push_back({b + V3{0, 0.3f, 0}, ember(2.0f), 1.6f});
    s.cam = Camera::look({0.4f - 0.5f * s.u, 1.1f, -4.4f}, {-0.4f, 1.75f, 5.0f}, 52);
    s.shoot();
    stars(s.f, s.cam, 1.2f, s.t);
    glow3(s.f, s.cam, b, 0.6f, ember(0.22f));
}

// 1:35  A thousand lit windows go by and not one looks down.
void under_the_liner(Stage& s)
{
    night(s.w, s.t, -1.2f, 0.5f, 0.06f);
    s.w.sea.amp = 0.22f;
    s.w.prepare();
    const float x = mix(26.0f, -30.0f, s.u);
    s.put<Liner>(V3{x, 0, 13.5f}, Pi, 1.0f, 1.25f);
    s.w.ambient = rgb(0x4a78b8) * 0.42f;
    const float wake = smooth(prog(s.local, 1.2f, 1.0f));
    const float h = s.w.sea_height(0, 0, 4) + 0.22f * wake * std::sin(s.t * 6.0f);
    const V3 b{0.35f - 0.9f * wake, h + 0.12f, 0.3f};
    s.w.glasses.push_back(bottle(b, rot_z(-0.9f + 0.5f * wake * std::sin(s.t * 5.0f)) * rot_y(s.t * 0.5f), 0.8f, 1.1f));
    s.w.lights.push_back({b + V3{0, 0.35f, -0.2f}, ember(2.0f), 1.7f});
    for (int i = 0; i < 4; ++i) s.w.lights.push_back({{x + 14.0f - 9.0f * static_cast<float>(i), 2.6f, 8.6f}, rgb(0xffd68a) * 2.0f, 3.5f});
    s.w.rings.push_back({x - 24.0f, 9.0f, 3.0f + 5.0f * wake, 0.5f, rgb(0xcfe8ff) * 0.5f});
    s.cam = Camera::look({-0.7f, 0.75f, -4.0f}, {0.3f, 3.7f, 6.0f}, 62, 0.05f * std::sin(s.t * 1.2f));
    s.shoot();
    stars(s.f, s.cam, 1.0f, s.t);
    glow3(s.f, s.cam, b, 0.6f, ember(0.22f));
}

// 1:39  The whale again. It tosses the little light at the moon.
void breach(Stage& s)
{
    night(s.w, s.t, 0.12f, 0.36f, 0.24f);
    s.w.sky.sun = rgb(0x9ab8d8) * 0.72f;
    s.w.sky.cumulus = 0.0f;
    s.w.sea.amp = 0.25f;
    s.w.prepare();
    const float p = clamp01(s.local / 2.35f);
    const float arc = std::sin(p * Pi);
    const V3 at{mix(4.6f, -4.4f, p), -5.2f + 11.2f * arc, 15.0f};
    const float pitch = mix(1.15f, -1.0f, smooth(p));
    const auto& whale = s.put<Whale>(at, rot_y(-Pi * 0.5f) * rot_x(-pitch), 1.0f, s.t * 3.0f);
    (void)whale;
    const float q = clamp01((s.local - 0.35f) / 1.8f);
    const V3 b{mix(2.6f, 5.6f, q) - 4.0f * q, 0.2f + 41.0f * q * (1.0f - q), 12.5f};
    if (q > 0.0f && q < 1.0f) {
        s.w.glasses.push_back(bottle(b, rot_z(s.t * 8.0f) * rot_x(0.4f), 1.35f, 2.0f));
        s.w.lights.push_back({b, ember(3.0f), 3.0f});
    }
    s.cam = Camera::look({-0.6f, 1.3f, -3.2f}, {-0.2f, 4.7f, 14.0f}, 52, 0.03f);
    s.shoot();
    stars(s.f, s.cam, 1.0f, s.t);
    glow3(s.f, s.cam, b, 1.0f, ember(q > 0.0f && q < 1.0f ? 0.6f : 0.0f), false);
    splash(s, {3.9f, 0.1f, 14.0f}, (s.local - 0.15f) * 0.75f, 5.5f, rgb(0xe4f4ff) * 1.3f, 11u);
    splash(s, {-3.6f, 0.1f, 14.0f}, (s.local - 1.95f) * 0.75f, 6.5f, rgb(0xe4f4ff) * 1.3f, 12u);
    for (std::uint32_t i = 0; i < 80; ++i) {
        const float a = std::fmod(hash1(i * 3u) + s.t * 0.9f, 1.0f);
        dot3(s.f, s.cam, at + V3{(hash1(i * 5u) - 0.5f) * 6.0f, -a * 5.0f, -1.3f}, rgb(0xd0e8ff) * (0.8f * arc * (1 - a)), false);
    }
}

// 1:41  The picture again, turned: calm evening outside, his storm under the glass.
void storm_under_glass(Stage& s)
{
    sunset(s.w, s.t, 0.8f);
    s.w.sky.sun_dir = norm(V3{-0.25f, 0.22f, 1.0f});
    s.w.sea.amp = 0.10f;
    s.w.sea.glitter = 0.5f;
    s.w.prepare();
    World& in = s.inner();
    const float bolt = s.m.snare > 0.5f && s.m.snare_index % 2 == 0 ? s.m.snare : 0.0f;
    storm(in, s.t, bolt);
    in.sea.amp = 0.9f;
    in.sea.scale = 1.4f;
    in.fog_at = 60.0f;
    in.sky.top = in.sky.mid = rgb(0x101c34);
    in.sky.low = rgb(0x2a5a70);
    in.fog = rgb(0x1c4258);
    in.sky.cloud_dark = in.sky.cloud_dark * 0.45f;
    in.sky.cloud_lit = in.sky.cloud_lit * 0.6f;
    in.land.sand = rgb(0xd8c49a);
    in.sun_light = in.sun_light * 1.6f;
    Palm& palm = home(s, in, s.t, 0.8f, 5.0f);
    Pose p = Poses::cling(s.t);
    p.roll = 66.0f + 9.0f * std::sin(s.t * 7.0f);
    p.arm_l = {176, 4, 6};
    p.arm_r = {168, 4, 10};
    s.put_in<Person>(in, p, Cast::castaway(1), palm.trunk(0.45f) + V3{1.7f, -0.85f, -0.5f}, Pi * 1.5f - 0.35f, 1.35f);
    Glass g;
    g.size = 2.0f;
    g.pos = {0, 0.36f + 0.6f * s.w.sea_height(0, 0, 3), 0};
    g.rot = rot_z(rad(-80.0f) + 0.10f * std::sin(s.t * 1.9f));
    g.inner = &in;
    g.inner_scale = 0.042f;
    g.inner_rot = rot_z(rad(80.0f));
    g.inner_offset = g.inner_rot.to_world({0.0f, -0.085f, 0.0f});
    g.inner_air = 0.96f;
    g.tint = rgb(0x8ad0d8);
    s.w.glasses.push_back(g);
    s.w.lights.push_back({{0, 0.8f, -0.6f}, rgb(0xc0e4f0) * (0.4f + 1.6f * bolt), 1.6f});
    const float a = mix(-0.55f, 0.40f, s.u);
    const float r = mix(4.0f, 3.0f, ease_io(s.u));
    s.cam = Camera::look({0.05f + r * std::sin(a), 0.98f, -r * std::cos(a)}, {0.08f, 0.42f, 0}, 38);
    s.shoot();
    if (bolt > 0.3f) {
        const auto id = static_cast<std::uint32_t>(s.m.snare_index);
        V3 q = g.pos + V3{(hash1(id) - 0.6f) * 0.7f, 0.42f, 0.05f};
        for (std::uint32_t i = 0; i < 5; ++i) {
            const V3 n = q + V3{(hash1(id * 9u + i) - 0.5f) * 0.16f, -0.11f, 0};
            float x0 = 0, y0 = 0, x1 = 0, y1 = 0, z = 0;
            if (s.cam.project(q, s.f.w, s.f.h, x0, y0, z) && s.cam.project(n, s.f.w, s.f.h, x1, y1, z))
                streak(s.f, x0, y0, x1, y1, 1.1f, rgb(0xeef6ff) * (2.0f * bolt));
            q = n;
        }
    }
}

// 1:48  It sinks. Down where the light is other people's.
void the_deep(Stage& s)
{
    under(s.w, s.t, 1.0f);
    s.w.sky.shafts = 0.0f;
    s.w.fog_at = 16.0f;
    const float down = s.local;
    const float ebb = mix(0.9f, 0.35f, smooth(s.u)) * (0.8f + 0.4f * s.m.snare);
    const V3 b{0.25f * std::sin(s.t * 0.9f), -0.55f * down, 0};
    const std::array<V3, 4> Tones{rgb(0xff5ab0), rgb(0x5ad0ff), rgb(0xa070ff), rgb(0x5affc0)};
    std::array<V3, 11> bells{};
    for (std::uint32_t i = 0; i < bells.size(); ++i) {
        const float squeeze = 0.5f + 0.5f * std::sin((s.m.beat * 0.5f + hash1(i * 3u)) * Tau);
        const float angle = static_cast<float>(i) * 2.4f;
        const float out = 1.7f + 2.6f * hash1(i * 5u);
        V3 c{std::sin(angle) * out,
             -3.4f * hash1(i * 7u) + 0.42f * static_cast<float>(i % 5) - 1.4f + 0.16f * s.t - 14.0f - 0.6f * squeeze * 0.4f,
             1.2f + 4.2f * hash1(i * 11u)};
        c.y = b.y + std::fmod(c.y - b.y + 60.0f, 7.0f) - 3.3f;
        bells[i] = c;
        s.put<Jelly>(c, 0.42f + 0.35f * hash1(i * 13u), squeeze, Tones[i % 4] * (0.55f + 0.55f * (1.0f - squeeze)));
        s.w.lights.push_back({c, Tones[i % 4] * 0.35f, 1.0f, false});
    }
    s.w.glasses.push_back(bottle(b, rot_z(2.5f + 0.35f * std::sin(s.t * 1.1f)) * rot_x(0.4f), 0.85f, ebb));
    s.w.lights.push_back({b, ember(1.3f * ebb), 1.8f, false});
    s.cam = Camera::look({0.5f * std::sin(s.t * 0.4f), b.y + 0.5f, -3.9f}, {0, b.y + 0.05f, 0.5f}, 46, 0.08f * std::sin(s.t * 0.5f));
    s.shoot();
    for (std::uint32_t i = 0; i < bells.size(); ++i)
        for (std::uint32_t k = 0; k < 4; ++k) {
            V3 q = bells[i] + V3{(static_cast<float>(k) - 1.5f) * 0.16f, -0.02f, 0};
            float x0 = 0, y0 = 0, x1 = 0, y1 = 0, z = 0;
            for (int j = 0; j < 6; ++j) {
                const V3 n = q + V3{0.07f * std::sin(s.t * 2.0f - static_cast<float>(j) * 0.9f + static_cast<float>(k + i)), -0.17f, 0};
                if (s.cam.project(q, s.f.w, s.f.h, x0, y0, z) && z > 0.6f && s.cam.project(n, s.f.w, s.f.h, x1, y1, z))
                    streak(s.f, x0, y0, x1, y1, 0.7f, Tones[i % 4] * (0.30f * (1.0f - static_cast<float>(j) / 6.0f) / (0.6f + 0.12f * z)));
                q = n;
            }
        }
    glow3(s.f, s.cam, b, 0.8f, ember(0.25f * ebb));
    for (std::uint32_t i = 0; i < 70; ++i)
        dot3(s.f, s.cam,
             {(hash1(i * 3u) - 0.5f) * 7.0f, b.y - 3.0f + std::fmod(hash1(i * 5u) * 6.0f + 0.4f * s.t, 6.0f), hash1(i * 7u) * 5.0f - 1.0f},
             rgb(0x9ad0ff) * 0.22f);
}

// 1:54  And rises into a night with no surface: stars above, stars below.
void between_the_stars(Stage& s)
{
    night(s.w, s.t, 2.5f, 0.6f, 0.05f);
    auto& w = s.w;
    w.sky.top = rgb(0x06082a);
    w.sky.mid = rgb(0x141c58);
    w.sky.low = rgb(0x3a2f7e);
    w.sky.halo = {};
    w.sky.cumulus = 0.0f;
    w.sea.amp = 0.012f;
    w.sea.mirror = 0.88f;
    w.sea.glitter = 0.0f;
    w.sea.deep = rgb(0x080a30);
    w.sea.body = rgb(0x141a50);
    w.fog = rgb(0x3a2f7e);
    w.fog_at = 1500.0f;
    w.prepare();
    const float glow_now = 0.8f + 0.8f * s.m.snare;
    const V3 b{0, 0.10f, 0};
    w.glasses.push_back(bottle(b, rot_y(0.35f * s.local) * rot_z(-1.05f), 0.9f, glow_now));
    w.lights.push_back({b + V3{0, 0.35f, 0}, ember(1.8f * glow_now), 1.5f});
    // Its own rings, one per backbeat.
    for (int k = 0; k < 4; ++k) {
        const int i = s.m.snare_index - k;
        if (i < 0)
            break;
        const float age = s.t - static_cast<float>(Timing::Snares[i]) * 0.001f;
        w.rings.push_back({0, 0, 0.35f + 2.2f * age, 0.07f + 0.10f * age, ember(0.8f * std::exp(-age * 1.3f))});
    }
    const float k = ease_io(s.u);
    s.cam = Camera::look({mix(-2.2f, 1.6f, s.u), mix(0.55f, 2.2f, k), mix(-3.0f, -6.6f, k)}, {0, mix(0.35f, 0.55f, k), 0}, 48,
                         0.10f * std::sin(s.local * 0.5f));
    s.shoot();
    stars(s.f, s.cam, 2.4f, s.t, 0.05f * s.local, 0.75f);
    // The river of stars and its double.
    for (std::uint32_t i = 0; i < 900; ++i) {
        const float u = hash1(i * 3u) * 2.6f - 1.3f, v = (hash1(i * 5u) + hash1(i * 7u) + hash1(i * 9u) - 1.5f) * 0.32f;
        const V3 d = norm(V3{u + 0.12f * s.local * 0.3f, 0.52f + 0.5f * u + v, 1.0f});
        if (d.y < 0.01f)
            continue;
        const V3 c = mix(rgb(0xa8b8ff), rgb(0xffc0e0), hash1(i * 11u)) * (0.30f + 0.6f * pow4(hash1(i * 13u)));
        for (int m = 0; m < 2; ++m) {
            float x = 0, y = 0, z = 0;
            if (!s.cam.project(s.cam.pos + V3{d.x, m ? -d.y : d.y, d.z} * 100.0f, s.f.w, s.f.h, x, y, z) ||
                !s.f.inside(static_cast<int>(x), static_cast<int>(y)))
                continue;
            const bool sky = s.f.depth[s.f.at(static_cast<int>(x), static_cast<int>(y))] > Far * 0.5f;
            const float near = s.f.depth[s.f.at(static_cast<int>(x), static_cast<int>(y))];
            if ((m == 0) == sky && (sky || near > 4.0f + s.cam.pos.y * 2))
                dot_at(s.f, x, y, c * (m ? 0.6f : 1.0f));
        }
    }
    // Falling stars.
    for (std::uint32_t i = 0; i < 4; ++i) {
        const float age = s.local - 0.9f - 1.55f * static_cast<float>(i);
        if (age < 0.0f || age > 0.55f)
            continue;
        const float x = 20.0f + 80.0f * hash1(i * 17u + 3u) + age * 60.0f, y = 8.0f + 18.0f * hash1(i * 19u) + age * 34.0f;
        streak(s.f, x - 11.0f, y - 6.2f, x, y, 1.0f, rgb(0xe8f0ff) * (1.2f * (1.0f - age / 0.55f)));
    }
    glow3(s.f, s.cam, b, 0.8f, ember(0.18f * glow_now));
}

// 2:01  Another shore, another pair of feet.
void other_shore(Stage& s)
{
    dawn(s.w, s.t, 0.35f + 0.35f * s.u);
    auto& w = s.w;
    w.sky.sun_dir = norm(V3{-0.45f, 0.14f, 1.0f});
    w.land.isles[0] = {0, 0, 7.5f, 1.1f};
    w.land.isles[1] = {5.5f, 5.0f, 4.0f, 2.0f};
    w.land.count = 2;
    w.prepare();
    s.put<Palm>(on_ground(w, 4.6f, 4.0f), 3.6f, 0.5f, 2.6f, 0.0f, s.t);
    s.put<Palm>(on_ground(w, 5.9f, 4.8f), 4.6f, 0.35f, 0.2f, 0.0f, s.t + 2);
    const float in = ease_out(prog(s.local, 0.0f, 1.0f));
    const float walk = ease_io(prog(s.local, 0.5f, 1.5f));
    const float bend = ease_io(prog(s.local, 2.0f, 0.55f)), lift = ease_io(prog(s.local, 2.75f, 0.8f));
    const V3 lie = on_ground(w, 0.3f, -6.3f);
    Pose down = Poses::kneel(0.5f);
    down.arm_l = {54, 8, 14};
    down.arm_r = {54, 8, 14};
    Pose up = Poses::stand(s.t);
    const Pose arms = Poses::hold(0.14f);
    up.arm_l = arms.arm_l;
    up.arm_r = arms.arm_r;
    up.nod = 18;
    const Face face{.open = 1.0f,
                    .look_x = 0.0f,
                    .look_y = -0.4f,
                    .mouth = 0.0f,
                    .smile = lift,
                    .brow = lift,
                    .detail = lift > 0.5f ? 1.0f : 0.0f,
                    .shine = ember(0.35f)};
    const V3 feet = on_ground(w, mix(3.6f, 0.45f, walk), mix(-1.0f, -5.55f, walk));
    const auto& she = s.put<Person>(mix(mix(Poses::walk(s.t * 9.0f), down, bend), up, lift), Cast::sailor_woman(), feet,
                                    mix(Pi - 0.6f, Pi + 0.12f, walk), 1.0f, face);
    const V3 beach{mix(-0.6f, lie.x, in), std::max(w.ground(lie.x, mix(-9.0f, lie.z, in)), 0.0f) + 0.13f, mix(-9.0f, lie.z, in)};
    const V3 held = she.hands() + she.frame().z * 0.10f + V3{0, -0.02f, 0};
    const V3 b = mix(beach, held, lift > 0.0f ? smooth(lift * 1.5f) : 0.0f);
    const float light = mix(0.35f, 1.15f, lift) * (0.85f + 0.3f * s.m.snare);
    w.glasses.push_back(bottle(b, rot_y(0.5f) * rot_z(mix(-1.5f, -0.25f, lift)), 0.52f, light));
    w.lights.push_back({b + V3{0, 0.12f, -0.35f}, ember(1.35f * light), 1.3f});
    const float close = ease_io(prog(s.local, 2.6f, 2.6f));
    s.cam = Camera::look({mix(-1.7f, -0.6f, close), mix(0.75f, 1.75f, close), mix(-10.2f, -8.5f, close)},
                         {mix(0.7f, 0.42f, close), mix(1.0f, 1.55f, close), -5.4f}, 42);
    s.shoot();
    glow3(s.f, s.cam, b, 0.45f, ember(0.20f * light));
}

// 2:07  Home, before dawn. He sleeps; something knocks on the sand.
void asleep(Stage& s)
{
    World a, b;
    night(a, s.t, -0.9f, 0.18f);
    dawn(b, s.t, 0.0f);
    s.w.sea = a.sea;
    blend_weather(s.w, a, b, 0.25f + 0.55f * s.u);
    s.w.sky.sun = {};
    s.w.sky.sun_dir = norm(V3{0.5f, 0.35f, -0.4f});
    s.w.sea.amp = 0.08f;
    home(s, s.w, s.t);
    s.put<Camp>(Camp::Kind::LeanTo, on_ground(s.w, -1.4f, 0.4f), Pi, 1.0f);
    Pose p = Poses::stand(0);
    p.roll = -86;
    p.leg_l = {24, 5, 30};
    p.leg_r = {8, 5, 14};
    p.arm_l = {30, 10, 60};
    p.arm_r = {160, 20, 60};
    p.lift = -0.60f + 0.012f * std::sin(s.t * 2.2f);
    s.put<Person>(p, Cast::castaway(1), on_ground(s.w, -2.1f, -1.0f), 1.45f, 1.0f,
                  Face{.open = 0.03f, .look_x = 0, .look_y = 0, .mouth = 0, .smile = 0, .brow = 0, .detail = 0, .shine = {}});
    // One after another, on the backbeats, small lights ride in.
    for (std::uint32_t i = 0; i < 7; ++i) {
        const float in = ease_out(prog(s.local, 0.35f + 0.42f * static_cast<float>(i), 1.3f));
        if (in <= 0.0f)
            continue;
        const float x = -4.2f + 1.45f * static_cast<float>(i) + 0.6f * hash1(i * 3u),
                    z = mix(-11.0f, -5.4f - 0.8f * hash1(i * 5u) + 0.11f * pow2(x), in);
        const V3 q{x, std::max(0.0f, s.w.ground(x, z)) + 0.10f, z};
        s.w.glasses.push_back(bottle(q, rot_y(hash1(i * 7u) * 6.0f) * rot_z(-1.4f), 0.55f, 0.75f));
        s.w.lights.push_back({q + V3{0, 0.25f, 0}, ember(0.75f), 0.9f});
    }
    s.cam = Camera::look({-3.4f + 0.7f * s.u, 2.0f + 0.4f * s.u, -11.4f}, {-0.6f, 1.15f, -1.0f}, 42);
    s.shoot();
    stars(s.f, s.cam, 1.1f * (1.0f - s.u), s.t);
}

constexpr std::array Shots{
    Shot{61.505f, falling_days},
    Shot{64.94f, tally},
    Shot{67.56f, it_comes_back},
    Shot{71.355f, face_in_the_rain},
    Shot{73.985f, holding_on},
    Shot{77.8f, after_the_storm, Shot::In::Flash, 0.5f},
    Shot{80.205f, heart_in_the_sand},
    Shot{86.395f, bonfire},
    Shot{89.56f, rings_over_the_sea},
    Shot{92.675f, northern},
    Shot{95.845f, under_the_liner},
    Shot{98.97f, breach},
    Shot{101.515f, storm_under_glass, Shot::In::Flash, 0.35f},
    Shot{108.11f, the_deep, Shot::In::Fade, 0.7f},
    Shot{114.235f, between_the_stars, Shot::In::Fade, 0.6f},
    Shot{121.015f, other_shore, Shot::In::Fade, 0.6f},
    Shot{127.00f, asleep, Shot::In::Fade, 0.6f},
};

}  // namespace

std::span<const Shot> act_two()
{
    return Shots;
}

}  // namespace SongScenes::Miab56
