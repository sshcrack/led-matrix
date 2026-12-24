// Act one, 0:00 to 1:14. A candy-colored morning goes sour under a sun with a
// spot in it, until the spot takes the whole disc and the rain turns around.

#include "Set.h"

namespace SongScenes::Suburb {

namespace {

// Guitar notes of the opening, measured.
constexpr std::array<float, 21> Notes = {0.10f, 0.43f, 0.68f, 1.00f, 1.58f, 1.87f, 2.47f,  3.03f,  3.34f,  4.85f, 5.70f,
                                         6.27f, 7.12f, 7.66f, 7.96f, 9.14f, 9.44f, 10.32f, 11.77f, 12.63f, 14.20f};

float note_hit(float t, int voice_index, int voices, float decay)
{
    float v = 0.0f;
    for (size_t i = 0; i < Notes.size(); ++i)
        if (static_cast<int>(i) % voices == voice_index)
            v = std::max(v, hit(t, Notes[i], decay));
    return v;
}

void jet(Ctx& c, V3 at, float angle, float on, V3 color)
{
    for (int i = 0; i < 26; ++i) {
        const float age = fract(c.t * 1.1f + static_cast<float>(i) / 26.0f);
        const float a = angle - age * 0.5f;
        const float d = age * 2.6f * on;
        const V3 p = at + V3{std::cos(a) * d, 0.3f + (3.0f * age - 3.3f * age * age) * on, std::sin(a) * d};
        c.s.dot3(c.img, p, 0.05f, color * (1.0f - 0.6f * age), 0.0f);
    }
}

// 0:00 A toy suburb at sunrise, seen from the air; every guitar note makes a
// house hop and its windows light, like a music box.
void toy_town(Ctx& c)
{
    c.s.look = day(0.0f);
    c.s.look.sun_dir = {0.10f, 0.13f, 1.0f};
    c.s.look.light_dir = {0.55f, 0.55f, -0.10f};
    c.s.look.sun_radius = 0.13f;
    c.s.look.fog = 0.012f;
    const float k = ss(0.0f, 1.0f, c.u / (c.len + 1.0f));
    c.s.cam.pos = mix({3.5f, 9.5f, -11.0f}, {0.3f, 4.2f, -6.5f}, k);
    c.s.cam.target = mix({0.0f, 0.4f, 4.0f}, {0.0f, 2.2f, 12.0f}, k);
    c.s.cam.fov = 1.0f;
    c.s.ground_mat = [](V3 p, float d) { return street(p, d, 0.0f, 0.0f); };
    Town w;
    w.rows = 6;
    w.z0 = -1.0f;
    w.each = [&](Obj& h, int id) {
        const float n = note_hit(c.t, (id * 7) % 6, 6, 0.28f);
        h.pos.y = 0.55f * n * std::fabs(std::sin(n * 3.0f));
        h.scale = 1.0f + 0.10f * n;
        h.p[0] = 0.12f + 1.3f * note_hit(c.t, (id * 7) % 6, 6, 0.9f);
    };
    town(c, w);
    Obj& car = c.s.add(Kind::Car, {-0.95f, 0.0f, 13.0f - c.u * 1.3f}, Pi);
    car.col[0] = rgb(0x58c8d8);
    c.render();
    for (int i = 0; i < 6; ++i) {
        const float sx = i % 2 ? 3.9f : -3.9f;
        jet(c, {sx, 0.0f, 1.6f + 3.0f * static_cast<float>(i)}, c.t * 2.4f + static_cast<float>(i) * 2.0f,
            0.7f + 0.5f * note_hit(c.t, i % 3, 3, 0.4f), {0.55f, 0.75f, 0.95f});
    }
}

// 0:07 Along a picket fence: neighbor after neighbor turns and waves.
void neighbors(Ctx& c)
{
    c.s.look = day(0.0f);
    c.s.look.sun_dir = {-0.35f, 0.40f, 0.85f};
    c.s.look.sun_radius = 0.12f;
    const float x = -5.6f + 1.75f * c.u;
    c.s.cam.pos = {x, 1.35f, -3.3f};
    c.s.cam.target = {x + 0.45f, 1.25f, 0.0f};
    c.s.cam.fov = 0.95f;
    c.s.ground_mat = [](V3 p, float) { return lawn({p.z, 0.0f, p.x}, 0.0f); };
    for (int i = 0; i < 10; ++i) {
        Obj& f = c.s.add(Kind::Fence, {-9.0f + 1.76f * static_cast<float>(i), 0.0f, -0.75f});
        f.p[0] = 0.88f;
    }
    for (int i = 0; i < 6; ++i) {
        const float px = -4.9f + 2.35f * static_cast<float>(i);
        const float seen = ss(px - 2.2f, px - 1.0f, x);
        Pose p = stand(c.t, static_cast<float>(i));
        const Pose wv = wave_pose(c.t, static_cast<float>(i));
        p.arm[1] = mixf(0.0f, wv.arm[1], pop(seen, 0.2f, 0.8f));
        p.spread[1] = 0.45f;
        p.elbow[1] = wv.elbow[1];
        p.head_roll = wv.head_roll * seen;
        Obj& n = neighbor(c, i, {px, 0.0f, 0.3f}, Pi + 1.5f * (1.0f - seen), p);
        n.p[1] = 1.0f;
    }
    for (int i = 0; i < 4; ++i) {
        Obj& h = c.s.add(Kind::House, {-6.0f + 4.4f * static_cast<float>(i), 0.0f, 5.0f}, Pi);
        h.col = {candy(i * 5 + 2, 0), candy(i * 5 + 2, 1), candy(i * 5 + 2, 2)};
        h.p[0] = 0.15f;
    }
    c.render();
    // The band comes in: the sun swells into the lens
    fade(c.img, {2.2f, 1.7f, 0.8f}, ss(14.2f, 15.25f, c.t) * 0.95f);
}

/// Porcelain with an almond-shaped hole; the eyeball behind it is 3D.
void eye_shot(Ctx& c, float open, float pupil, float push, float bite, V3 iris_a, V3 iris_b, float lid_tint)
{
    c.s.ground = false;
    c.s.look = {};
    c.s.look.time = c.t;
    c.s.look.sun_dir = {-0.3f, 0.8f, -0.6f};
    c.s.look.key = {1.3f, 1.15f, 0.95f};
    c.s.look.mode = SkyMode::Plain;
    c.s.look.cast_shadows = false;
    c.s.look.vignette = 0.1f;
    c.s.cam.pos = {0.0f, 0.0f, -mixf(3.9f, 1.75f, push)};
    c.s.cam.target = {0.0f, 0.0f, 0.0f};
    c.s.cam.fov = 0.62f;
    Obj& e = c.s.add(Kind::Eye, {0.0f, 0.0f, 0.0f}, Pi);
    const float dart = 0.10f * (vnoise({std::floor(c.t * 3.5f), 3.0f, 0.0f}) - 0.5f) * (1.0f - push);
    e.rot = face_to({dart, dart * 0.4f, -1.0f});
    e.p[0] = pupil;
    e.col[0] = iris_a;
    e.col[1] = iris_b;
    c.render();
    const float unit = 0.5f * Size / std::tan(c.s.cam.fov * 0.5f) / (-c.s.cam.pos.z - 0.45f);
    for (int y = 0; y < Size; ++y)
        for (int x = 0; x < Size; ++x) {
            const float u = (static_cast<float>(x) - 63.5f) / unit, v = -(static_cast<float>(y) - 63.5f) / unit;
            // The sun mirrored in the wet surface, with its spot
            const float rx = u + 0.20f, ry = v - 0.21f;
            const float rr = std::hypot(rx, ry);
            V3& p = c.img.at(x, y);
            p = mix(p, V3{2.4f, 1.9f, 0.8f}, ss(0.10f, 0.08f, rr));
            p = mix(p, V3{0.0f, 0.0f, 0.0f}, ss(0.10f * bite, 0.08f * bite, rr) * (bite > 0.01f ? 1.0f : 0.0f));
            const float w = sat(1.0f - (u * u) / 1.1f);
            const float top = 0.60f * open * std::pow(w, 0.8f) - 0.02f, bottom = -0.50f * open * std::pow(w, 0.8f) - 0.02f;
            const float in = std::min(top - v, v - bottom);
            p = p * (0.35f + 0.65f * ss(0.0f, 0.22f, in));
            const float hole = ss(-0.012f, 0.012f, in);
            const float edge = std::exp(-std::max(0.0f, -in) * 14.0f);
            V3 shell = mix(V3{0.86f, 0.74f, 0.62f}, V3{0.95f, 0.22f, 0.20f}, lid_tint * ss(0.9f, 0.2f, std::hypot(u - 0.4f, v + 0.9f)));
            shell = shell * (0.62f + 0.28f * (v * 0.6f + 0.5f)) + V3{0.5f, 0.45f, 0.4f} * edge * (v > 0.0f ? 0.3f : 0.9f);
            // Painted brow
            const float brow = std::fabs(v - 1.02f + 0.18f * u * u);
            if (brow < 0.07f && std::fabs(u) < 0.95f)
                shell = {0.05f, 0.03f, 0.04f};
            p = mix(shell, p, hole);
        }
}

// 0:15 The drums open an eye behind a mask; the sun stands in it.
void eye_opens(Ctx& c)
{
    const float open = 0.10f * pop(c.t, 15.30f, 0.15f) + 0.55f * pop(c.t, 15.81f, 0.2f) + 0.35f * pop(c.t, 16.39f, 0.25f);
    const float push = ramp(c.t, 16.55f, 17.8f);
    eye_shot(c, open, 0.17f + 0.05f * drum(c.t) + 0.06f * push, push * 0.85f, 0.35f * pop(c.t, 17.05f, 0.4f), rgb(0x2ab0c8), rgb(0x0c4a78),
             1.0f);
}

// 0:18 The man in the dark suit, umbrella shut, standing in the road. He
// starts to tip over, and nobody stops waving.
void unwell(Ctx& c)
{
    c.s.look = day(0.12f);
    const float tip = ramp(c.t, 17.95f, 19.9f);
    c.s.cam.pos = {0.0f, 1.0f, -3.7f + 0.25f * c.u};
    c.s.cam.target = {0.0f, 1.12f, 0.0f};
    c.s.cam.roll = -0.22f * tip;
    c.s.cam.fov = 0.85f;
    c.s.ground_mat = [](V3 p, float d) { return street(p, d, 0.0f, 0.0f); };
    Town w;
    w.rows = 3;
    w.z0 = 3.5f;
    w.props = false;
    town(c, w);
    Pose p = stand(c.t, 1.0f);
    p.side = -0.42f * tip;
    p.head_roll = -0.30f * tip;
    p.arm = {0.05f, 0.35f};
    p.spread = {0.12f + 0.5f * tip, 0.25f};
    Obj& h = hero(c, {0.0f, 0.0f, 0.0f}, Pi, p);
    h.p[1] = 1.0f - 1.3f * tip;
    h.p[3] = 1.0f - 0.45f * tip;
    const V3 hand = h.world(h.rig.hand[1]);
    umbrella(c, hand + V3{0.0f, 0.05f, 0.0f}, {0.10f, -1.0f, -0.08f}, 0.0f, 0.0f, 0.72f);
    for (int i = 0; i < 4; ++i) {
        const float sx = i % 2 ? 1.0f : -1.0f;
        neighbor(c, i, {sx * (1.75f + 0.5f * static_cast<float>(i / 2)), 0.0f, 1.6f + 1.4f * static_cast<float>(i / 2)}, Pi,
                 wave_pose(c.t * 1.0f, static_cast<float>(i)));
    }
    c.render();
}

// 0:20 Five of them in a row. All heads turn at once; none is different.
void line_up(Ctx& c)
{
    c.s.look = day(0.2f);
    c.s.look.sun_dir = {0.0f, 0.5f, 0.85f};
    c.s.cam.pos = {0.0f, 1.42f, -4.4f + 1.1f * ramp(c.t, 20.6f, 24.2f)};
    c.s.cam.target = {0.0f, 1.32f, 0.0f};
    c.s.cam.fov = 0.72f;
    c.s.ground_mat = [](V3 p, float) { return lawn(p, 0.0f); };
    for (int i = 0; i < 5; ++i) {
        const float at = 20.70f + 0.05f * static_cast<float>(i);
        const float turned = pop(c.t, at, 0.28f);
        Pose p = stand(c.t, 0.0f);
        p.head_yaw = 1.45f * (1.0f - turned);
        float roll = 0.0f;
        const std::array<float, 4> words = {21.89f, 22.49f, 22.87f, 23.45f};
        for (size_t k = 0; k < words.size(); ++k)
            roll = mixf(roll, (k % 2 ? -0.42f : 0.42f) * (i % 2 ? -1.0f : 1.0f), pop(c.t, words[k], 0.25f));
        p.head_roll = roll;
        Obj& n = neighbor(c, i, {-1.72f + 0.86f * static_cast<float>(i), 0.0f, 0.12f * static_cast<float>(std::abs(i - 2))}, Pi, p);
        n.p[4] = 0.9f * ramp(c.t, 22.87f, 23.3f);
    }
    for (int i = 0; i < 3; ++i) {
        Obj& h = c.s.add(Kind::House, {-4.2f + 4.2f * static_cast<float>(i), 0.0f, 5.2f}, Pi);
        h.col = {candy(i * 5 + 3, 0), candy(i * 5 + 3, 1), candy(i * 5 + 3, 2)};
        h.p[0] = 0.5f;
    }
    c.render();
}

// 0:24 He lifts the umbrella before his face; it snaps open and is the sun.
void hide_face(Ctx& c)
{
    c.s.look = day(0.3f);
    c.s.look.light_dir = {0.4f, 0.6f, -0.7f};
    c.s.cam.pos = {0.0f, 1.55f, -2.35f};
    c.s.cam.target = {0.0f, 1.45f, 0.0f};
    c.s.cam.fov = 0.72f;
    c.s.ground_mat = [](V3 p, float d) { return street(p, d, 0.0f, 0.0f); };
    Town w;
    w.rows = 2;
    w.z0 = 4.0f;
    w.props = false;
    town(c, w);
    const float lift = ramp(c.t, 24.35f, 25.05f);
    Pose p = stand(c.t, 1.0f);
    p.arm = {1.35f * lift, 1.45f * lift};
    p.spread = {-0.25f * lift, -0.30f * lift};
    p.elbow = {0.35f * lift + 0.15f, 0.25f};
    Obj& h = hero(c, {0.0f, 0.0f, 0.0f}, Pi, p);
    h.p[1] = 0.1f;
    h.p[5] = -0.8f + 1.6f * ss(24.3f, 24.6f, c.t);
    h.p[4] = 0.7f;
    const V3 hand = (h.world(h.rig.hand[0]) + h.world(h.rig.hand[1])) * 0.5f;
    const float open = pop(c.t, 25.22f, 0.3f);
    umbrella(c, hand + V3{0.0f, 0.12f, 0.05f}, mix({0.0f, 1.0f, -0.15f}, {0.0f, 0.10f, -1.0f}, lift), open, 0.0f, 0.95f,
             (c.t - 25.2f) * 0.5f);
    c.render();
}

// 0:26 The garden hose has been listening.
void hose(Ctx& c)
{
    c.s.look = day(0.38f);
    c.s.look.light_dir = {0.6f, 0.6f, -0.3f};
    c.s.cam.pos = {0.25f, 0.42f, -2.5f};
    c.s.cam.target = {0.0f, 0.42f, 1.0f};
    c.s.cam.fov = 0.95f;
    c.s.ground_mat = [](V3 p, float) { return lawn(p, 0.0f); };
    Obj& h = c.s.add(Kind::House, {-2.4f, 0.0f, 7.0f}, Pi);
    h.col = {candy(1, 0), candy(1, 1), candy(1, 2)};
    Obj& h2 = c.s.add(Kind::House, {2.8f, 0.0f, 7.5f}, Pi);
    h2.col = {candy(2, 0), candy(2, 1), candy(2, 2)};
    const float crawl = 0.4f + 3.2f * ramp(c.t, 26.55f, 27.9f);
    const float rear = pop(c.t, 27.95f, 0.35f);
    const float strike = ramp(c.t, 28.55f, 28.85f);
    const auto path = [&](float s) {
        // s = distance along the lawn; it comes from the right and curls to us
        const float z = 5.2f - s * 1.35f;
        V3 p{1.15f * std::sin(s * 1.75f + 0.4f) * mixf(1.0f, 0.55f, sat(s / 4.0f)), 0.13f, z};
        const float near_head = sat(1.0f - (crawl - s) / 1.15f);
        p.y += rear * 0.72f * near_head * near_head * (3.0f - 2.0f * near_head);
        p.z -= strike * 1.0f * near_head * near_head;
        p.x = mixf(p.x, 0.15f, near_head * rear * 0.8f);
        return p;
    };
    snake(c, path, crawl, 7.0f, 0.17f, 0.15f + 0.85f * strike, true);
    c.render();
    for (int i = 0; i < 60; ++i) {
        const V3 g{(hashi(i, 51) - 0.5f) * 4.0f, 0.0f, -1.6f + 3.6f * hashi(i, 52)};
        c.s.streak(c.img, g, g + V3{0.05f * std::sin(c.t * 2.0f + g.x * 3.0f), 0.10f + 0.12f * hashi(i, 53), 0.0f}, V3{0.10f, 0.30f, 0.05f},
                   0.3f);
    }
}

// 0:29 The sun, with the spot in it.
void spot(Ctx& c)
{
    const float sick = 0.45f + 0.25f * c.k();
    c.s.look = day(sick);
    c.s.look.sun_dir = {0.0f, 0.60f, 1.0f};
    c.s.look.light_dir = {0.0f, 0.60f, 1.0f};
    c.s.look.sun_radius = 0.17f + 0.02f * drum(c.t) + 0.05f * ramp(c.t, 31.5f, 33.6f);
    c.s.look.bite = 0.42f * pop(c.t, 30.09f, 0.5f) + 0.22f * pop(c.t, 31.58f, 0.8f) + 0.03f * drum(c.t);
    c.s.look.rim = {1.2f, 0.7f, 0.2f};
    c.s.look.key = c.s.look.key * 0.8f;
    c.s.cam.pos = {0.0f, 0.55f, -3.9f + 0.18f * c.u};
    c.s.cam.target = {0.0f, 1.85f + 0.06f * c.u, 0.4f};
    c.s.cam.fov = 1.12f;
    c.s.ground_mat = [](V3 p, float d) { return street(p, d, 0.0f, 0.1f); };
    Town w;
    w.rows = 4;
    w.z0 = 2.0f;
    w.props = false;
    town(c, w);
    Pose p = stand(c.t, 1.0f);
    p.head_pitch = -0.45f * ramp(c.t, 29.5f, 30.1f);
    p.arm = {0.0f, 0.2f};
    Obj& h = hero(c, {0.0f, 0.0f, 0.4f}, 0.0f, p);
    umbrella(c, h.world(h.rig.hand[1]) + V3{0.0f, 0.05f, 0.0f}, {0.06f, -1.0f, 0.1f}, 0.0f, 0.0f, 0.72f);
    c.render();
}

// 0:34 The paddling pool boils. The duck keeps smiling.
void pool(Ctx& c)
{
    c.s.look = day(0.8f);
    c.s.look.light_dir = {0.5f, 0.8f, -0.2f};
    const float boil = 0.25f + 0.75f * ramp(c.t, 33.84f, 34.8f);
    c.s.cam.pos = {0.5f * std::sin(c.u * 0.4f), 1.75f, -3.3f};
    c.s.cam.target = {0.0f, 0.42f, 0.0f};
    c.s.cam.fov = 0.86f;
    c.s.ground_mat = [](V3 p, float) { return lawn(p, 0.35f); };
    Obj& b = c.s.add(Kind::Pool, {0.0f, 0.0f, 0.0f});
    b.p[0] = boil;
    b.p[1] = c.t;
    b.col[0] = rgb(0xff5a7a);
    b.col[1] = rgb(0x2ab8d8);
    const float hop = drum(c.t, 0.3f);
    Obj& d = c.s.add(Kind::Duck, {0.25f * std::sin(c.t * 1.9f), 0.20f + 0.28f * hop * boil, 0.15f * std::cos(c.t * 2.3f)},
                     Pi + 0.5f * std::sin(c.t * 1.3f), 1.15f);
    d.rot = euler(Pi + 0.5f * std::sin(c.t * 1.3f), 0.25f * std::sin(c.t * 9.0f) * boil, 0.25f * std::sin(c.t * 7.0f) * boil);
    c.render();
    for (int i = 0; i < 34; ++i) {
        const float ph = fract(hashi(i, 61) + c.t * (0.9f + hashi(i, 62)));
        const float a = hashi(i, 63) * Tau, r = 1.35f * std::sqrt(hashi(i, 64));
        c.s.dot3(c.img, {std::cos(a) * r, 0.36f + 0.16f * ph, std::sin(a) * r}, 0.09f * std::sin(ph * Pi) * boil, V3{0.55f, 0.75f, 0.80f},
                 0.7f);
    }
    for (int i = 0; i < 26; ++i) {
        const float ph = fract(hashi(i, 65) + c.t * 0.35f);
        const float a = hashi(i, 66) * Tau;
        c.s.puff(c.img, {std::cos(a) * 1.1f + 0.3f * std::sin(ph * 5.0f + a), 0.5f + 2.2f * ph, std::sin(a) * 1.1f}, 0.30f + 0.5f * ph,
                 V3{0.95f, 0.85f, 0.7f}, 0.5f * std::sin(ph * Pi) * boil);
    }
    ripple(c.img, 0.7f * boil, 0.22f, c.t * 9.0f);
}

// 0:36 Sunflowers that will not look at that sun.
void sunflowers(Ctx& c)
{
    c.s.look = day(0.95f);
    c.s.look.sky_top = mix(c.s.look.sky_top, rgb(0x5a7a20), 0.6f);
    c.s.look.sky_low = rgb(0xc8b83a);
    c.s.look.fog_col = rgb(0xb0a838);
    c.s.look.sun_dir = {0.35f, 0.42f, 0.8f};
    c.s.look.sun_radius = 0.13f;
    c.s.look.bite = 0.62f;
    c.s.cam.pos = {-1.0f + 0.35f * c.u, 0.72f, -2.6f};
    c.s.cam.target = {-0.2f + 0.2f * c.u, 0.98f, 0.0f};
    c.s.cam.fov = 0.95f;
    c.s.ground_mat = [](V3 p, float) { return lawn(p, 0.25f); };
    for (int row = 0; row < 2; ++row)
        for (int i = 0; i < 7; ++i) {
            const float at = 36.90f + 0.14f * static_cast<float>((i * 3) % 7) + 0.35f * static_cast<float>(row);
            Obj& f = c.s.add(Kind::Sunflower,
                             {-2.6f + 0.85f * static_cast<float>(i) + 0.4f * static_cast<float>(row), 0.0f, 1.3f * static_cast<float>(row)},
                             Pi + 0.3f * (hashi(i, row) - 0.5f), 1.05f + 0.25f * hashi(i, row, 2));
            const float w = pop(c.t, at, 0.7f);
            f.p[0] = w;
            f.col[0] = mix(rgb(0xffc400), rgb(0x9a6a10), w);
            f.col[1] = mix(rgb(0x2f8f2a), rgb(0x5a6a20), w);
        }
    Obj& f = c.s.add(Kind::House, {2.6f, 0.0f, 7.0f}, Pi);
    f.col = {candy(4, 0), candy(4, 1), candy(4, 2)};
    c.render();
    const float stink = ramp(c.t, 36.7f, 37.6f);
    for (int i = 0; i < 40; ++i) {
        const float ph = fract(hashi(i, 71) + c.t * 0.3f);
        c.s.puff(c.img,
                 {-2.8f + 5.6f * hashi(i, 72) + 0.35f * std::sin(ph * 7.0f + static_cast<float>(i)), 0.1f + 2.3f * ph,
                  0.4f * hashi(i, 73) - 0.6f},
                 0.20f + 0.35f * ph, rgb(0x6a9a10), 0.6f * std::sin(ph * Pi) * stink);
    }
    for (int i = 0; i < 9; ++i) {
        const float a = c.t * (3.0f + 2.0f * hashi(i, 75)) + static_cast<float>(i);
        c.s.dot3(c.img, {-0.4f + 1.4f * std::sin(a * 0.8f) + 0.3f * std::sin(a * 3.1f), 1.0f + 0.5f * std::cos(a * 1.1f), -0.5f}, 0.022f,
                 {0.02f, 0.02f, 0.0f}, 1.0f * stink + 0.001f);
    }
}

// 0:38 The spot eats the light, the sky goes the color of ash, and what flew
// in it falls.
void dead_sky(Ctx& c)
{
    const float black = ramp(c.t, 39.2f, 40.0f), dead = ramp(c.t, 40.0f, 41.4f);
    c.s.look = day(1.0f);
    auto& l = c.s.look;
    l.sun_dir = {0.0f, 0.62f, 1.0f};
    l.light_dir = {0.1f, 0.7f, -0.4f};
    l.sun_radius = 0.24f;
    l.bite = 0.64f + 0.30f * black;
    const V3 ash = rgb(0x5c5a58);
    l.sky_top = mix(l.sky_top, rgb(0x2c2b30), dead);
    l.sky_low = mix(l.sky_low, ash, dead);
    l.cloud_col = mix(l.cloud_col, rgb(0x77706a), dead);
    l.sun_col = mix(l.sun_col, V3{1.0f, 0.75f, 0.45f}, dead);
    l.key = l.key * (1.0f - 0.55f * dead);
    l.fog_col = mix(l.fog_col, ash, dead);
    l.saturation = 1.2f - 0.65f * dead;
    c.s.cam.pos = {0.0f, 0.55f, -4.0f};
    c.s.cam.target = {0.0f, 2.35f - 0.75f * ramp(c.t, 41.3f, 41.9f), 0.0f};
    c.s.cam.fov = 1.15f;
    c.s.ground_mat = [](V3 p, float d) { return street(p, d, 0.0f, 0.5f); };
    Town w;
    w.rows = 3;
    w.z0 = 1.5f;
    w.props = false;
    town(c, w);
    const float drop = std::max(0.0f, c.t - 41.33f);
    for (int i = 0; i < 11; ++i) {
        const int arm = i % 2 ? 1 : -1;
        const float n = static_cast<float>((i + 1) / 2);
        const float slow = c.u - 0.8f * dead * std::min(c.u, 3.0f) * 0.3f;
        V3 p{static_cast<float>(arm) * n * 0.62f + 0.5f * std::sin(slow * 0.5f), 4.0f + 0.12f * n + 0.18f * std::sin(c.t * 2.0f + n),
             1.2f + n * 0.4f - 0.5f * slow};
        const float land = 0.05f;
        const float mine = std::max(0.0f, drop - 0.05f * n);
        p.y = std::max(land, p.y - 7.5f * mine * mine);
        Obj& b = c.s.add(Kind::Bird, p, Pi, 1.25f);
        b.rot = euler(Pi, mine > 0.0f && p.y > land ? 1.4f : 0.0f, p.y <= land ? 2.8f : mine * 3.0f);
        b.p[0] = mine > 0.0f ? 1.1f : 0.75f * std::sin(c.t * 13.0f * (1.0f - 0.7f * dead) + n * 0.7f);
        b.p[2] = 1.0f;
        b.col[0] = rgb(0x18161c);
        b.col[1] = rgb(0x26222c);
    }
    if (drop > 0.0f) {
        const float fall = std::min(1.0f, drop / 0.45f);
        const float squash = 0.5f * hit(c.t, 41.78f, 0.12f);
        Obj& b = c.s.add(Kind::Bird,
                         {0.25f,
                          std::max(0.10f, 2.6f * (1.0f - fall * fall)) +
                              0.25f * hit(c.t, 41.78f, 0.15f) * std::sin(std::min(1.0f, sat((drop - 0.45f) / 0.3f)) * Pi),
                          -2.75f},
                         2.4f, 1.5f - squash);
        b.rot = euler(2.4f, 0.3f, fall < 1.0f ? drop * 9.0f : 2.7f);
        b.p[0] = 0.5f;
        b.p[2] = 0.8f;
        b.col[0] = rgb(0x18161c);
        b.col[1] = rgb(0x26222c);
    }
    c.render();
}

// 0:42 They call him, all of them, down the length of the street.
void calling(Ctx& c)
{
    c.s.look = day(1.0f);
    c.s.look.saturation = 0.95f;
    c.s.look.key = c.s.look.key * 0.8f;
    c.s.look.sun_radius = 0.16f;
    c.s.look.sun_dir = {0.0f, 0.40f, 1.0f};
    c.s.look.bite = 0.9f;
    const float z = -4.6f + 2.3f * c.u;
    c.s.cam.pos = {0.12f * std::sin(c.t * 5.5f), 1.42f + 0.04f * std::sin(c.t * 11.0f), z};
    c.s.cam.target = {0.0f, 1.42f, z + 4.0f};
    c.s.cam.fov = 1.05f;
    c.s.ground_mat = [](V3 p, float d) { return street(p, d, 0.0f, 0.3f); };
    for (int i = 0; i < 10; ++i) {
        const float sx = i % 2 ? 1.0f : -1.0f;
        const V3 at{sx * (0.95f + 0.25f * hashi(i, 81)), 0.0f, -2.6f + 0.95f * static_cast<float>(i)};
        const float mouth = 0.25f + 0.75f * voice(c.t) * ramp(c.t, 42.7f, 42.9f);
        const V3 to = c.s.cam.pos - at;
        Pose p = stand(c.t, static_cast<float>(i));
        p.lean = 0.28f;
        p.arm = {1.75f, 1.75f};
        p.spread = {0.25f, 0.25f};
        p.elbow = {0.2f + 0.2f * std::sin(c.t * 9.0f + static_cast<float>(i)), 0.2f + 0.2f * std::cos(c.t * 8.0f + static_cast<float>(i))};
        Obj& n = neighbor(c, i, at, std::atan2(to.x, to.z), p);
        n.p[2] = ss(42.65f, 43.0f, c.t) * mouth + 0.3f * pop(c.t, 43.65f, 0.2f);
        n.p[1] = 1.0f;
    }
    Town w;
    w.rows = 2;
    w.z0 = 4.0f;
    w.props = false;
    w.trees = false;
    town(c, w);
    c.render();
}

/// Thick melt running down the picture; `level` 0..1.2 is how far it came.
void cream_flood(Ctx& c, float level, float lift, V3 color)
{
    for (int x = 0; x < Size; ++x) {
        const float fx = static_cast<float>(x) / Size;
        const float finger = std::pow(vnoise({fx * 7.0f, 2.0f, 0.0f}), 1.5f) * 0.55f + 0.06f * std::sin(fx * 21.0f + c.t * 1.2f);
        const float down = (level * 1.55f - 0.45f + finger * sat(level * 3.0f)) * Size;
        const float up = lift * 1.45f * Size - (vnoise({fx * 6.0f, 9.0f, 0.0f}) * 0.6f) * Size * sat(lift * 2.0f);
        const float slope = vnoise({fx * 7.0f + 0.15f, 2.0f, 0.0f}) - vnoise({fx * 7.0f - 0.15f, 2.0f, 0.0f});
        for (int y = 0; y < Size; ++y) {
            const float d = std::min(down - static_cast<float>(y), static_cast<float>(y) - up);
            const float k = sat(d + 0.5f);
            if (k <= 0.0f)
                continue;
            const float round = std::exp(-std::max(0.0f, d) / 3.2f);
            float sheen = 0.0f;
            for (int j = 0; j < 13; ++j) {  // fat drops sliding down the sheet, lit from the left
                const float len = 5.0f + 9.0f * hashi(j, 3);
                const float dx = static_cast<float>(x) - (static_cast<float>(j) + 0.3f + 0.4f * hashi(j, 4)) * Size / 13.0f;
                const float yy = fract(hashi(j, 5) + c.t * (0.10f + 0.16f * hashi(j, 6))) * 200.0f - 36.0f;
                const float dy = static_cast<float>(y) - yy;
                const float tip = std::hypot(dx, std::max(0.0f, std::fabs(dy) - len));
                sheen += 0.9f * ss(1.5f, 0.6f, std::hypot(dx + 1.8f, std::max(0.0f, std::fabs(dy) - 0.6f * len)));
                sheen +=
                    0.12f * ss(5.0f, 2.0f, tip) - 0.13f * ss(2.4f, 0.4f, std::fabs(tip - 5.0f)) * ss(-1.0f, 3.5f, dx + 2.5f * dy / len);
            }
            const V3 col = color * (0.85f - 0.40f * round + 0.55f * slope) + V3{0.45f, 0.40f, 0.42f} * sheen;
            c.img.at(x, y) = mix(c.img.at(x, y), col, k);
        }
    }
}
const V3 Cream = rgb(0xffa0b8);

// 0:44 Ice cream in the heat. It keeps coming.
void ice_cream(Ctx& c)
{
    c.s.look = day(1.0f);
    c.s.look.sun_radius = 0.14f;
    c.s.look.sun_dir = {-0.35f, 0.42f, 1.0f};
    c.s.look.bite = 0.9f;
    const float melt = ramp(c.t, 44.6f, 46.3f);
    c.s.cam.pos = {0.0f, 1.55f, -3.1f + 0.45f * c.u};
    c.s.cam.target = {0.0f, 1.42f, 0.0f};
    c.s.cam.fov = 0.80f;
    c.s.ground_mat = [](V3 p, float) { return lawn(p, 0.3f); };
    Obj& i = c.s.add(Kind::Cone, {0.0f, 0.52f, 0.0f}, 0.3f * std::sin(c.t));
    i.rot = euler(0.4f, 0.0f, 0.10f * std::sin(c.t * 3.0f));
    i.p[0] = melt;
    i.col[0] = Cream;
    // A small hand holds it
    Obj& f = c.s.add(Kind::Ball, {0.0f, 0.78f, 0.02f}, 0.0f, 0.20f);
    f.p[0] = 0.75f;
    f.col[0] = {0.86f, 0.80f, 0.74f};
    const std::vector<V3> arm = {{0.05f, 0.72f, 0.0f}, {0.35f, 0.30f, 0.1f}, {0.7f, -0.2f, 0.2f}};
    Obj& a = c.s.chain(arm, 0.13f, 0.2f);
    a.col = {rgb(0xff7a3a), rgb(0xff7a3a), rgb(0xff7a3a)};
    Obj& h = c.s.add(Kind::House, {2.8f, 0.0f, 6.5f}, Pi);
    h.col = {candy(3, 0), candy(3, 1), candy(3, 2)};
    Obj& h2 = c.s.add(Kind::House, {-2.6f, 0.0f, 7.0f}, Pi);
    h2.col = {candy(5, 0), candy(5, 1), candy(5, 2)};
    c.render();
    const float flood = ss(45.4f, 46.95f, c.t);
    if (flood > 0.0f)
        cream_flood(c, flood, 0.0f, Cream);
}

// 0:47 The cream slides off a smiling mask. The smile turns over, opens, and
// the scream gets big enough to walk into.
void scream(Ctx& c)
{
    auto& l = c.s.look;
    l = day(1.0f);
    l.mode = SkyMode::Plain;
    l.clouds = 0.0f;
    l.sky_top = rgb(0x8a1f2a);
    l.sky_low = rgb(0xf07a20);
    l.sky_down = rgb(0x5a1418);
    l.light_dir = {0.35f, 0.6f, -0.8f};
    l.key = {1.5f, 1.2f, 0.9f};
    c.s.ground = false;
    const float turn = ramp(c.t, 47.9f, 48.6f), open = pop(c.t, 49.25f, 0.3f), again = pop(c.t, 50.36f, 0.35f);
    const float in = ss(50.9f, 52.55f, c.t);
    const float mouth = std::min(1.0f, open * 0.8f + 0.2f * again) * (0.92f + 0.12f * voice(c.t) * std::sin(c.t * 43.0f));
    c.s.cam.pos = {0.0f, -0.02f, -mixf(1.75f - 0.25f * open, 0.52f, in * in)};
    c.s.cam.target = {0.0f, mixf(-0.02f, -0.155f, in), 0.0f};
    c.s.cam.pos.y = mixf(-0.02f, -0.155f, in);
    c.s.cam.fov = 0.52f;
    shake(c, 0.05f * voice(c.t) * open);
    Obj& m = c.s.add(Kind::Mask, {0.0f, 0.0f, 0.0f}, Pi);
    m.rot = euler(Pi + 0.12f * std::sin(c.t * 2.0f) * (1.0f - open), 0.0f, 0.06f * std::sin(c.t * 1.7f));
    m.p[1] = 1.0f - 1.9f * turn;
    m.p[2] = mouth;
    m.p[3] = 1.0f + 0.35f * open;
    // Around it, the others join in
    for (int i = 0; i < 7; ++i) {
        const float a = static_cast<float>(i) * Tau / 7.0f + 0.25f * c.t;
        const float in_at = pop(c.t, 50.36f + 0.05f * static_cast<float>(i), 0.3f);
        if (in_at <= 0.01f)
            continue;
        const float r = 0.68f;
        Obj& o = c.s.add(Kind::Mask, {std::cos(a) * r, std::sin(a) * r, 0.35f}, Pi, 0.75f * in_at);
        o.rot = euler(Pi, 0.0f, a - Pi * 0.5f);
        o.p[1] = -0.9f;
        o.p[2] = 0.75f + 0.25f * std::sin(c.t * 31.0f + a);
        o.p[3] = 1.3f;
    }
    c.render();
    const float lift = ss(47.0f, 48.3f, c.t);
    if (lift < 1.0f)
        cream_flood(c, 1.2f, lift, Cream);
    fade(c.img, {0.0f, 0.0f, 0.0f}, ss(52.25f, 52.6f, c.t));
}

// ---- first refrain ---------------------------------------------------------

// 0:53 Out of the open mouth: the black sun lights its ring on the drums, and
// the street finds itself underneath it.
void black_sun(Ctx& c)
{
    c.s.look = eclipse(c.t);
    auto& l = c.s.look;
    const float lit = 0.25f * pop(c.t, 53.13f, 0.2f) + 0.75f * pop(c.t, 54.20f, 0.35f);
    const float bloom = pop(c.t, 55.35f, 0.6f);
    l.ring *= lit;
    l.corona *= 0.15f * lit + 0.95f * bloom;
    l.corona_far = l.corona_far * (0.3f + 0.7f * bloom);
    const float out = ss(53.9f, 57.3f, c.t);
    l.sun_radius = mixf(0.62f, 0.27f, out);
    l.sun_dir = {0.0f, 0.55f, 1.0f};
    l.clouds *= bloom;
    l.sky_top = l.sky_top * (0.1f + 0.9f * bloom);
    l.sky_low = l.sky_low * (0.05f + 0.95f * bloom);
    c.s.cam.pos = {0.0f, 0.7f, -5.0f - 0.25f * c.u};
    c.s.cam.target = c.s.cam.pos + V3{0.0f, mixf(0.55f, 0.32f, out), 1.0f};
    c.s.cam.fov = 1.15f;
    c.s.ground_mat = [](V3 p, float d) { return street(p, d, 0.35f, 0.25f); };
    Town w;
    w.rows = 4;
    w.z0 = 0.8f;
    w.side = 5.0f;
    w.props = false;
    w.windows = 0.6f * bloom;
    town(c, w);
    const float raise = pop(c.t, 57.36f, 0.5f);
    Pose p = stand(c.t, 1.0f);
    p.head_pitch = -0.4f;
    p.arm = {0.1f, mixf(0.2f, 2.7f, raise)};
    p.spread = {0.2f, 0.2f};
    Obj& h = hero(c, {0.0f, 0.0f, -1.2f}, 0.0f, p);
    umbrella(c, h.world(h.rig.hand[1]), mix({0.06f, -1.0f, 0.1f}, {0.05f, 1.0f, 0.12f}, raise), pop(c.t, 57.45f, 0.35f), 0.0f, 0.78f,
             c.t * 0.3f);
    c.render();
}

// 0:59 Rain on the red umbrella. It slows, stops in the air, and goes back up.
void rain_turns(Ctx& c)
{
    c.s.look = eclipse(c.t);
    auto& l = c.s.look;
    l.sun_dir = {0.55f, 0.42f, 0.85f};
    l.sun_radius = 0.17f;
    c.s.cam.pos = {-0.5f + 0.12f * c.u, 0.95f, -3.4f};
    c.s.cam.target = {0.25f, 1.45f, 0.0f};
    c.s.cam.fov = 0.98f;
    c.s.ground_mat = [](V3 p, float d) { return street({p.z, 0.0f, p.x + 0.6f}, d, 0.85f, 0.3f); };
    // Integral of the fall speed: down until 60.6, still at 61.6, then up
    const float t0 = 59.3f;
    const auto speed = [](float t) { return mixf(9.0f, 0.0f, ss(59.95f, 61.2f, t)) - 13.0f * ss(61.75f, 62.6f, t); };
    float flow = 0.0f;
    for (float q = t0; q < c.t; q += 0.05f) flow += speed(q) * std::min(0.05f, c.t - q);
    const float up = ss(61.8f, 62.5f, c.t);
    Pose p = stand(c.t, 1.0f);
    p.arm = {0.15f + 0.3f * up, 2.05f + 0.7f * up};
    p.elbow = {0.2f, 0.7f - 0.6f * up};
    p.head_pitch = -0.5f * ss(60.6f, 61.4f, c.t);
    Obj& h = hero(c, {0.2f, 0.10f * up, 0.0f}, 0.55f, p);
    umbrella(c, h.world(h.rig.hand[1]), {-0.05f, 1.0f, -0.05f}, 1.0f, pop(c.t, 62.01f, 0.35f), 0.95f);
    Obj& house = c.s.add(Kind::House, {-3.4f, 0.0f, 6.0f}, Pi);
    house.col = {candy(0, 0), candy(0, 1), candy(0, 2)};
    house.p[0] = 0.9f;
    Obj& lamp = c.s.add(Kind::Lamp, {-1.9f, 0.0f, 1.6f}, 0.6f);
    lamp.p[0] = 1.2f;
    c.render();
    const float v = std::fabs(speed(c.t));
    rain(c, flow, 1.0f, V3{0.50f, 0.42f, 0.55f}, 0.07f + 0.05f * v);
    // Splashes: rings on the ground while it falls, drops leaving it after
    for (int i = 0; i < 26; ++i) {
        const float ph = fract(hashi(i, 101) + flow * 0.12f);
        const V3 g{(hashi(i, 102) - 0.5f) * 6.0f, 0.02f, (hashi(i, 103) - 0.35f) * 5.0f};
        c.s.dot3(c.img, g + V3{0.0f, 0.25f * (up > 0.0f ? 1.0f - ph : ph), 0.0f}, 0.035f, V3{0.7f, 0.6f, 0.8f} * std::sin(ph * Pi));
    }
}

// 1:03 The street lets go of its small things.
void things_rise(Ctx& c)
{
    c.s.look = eclipse(c.t);
    auto& l = c.s.look;
    l.sun_dir = {0.0f, 0.78f, 1.0f};
    l.sun_radius = 0.27f + 0.05f * pop(c.t, 64.44f, 0.5f);
    c.s.cam.pos = {0.0f, 0.5f, -4.6f};
    c.s.cam.target = {0.0f, 2.35f + 0.14f * c.u, 0.0f};
    c.s.cam.fov = 1.2f;
    c.s.cam.roll = 0.05f * std::sin(c.t * 0.9f);
    c.s.ground_mat = [](V3 p, float d) { return street(p, d, 0.5f, 0.25f); };
    Town w;
    w.rows = 2;
    w.z0 = 1.0f;
    w.side = 5.2f;
    w.props = false;
    w.windows = 0.8f;
    town(c, w);
    rising(c, 62.8f, 15, 3.4f, 1.1f, 1.0f);
    Pose p = stand(c.t, 1.0f);
    p.head_pitch = -0.6f;
    p.arm = {0.3f, 2.8f};
    Obj& h = hero(c, {0.0f, 0.0f, -1.6f}, 0.0f, p);
    umbrella(c, h.world(h.rig.hand[1]), {0.04f, 1.0f, 0.15f}, 1.0f, 1.0f, 0.8f);
    c.render();
    rain(c, -13.0f * c.u, 0.6f, V3{0.45f, 0.35f, 0.50f}, 0.55f);
}

// 1:07 Shoes: every heel leaves the road on the word, a little higher each time.
void heels(Ctx& c)
{
    c.s.look = eclipse(c.t);
    auto& l = c.s.look;
    l.sun_dir = {0.0f, 0.16f, 1.0f};
    l.sun_radius = 0.30f;
    l.light_dir = {0.05f, 0.30f, 1.0f};
    c.s.cam.pos = {-0.25f + 0.1f * c.u, 0.26f, -2.1f};
    c.s.cam.target = {0.0f, 0.34f, 0.0f};
    c.s.cam.fov = 0.72f;
    c.s.ground_mat = [](V3 p, float d) { return street({p.x + 0.9f, 0.0f, p.z}, d, 0.9f, 0.3f); };
    const float lift = 0.13f * pop(c.t, 67.87f, 0.5f) + 0.22f * pop(c.t, 68.67f, 0.6f) + 0.02f * std::sin(c.t * 4.0f);
    for (int i = 0; i < 5; ++i) {
        const float mine = lift * (0.75f + 0.5f * hashi(i, 111));
        Pose p = stand(c.t, static_cast<float>(i));
        p.leg = {0.05f + 0.25f * lift * std::sin(c.t * 3.0f + static_cast<float>(i)), -0.05f};
        p.knee = {0.3f * lift, 0.5f * lift};
        const V3 at{-1.5f + 0.75f * static_cast<float>(i), mine, i % 2 ? 0.55f : 0.0f};
        if (i == 2)
            hero(c, at, 0.0f, p);
        else
            neighbor(c, i, at, 0.0f, p);
    }
    c.render();
    rain(c, -13.0f * c.u, 0.35f, V3{0.45f, 0.32f, 0.35f}, 0.4f);
}

// 1:10 Up, into it, until the band lets everything drop.
void pulled(Ctx& c)
{
    c.s.look = eclipse(c.t);
    auto& l = c.s.look;
    const float in = ramp(c.t, 70.1f, 72.2f);
    l.sun_dir = {0.0f, 1.0f, 0.55f};
    l.sun_radius = 0.24f + 0.30f * in * in;
    c.s.ground = false;
    c.s.cam.pos = {0.0f, 0.0f, 0.0f};
    c.s.cam.target = {0.0f, 1.0f, 0.55f};
    c.s.cam.fov = 1.2f;
    c.s.cam.roll = 0.5f * in;
    for (int i = 0; i < 8; ++i) {
        const float a = static_cast<float>(i) * Tau / 8.0f + 0.3f * c.u;
        const float r = 2.6f - 1.2f * in;
        const V3 fwd = norm(c.s.cam.target), x{1.0f, 0.0f, 0.0f}, y = cross(fwd, x);
        const V3 at = fwd * (4.0f + 2.0f * in + hashi(i, 121)) + x * (std::cos(a) * r) + y * (std::sin(a) * r);
        Obj& n = i == 0 ? hero(c, at, 0.0f, float_pose(c.t, 0.1f)) : neighbor(c, i, at, 0.0f, float_pose(c.t, hashi(i, 122)));
        n.rot = aim(fwd * 0.6f - (x * std::cos(a) + y * std::sin(a)) * 0.5f, a);
        n.shadow = false;
    }
    c.render();
    zoom(c.img, 1.0f + 0.05f * drum(c.t), 0.5f, 0.5f);
}

}  // namespace

void act1(std::vector<Shot>& s)
{
    s.push_back({0.0f, toy_town});
    s.push_back({7.55f, neighbors, 0.6f});
    s.push_back({15.29f, eye_opens});
    s.push_back({17.80f, unwell});
    s.push_back({20.42f, line_up});
    s.push_back({24.24f, hide_face});
    s.push_back({26.50f, hose});
    s.push_back({29.29f, spot});
    s.push_back({33.62f, pool});
    s.push_back({35.92f, sunflowers});
    s.push_back({38.62f, dead_sky});
    s.push_back({42.62f, calling});
    s.push_back({44.66f, ice_cream});
    s.push_back({46.95f, scream});
    s.push_back({53.10f, black_sun});
    s.push_back({59.13f, rain_turns});
    s.push_back({63.28f, things_rise});
    s.push_back({67.62f, heels});
    s.push_back({70.14f, pulled});
}

}  // namespace SongScenes::Suburb
