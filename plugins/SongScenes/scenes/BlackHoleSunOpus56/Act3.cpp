// Act three, 3:23 to 5:18. Silence under water, where the mask comes off;
// then the last refrain, on a sea like a mirror and up into the ring, letting
// go of one thing after another until only the ring is left.

#include "Set.h"

namespace SongScenes::Suburb {

namespace {

Look deep(float t, float dark)
{
    Look l;
    l.time = t;
    l.mode = SkyMode::Water;
    l.sky_top = mix(rgb(0x3aa8b0), rgb(0x0e4050), dark);
    l.sky_low = mix(rgb(0x0d4a60), rgb(0x061c2c), dark);
    l.sky_down = rgb(0x020a14);
    l.sun_col = V3{0.45f, 0.95f, 0.90f} * (1.0f - 0.6f * dark);
    l.light_dir = {0.15f, 1.0f, -0.35f};
    l.key = V3{0.55f, 0.95f, 0.95f} * (1.0f - 0.5f * dark);
    l.amb_up = {0.14f, 0.30f, 0.36f};
    l.amb_down = {0.03f, 0.08f, 0.12f};
    l.fog_col = mix(rgb(0x0c4256), rgb(0x04141f), dark);
    l.fog = 0.09f;
    l.rim = V3{0.30f, 0.70f, 0.72f} * (1.0f - 0.4f * dark);
    l.saturation = 1.15f;
    l.vignette = 0.45f;
    return l;
}

/// The last refrain is almost without color: gold on black.
Look last_light(float t)
{
    Look l = eclipse(t);
    l.sky_top = rgb(0x05060e);
    l.sky_low = rgb(0x1c1a2c);
    l.sky_down = rgb(0x04050a);
    l.cloud_col = rgb(0x4a2a38);
    l.clouds = 0.30f;
    l.corona_col = {1.25f, 0.55f, 0.15f};
    l.corona_far = {0.09f, 0.04f, 0.035f};
    l.corona *= 0.75f;
    l.reach = 0.40f;
    l.fog_col = rgb(0x1a1826);
    l.fog = 0.010f;
    l.amb_up = {0.14f, 0.15f, 0.24f};
    l.amb_down = {0.12f, 0.08f, 0.07f};
    l.stars = 0.6f;
    return l;
}

/// Black water. rings(p) pushes the normal.
Surface mirror_sea(V3 p, float dist, float t)
{
    Surface s;
    s.albedo = {0.006f, 0.012f, 0.022f};
    s.mirror = 1.0f;
    const float calm = 0.10f * sat(1.2f - dist * 0.02f);
    s.bump = V3{vnoise({p.x * 1.2f, t * 0.5f, p.z * 2.6f}) - 0.5f, 0.0f, vnoise({p.x * 1.2f, t * 0.5f + 9.0f, p.z * 2.6f}) - 0.5f} * calm;
    return s;
}
V3 ring_bump(V3 p, V3 at, float age, float strength)
{
    if (age < 0.0f || age > 2.5f)
        return {};
    const float dx = p.x - at.x, dz = p.z - at.z, r = std::hypot(dx, dz);
    if (r < 1e-3f)
        return {};
    const float front = r - age * 1.5f;
    const float w = std::sin(front * 14.0f) * std::exp(-front * front * 9.0f) * std::exp(-age * 1.4f) * strength;
    return {dx / r * w, 0.0f, dz / r * w};
}

// 3:23 Into the water, and the noise is gone. He sinks with his head hanging.
void sinking(Ctx& c)
{
    c.s.look = deep(c.t, 0.25f * c.k());
    c.s.ground = false;
    const float hang = ramp(c.t, 206.6f, 207.7f);
    const float drift = 0.25f * std::sin(c.t * 0.7f);
    const float plunge = std::exp(-c.u * 1.3f);
    c.s.cam.pos = {0.5f * std::sin(c.u * 0.22f), 0.55f, -3.9f + 0.16f * c.u};
    c.s.cam.target = {0.0f, 0.75f, 0.0f};
    c.s.cam.fov = 0.98f;
    Pose p;
    p.arm = {mixf(2.2f, 0.75f, hang) + 0.12f * std::sin(c.t * 1.1f), mixf(2.5f, 0.85f, hang) + 0.12f * std::cos(c.t * 0.9f)};
    p.spread = {0.75f, 0.70f};
    p.elbow = {0.4f, 0.35f};
    p.leg = {0.45f + 0.1f * std::sin(c.t * 0.8f), 0.10f};
    p.knee = {0.75f, 0.45f};
    p.lean = 0.35f * hang;
    p.head_pitch = -0.35f + 1.15f * hang;
    Obj& h = hero(c, {drift, -0.10f + 2.2f * plunge, 0.0f}, Pi + 0.45f * std::sin(c.t * 0.35f), p);
    h.p[1] = 0.2f - 0.5f * hang;
    h.p[3] = 1.0f - 0.55f * hang;
    umbrella(c, {1.25f + 0.1f * std::sin(c.t), 1.9f - 0.16f * c.u + 1.5f * plunge, 0.9f},
             norm({0.55f, -0.75f, 0.25f * std::sin(c.t * 0.5f)}), 1.0f, 0.0f, 0.75f, c.t * 0.2f);
    c.render();
    bubbles(c, {drift, 0.6f, 0.0f}, 34, 0.30f, 0.65f, {0.35f, 0.65f, 0.68f}, 0.045f);
    // The splash itself: white water that rises and clears
    for (int i = 0; i < 130; ++i) {
        const float a = hashi(i, 61) * Tau, r = 1.7f * std::sqrt(hashi(i, 62));
        const float y = -1.2f + 3.6f * hashi(i, 63) + 1.6f * c.u * (0.5f + hashi(i, 64));
        c.s.puff(c.img, {std::cos(a) * r, y, std::sin(a) * r}, 0.22f + 0.35f * hashi(i, 65), {0.75f, 0.95f, 0.95f}, 0.9f * plunge * plunge);
    }
    fade(c.img, {2.6f, 2.6f, 2.4f}, 1.0f - ss(0.0f, 0.55f, c.u));
}

// 3:29 The mask comes loose and drifts away. There is a face.
void face_free(Ctx& c)
{
    c.s.look = deep(c.t, 0.35f);
    c.s.look.fog = 0.05f;
    c.s.ground = false;
    c.s.cam.pos = {0.25f, 1.50f, -2.15f + 0.08f * c.u};
    c.s.cam.target = {0.08f, 1.52f, 0.0f};
    c.s.cam.fov = 0.78f;
    const float off = ramp(c.t, 209.05f, 211.6f);
    Pose p;
    p.arm = {0.8f, 0.9f};
    p.spread = {0.8f, 0.8f};
    p.head_pitch = 0.24f - 0.22f * ramp(c.t, 209.6f, 211.0f);
    p.head_roll = 0.08f * std::sin(c.t * 0.8f);
    Obj& h = hero(c, {0.0f, 0.02f * std::sin(c.t), 0.0f}, Pi, p, FaceReal);
    h.p[1] = -0.25f;
    h.p[3] = 0.0f;
    const V3 head = h.world(h.rig.head);
    const M3 r = h.rig.head_rot;
    Obj& m = c.s.add(Kind::Mask, head + V3{0.75f * off * off, 0.75f * off * off, -0.02f - 0.55f * off}, Pi);
    const M3 w = euler(0.9f * off, -0.5f * off, 0.8f * off);
    const M3 b{h.rot.to_world(r.x), h.rot.to_world(r.y), h.rot.to_world(r.z)};
    m.rot = {b.to_world(w.x), b.to_world(w.y), b.to_world(w.z)};
    m.p[1] = -0.3f;
    m.p[3] = 0.45f;
    c.render();
    bubbles(c, {0.0f, 1.45f, -0.3f}, 24, 0.35f, 0.35f, {0.35f, 0.62f, 0.66f}, 0.03f);
}

// 3:31 All of them, hanging in the deep. Word by word there are fewer.
void disappear(Ctx& c)
{
    const float dark = ramp(c.t, 213.4f, 216.0f);
    c.s.look = deep(c.t, 0.45f + 0.55f * dark);
    c.s.look.fog = 0.055f;
    c.s.ground = false;
    c.s.cam.pos = {0.0f, 1.1f, -5.6f - 0.30f * c.u};
    c.s.cam.target = {0.0f, 0.95f, 0.0f};
    c.s.cam.fov = 0.98f;
    // Leaves on: until, you, all, just, dis-, ap-, pear
    constexpr std::array<float, 7> When = {211.45f, 211.97f, 212.39f, 212.85f, 213.39f, 213.75f, 214.05f};
    struct Gone {
        V3 at;
        float age;
    };
    std::array<Gone, 14> gone;
    int k = 0;
    for (int row = 0; row < 3; ++row)
        for (int i = 0; i < 5; ++i) {
            const float x = (static_cast<float>(i) - 2.0f) * 1.18f + (row % 2 ? 0.4f : 0.0f);
            const V3 at{x, 1.35f - 1.35f * static_cast<float>(row) + 0.10f * std::sin(c.t * 0.9f + static_cast<float>(i * 3 + row)),
                        0.4f * static_cast<float>(row % 2)};
            Pose p;
            p.arm = {0.9f + 0.15f * std::sin(c.t + static_cast<float>(i)), 0.9f};
            p.spread = {0.8f, 0.8f};
            p.leg = {0.25f, -0.05f};
            p.knee = {0.4f, 0.3f};
            p.head_pitch = 0.45f;
            if (row == 1 && i == 2) {
                Obj& h = hero(c, at, Pi, p, FaceReal);
                h.p[3] = 0.0f;
                h.p[1] = -0.2f;
                continue;
            }
            const float when = When[static_cast<size_t>((k * 5) % 7)] + 0.04f * static_cast<float>(k % 3);
            const float age = c.t - when;
            gone[static_cast<size_t>(k)] = {at + V3{0.0f, 0.9f, 0.0f}, age};
            if (age < 0.0f) {
                Obj& n = neighbor(c, k, at, Pi + 0.4f * std::sin(static_cast<float>(k)), p, k % 3 == 0 ? FaceVoid : FaceMask);
                n.p[3] = 0.12f;
                n.p[1] = 0.6f;
                n.p[4] = k % 3 == 0 ? 0.6f : 0.0f;
            }
            ++k;
        }
    c.render();
    for (const Gone& g : gone) {
        if (g.age < 0.0f || g.age > 3.0f)
            continue;
        for (int i = 0; i < 26; ++i) {
            const float s = static_cast<float>(i) / 26.0f;
            const V3 body = g.at + V3{(hashi(i, 71) - 0.5f) * 0.6f, 1.6f * (s - 0.6f), 0.0f};
            const V3 q = body + V3{0.35f * std::sin(g.age * 3.0f + s * 20.0f) * g.age, (0.5f + 1.3f * hashi(i, 72)) * g.age, 0.0f};
            c.s.dot3(c.img, q, 0.05f * (0.5f + hashi(i, 73)), V3{0.55f, 0.95f, 0.95f} * std::exp(-g.age * 1.3f));
        }
    }
    fade(c.img, {0.0f, 0.0f, 0.0f}, 0.75f * ramp(c.t, 214.8f, 216.4f));
}

// 3:35 Dark. On the drum fill his eyes open, and there is light above.
void eyes_open(Ctx& c)
{
    const float wake = pop(c.t, 216.81f, 0.25f);
    c.s.look = deep(c.t, 1.0f - 0.8f * wake);
    c.s.look.fog = 0.03f;
    c.s.ground = false;
    const float rush = ss(216.8f, 217.8f, c.t);
    c.s.cam.pos = {0.0f, 1.60f, -1.55f + 0.35f * rush};
    c.s.cam.target = {0.0f, 1.60f, 0.0f};
    c.s.cam.fov = 0.72f;
    Pose p;
    p.arm = {0.8f, 0.9f};
    p.spread = {0.8f, 0.8f};
    p.head_pitch = 0.10f - 0.30f * wake;
    Obj& h = hero(c, {0.0f, 0.02f, 0.0f}, Pi, p, FaceReal);
    h.p[3] = wake;
    h.p[1] = -0.2f;
    h.p[4] = 0.5f * wake * (0.5f + drum(c.t));
    h.p[6] = 0.8f;
    c.render();
    bubbles(c, {0.0f, 1.0f, -0.4f}, 12 + static_cast<int>(50.0f * rush), 0.35f + 0.1f * rush, 0.55f, {0.35f, 0.62f, 0.66f}, 0.03f);
    if (rush > 0.0f)
        zoom(c.img, 1.0f + 0.35f * rush * rush, 0.5f, 0.45f);
    fade(c.img, {2.4f, 2.6f, 2.5f}, ss(217.45f, 217.82f, c.t));
}

// ---- last refrain -----------------------------------------------------------

/// Man on the mirror under a sun that fills the sky; feet make rings.
void on_the_sea(Ctx& c, float sun_radius, float height)
{
    c.s.look = last_light(c.t);
    c.s.look.sun_dir = {0.0f, height, 1.0f};
    c.s.look.sun_radius = sun_radius;
    c.s.look.light_dir = {0.1f, 0.5f, 0.8f};
}

// 3:38 The surface. No town, no rain: a black mirror and the sun, enormous.
void surface(Ctx& c)
{
    const float rise = pop(c.t, 218.93f, 1.0f);
    on_the_sea(c, 0.36f + 0.04f * rise, 0.40f);
    c.s.look.ring *= 0.6f + 0.5f * pop(c.t, 217.83f, 0.4f);
    c.s.cam.pos = {0.0f, 0.62f + 0.04f * c.u, -4.4f - 0.18f * c.u};
    c.s.cam.target = {0.0f, 1.25f, 1.0f};
    c.s.cam.fov = 1.12f;
    const float t = c.t;
    c.s.ground_mat = [=](V3 p, float d) {
        Surface s = mirror_sea(p, d, t);
        for (const float at : {217.83f, 218.93f, 220.17f, 221.01f, 221.87f}) s.bump += ring_bump(p, {0.0f, 0.0f, 0.0f}, t - at, 0.35f);
        return s;
    };
    Pose p = stand(c.t, 0.4f);
    p.head_pitch = -0.30f;
    const float open = pop(c.t, 220.96f, 0.8f);
    p.arm = {0.25f * open, 0.25f * open};
    p.spread = {0.12f + 0.75f * open, 0.12f + 0.75f * open};
    hero(c, {0.0f, 0.0f, 0.0f}, 0.0f, p, FaceReal);
    c.render();
    fade(c.img, {2.4f, 2.6f, 2.5f}, 1.0f - ss(217.85f, 218.5f, c.t));
}

// 3:43 Drops leave the mirror. His face, lifted, for the first time in the light.
void rain_returns(Ctx& c)
{
    on_the_sea(c, 0.30f, 0.55f);
    auto& l = c.s.look;
    l.sun_dir = {-0.75f, 0.35f, 0.75f};
    l.light_dir = {-0.85f, 0.45f, -0.25f};
    l.key = l.key * 1.25f;
    c.s.cam.pos = {0.55f - 0.10f * c.u, 1.35f, -2.15f};
    c.s.cam.target = {-0.15f, 1.52f, 0.0f};
    c.s.cam.fov = 0.85f;
    const float t = c.t;
    c.s.ground_mat = [=](V3 p, float d) { return mirror_sea(p, d, t); };
    Pose p = stand(c.t, 0.4f);
    p.head_pitch = -0.35f * ramp(c.t, 223.3f, 224.4f);
    Obj& h = hero(c, {0.0f, 0.0f, 0.0f}, Pi + 0.55f, p, FaceReal);
    h.p[3] = 1.0f - 0.95f * ramp(c.t, 225.4f, 226.0f);
    h.p[1] = 0.6f * ramp(c.t, 225.3f, 226.2f);
    c.render();
    const float go = 0.5f * c.u + 1.1f * c.u * c.u * 0.5f;
    for (int i = 0; i < 150; ++i) {
        const float ph = fract(hashi(i, 81) + go * 0.35f * (0.7f + 0.6f * hashi(i, 82)));
        const V3 a{-2.6f + 5.2f * hashi(i, 83), 3.4f * ph, -1.2f + 4.0f * hashi(i, 84)};
        c.s.streak(c.img, a, a + V3{0.0f, 0.05f + 0.09f * go * 0.5f, 0.0f}, V3{0.75f, 0.62f, 0.45f} * ss(0.0f, 0.3f, c.u), 0.4f);
    }
}

// 3:46 He walks across the face of the sun, a ring on the water at each beat.
void crossing(Ctx& c)
{
    on_the_sea(c, 0.42f, 0.32f);
    const float q = quarters(c.t);
    const float x = -1.9f + 0.95f * (q - quarters(226.45f)) * 0.95f;
    c.s.look.sun_dir = {0.0f, 0.33f, 1.0f};
    c.s.cam.pos = {0.0f, 0.55f, -4.6f};
    c.s.cam.target = {0.0f, 1.25f, 0.0f};
    c.s.cam.fov = 1.05f;
    const float t = c.t;
    const float base = std::floor(q);
    c.s.ground_mat = [=](V3 p, float d) {
        Surface s = mirror_sea(p, d, t);
        for (int i = 0; i < 3; ++i) {
            const float k = q - base + static_cast<float>(i);
            s.bump += ring_bump(p, {x - 0.95f * k + 0.25f, 0.0f, 0.0f}, k * 1.1f, 0.32f);
        }
        return s;
    };
    Pose p = walk(q + 0.5f, 0.55f);
    p.head_pitch = -0.12f;
    hero(c, {x, 0.0f, 0.0f}, Pi * 0.5f, p, FaceReal);
    c.render();
    rain(c, -11.0f * c.u, 0.25f, {0.30f, 0.24f, 0.18f}, 0.4f);
}

// 3:50 Towards us, smiling a little; behind him the masks go down like lanterns.
void towards(Ctx& c)
{
    on_the_sea(c, 0.40f, 0.34f);
    auto& l = c.s.look;
    l.light_dir = {0.45f, 0.55f, -0.6f};
    l.key = l.key * 0.85f;
    const float q = quarters(c.t);
    const float t = c.t;
    c.s.cam.pos = {0.0f, 1.15f, -3.0f + 0.05f * c.u};
    c.s.cam.target = {0.0f, 1.32f, 0.0f};
    c.s.cam.fov = 0.95f;
    const float go = q * 0.8f;
    c.s.ground_mat = [=](V3 p, float d) {
        Surface s = mirror_sea({p.x, 0.0f, p.z + go}, d, t);
        s.bump += ring_bump(p, {0.0f, 0.0f, 0.1f}, fract(q) * 1.1f, 0.32f);
        return s;
    };
    Obj& h = hero(c, {0.0f, 0.0f, 0.0f}, Pi, walk(q + 0.5f, 0.5f), FaceReal);
    h.p[1] = 0.55f * ramp(c.t, 231.4f, 232.4f);
    h.p[5] = 0.0f;
    for (int i = 0; i < 8; ++i) {
        const float side = i % 2 ? 1.0f : -1.0f;
        const float z = 1.2f + fract(static_cast<float>(i) * 0.31f + go * 0.10f) * 8.0f;
        const float bob = 0.06f * std::sin(c.t * 1.8f + static_cast<float>(i));
        Obj& m = c.s.add(Kind::Mask, {side * (1.15f + 2.0f * hashi(i, 86)), 0.20f + bob, z}, Pi, 1.25f);
        m.rot =
            euler(Pi + 0.5f * (hashi(i, 87) - 0.5f), -0.40f + 0.15f * std::sin(c.t + static_cast<float>(i)), 0.4f * (hashi(i, 88) - 0.5f));
        m.p[4] = 1.4f;
    }
    c.render();
    for (int i = 0; i < 8; ++i) {
        const float side = i % 2 ? 1.0f : -1.0f;
        const float z = 1.2f + fract(static_cast<float>(i) * 0.31f + go * 0.10f) * 8.0f;
        c.s.puff(c.img, {side * (1.15f + 2.0f * hashi(i, 86)), 0.02f, z - 0.3f}, 0.65f, {1.2f, 0.65f, 0.20f}, 0.20f + 0.30f * drum(c.t));
    }
}

// 3:55 The umbrella opens once more, and this time it carries him.
void lift_off(Ctx& c)
{
    const float up_t = std::max(0.0f, c.t - 238.72f);
    const float y = 0.30f * up_t + 0.60f * up_t * up_t;
    on_the_sea(c, 0.40f, 0.42f);
    c.s.cam.pos = {0.35f, 0.70f + 0.35f * y, -4.3f};
    c.s.cam.target = {0.0f, 1.45f + 0.85f * y, 0.0f};
    c.s.cam.fov = 1.1f;
    const float t = c.t;
    c.s.ground_mat = [=](V3 p, float d) {
        Surface s = mirror_sea(p, d, t);
        for (const float at : {235.98f, 236.99f, 238.18f, 238.96f}) s.bump += ring_bump(p, {0.0f, 0.0f, 0.0f}, t - at, 0.40f);
        return s;
    };
    Pose p = stand(c.t, 0.4f);
    const float raise = pop(c.t, 236.0f, 0.5f), fly = sat(up_t * 1.4f);
    p.arm = {0.15f + 0.3f * fly, mixf(0.2f, 3.0f, raise)};
    p.spread = {0.15f + 0.5f * fly, 0.08f};
    p.elbow = {0.2f, 0.12f};
    p.leg = {0.15f * fly + 0.2f * fly * std::sin(c.t * 2.0f), -0.15f * fly - 0.2f * fly * std::sin(c.t * 2.0f)};
    p.knee = {0.5f * fly, 0.35f * fly};
    p.head_pitch = -0.4f;
    Obj& h = hero(c, {0.12f * std::sin(c.t * 1.2f) * fly, y, 0.0f}, 0.25f, p, FaceReal);
    umbrella(c, h.world(h.rig.hand[1]), {0.05f + 0.08f * std::sin(c.t * 1.7f), 1.0f, 0.05f}, pop(c.t, 236.99f, 0.35f), 0.0f, 0.95f,
             c.t * 0.25f);
    c.render();
    rain(c, -7.0f * c.u, 0.3f, {0.34f, 0.27f, 0.20f}, 0.35f);
}

// 4:01 Over the drowned town, everything streaming the same way.
void over_town(Ctx& c)
{
    c.s.look = last_light(c.t);
    auto& l = c.s.look;
    l.sun_dir = {0.0f, 0.16f, 1.0f};
    l.sun_radius = 0.24f + 0.05f * c.k();
    l.light_dir = {0.0f, 0.55f, 0.8f};
    const float t = c.t, go = 2.6f * c.u;
    c.s.cam.pos = {0.6f, 7.4f, -6.0f};
    c.s.cam.target = {0.0f, 5.2f, 2.0f};
    c.s.cam.fov = 1.1f;
    c.s.ground_mat = [=](V3 p, float d) { return mirror_sea({p.x, 0.0f, p.z + go}, d, t); };
    for (int i = 0; i < 16; ++i) {  // roofs and lamp tops above the water
        const float side = i % 2 ? 1.0f : -1.0f;
        const float z = 26.0f - std::fmod(static_cast<float>(i) * 1.9f + go, 30.0f);
        Obj& h = c.s.add(Kind::House, {side * (3.0f + 2.4f * hashi(i, 91)), -1.25f - 0.3f * hashi(i, 92), z}, side * -1.2f);
        h.col = {candy(i, 0) * 0.5f, candy(i, 1) * 0.6f, candy(i, 2)};
        h.p[0] = 1.3f + 0.8f * drum(c.t);
    }
    Pose p = float_pose(c.t, 0.2f);
    p.arm[1] = 3.05f;
    p.spread[1] = 0.06f;
    p.elbow[1] = 0.05f;
    p.leg = {-0.35f, -0.55f};
    Obj& h = hero(c, {0.15f * std::sin(c.t), 5.3f + 0.12f * std::sin(c.t * 1.6f), -0.6f}, 0.0f, p, FaceReal);
    h.rot = euler(0.0f, 0.35f, 0.08f * std::sin(c.t * 1.2f));
    umbrella(c, h.world(h.rig.hand[1]), {0.0f, 1.0f, 0.42f}, 1.0f, 0.0f, 0.95f, c.t * 0.3f);
    c.render();
    for (int i = 0; i < 130; ++i) {
        const float ph = fract(hashi(i, 93) + c.t * (0.22f + 0.15f * hashi(i, 94)) + 0.3f * ramp(c.t, 243.5f, 244.6f));
        const V3 a{-6.0f + 12.0f * hashi(i, 95), 9.5f * ph, -3.0f + 15.0f * hashi(i, 96)};
        c.s.streak(c.img, a, a + V3{0.0f, 0.35f, 0.12f}, {0.42f, 0.33f, 0.24f}, 0.3f);
    }
}

/// Man hanging from the umbrella, small, seen in space.
Obj& glider(Ctx& c, V3 at, float yaw, float scale, bool with_umbrella)
{
    Pose p = float_pose(c.t * 0.8f, 0.2f);
    if (with_umbrella) {
        p.arm[1] = 3.05f;
        p.spread[1] = 0.05f;
        p.elbow[1] = 0.05f;
        p.leg = {0.2f * std::sin(c.t * 1.7f), -0.2f * std::sin(c.t * 1.7f)};
    }
    Obj& h = c.s.person(at, yaw, p, false, scale);
    h.p[0] = FaceReal;
    h.p[1] = 0.6f;
    h.p[3] = 1.0f;
    h.col = {rgb(0x3a4470), rgb(0x2c3458), rgb(0x201512)};
    return h;
}

void space(Ctx& c)
{
    c.s.look = last_light(c.t);
    c.s.look.stars = 1.0f;
    c.s.look.clouds = 0.25f;
    c.s.look.cast_shadows = false;
    c.s.ground = false;
}

// 4:05 Out above the clouds: everything that was taken is here, turning slowly.
void reunion(Ctx& c)
{
    space(c);
    auto& l = c.s.look;
    l.sun_dir = {0.10f, 0.10f, 1.0f};
    l.sun_radius = 0.30f + 0.04f * pop(c.t, 245.98f, 0.5f);
    l.light_dir = {0.35f, 0.5f, -0.5f};
    l.point_pos = {0.6f, 0.6f, 6.0f};
    l.point_col = {14.0f, 8.0f, 3.0f};
    c.s.cam.pos = {0.0f, 0.4f, -5.0f};
    c.s.cam.target = {0.1f, 0.25f, 0.0f};
    c.s.cam.fov = 1.1f;
    c.s.cam.roll = 0.10f * std::sin(c.t * 0.5f);
    Obj& h = glider(c, {-0.35f + 0.18f * c.u, -0.85f + 0.10f * std::sin(c.t * 1.3f), -1.9f}, 0.35f, 0.85f, true);
    umbrella(c, h.world(h.rig.hand[1]), {0.05f, 1.0f, 0.10f}, 1.0f, 0.0f, 0.82f, c.t * 0.3f);
    const std::array<Kind, 10> kinds = {Kind::House, Kind::Duck,    Kind::Dog,  Kind::Car,   Kind::Sunflower,
                                        Kind::Cone,  Kind::Balloon, Kind::Lamp, Kind::Swing, Kind::Bird};
    for (int i = 0; i < 14; ++i) {
        const float a = static_cast<float>(i) * Tau / 14.0f + 0.20f * c.u;
        const float r = 2.7f + 0.9f * hashi(i, 101);
        const Kind k = kinds[static_cast<size_t>(i % 10)];
        const V3 at{0.6f + std::cos(a) * r, 0.5f + std::sin(a) * r * 0.85f, 2.0f + 1.6f * std::sin(a * 2.0f)};
        const float size = k == Kind::House ? 0.55f : k == Kind::Swing || k == Kind::Lamp ? 0.5f : k == Kind::Car ? 0.6f : 0.95f;
        Obj& o = c.s.add(k, at, 0.0f, size);
        o.rot = euler(c.t * 0.5f + a, 0.35f * std::sin(c.t * 0.6f + a), 0.35f * std::sin(c.t * 0.45f + 2.0f * a));
        o.col = {candy(i, 0), candy(i, 1), candy(i, 2)};
        if (k == Kind::House || k == Kind::Lamp || k == Kind::Car)
            o.p[0] = 1.2f + 0.8f * drum(c.t);
        if (k == Kind::Duck || k == Kind::Balloon || k == Kind::Cone || k == Kind::Sunflower)
            o.p[0] = 0.0f;
        if (k == Kind::Bird) {
            o.p[0] = 0.8f * std::sin(c.t * 9.0f);
            o.p[2] = 1.0f;
            o.col[0] = rgb(0xf02028);
            o.col[1] = rgb(0x901018);
        }
        if (k == Kind::Balloon)
            o.col[0] = rgb(0xe8101c);
        if (k == Kind::Dog)
            o.col = {rgb(0xc89858), rgb(0x5a3218), V3{}};
        if (k == Kind::Cone)
            o.col[0] = rgb(0xffa0b8);
    }
    c.render();
}

// 4:09 The street in a line behind him, its windows answering the calls.
void parade(Ctx& c)
{
    space(c);
    auto& l = c.s.look;
    l.sun_dir = {-0.62f, 0.20f, 0.8f};
    l.sun_radius = 0.25f;
    l.light_dir = {-0.4f, 0.5f, -0.45f};
    c.s.cam.pos = {1.0f + 0.10f * c.u, 0.7f, -4.6f};
    c.s.cam.target = {-0.1f, 0.35f, 0.0f};
    c.s.cam.fov = 1.05f;
    const float answer = call(c.t);
    Obj& h = glider(c, {-1.25f, -0.50f + 0.12f * std::sin(c.t * 1.4f), -1.0f}, -Pi * 0.5f, 0.85f, true);
    umbrella(c, h.world(h.rig.hand[1]), {-0.30f, 1.0f, 0.0f}, 1.0f, 0.0f, 0.82f, c.t * 0.3f);
    for (int i = 0; i < 9; ++i) {
        const float s = static_cast<float>(i) - fract(c.u * 0.10f);
        const float a = 0.55f * s;
        const V3 at{0.45f + 1.15f * s, 0.10f + 0.9f * std::sin(a + c.t * 0.5f), 0.6f + 1.15f * s};
        Obj& o = c.s.add(Kind::House, at, 0.0f, 0.60f + 0.05f * answer);
        o.rot = euler(Pi - 0.35f + 0.2f * std::sin(c.t * 0.7f + s), 0.0f, 0.25f * std::cos(a + c.t * 0.5f));
        o.col = {candy(i * 5 + 1, 0), candy(i * 5 + 1, 1), candy(i * 5 + 1, 2)};
        o.p[0] = 0.25f + 2.2f * answer + 0.5f * drum(c.t);
        o.p[2] = answer;
        o.p[4] = 0.7f;
        o.radius = 2.9f;
        o.center = {0.0f, 1.0f, 0.0f};
    }
    c.render();
}

// 4:16 They dance: hand in hand round the black sun, no masks, one step a beat.
void ring_dance(Ctx& c)
{
    space(c);
    auto& l = c.s.look;
    l.sun_dir = {0.0f, 0.0f, 1.0f};
    l.sun_radius = 0.255f;
    l.light_dir = {0.0f, 0.2f, -1.0f};
    l.key = l.key * 0.55f;
    l.point_pos = {0.0f, 0.0f, 0.8f};
    l.point_col = V3{7.0f, 3.6f, 1.2f} * (0.8f + 0.5f * drum(c.t));
    c.s.cam.pos = {0.0f, 0.0f, -4.7f + 0.10f * c.u};
    c.s.cam.target = {0.0f, 0.0f, 0.0f};
    c.s.cam.fov = 1.0f;
    const float q = quarters(c.t);
    const float step = std::floor(q) + ss(0.0f, 0.45f, fract(q));
    const float turn = step * Tau / 40.0f;
    constexpr int N = 10;
    for (int i = 0; i < N; ++i) {
        const float a = static_cast<float>(i) * Tau / N + turn;
        const float hop = 0.14f * std::sin(ss(0.0f, 0.6f, fract(q)) * Pi);
        const V3 out{std::cos(a), std::sin(a), 0.0f};
        const float r = 1.18f + hop;
        Pose p;
        const float kick_side = static_cast<int>(std::floor(q)) % 2 ? 1.0f : -1.0f;
        p.arm = {0.25f, 0.25f};
        p.spread = {1.25f, 1.25f};
        p.elbow = {0.1f, 0.1f};
        p.leg = {kick_side > 0.0f ? 0.7f * hop * 6.0f : 0.0f, kick_side < 0.0f ? 0.7f * hop * 6.0f : 0.0f};
        p.side = 0.10f * kick_side;
        Obj& n = neighbor(c, i, out * r, 0.0f, p, FaceVoid);
        n.scale = 0.68f;
        const V3 tangent{-out.y, out.x, 0.0f};
        n.rot = {tangent, out, cross(tangent, out)};
        if (n.rot.z.z > 0.0f)
            n.rot = {-tangent, out, cross(-tangent, out)};
        n.p[4] = 1.0f + 1.5f * call(c.t) + 0.6f * drum(c.t);
    }
    c.render();
}

// 4:22 A planet no bigger than a garden, one house left; its road unwinds
// into the light.
void small_planet(Ctx& c)
{
    space(c);
    auto& l = c.s.look;
    l.sun_dir = {0.52f, 0.42f, 0.85f};
    l.sun_radius = 0.22f;
    l.light_dir = {0.55f, 0.6f, -0.35f};
    l.key = l.key * 1.2f;
    l.cast_shadows = true;
    c.s.cam.pos = {0.0f, 0.75f, -4.7f + 0.10f * c.u};
    c.s.cam.target = {0.25f, 0.35f, 0.0f};
    c.s.cam.fov = 0.98f;
    const V3 mid{-0.35f, -0.55f, 0.0f};
    constexpr float R = 1.15f;
    Obj& w = c.s.add(Kind::Planet, mid, 0.0f, R);
    const float spin = 0.35f * c.u;
    w.rot = euler(0.9f, spin, 0.0f);
    w.col = {rgb(0x3aa23c), rgb(0x7ac050), V3{}};
    const auto on = [&](Kind k, V3 dir, float size) -> Obj& {
        const V3 up = norm(w.rot.to_world(norm(dir)));
        Obj& o = c.s.add(k, mid + up * (R * 0.98f), 0.0f, size);
        o.rot = aim(up, 0.4f);
        return o;
    };
    Obj& h = on(Kind::House, {0.42f, 1.0f, -0.3f}, 0.30f);
    h.col = {candy(1, 0), candy(1, 1), candy(1, 2)};
    h.p[0] = 0.8f + 1.6f * call(c.t);
    for (int i = 0; i < 6; ++i) {
        Obj& t =
            on(Kind::Tree, {i % 2 ? 0.8f : -0.75f, std::sin(static_cast<float>(i) * 1.1f), std::cos(static_cast<float>(i) * 1.1f)}, 0.26f);
        t.col[0] = i % 2 ? rgb(0x3fae5a) : rgb(0xff9ab8);
        t.col[1] = rgb(0x6a4030);
    }
    // The road peels off and flies to the sun
    for (int i = 0; i < 16; ++i) {
        const float s = (static_cast<float>(i) + fract(c.t * 0.9f)) / 16.0f;
        const V3 a = mid + V3{0.35f, R + 0.02f, -0.25f};
        const V3 b{4.6f, 3.9f, 7.5f};
        const V3 p = mix(a, b, s * s * 0.55f + s * 0.45f) + V3{0.45f * std::sin(s * 7.0f - c.t * 1.2f) * s, 0.85f * std::sin(s * Pi), 0.0f};
        Obj& o = c.s.add(Kind::Slab, p, 0.0f, 0.26f);
        o.rot = euler(0.75f + 0.9f * s, -0.7f + 0.5f * std::sin(s * 9.0f + c.t), 0.6f * std::sin(s * 8.0f + c.t));
        o.p = {0.62f, 0.09f, 0.62f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f};
        o.radius = 1.0f;
        o.col[0] = rgb(0x4a4654);
        o.shadow = false;
    }
    Obj& g = glider(c, {1.35f + 0.1f * std::sin(c.t), -0.65f + 0.13f * c.u, -1.3f}, -0.5f, 0.62f, true);
    umbrella(c, g.world(g.rig.hand[1]), {0.05f, 1.0f, 0.10f}, 1.0f, 0.0f, 0.62f, c.t * 0.3f);
    c.render();
}

// 4:29 Even the snake goes, a long gold thread down the drain.
void snake_goes(Ctx& c)
{
    drain(c, 0.9f + 0.6f * drum(c.t));
    const float a0 = 0.22f * c.u;
    c.s.cam.pos = {std::sin(a0) * 6.0f, 4.4f - 0.16f * c.u, -std::cos(a0) * 6.0f};
    c.s.cam.target = {0.0f, 0.0f, 0.0f};
    c.s.cam.fov = 0.98f;
    Obj& ball = c.s.add(Kind::Ball, {0.0f, 0.0f, 0.0f}, 0.0f, 1.18f);
    ball.col[0] = {0.0f, 0.0f, 0.0f};
    const float head = 4.0f + 1.25f * c.u;
    const auto path = [](float s) {
        // s = arc towards the hole
        const float r = std::max(1.0f, 6.6f - 0.42f * s);
        const float a = -s * 0.42f - 1.2f / r * 3.0f;
        return V3{std::cos(a) * r, 0.42f + 0.18f * std::sin(s * 1.6f), std::sin(a) * r};
    };
    const auto first = c.s.objs.size();
    snake(c, path, head, 22.0f, 0.34f, 0.3f + 0.6f * call(c.t), true);
    for (size_t i = first; i < c.s.objs.size(); ++i)
        if (c.s.objs[i].kind == Kind::Chain && c.s.objs[i].count > 4) {
            c.s.objs[i].col = {rgb(0xc88820), rgb(0x4a1a10), rgb(0xf0c860)};
            c.s.objs[i].glow = 0.25f;
        }
    for (int i = 0; i < 8; ++i) {
        const float ph = fract(hashi(i, 111) + c.t * 0.06f);
        const float r = 1.6f + 4.8f * (1.0f - ph), a = hashi(i, 112) * Tau + c.t * 0.5f + 5.0f * ph * ph;
        Obj& m = c.s.add(Kind::Mask, {std::cos(a) * r, 0.35f, std::sin(a) * r}, 0.0f, 0.95f);
        m.rot = euler(a * 2.0f + c.t, -1.2f, 0.0f);
    }
    c.render();
}

// 4:36 The sun is an eye, the one from the beginning, and it weeps upwards.
void sun_eye(Ctx& c)
{
    space(c);
    auto& l = c.s.look;
    l.mode = SkyMode::Plain;
    l.clouds = 0.0f;
    c.s.cam.pos = {0.0f, 0.0f, 0.0f};
    c.s.cam.target = {0.0f, 0.0f, 1.0f};
    c.s.cam.fov = 1.0f;
    const float t = c.t;
    const float iris_in = pop(c.t, 276.31f, 0.9f);
    const float blink = 1.0f - 0.95f * std::max(hit(c.t, 279.44f, 0.09f), hit(c.t, 281.66f, 0.09f));
    const float beat = drum(t), sing = voice(t), answer = call(t);
    c.s.sky = [=](V3 rd) {
        const float x = rd.x / rd.z, y = rd.y / rd.z;
        const float gx = 0.05f * std::sin(t * 0.8f), gy = 0.04f * std::sin(t * 0.6f + 1.0f);
        const float r = std::hypot(x - gx, y - gy), a = std::atan2(y - gy, x - gx);
        const float pupil = 0.135f + 0.02f * beat;
        const float iris = pupil + 0.17f * iris_in;
        V3 col{0.015f, 0.012f, 0.03f};
        const float w = sat(1.0f - x * x / 0.30f);
        const float open = 0.34f * std::pow(w, 0.75f) * blink;
        const float in = open - std::fabs(y);
        if (in > 0.0f) {
            // Eyeball made of embers
            const float n = fbm({std::cos(a) * 3.0f, std::sin(a) * 3.0f, r * 6.0f - t * 0.8f}, 4);
            col = mix(V3{0.55f, 0.10f, 0.03f}, V3{1.4f, 0.65f, 0.18f}, n) * (0.45f + 0.5f * sing) * ss(0.0f, 0.12f, in);
            if (r < iris) {
                const float f = vnoise({a * 9.0f, r * 22.0f, 1.0f});
                col = mix(rgb(0x2ab0c8), rgb(0x0c4a78), f) * (1.1f + 0.9f * answer);
                col += V3{1.6f, 1.1f, 0.5f} * std::exp(-std::pow((r - pupil) / 0.014f, 2.0f));
                col = col * (r > iris - 0.018f ? 0.25f : 1.0f);
            }
            if (r < pupil)
                col = {};
        }
        // Lashes of light along the lids
        const float edge = std::exp(-std::fabs(in) * 60.0f) * (w > 0.0f ? 1.0f : 0.0f);
        // Flames stand off the lids and stream away from the middle
        const float ang = std::atan2(y, x * 0.6f);
        const float flame = fbm({std::cos(ang) * 5.0f, std::sin(ang) * 5.0f, std::hypot(x * 0.6f, y) * 5.0f - t * 1.1f}, 3);
        const float flare = in < 0.0f ? std::exp(in * 9.0f) * ss(0.30f, 0.75f, flame) * 1.6f : 0.0f;
        col += V3{2.0f, 1.35f, 0.55f} * edge * (0.8f + 0.7f * beat);
        col += V3{0.95f, 0.32f, 0.08f} * (flare * (0.7f + 0.6f * sing));
        return col;
    };
    c.render();
    for (int i = 0; i < 46; ++i) {
        const float ph = fract(hashi(i, 113) + t * (0.20f + 0.15f * hashi(i, 114)));
        const float x = -0.5f + 1.0f * hashi(i, 115);
        const V3 p{x * (1.0f + 0.4f * ph) * 2.0f, (-0.10f + 0.85f * ph) * 2.0f, 2.0f};
        c.s.streak(c.img, p, p - V3{0.0f, 0.05f, 0.0f}, V3{0.45f, 0.75f, 0.95f} * std::sin(ph * Pi), 0.45f);
    }
}

// 4:43 He opens his hand. The umbrella goes ahead, a red point, then a spark.
void gives_up_umbrella(Ctx& c)
{
    space(c);
    auto& l = c.s.look;
    l.sun_dir = {0.0f, 0.30f, 1.0f};
    l.sun_radius = 0.27f;
    l.light_dir = {0.35f, 0.4f, -0.5f};
    l.point_pos = {0.0f, 2.5f, 7.0f};
    l.point_col = {18.0f, 10.0f, 4.0f};
    const float gone = std::max(0.0f, c.t - 283.60f);
    c.s.cam.pos = {0.55f, 0.55f, -3.3f - 0.10f * c.u};
    c.s.cam.target = {0.05f, 1.25f, 0.0f};
    c.s.cam.fov = 1.1f;
    c.s.cam.roll = 0.07f * std::sin(c.t * 0.6f);
    Pose p = float_pose(c.t * 0.7f, 0.2f);
    p.arm[1] = 2.85f;
    p.spread[1] = 0.12f;
    p.elbow[1] = 0.10f;
    p.arm[0] = 0.4f;
    p.head_pitch = -0.45f;
    Obj& h = hero(c, {0.0f, 0.10f * std::sin(c.t * 1.1f), 0.0f}, 0.2f, p, FaceReal);
    h.col = {rgb(0x3a4470), rgb(0x2c3458), rgb(0x201512)};
    const V3 hand = h.world(h.rig.hand[1]);
    const V3 goal{0.0f, 7.5f, 25.0f};
    const float k = 1.0f - std::exp(-0.10f * gone * gone);
    const V3 at = mix(hand, goal, k) + V3{0.35f * std::sin(gone * 1.6f) * std::min(1.0f, gone), 0.25f * gone, 0.0f};
    umbrella(c, at, {0.10f * std::sin(gone * 2.0f), 1.0f, 0.25f + 0.5f * k}, 1.0f, 0.0f, 0.95f, gone * 1.6f);
    c.render();
    const float spark = hit(c.t, 288.27f, 0.35f);
    if (spark > 0.01f) {
        c.s.puff(c.img, {0.0f, 7.5f, 25.0f}, 4.5f * spark + 1.0f, {5.0f, 1.2f, 0.7f}, spark);
    }
}

// 4:49 He goes the same way, a little at a time, starting with the shoes.
void dissolves(Ctx& c)
{
    space(c);
    auto& l = c.s.look;
    l.sun_dir = {0.0f, 0.36f, 1.0f};
    l.sun_radius = 0.33f;
    l.light_dir = {0.35f, 0.4f, -0.4f};
    l.rim = l.rim * 1.5f;
    c.s.cam.pos = {0.0f, 0.65f, -3.4f};
    c.s.cam.target = {0.0f, 1.25f, 0.0f};
    c.s.cam.fov = 1.05f;
    const float line = -0.1f + 2.15f * ss(289.3f, 295.4f, c.t);
    Pose p = stand(c.t * 0.6f, 0.4f);
    p.spread = {0.85f, 0.85f};
    p.arm = {0.25f, 0.25f};
    p.head_pitch = -0.40f;
    p.leg = {0.08f, -0.05f};
    p.knee = {0.25f, 0.15f};
    Obj& h = hero(c, {0.0f, 0.05f * std::sin(c.t), 0.0f}, 0.0f, p, FaceReal);
    h.col = {rgb(0x3a4470), rgb(0x2c3458), rgb(0x201512)};
    const Rig rig = h.rig;
    const V3 base = h.pos;
    // The body, then the same view without it; the border eats upwards
    c.render();
    static thread_local Image with;
    with = c.img;
    c.s.objs.clear();
    c.render();
    for (int y = 0; y < Size; ++y)
        for (int x = 0; x < Size; ++x) {
            const auto i = static_cast<size_t>(y * Size + x);
            if (with.depth[i] > 1e8f)
                continue;
            // Height of the body at this pixel, from the camera's geometry
            float sx = 0.0f, sy0 = 0.0f, sy1 = 0.0f, d = 0.0f;
            c.s.project(base, sx, sy0, d);
            c.s.project(base + V3{0.0f, 2.0f, 0.0f}, sx, sy1, d);
            const float height = 2.0f * (sy0 - static_cast<float>(y)) / std::max(1.0f, sy0 - sy1);
            const float edge =
                height - line + 0.35f * (vnoise({static_cast<float>(x) * 0.35f, static_cast<float>(y) * 0.35f, c.t * 1.5f}) - 0.5f);
            const float keep = ss(0.0f, 0.06f, edge);
            c.img.px[i] = mix(c.img.px[i], with.px[i], keep) + V3{2.2f, 1.1f, 0.3f} * std::exp(-edge * edge * 220.0f);
        }
    const std::array<V3, 9> parts = {rig.foot[0], rig.foot[1], rig.knee[0], rig.knee[1], rig.pelvis,
                                     rig.chest,   rig.hand[0], rig.hand[1], rig.head};
    for (int i = 0; i < 260; ++i) {
        const V3 from = parts[static_cast<size_t>(i % 9)] + V3{hashi(i, 121) - 0.5f, hashi(i, 122) - 0.5f, hashi(i, 123) - 0.5f} * 0.32f;
        const float start = 289.3f + 6.1f * std::sqrt(sat((from.y + 0.1f) / 2.3f)) * 0.95f;
        const float age = c.t - start;
        if (age < 0.0f)
            continue;
        const float k = 1.0f - std::exp(-0.16f * age * age);
        const V3 goal{0.0f, 4.2f, 10.0f};
        const V3 at = mix(base + from, goal, k) +
                      V3{std::sin(age * 2.0f + static_cast<float>(i)), std::cos(age * 1.7f + static_cast<float>(i)), 0.0f} *
                          (0.35f * std::min(1.0f, age) * (1.0f - k));
        c.s.dot3(c.img, at, 0.032f, V3{1.6f, 0.85f, 0.28f} * (1.0f - 0.7f * k));
    }
}

// 4:56 Only the sun now. Light falls into it from all sides, wave on wave.
void only_sun(Ctx& c)
{
    space(c);
    auto& l = c.s.look;
    const float k = c.k();
    l.sun_dir = {0.0f, 0.0f, 1.0f};
    l.sun_radius = 0.24f + 0.07f * pop(c.t, 297.12f, 0.6f) - 0.05f * ramp(c.t, 299.5f, 303.0f);
    l.stars = 0.0f;
    l.corona *= 1.1f - 0.45f * k;
    l.clouds *= 1.0f - 0.8f * k;
    c.s.cam.pos = {0.0f, 0.0f, 0.0f};
    c.s.cam.target = {0.0f, 0.0f, 1.0f};
    c.s.cam.fov = 1.05f;
    c.s.cam.roll = 0.15f * c.u;
    c.render();
    for (int i = 0; i < 170; ++i) {
        const float ph = fract(hashi(i, 131) + c.t * (0.30f + 0.25f * hashi(i, 132)));
        const float a = hashi(i, 133) * Tau + 1.4f * ph * ph;
        const float r = 1.05f * (1.0f - ph) + 0.22f;
        const float r2 = r + 0.07f + 0.12f * (1.0f - ph);
        const V3 p{std::cos(a) * r, std::sin(a) * r, 1.0f}, q{std::cos(a - 0.05f) * r2, std::sin(a - 0.05f) * r2, 1.0f};
        c.s.streak(c.img, p, q, V3{1.1f, 0.75f, 0.38f} * (ss(0.0f, 0.2f, ph) * (0.6f + 0.6f * drum(c.t)) * (1.0f - 0.5f * k)), 0.3f);
    }
    for (int i = 0; i < 3; ++i) {  // every snare sends a wave inwards
        const float ph = fract(quarters(c.t) * 0.5f + static_cast<float>(i) / 3.0f);
        ring2d(c.img, 63.5f, 63.5f, 90.0f * (1.0f - ph) + 42.0f, 5.0f, V3{0.40f, 0.20f, 0.08f} * ph);
    }
    zoom(c.img, 1.0f + 0.05f * drum(c.t));
}

// 5:03 The band falls apart; each last blow makes the ring smaller, thinner.
void ring_closes(Ctx& c)
{
    space(c);
    auto& l = c.s.look;
    float size = 0.27f, flash = 0.0f;
    constexpr std::array<float, 8> Blows = {303.70f, 304.27f, 305.09f, 305.92f, 306.20f, 308.21f, 308.77f, 309.34f};
    for (const float b : Blows) {
        size -= 0.024f * pop(c.t, b, 0.5f);
        flash = std::max(flash, hit(c.t, b, 0.45f));
    }
    size *= 1.0f - 0.97f * ss(309.5f, 312.2f, c.t);
    const float fade_out = ss(309.4f, 311.8f, c.t);
    l.sun_dir = {0.0f, 0.0f, 1.0f};
    l.sun_radius = std::max(0.004f, size);
    l.stars = 0.0f;
    l.clouds = 0.0f;
    l.sky_top = l.sky_low = l.sky_down = rgb(0x030308);
    l.corona = (0.25f + 0.9f * flash) * (1.0f - fade_out);
    l.ring = (0.7f + 1.1f * flash) * (1.0f - 0.3f * fade_out);
    c.s.cam.pos = {0.0f, 0.0f, 0.0f};
    c.s.cam.target = {0.0f, 0.0f, 1.0f};
    c.s.cam.fov = 1.05f;
    c.render();
    for (int i = 0; i < 2; ++i) {
        const float b = i == 0 ? 305.92f : 309.34f;
        const float age = c.t - b;
        if (age > 0.0f)
            ring2d(c.img, 63.5f, 63.5f, 14.0f + 70.0f * age, 3.0f, V3{0.6f, 0.35f, 0.14f} * std::exp(-age * 1.6f));
    }
    if (c.t > 311.0f)
        c.s.puff(c.img, {0.0f, 0.0f, 1.0f}, 0.05f, {2.5f, 2.0f, 1.2f}, ss(311.0f, 312.2f, c.t));
}

// 5:12 Morning. The road, the lawn, the ordinary sun. A red umbrella lies
// where he stood, and one drop falls.
void morning(Ctx& c)
{
    c.s.look = day(0.0f);
    auto& l = c.s.look;
    const float dawn = ramp(c.t, 312.2f, 314.4f), out = ss(315.6f, 317.9f, c.t);
    l.sun_dir = {0.0f, 0.075f + 0.05f * dawn, 1.0f};
    l.sun_radius = 0.02f + 0.06f * dawn;
    l.sky_top = mix(rgb(0x05060e), rgb(0x2a5a90), dawn);
    l.sky_low = mix(rgb(0x100c14), rgb(0xf0a878), dawn);
    l.sky_down = rgb(0x203040);
    l.clouds = 0.5f * dawn;
    l.cloud_col = {0.9f, 0.55f, 0.45f};
    l.fog_col = l.sky_low;
    l.fog = 0.03f;
    l.light_dir = {0.25f, 0.35f, 0.8f};
    l.key = V3{1.0f, 0.70f, 0.45f} * dawn;
    l.amb_up = V3{0.22f, 0.24f, 0.32f} * dawn;
    l.amb_down = V3{0.10f, 0.08f, 0.09f} * dawn;
    l.rim = V3{0.8f, 0.5f, 0.3f} * dawn;
    c.s.cam.pos = {0.0f, 0.95f, -4.4f - 0.08f * c.u};
    c.s.cam.target = {0.0f, 0.95f, 2.0f};
    c.s.cam.fov = 0.95f;
    constexpr float Drop = 314.6f;
    const float t = c.t;
    const V3 puddle{-0.75f, 0.0f, -1.4f};
    c.s.ground_mat = [=](V3 p, float d) {
        Surface s = street(p, d, 0.0f, 0.15f);
        if (std::fabs(p.x) > 3.0f)
            s = lawn(p, 0.1f);
        const float r = std::hypot((p.x - puddle.x) / 0.75f, (p.z - puddle.z) / 0.55f) + 0.25f * vnoise({p.x * 2.5f, 0.0f, p.z * 2.5f});
        const float k = ss(1.05f, 0.98f, r);
        s.mirror = k;
        s.albedo = s.albedo * (1.0f - 0.8f * k);
        s.bump = ring_bump(p, puddle, (t - Drop) * 0.8f, 0.5f) * k;
        return s;
    };
    umbrella(c, {0.95f, 0.36f, -0.2f}, {-0.85f, 0.32f, -0.45f}, 1.0f, 0.0f, 0.95f);
    c.render();
    const float fall = c.t - (Drop - 0.62f);
    if (fall > 0.0f && c.t < Drop) {
        const V3 p = puddle + V3{0.0f, 2.6f - 6.8f * fall * fall, 0.0f};
        c.s.streak(c.img, p, p + V3{0.0f, 0.12f, 0.0f}, {1.2f, 1.2f, 1.3f}, 0.5f);
    }
    if (c.t >= Drop && c.t < Drop + 0.45f) {
        const float a = c.t - Drop;
        for (int i = 0; i < 7; ++i) {
            const float b = static_cast<float>(i) * 0.9f;
            c.s.dot3(c.img, puddle + V3{std::cos(b) * a * 0.6f, 1.5f * a - 4.0f * a * a, std::sin(b) * a * 0.4f}, 0.022f,
                     {0.9f, 0.85f, 0.85f});
        }
    }
    fade(c.img, {0.0f, 0.0f, 0.0f}, out);
}

}  // namespace

void act3(std::vector<Shot>& s)
{
    s.push_back({203.65f, sinking});
    s.push_back({208.92f, face_free, 0.35f});
    s.push_back({211.30f, disappear, 0.35f});
    s.push_back({216.30f, eyes_open, 0.45f});
    s.push_back({217.83f, surface});
    s.push_back({223.05f, rain_returns});
    s.push_back({226.45f, crossing});
    s.push_back({230.95f, towards});
    s.push_back({235.70f, lift_off});
    s.push_back({240.46f, over_town});
    s.push_back({244.65f, reunion});
    s.push_back({249.15f, parade});
    s.push_back({255.85f, ring_dance});
    s.push_back({262.45f, small_planet});
    s.push_back({269.13f, snake_goes});
    s.push_back({275.85f, sun_eye});
    s.push_back({282.49f, gives_up_umbrella});
    s.push_back({289.08f, dissolves});
    s.push_back({295.71f, only_sun});
    s.push_back({303.14f, ring_closes});
    s.push_back({312.05f, morning});
}

}  // namespace SongScenes::Suburb
