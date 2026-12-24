// Act two, 1:12 to 3:23. After the pull everything is cold and wet. The man
// walks through what is left, the second refrain takes the masks, the people,
// the houses and the road, and the solo is the inside of the hole.

#include "Set.h"

namespace SongScenes::Suburb {

namespace {

// 1:12 The band stops: what was in the air comes down softly, the red umbrella last.
void comes_down(Ctx& c)
{
    c.s.look = damp();
    c.s.cam.pos = {0.0f, 0.75f, -4.4f + 0.12f * c.u};
    c.s.cam.target = {0.0f, 1.15f, 0.0f};
    c.s.cam.fov = 1.0f;
    c.s.ground_mat = [](V3 p, float d) { return street(p, d, 0.9f, 0.8f); };
    Town w;
    w.rows = 3;
    w.z0 = 2.5f;
    w.tint = 0.8f;
    w.windows = 0.25f;
    town(c, w);
    const auto fall = [&](float from, float speed, float land) { return std::max(land, from - speed * c.u); };
    Obj& d = c.s.add(Kind::Duck, {1.15f, fall(1.6f, 1.6f, 0.0f), -0.6f}, 2.6f, 0.75f);
    d.rot = euler(2.6f, 0.0f, d.pos.y > 0.0f ? 0.5f : 0.0f);
    const float sway = std::sin(c.u * 2.6f);
    const float uy = fall(3.4f, 1.25f, 0.42f);
    umbrella(c, {-0.55f + 0.35f * sway * sat(uy - 0.42f), uy, -0.7f},
             uy > 0.45f ? V3{0.30f * sway, 1.0f, -0.1f} : V3{-0.85f, 0.35f, -0.35f}, 1.0f, 0.0f, 0.85f);
    Pose p;
    const float drop = pop(c.t, 72.5f, 0.6f);
    p.crouch = 0.34f * drop;
    p.leg = {1.2f * drop, 0.25f * drop};
    p.knee = {1.5f * drop, 1.55f * drop};
    p.lean = 0.5f * drop;
    p.head_pitch = 0.45f * drop;
    p.arm = {0.5f, 0.6f};
    hero(c, {0.35f, 0.05f + 0.6f * (1.0f - drop), 0.6f}, Pi - 0.5f, p);
    c.render();
    rain(c, 3.0f * c.u, 0.35f, {0.22f, 0.32f, 0.36f}, 0.22f);
}

// 1:14 He walks, but time sticks: every step hangs, repeats, jumps.
void stutter(Ctx& c)
{
    c.s.look = damp();
    c.s.look.fog = 0.06f;
    const float q = quarters(c.t) * 4.0f;
    const float held = std::floor(q) + (hashi(static_cast<int>(std::floor(q)), 5) > 0.5f ? 0.0f : ss(0.0f, 0.4f, fract(q)));
    const float back = hashi(static_cast<int>(std::floor(q)), 6) > 0.72f ? 1.0f : 0.0f;
    const float step = held * 0.5f - 0.6f * back;
    c.s.cam.pos = {0.0f, 1.05f, -3.5f};
    c.s.cam.target = {0.0f, 1.0f, 0.0f};
    c.s.cam.fov = 0.92f;
    const float move = step * 0.55f;
    c.s.ground_mat = [=](V3 p, float d) { return street({p.z - 0.3f, 0.0f, p.x + move}, d, 0.95f, 0.8f); };
    for (int i = 0; i < 4; ++i) {
        const float x = -5.0f + 4.0f * static_cast<float>(i) - fract(move / 8.0f) * 8.0f + 3.0f;
        Obj& h = c.s.add(Kind::House, {x, 0.0f, 6.2f}, Pi);
        for (size_t p = 0; p < 3; ++p) h.col[p] = mix(candy(i, static_cast<int>(p)), {0.25f, 0.33f, 0.35f}, 0.6f);
        h.p[0] = i % 2 ? 0.9f : 0.0f;
    }
    for (int g = 3; g >= 0; --g) {
        const float ph = step - 0.42f * static_cast<float>(g);
        Obj& h = hero(c, {0.55f - 0.52f * static_cast<float>(g), 0.0f, 0.12f * static_cast<float>(g)}, Pi * 0.5f, walk(ph, 0.6f));
        const float w = 1.0f - 0.24f * static_cast<float>(g);
        for (auto& col : h.col) col = mix(rgb(0x4f7478), col, w);
        h.p[1] = -0.2f;
        const V3 hand = h.world(h.rig.hand[1]);
        Obj& um = umbrella(c, hand, {0.25f, -1.0f, 0.0f}, 0.0f, 0.0f, 0.72f);
        um.col[0] = mix(rgb(0x4f7478), um.col[0], w * w);
    }
    c.render();
    zoom(c.img, 1.0f + 0.10f * drum(c.t, 0.08f), 0.5f, 0.45f, 0.03f * drum(c.t, 0.06f));
    rain(c, 9.0f * c.t, 0.35f, {0.20f, 0.30f, 0.34f}, 0.35f);
}

// 1:17 From inside a cold room: he walks by, frost creeps in from the frame.
// On the snare he stands right at the glass, shivering, and drops run.
void window_pane(Ctx& c)
{
    c.s.look = damp();
    c.s.look.fog = 0.05f;
    c.s.cam.pos = {0.0f, 1.35f, -3.2f};
    c.s.cam.target = {0.0f, 1.2f, 0.0f};
    c.s.cam.fov = 1.0f;
    c.s.ground_mat = [](V3 p, float d) { return street({p.z, 0.0f, p.x}, d, 0.9f, 0.8f); };
    Obj& h = c.s.add(Kind::House, {1.3f, 0.0f, 6.0f}, Pi);
    h.p[0] = 1.1f;
    h.col[0] = rgb(0x5a7074);
    h.col[1] = rgb(0x394a50);
    Obj& l = c.s.add(Kind::Lamp, {-1.7f, 0.0f, 2.4f}, 1.2f);
    l.p[0] = 1.5f;
    c.s.look.point_pos = {-1.2f, 2.8f, 2.4f};
    c.s.look.point_col = {2.6f, 1.6f, 0.6f};
    const bool near = c.t > 78.12f;
    if (near) {
        Pose p = stand(c.t, 2.0f);
        p.arm = {0.9f, 0.9f};
        p.elbow = {2.0f, 2.0f};
        p.head_yaw = 0.10f * std::sin(c.t * 47.0f);
        p.head_roll = 0.05f * std::sin(c.t * 39.0f);
        const float shiver = 0.022f * std::sin(c.t * 52.0f);
        Obj& m = hero(c, {0.40f + shiver, -0.62f + 0.04f * pop(c.t, 78.13f, 0.2f), -1.35f}, Pi, p);
        m.p[1] = -0.7f;
        m.p[2] = 0.25f + 0.2f * std::sin(c.t * 33.0f);
        umbrella(c, {0.95f + shiver, 1.45f, -1.15f}, {-0.45f, 1.0f, 0.1f}, 1.0f, 0.0f, 0.8f);
    }
    else {
        const float x = -1.5f + 1.5f * ramp(c.t, 76.9f, 78.2f);
        Obj& m = hero(c, {x, 0.0f, 0.3f}, Pi * 0.5f, walk(quarters(c.t), 0.45f));
        umbrella(c, m.world(m.rig.hand[1]) + V3{0.1f, 0.45f, 0.0f}, {0.05f, 1.0f, 0.0f}, 1.0f, 0.0f, 0.8f);
    }
    c.render();
    rain(c, 9.0f * c.t, 0.4f, {0.18f, 0.28f, 0.32f}, 0.4f);
    blur(c.img, near ? 0.6f : 0.9f);
    static thread_local Image src;
    src = c.img;
    const float cold = ramp(c.t, 76.9f, 78.3f), wet = ramp(c.t, 78.13f, 78.5f);
    const float breath = near ? 0.35f + 0.65f * std::pow(0.5f + 0.5f * std::sin((c.t - 78.13f) * 5.5f), 2.0f) : 0.0f;
    for (int y = 0; y < Size; ++y)
        for (int xx = 0; xx < Size; ++xx) {
            const float u = static_cast<float>(xx) / Size, v = static_cast<float>(y) / Size;
            V3& p = c.img.at(xx, y);
            const float border = std::min({u - 0.06f, 0.94f - u, v - 0.05f, 0.90f - v});
            const float cross_bar = std::min(std::fabs(u - 0.5f), std::fabs(v - 0.44f));
            const float pane = std::min(border, cross_bar - 0.018f);
            if (pane < 0.0f) {
                p = V3{0.050f, 0.040f, 0.045f} * (border < 0.0f ? 0.6f : 1.0f) + V3{0.05f, 0.07f, 0.08f} * ss(-0.012f, 0.0f, pane);
                continue;
            }
            // Frost feathers in from the frame
            const float ridge = 1.0f - std::fabs(2.0f * fbm({u * 13.0f + 1.5f * v, v * 13.0f, 2.0f}, 4) - 1.0f);
            const float feather = ridge * ridge + 0.25f * vnoise({u * 50.0f, v * 50.0f, 1.0f});
            const float corner = ss(0.32f, 0.62f, std::hypot(u - 0.5f, (v - 0.47f) * 1.1f));
            const float ice = ss(0.0f, 0.035f, cold * (0.015f + 0.13f * corner) * (0.35f + 1.3f * feather) - pane);
            p = mix(p, {0.62f, 0.72f, 0.76f}, 0.55f * breath * ss(0.16f, 0.03f, std::hypot(u - 0.70f, (v - 0.70f) * 1.5f)));
            // Running drops: columns with their own speed and a wet trail
            const int col = static_cast<int>(u * 15.0f);
            const float cu = fract(u * 15.0f) - 0.5f - 0.18f * std::sin(v * 22.0f + static_cast<float>(col));
            const float head = fract(hashi(col, 7) + c.t * (0.16f + 0.22f * hashi(col, 8))) * 1.3f - 0.1f;
            const float dy = v - head;
            const float drop = ss(0.30f, 0.16f, std::hypot(cu, dy * 11.0f));
            const float trail = dy < 0.0f ? ss(0.13f, 0.05f, std::fabs(cu)) * std::exp(dy * 3.5f) : 0.0f;
            const float k = wet * std::max(drop, 0.65f * trail);
            const V3 lens = src.sample((u - cu * 0.12f) * Size, (1.0f - v) * Size) * 1.5f + V3{0.05f, 0.08f, 0.09f};
            p = mix(p, lens, k);
            p += V3{0.55f, 0.65f, 0.70f} * (wet * ss(0.14f, 0.05f, std::hypot(cu + 0.10f, dy * 11.0f + 0.10f)));
            p = mix(p, V3{0.50f, 0.68f, 0.78f} * (0.65f + 0.5f * feather), ice * 0.9f * (1.0f - 0.85f * k));
        }
}

// 1:19 Laundry in the last warm wind. One orange sheet goes with it and the
// old dog under the line lies down.
void laundry(Ctx& c)
{
    c.s.look = damp();
    auto& l = c.s.look;
    const float warm = 1.0f - ramp(c.t, 81.3f, 82.6f);
    l.key = mix(l.key, {1.25f, 0.72f, 0.36f}, warm * 0.8f);
    l.sky_low = mix(l.sky_low, rgb(0xd08a5a), warm * 0.8f);
    l.fog_col = mix(l.fog_col, rgb(0xb0785a), warm * 0.8f);
    l.light_dir = {-0.6f, 0.6f, -0.5f};
    l.fog = 0.025f;
    const float pan = ramp(c.t, 81.0f, 82.4f);
    c.s.cam.pos = mix({0.3f, 1.25f, -4.3f}, {0.2f, 0.75f, -2.9f}, pan);
    c.s.cam.target = mix({0.1f, 1.45f, 0.0f}, {0.1f, 0.62f, 0.0f}, pan);
    c.s.cam.fov = 0.95f;
    c.s.ground_mat = [](V3 p, float) { return lawn(p, 0.65f); };
    for (const float x : {-3.3f, 3.3f}) {
        Obj& p = c.s.add(Kind::Pole, {x, -1.75f, 0.2f}, Pi * 0.5f);
        p.center = {0.0f, 2.1f, 0.0f};
    }
    Obj& line = c.s.chain({{-3.3f, 2.25f, 0.2f}, {-1.6f, 2.13f, 0.2f}, {0.0f, 2.08f, 0.2f}, {1.6f, 2.13f, 0.2f}, {3.3f, 2.25f, 0.2f}},
                          0.018f, 0.018f);
    line.col = {rgb(0x222222), rgb(0x222222), rgb(0x222222)};
    const float wind = 0.55f + 0.45f * std::sin(c.t * 1.9f) + 0.5f * drum(c.t, 0.4f);
    const std::array<V3, 4> cloth = {rgb(0xd8d4c8), rgb(0xff7a18), rgb(0x9ab8c0), rgb(0xe8c8c8)};
    for (int i = 0; i < 4; ++i) {
        V3 at{-2.35f + 1.45f * static_cast<float>(i), 2.10f, 0.2f};
        const float gone = i == 1 ? std::max(0.0f, c.t - 80.88f) : 0.0f;
        Obj& s = c.s.add(Kind::Sheet, at + V3{1.2f * gone * gone, 0.9f * gone + 0.4f * gone * gone, 1.0f * gone}, Pi);
        s.rot = euler(Pi + 0.6f * gone, 0.3f * std::sin(gone * 5.0f), 0.9f * std::sin(gone * 3.0f));
        s.p[0] = i == 2 ? 0.42f : 0.58f;
        s.p[1] = i == 2 ? 0.75f : 1.15f;
        s.p[2] = -wind * (0.6f + 0.25f * hashi(i, 4)) * mixf(1.0f, 0.15f, ramp(c.t, 81.3f, 82.4f));
        s.p[3] = c.t + static_cast<float>(i);
        s.p[4] = i == 2 ? 6.0f : 0.0f;
        s.col = {cloth[static_cast<size_t>(i)], rgb(0x4a7888), V3{}};
        s.radius = 1.9f;
    }
    Obj& d = c.s.add(Kind::Dog, {0.15f, 0.0f, -0.35f}, Pi - 0.55f, 0.95f);
    d.p[0] = pop(c.t, 82.31f, 0.7f);
    d.p[2] = 0.30f * ramp(c.t, 81.4f, 81.9f) + 0.06f * std::sin(c.t * 2.0f);
    d.col = {rgb(0xc89858), rgb(0x5a3218), V3{}};
    c.render();
    for (int i = 0; i < 26; ++i) {  // leaves on the wind
        const float ph = fract(hashi(i, 15) + c.t * 0.45f);
        c.s.dot3(c.img, {-4.0f + 8.0f * ph, 0.4f + 2.6f * hashi(i, 16) + 0.3f * std::sin(ph * 9.0f), -0.8f + hashi(i, 17)}, 0.035f,
                 rgb(0xd87828), warm);
    }
}

// 1:23 A square seen from above: men stand as the hours of a sundial. The
// shadow goes round and there is nobody where it has been.
void sundial(Ctx& c)
{
    const float turn = 0.10f + 1.02f * ss(83.7f, 88.4f, c.t);  // rounds
    const float a = turn * Tau;
    c.s.look = damp();
    auto& l = c.s.look;
    l.light_dir = {std::cos(a + Pi), 0.52f, std::sin(a + Pi)};
    l.key = {1.25f, 1.05f, 0.80f};
    l.amb_up = {0.16f, 0.22f, 0.27f};
    l.fog = 0.0f;
    c.s.cam.pos = {0.0f, 9.0f - 0.35f * c.u, -4.6f};
    c.s.cam.target = {0.0f, 0.0f, -0.15f};
    c.s.cam.fov = 0.82f;
    c.s.cam.roll = -0.05f * c.u;
    c.s.ground_mat = [](V3 p, float) {
        Surface s;
        const float r = std::hypot(p.x, p.z), ang = std::atan2(p.z, p.x) / Tau;
        const bool tile = (static_cast<int>(std::floor(r * 1.6f)) + static_cast<int>(std::floor(fract(ang) * 24.0f))) % 2 == 0;
        s.albedo = tile ? rgb(0xa89880) : rgb(0x857868);
        if (std::fabs(r - 3.55f) < 0.07f || std::fabs(r - 1.55f) < 0.05f)
            s.albedo = rgb(0x4a2f2a);
        if (r > 4.2f)
            s.albedo = lawn(p, 0.6f).albedo;
        return s;
    };
    Obj& g = c.s.add(Kind::Slab, {0.0f, 1.3f, 0.0f}, -a);
    g.p = {0.16f, 1.35f, 0.10f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    g.radius = 1.45f;
    g.col[0] = rgb(0x8a3a28);
    for (int i = 0; i < 12; ++i) {
        const float slot = static_cast<float>(i) / 12.0f;
        const float passed = turn - (slot + (slot < 0.08f ? 1.0f : 0.0f));
        const float gone = ss(0.0f, 0.10f, passed);
        const V3 at{std::cos(slot * Tau) * 2.75f, 0.0f, std::sin(slot * Tau) * 2.75f};
        if (gone < 1.0f) {
            Pose p = stand(c.t, slot);
            p.head_pitch = 0.5f * gone;
            p.crouch = 0.6f * gone;
            Obj& o = i == 6 ? hero(c, at, 0.0f, p) : neighbor(c, i * 2 + 1, at + V3{0.0f, -1.3f * gone, 0.0f}, 0.0f, p);
            o.rot = euler(Pi * 0.5f - slot * Tau + Pi);
            o.scale = 1.05f;
        }
        if (passed > 0.0f && passed < 0.4f)
            g.shadow = true;
    }
    c.render();
    for (int i = 0; i < 12; ++i) {
        const float slot = static_cast<float>(i) / 12.0f;
        const float passed = turn - (slot + (slot < 0.08f ? 1.0f : 0.0f));
        if (passed > 0.0f)
            dust(c, {std::cos(slot * Tau) * 2.75f, 0.7f, std::sin(slot * Tau) * 2.75f}, passed * 5.0f, 34, 1.1f, V3{0.55f, 0.45f, 0.36f},
                 0.06f);
    }
}

// 1:28 A snake with no end winds through the gardens towards us.
void long_snake(Ctx& c)
{
    c.s.look = damp();
    c.s.look.fog = 0.022f;
    c.s.look.key = c.s.look.key * 1.5f;
    c.s.cam.pos = mix({3.2f, 8.5f, -5.0f}, {0.7f, 2.3f, -7.0f}, ramp(c.t, 88.2f, 91.6f));
    c.s.cam.target = mix({0.0f, 0.0f, 12.0f}, {0.1f, 1.15f, 0.0f}, ramp(c.t, 88.4f, 91.5f));
    c.s.cam.fov = 1.05f;
    c.s.ground_mat = [](V3 p, float d) { return street(p, d, 0.7f, 0.7f); };
    Town w;
    w.rows = 6;
    w.z0 = 1.0f;
    w.tint = 0.6f;
    w.windows = 0.8f;
    w.props = false;
    w.trees = false;
    w.side = 5.0f;
    town(c, w);
    const float head = 32.0f + 23.0f * ss(88.2f, 91.7f, c.t) + 0.25f * std::sin(c.t * 5.0f);
    const float rear = pop(c.t, 91.43f, 0.5f), gulp = ss(92.35f, 93.2f, c.t);
    const auto path = [&](float s) {
        const float z = 34.0f - s * 0.66f;
        const float near_head = sat(1.0f - (head - s) / 2.6f);
        V3 p{7.3f * std::sin(z * 0.523f + 0.9f), 0.40f, z};
        const float settle = ss(3.5f, -1.0f, z);
        p.x = mixf(p.x, 0.1f, settle);
        p.y += near_head * near_head * (1.15f * rear) + 0.05f * std::sin(s * 2.0f + c.t * 3.0f);
        p.z -= near_head * near_head * (0.6f * rear + 3.6f * gulp);
        return p;
    };
    snake(c, path, head, 46.0f, 0.42f, 0.12f + 0.25f * voice(c.t) + 0.95f * gulp, false);
    c.render();
    rain(c, 9.0f * c.t, 0.3f, {0.16f, 0.24f, 0.28f}, 0.4f);
    fade(c.img, {0.0f, 0.0f, 0.0f}, ss(92.95f, 93.25f, c.t));
}

// 1:33 His shoes; the puddle keeps the sky.
void shoes(Ctx& c)
{
    c.s.look = damp();
    c.s.look.sky_low = rgb(0x9ab0b0);
    const float ph = quarters(c.t);
    c.s.cam.pos = {0.75f, 0.30f, -1.45f};
    c.s.cam.target = {0.05f, 0.24f, 0.0f};
    c.s.cam.fov = 0.95f;
    const float run = ph * 0.72f;
    c.s.ground_mat = [=](V3 p, float d) {
        Surface s = street({p.x + 0.9f, 0.0f, p.z - run}, d, 1.0f, 0.8f);
        const float r = std::hypot(p.x, p.z + 0.1f);
        const float k = fract(ph);
        const float wave = std::sin((r - k * 2.4f) * 16.0f) * std::exp(-std::fabs(r - k * 2.4f) * 3.0f) * (1.0f - k);
        if (r > 0.01f)
            s.bump += V3{p.x / r, 0.0f, p.z / r} * (0.22f * wave);
        return s;
    };
    Obj& h = hero(c, {0.0f, 0.0f, 0.0f}, Pi, walk(ph, 0.62f));
    umbrella(c, h.world(h.rig.hand[1]) + V3{0.0f, 0.02f, 0.0f}, {0.05f, -1.0f, -0.05f}, 0.0f, 0.0f, 0.70f);
    Obj& l = c.s.add(Kind::Lamp, {-1.6f, 0.0f, 3.2f}, 1.0f);
    l.p[0] = 1.6f;
    c.render();
    // Splash on the step
    for (const float at : {93.55f, 94.12f, 95.28f}) {
        const float age = c.t - at;
        if (age < 0.0f || age > 0.6f)
            continue;
        for (int i = 0; i < 26; ++i) {
            const float a = hashi(i, 41) * Tau, v = 0.7f + 1.0f * hashi(i, 42);
            c.s.dot3(c.img,
                     {std::cos(a) * v * age * 0.9f, 0.03f + (2.0f * hashi(i, 43) + 0.8f) * age - 4.6f * age * age,
                      -0.1f + std::sin(a) * v * age * 0.7f},
                     0.025f, {0.45f, 0.60f, 0.65f});
        }
    }
}

// 1:35 The whole street asleep on its feet, in step.
void sleepwalkers(Ctx& c)
{
    c.s.look = damp();
    c.s.look.fog = 0.075f;
    const float ph = quarters(c.t);
    const float x = ph * 0.75f;
    c.s.cam.pos = {0.6f, 1.15f, -3.5f};
    c.s.cam.target = {-0.1f, 1.08f, 0.0f};
    c.s.cam.fov = 0.98f;
    c.s.ground_mat = [=](V3 p, float d) { return street({p.z - 0.6f, 0.0f, p.x + x}, d, 0.95f, 0.85f); };
    for (int i = 0; i < 7; ++i) {
        const bool him = i == 3;
        Pose p = walk(ph + 0.0f, 0.42f);
        if (!him) {
            p.arm = {1.5f + 0.06f * std::sin(ph * Pi), 1.5f - 0.06f * std::sin(ph * Pi)};
            p.elbow = {0.1f, 0.1f};
        }
        p.head_pitch = 0.18f;
        p.head_roll = 0.10f * std::sin(ph * Pi + static_cast<float>(i));
        const V3 at{-2.9f + 0.98f * static_cast<float>(i), 0.0f, i % 2 ? 0.0f : 1.1f};
        Obj& o = him ? hero(c, at, Pi * 0.5f + 0.35f, p) : neighbor(c, i + 1, at, Pi * 0.5f + 0.35f, p);
        o.p[3] = 0.1f;  // lids shut
        o.p[1] = 0.45f;
        if (him)
            umbrella(c, o.world(o.rig.hand[0]), {0.2f, -1.0f, 0.0f}, 0.0f, 0.0f, 0.72f);
    }
    for (int i = 0; i < 3; ++i) {
        const float lx = -6.0f + 5.0f * static_cast<float>(i) - fract(x / 5.0f) * 5.0f + 3.0f;
        Obj& l = c.s.add(Kind::Lamp, {lx, 0.0f, 3.0f}, Pi);
        l.p[0] = 1.8f;
    }
    c.render();
    for (int i = 0; i < 16; ++i) {
        const float fx = fract(hashi(i, 44) - x * 0.06f) * 9.0f - 4.5f;
        c.s.puff(c.img, {fx, 0.35f + 0.5f * hashi(i, 45), -1.2f + 3.0f * hashi(i, 46)}, 0.9f, rgb(0x6f9498), 0.30f);
    }
}

// 1:38 What he prays to keep: a boy, a swing, a red balloon, no mask.
void swing(Ctx& c)
{
    c.s.look = day(0.55f);
    auto& l = c.s.look;
    l.sun_dir = {-0.35f, 0.22f, 1.0f};
    l.light_dir = {-0.55f, 0.5f, -0.35f};
    l.sun_radius = 0.16f;
    l.sky_top = rgb(0xc8783a);
    l.sky_low = rgb(0xffc070);
    l.fog_col = rgb(0xe8a058);
    l.fog = 0.02f;
    l.rim = {1.5f, 0.9f, 0.35f};
    l.vignette = 0.55f;
    c.s.cam.pos = {1.8f - 0.12f * c.u, 1.0f, -3.7f + 0.12f * c.u};
    c.s.cam.target = {0.0f, 1.40f, 0.0f};
    c.s.cam.fov = 0.92f;
    c.s.ground_mat = [](V3 p, float) {
        Surface s = lawn(p, 0.0f);
        s.albedo = mix(s.albedo, rgb(0xc8a030), 0.45f);
        return s;
    };
    const float a = 0.75f * std::sin(quarters(c.t) * Pi);
    Obj& sw = c.s.add(Kind::Swing, {0.0f, 0.0f, 0.0f}, Pi);
    sw.p[0] = a;
    sw.col[0] = rgb(0xc8483a);
    const float s = std::sin(a), cs = std::cos(a);
    const V3 seat = sw.world({0.0f, 2.6f - 2.05f * cs, 2.05f * s});
    Pose p;
    const float kick_leg = 0.5f * std::cos(quarters(c.t) * Pi);
    p.leg = {1.45f + 0.15f * kick_leg, 1.45f + 0.15f * kick_leg};
    p.knee = {0.9f - kick_leg * 1.3f, 0.9f - kick_leg * 1.3f};
    p.arm = {2.35f, 2.35f};
    p.spread = {0.18f, 0.18f};
    p.elbow = {0.35f, 0.35f};
    p.lean = -0.15f * kick_leg;
    Obj& kid = c.s.person(seat, Pi, p, false, 0.80f);
    kid.rot = euler(Pi, -a);
    kid.pos = seat - kid.rot.to_world({0.0f, 0.74f * 0.80f, 0.0f});
    kid.p[0] = FaceReal;
    kid.p[1] = 1.0f;
    kid.p[3] = 1.0f;
    kid.col = {rgb(0xf4e8d0), rgb(0x3a68a8), rgb(0x2a160c)};
    // The balloon leaves his hand at the last word
    const float gone = std::max(0.0f, c.t - 100.69f);
    const V3 hand = kid.world(kid.rig.hand[1]);
    const V3 held = hand + V3{0.18f - 0.25f * s, 0.95f, -0.15f};
    Obj& b = c.s.add(Kind::Balloon, held + V3{0.35f * gone, 1.1f * gone * gone + 0.3f * gone, 0.0f}, 0.0f, 0.85f);
    b.p[0] = c.t * 3.0f;
    b.col[0] = rgb(0xe8101c);
    b.glow = 0.15f;
    Obj& t = c.s.add(Kind::Tree, {-2.7f, 0.0f, 2.6f}, 0.0f, 1.7f);
    t.col[0] = rgb(0xe09a30);
    t.col[1] = rgb(0x5a3420);
    c.render();
    for (int i = 0; i < 22; ++i) {
        const float ph = fract(hashi(i, 47) + c.t * 0.10f);
        c.s.dot3(
            c.img,
            {-3.0f + 6.0f * hashi(i, 48) + 0.5f * std::sin(ph * 9.0f), 0.2f + 3.0f * hashi(i, 49) + 0.4f * ph, -1.5f + 2.0f * hashi(i, 50)},
            0.025f, V3{0.9f, 0.6f, 0.2f} * std::sin(ph * Pi));
    }
}

void cloud(Ctx& c, V3 at, float size, V3 col, int seed)
{
    for (int i = 0; i < 6; ++i) {
        Obj& b =
            c.s.add(Kind::Ball,
                    at + V3{(hashi(i, seed) - 0.5f) * 2.4f, (hashi(i, seed, 1) - 0.5f) * 0.5f, (hashi(i, seed, 2) - 0.5f) * 1.0f} * size,
                    0.0f, size * (0.45f + 0.35f * hashi(i, seed, 3)));
        b.p[0] = 0.72f;
        b.col[0] = col;
        b.shadow = false;
    }
}

// 1:42 The balloon goes up, through the clouds, into the light.
void ascent(Ctx& c)
{
    c.s.look = day(0.0f);
    auto& l = c.s.look;
    l.sun_dir = {0.0f, 0.85f, 0.6f};
    l.light_dir = {0.3f, 0.8f, -0.4f};
    l.sun_radius = 0.22f;
    l.sky_top = rgb(0x1a62c0);
    l.sky_low = rgb(0xe88858);
    l.sky_down = rgb(0xb04a50);
    l.key = {1.5f, 1.2f, 0.8f};
    l.amb_up = {0.42f, 0.40f, 0.45f};
    l.amb_down = {0.55f, 0.25f, 0.22f};
    l.clouds = 0.0f;
    c.s.ground = false;
    const float up = 1.8f * c.u + 1.2f * c.u * c.u;
    c.s.cam.pos = {0.0f, up - 1.7f, -4.6f};
    c.s.cam.target = {0.0f, up + 0.35f + 0.4f * ramp(c.t, 103.0f, 104.0f), 0.0f};
    c.s.cam.fov = 0.95f;
    Obj& b = c.s.add(Kind::Balloon, {0.25f * std::sin(c.t * 2.2f), up, 0.0f}, 0.0f, 1.25f);
    b.rot = euler(0.0f, 0.0f, 0.14f * std::sin(c.t * 2.2f + 1.0f));
    b.p[0] = c.t * 3.0f;
    b.col[0] = rgb(0xe8101c);
    b.glow = 0.15f;
    for (int i = 0; i < 7; ++i)
        cloud(c, {(i % 2 ? 1.0f : -1.0f) * (1.7f + 1.3f * hashi(i, 7)), 1.2f + 1.45f * static_cast<float>(i), 1.4f + 1.6f * hashi(i, 8)},
              0.95f, {1.0f, 0.90f, 0.80f}, 200 + i);
    c.render();
    // Shafts of light, wider on the second word
    const float ray = 0.35f + 0.9f * ramp(c.t, 102.1f, 103.5f);
    for (int y = 0; y < Size; ++y)
        for (int x = 0; x < Size; ++x) {
            const float dx = static_cast<float>(x) - 63.5f, dy = static_cast<float>(y) + 14.0f;
            const float a = std::atan2(dx, dy);
            const float k = ss(0.45f, 0.75f, vnoise({a * 7.0f, c.t * 0.3f, 0.0f})) * std::exp(-dy / 90.0f);
            c.img.at(x, y) += V3{0.75f, 0.55f, 0.22f} * (k * ray);
        }
    fade(c.img, {1.9f, 1.6f, 1.0f}, ss(103.7f, 104.08f, c.t));
}

// 1:44 It bursts. The ground is open and red underneath.
void below(Ctx& c)
{
    c.s.look = {};
    auto& l = c.s.look;
    l.time = c.t;
    l.mode = SkyMode::Plain;
    l.sky_top = rgb(0x12060c);
    l.sky_low = rgb(0x8a1c10);
    l.fog_col = rgb(0x6a140c);
    l.fog = 0.05f;
    l.cloud_col = rgb(0x4a0c10);
    l.clouds = 0.9f;
    l.light_dir = {0.3f, 0.5f, -0.6f};
    l.key = {0.35f, 0.12f, 0.10f};
    l.amb_up = {0.10f, 0.04f, 0.06f};
    l.amb_down = V3{1.1f, 0.25f, 0.05f} * (0.8f + 0.5f * drum(c.t));
    l.rim = {1.2f, 0.25f, 0.05f};
    const float fall = 1.0f - pop(c.t, 104.1f, 0.6f);
    c.s.cam.pos = {0.0f, 1.0f + 7.0f * fall, -4.6f};
    c.s.cam.target = {0.0f, 1.0f - 1.0f * fall, 0.5f};
    c.s.cam.fov = 1.05f;
    shake(c, 0.10f * drum(c.t) + 0.03f);
    const float open = 0.25f + 0.75f * ramp(c.t, 104.1f, 105.4f);
    const float glow = 0.75f + 0.6f * drum(c.t);
    c.s.ground_mat = [=](V3 p, float) {
        Surface s = street(p, 0.0f, 0.0f, 0.9f);
        // Distance to the nearest crack: edges between jittered cells
        float d1 = 9.0f, d2 = 9.0f;
        const float gx = std::floor(p.x * 0.7f), gz = std::floor(p.z * 0.7f);
        for (int i = -1; i <= 1; ++i)
            for (int j = -1; j <= 1; ++j) {
                const int cx = static_cast<int>(gx) + i, cz = static_cast<int>(gz) + j;
                const float d = std::hypot(static_cast<float>(cx) + hashi(cx, cz, 1) - p.x * 0.7f,
                                           static_cast<float>(cz) + hashi(cx, cz, 2) - p.z * 0.7f);
                if (d < d1) {
                    d2 = d1;
                    d1 = d;
                }
                else {
                    d2 = std::min(d2, d);
                }
            }
        const float crack = ss(0.20f * open, 0.05f * open, d2 - d1);
        s.albedo = s.albedo * 0.35f;
        s.emission = mix(V3{}, V3{2.6f, 0.62f, 0.05f}, crack) * (glow * (0.7f + 0.6f * vnoise({p.x * 2.0f, c.t * 2.0f, p.z * 2.0f})));
        return s;
    };
    Town w;
    w.rows = 3;
    w.z0 = 1.5f;
    w.side = 4.4f;
    w.props = false;
    w.trees = false;
    w.tint = 0.7f;
    w.windows = 1.4f;
    w.each = [&](Obj& h, int id) {
        const float k = pop(c.t, 104.46f + 0.28f * static_cast<float>(id % 5), 0.7f);
        h.rot = euler(std::atan2(h.rot.z.x, h.rot.z.z), 0.22f * k * (hashi(id, 1) - 0.3f), 0.45f * k * (hashi(id, 2) - 0.5f));
        h.pos.y = -0.75f * k * hashi(id, 5);
    };
    town(c, w);
    // Rags of the balloon
    const float since_pop = c.t - 104.1f;
    c.render();
    for (int i = 0; i < 14; ++i) {
        const V3 d = norm({hashi(i, 11) - 0.5f, hashi(i, 12) - 0.3f, hashi(i, 13) - 0.5f});
        c.s.dot3(c.img,
                 V3{0.0f, 2.2f, -1.5f} + d * (2.2f * (1.0f - std::exp(-since_pop * 3.0f))) - V3{0.0f, 1.2f * since_pop * since_pop, 0.0f},
                 0.09f, rgb(0xff1822), 1.0f);
    }
    for (int i = 0; i < 46; ++i) {
        const float ph = fract(hashi(i, 14) + c.t * (0.3f + 0.4f * hashi(i, 15)));
        c.s.dot3(c.img, {-4.0f + 8.0f * hashi(i, 16) + 0.3f * std::sin(ph * 8.0f), 3.6f * ph, -2.0f + 5.0f * hashi(i, 17)}, 0.035f,
                 V3{2.2f, 0.7f, 0.1f} * (1.0f - ph));
    }
    ripple(c.img, 0.5f, 0.25f, c.t * 10.0f);
}

constexpr float WireZ = 0.0f;
/// Birds on the wires. gone(i): seconds since bird i flew, or negative.
void wires(Ctx& c, const std::function<float(int)>& gone, V3 to)
{
    for (const float x : {-4.4f, 4.4f}) {
        Obj& p = c.s.add(Kind::Pole, {x, 0.0f, WireZ});
        (void)p;
    }
    for (int w = 0; w < 4; ++w) {
        const float y = 3.95f - 0.42f * static_cast<float>(w);
        std::vector<V3> pts;
        for (int i = 0; i <= 8; ++i) {
            const float k = static_cast<float>(i) / 8.0f;
            pts.push_back({-4.4f + 8.8f * k, y - 0.42f * 4.0f * k * (1.0f - k), WireZ});
        }
        Obj& o = c.s.chain(pts, 0.022f, 0.022f);
        o.col = {rgb(0x101418), rgb(0x101418), rgb(0x101418)};
    }
    for (int i = 0; i < 9; ++i) {
        const int w = (i * 5 + 2) % 4;
        const float x = -2.35f + 0.6f * static_cast<float>(i);
        const float k = (x + 4.4f) / 8.8f;
        const V3 sit{x, 3.95f - 0.42f * static_cast<float>(w) - 1.68f * k * (1.0f - k), WireZ - 0.02f};
        const float g = gone(i);
        const float sing = voice(c.t) * (0.4f + 0.6f * std::fabs(std::sin(c.t * 6.0f + static_cast<float>(i) * 1.3f)));
        V3 at = sit + V3{0.0f, 0.10f * pulse(c.t, 6.0f) * (i % 2 ? 1.0f : 0.4f), 0.0f};
        if (g > 0.0f)
            at = sit + (to - sit) * std::min(1.0f, 0.16f * g + 0.30f * g * g) +
                 V3{0.25f * std::sin(g * 6.0f), 0.0f, -0.6f * std::sin(std::min(g, 1.5f) * 2.0f)};
        if (g > 1.7f)
            continue;
        Obj& b = c.s.add(Kind::Bird, at, Pi + (i % 2 ? 0.5f : -0.5f), 1.5f);
        b.p[0] = 0.9f * std::sin(c.t * 24.0f + static_cast<float>(i));
        b.p[1] = g > 0.0f ? 0.0f : sing;
        b.p[2] = g > 0.0f ? 1.0f : 0.0f;
        const std::array<V3, 3> cols = {rgb(0xf0c040), rgb(0xe86a4a), rgb(0x68b0c8)};
        b.col[0] = i == 4 ? rgb(0xf02028) : cols[static_cast<size_t>(i % 3)];
        b.col[1] = b.col[0] * 0.6f;
    }
}

// 1:46 A choir on the telephone wires, going one by one until one is left.
void choir(Ctx& c)
{
    c.s.look = damp();
    auto& l = c.s.look;
    l.sky_low = rgb(0xc89a80);
    l.sky_top = rgb(0x3f6474);
    l.fog = 0.01f;
    l.light_dir = {0.4f, 0.5f, -0.7f};
    l.key = {0.85f, 0.70f, 0.55f};
    l.cloud_col = rgb(0xd8a890);
    c.s.cam.pos = {-0.3f + 0.10f * c.u, 2.35f, -4.6f + 0.35f * c.u};
    c.s.cam.target = {0.05f, 2.95f, 0.0f};
    c.s.cam.fov = 0.86f;
    c.s.ground_mat = [](V3 p, float d) { return street(p, d, 0.6f, 0.7f); };
    constexpr std::array<float, 9> Leave = {107.05f, 107.95f, 108.40f, 109.12f, 999.0f, 109.47f, 108.85f, 109.70f, 107.45f};
    wires(c, [&](int i) { return c.t - Leave[static_cast<size_t>(i)]; }, {5.0f, 8.5f, 3.0f});
    c.render();
}

// 1:50 The last one sings to the end of its breath, and the sky takes it.
void last_bird(Ctx& c)
{
    c.s.look = eclipse(c.t);
    auto& l = c.s.look;
    const float in = ramp(c.t, 110.5f, 113.0f);
    l.sun_dir = {0.0f, 0.62f, 1.0f};
    l.sun_radius = 0.02f + 0.30f * in * in;
    l.corona *= 0.4f + 0.6f * in;
    l.light_dir = {0.0f, 0.4f, -0.4f};
    l.key = mix({0.85f, 0.70f, 0.55f}, l.key, in);
    c.s.cam.pos = {0.0f, 2.35f, -3.4f};
    c.s.cam.target = {0.0f, 3.15f + 0.25f * in, 0.0f};
    c.s.cam.fov = 0.86f;
    shake(c, 0.09f * drum(c.t) * in);
    c.s.ground_mat = [](V3 p, float d) { return street(p, d, 0.6f, 0.5f); };
    wires(c, [&](int i) { return i == 4 ? c.t - 112.02f : 99.0f; }, c.s.cam.pos + V3{0.0f, 7.0f, 11.0f});
    c.render();
}

// ---- second refrain --------------------------------------------------------

// 1:53 Bigger. They all stand under it and raise their arms on the word.
void congregation(Ctx& c)
{
    c.s.look = eclipse(c.t);
    auto& l = c.s.look;
    l.sun_dir = {0.0f, 0.44f, 1.0f};
    l.sun_radius = 0.30f + 0.05f * pop(c.t, 114.66f, 0.5f) + 0.04f * pop(c.t, 116.66f, 0.5f);
    c.s.cam.pos = {0.0f, 1.55f - 0.08f * c.u, -5.2f + 0.25f * c.u};
    c.s.cam.target = {0.0f, 1.95f, 1.0f};
    c.s.cam.fov = 1.12f;
    c.s.ground_mat = [](V3 p, float d) { return street(p, d, 0.7f, 0.3f); };
    Town w;
    w.rows = 2;
    w.z0 = 2.0f;
    w.windows = 1.0f;
    w.props = false;
    w.trees = false;
    town(c, w);
    int n = 0;
    for (int row = 0; row < 3; ++row)
        for (int i = 0; i < 5 - row % 2; ++i) {
            const float x = (static_cast<float>(i) - 0.5f * static_cast<float>(4 - row % 2)) * 1.0f;
            const float up = pop(c.t, 116.66f + 0.05f * static_cast<float>(row), 0.45f);
            Pose p = stand(c.t, static_cast<float>(n));
            p.head_pitch = -0.45f;
            p.arm = {2.75f * up, 2.75f * up};
            p.spread = {0.40f, 0.40f};
            p.elbow = {0.15f, 0.15f};
            p.crouch = 0.05f * pulse(c.t);
            const V3 at{x, 0.0f, -1.5f + 1.25f * static_cast<float>(row)};
            if (row == 0 && i == 2) {
                Obj& h = hero(c, at, 0.0f, stand(c.t, 0.0f));
                umbrella(c, h.world(h.rig.hand[1]), {0.05f, -1.0f, 0.1f}, 0.0f, 0.0f, 0.72f);
            }
            else {
                neighbor(c, n, at, 0.0f, p);
            }
            ++n;
        }
    c.render();
    rain(c, 10.0f * c.t, 0.5f, {0.40f, 0.26f, 0.36f}, 0.45f);
}

// 1:58 The rain turns and takes the masks along. Nobody is behind them.
void unmasked(Ctx& c)
{
    c.s.look = eclipse(c.t);
    auto& l = c.s.look;
    l.sun_dir = {0.35f, 0.75f, -0.6f};
    l.light_dir = {0.35f, 0.65f, -0.75f};
    l.mode = SkyMode::Hole;
    l.key = l.key * 1.15f;
    c.s.cam.pos = {0.0f, 1.42f + 0.25f * ramp(c.t, 121.2f, 122.3f), -2.75f};
    c.s.cam.target = {0.0f, 1.50f + 0.55f * ramp(c.t, 121.2f, 122.3f), 0.0f};
    c.s.cam.fov = 0.92f;
    c.s.ground_mat = [](V3 p, float d) { return street(p, d, 0.7f, 0.3f); };
    constexpr std::array<float, 5> Off = {120.42f, 119.29f, 119.97f, 121.02f, 121.31f};
    for (int i = 0; i < 5; ++i) {
        const float off = std::max(0.0f, c.t - Off[static_cast<size_t>(i)]);
        const float loose = ss(Off[static_cast<size_t>(i)] - 0.5f, Off[static_cast<size_t>(i)], c.t);
        Pose p = stand(c.t, static_cast<float>(i));
        p.head_pitch = off > 0.0f ? -0.35f * std::exp(-off * 3.0f) - 0.10f : 0.12f * loose * std::sin(c.t * 40.0f);
        p.arm = {0.3f * loose, 0.3f * loose};
        const V3 at{-1.7f + 0.85f * static_cast<float>(i), 0.0f, i % 2 ? 0.45f : 0.0f};
        Obj& o = neighbor(c, i, at, Pi, p, off > 0.0f ? FaceVoid : FaceMask);
        o.p[4] = off > 0.0f ? 1.2f + 1.2f * drum(c.t) : 0.0f;
        o.p[1] = 1.0f;
        const V3 head = o.world(o.rig.head);
        if (off > 0.0f && off < 2.4f) {
            Obj& m = c.s.add(
                Kind::Mask,
                head + V3{0.25f * std::sin(off * 3.0f + static_cast<float>(i)), 0.25f * off + 1.0f * off * off, -0.35f - 0.5f * off}, Pi);
            m.rot = euler(Pi + 0.6f * std::sin(off * 2.0f), 0.8f * off, 0.7f * std::sin(off * 3.0f));
        }
    }
    for (int i = 0; i < 3; ++i) {
        Obj& h = c.s.add(Kind::House, {-4.2f + 4.2f * static_cast<float>(i), 0.0f, 5.5f}, Pi);
        h.col = {candy(i + 1, 0), candy(i + 1, 1), candy(i + 1, 2)};
        h.p[0] = 1.2f;
    }
    c.render();
    rain(c, -12.0f * c.u, 0.8f, {0.55f, 0.40f, 0.48f}, 0.5f);
}

// 2:02 He holds his own on with both hands.
void holds_on(Ctx& c)
{
    c.s.look = eclipse(c.t);
    auto& l = c.s.look;
    l.sun_dir = {0.0f, 0.10f, 1.0f};
    l.sun_radius = 0.44f + 0.05f * pop(c.t, 123.82f, 0.5f);
    l.light_dir = {0.5f, 0.55f, -0.65f};
    c.s.ground = false;
    const float lift = 0.5f + 0.5f * std::sin(c.t * 7.0f);
    c.s.cam.pos = {0.10f * std::sin(c.t * 0.8f), 1.40f, -1.95f + 0.06f * c.u};
    c.s.cam.target = {0.0f, 1.42f, 0.0f};
    c.s.cam.fov = 0.80f;
    shake(c, 0.05f * drum(c.t));
    Pose p = stand(c.t, 1.0f);
    p.arm = {1.62f, 1.62f};
    p.spread = {0.95f, 0.95f};
    p.elbow = {1.45f + 0.10f * lift, 1.45f + 0.10f * lift};
    p.fold = {1.16f, 1.16f};
    p.head_pitch = -0.10f - 0.08f * lift;
    p.head_roll = 0.10f * std::sin(c.t * 3.0f);
    Obj& h = hero(c, {0.0f, 0.0f, 0.0f}, Pi, p, FaceReal);
    h.p[3] = 1.0f;
    h.p[2] = 0.4f;
    const V3 head = h.world(h.rig.head);
    const M3 rot = h.rig.head_rot;
    const float gap = 0.05f + 0.10f * pop(c.t, 124.98f, 0.3f) * lift + 0.10f * pop(c.t, 125.78f, 0.3f) * lift;
    Obj& m = c.s.add(Kind::Mask, head + V3{0.0f, gap * 1.2f, -gap}, Pi);
    m.rot = {h.rot.to_world(rot.x), h.rot.to_world(rot.y), h.rot.to_world(rot.z)};
    m.p[1] = 0.2f - 0.9f * ramp(c.t, 124.9f, 125.9f);
    m.p[3] = 1.15f;
    m.p[4] = 0.8f;
    c.render();
    for (int i = 0; i < 60; ++i) {
        const float ph = fract(hashi(i, 18) + c.t * (0.9f + 0.5f * hashi(i, 19)));
        const V3 a{-1.6f + 3.2f * hashi(i, 20), -0.2f + 3.2f * ph, -0.6f + 1.8f * hashi(i, 21)};
        c.s.streak(c.img, a, a + V3{0.0f, 0.22f, 0.05f}, {0.55f, 0.38f, 0.45f}, 0.3f);
    }
}

// 2:07 Feet off the ground, arms out, row upon row.
void taken_up(Ctx& c)
{
    c.s.look = eclipse(c.t);
    auto& l = c.s.look;
    l.sun_dir = {0.0f, 1.0f, 0.62f};
    l.sun_radius = 0.30f + 0.10f * ramp(c.t, 128.0f, 131.0f);
    c.s.cam.pos = {0.0f, 0.4f, -3.8f};
    c.s.cam.target = {0.0f, 2.6f + 1.1f * c.k(), 0.0f};
    c.s.cam.fov = 1.25f;
    c.s.cam.roll = 0.10f * std::sin(c.t * 0.7f);
    c.s.ground_mat = [](V3 p, float d) { return street(p, d, 0.7f, 0.3f); };
    for (int i = 0; i < 12; ++i) {
        const float leave = 126.4f + 0.36f * static_cast<float>(i);
        const float age = std::max(0.0f, c.t - leave);
        const float y = 0.42f * age * age + 0.25f * age;
        if (y > 14.0f)
            continue;
        const float side = i % 2 ? 1.0f : -1.0f;
        const float x = side * (0.75f + 1.5f * hashi(i, 22)) / (1.0f + 0.05f * y);
        Obj& n = neighbor(c, i, {x, y, -0.8f + 0.42f * static_cast<float>(i % 6) + 0.55f * y}, 0.5f * std::sin(age + static_cast<float>(i)),
                          age > 0.0f ? float_pose(c.t, hashi(i, 23)) : stand(c.t, 0.0f), FaceVoid);
        n.shadow = false;
        n.p[4] = 1.5f;
    }
    Town w;
    w.rows = 2;
    w.z0 = 2.0f;
    w.windows = 1.0f;
    w.props = false;
    town(c, w);
    c.render();
    rain(c, -13.0f * c.u, 0.6f, {0.45f, 0.32f, 0.40f}, 0.55f);
}

// 2:11 A house pulls its roots out of the lawn.
void house_leaves(Ctx& c)
{
    c.s.look = eclipse(c.t);
    auto& l = c.s.look;
    l.sun_dir = {-0.42f, 0.70f, 1.0f};
    l.sun_radius = 0.26f;
    l.light_dir = {-0.35f, 0.8f, -0.25f};
    const float strain = ss(131.7f, 132.8f, c.t), tear = std::max(0.0f, c.t - 132.82f);
    const float y = 0.10f * strain * std::fabs(std::sin(c.t * 23.0f)) + 0.45f * tear + 0.17f * tear * tear;
    c.s.cam.pos = {0.6f, 0.85f, -5.6f};
    c.s.cam.target = {0.0f, 1.55f + 0.62f * y, 0.0f};
    c.s.cam.fov = 1.05f;
    shake(c, 0.16f * drum(c.t) * strain + 0.12f * hit(c.t, 132.82f, 0.5f));
    c.s.ground_mat = [=](V3 p, float) {
        Surface s = lawn({p.z, 0.0f, p.x}, 0.2f);
        const float hole = std::hypot(p.x / 1.75f, (p.z - 0.6f) / 1.4f);
        if (hole < 1.0f && strain > 0.3f)
            s.albedo = V3{0.12f, 0.06f, 0.035f} * (hole < 0.85f ? 0.45f : 1.4f);
        return s;
    };
    Obj& h = c.s.add(Kind::House, {0.0f, y, 0.6f}, Pi);
    h.rot = euler(Pi + 0.10f * tear, 0.05f * std::sin(c.t * 2.1f),
                  0.09f * std::sin(c.t * 1.7f) * sat(tear) + 0.03f * strain * std::sin(c.t * 31.0f));
    h.col = {candy(1, 0), candy(1, 1), candy(1, 2)};
    h.p[0] = 1.4f + 0.8f * drum(c.t);
    h.p[2] = 0.7f * sat(tear);
    h.p[4] = std::max(0.02f, sat(tear * 2.0f));
    h.radius = 2.9f;
    h.center = {0.0f, 1.0f, 0.0f};
    for (int i = 0; i < 6; ++i) {  // roots and pipes
        const float a = static_cast<float>(i) * 1.05f + 0.4f;
        const V3 top = h.world({std::cos(a) * 1.0f, -0.6f, std::sin(a) * 0.8f});
        const float hang = std::min(0.9f, y);
        Obj& r = c.s.chain({top, top + V3{0.1f * std::sin(c.t * 5.0f + a), -0.5f * hang, 0.0f},
                            top + V3{0.25f * std::sin(c.t * 4.0f + a), -1.1f * hang, 0.1f}},
                           0.06f, 0.02f);
        r.col = {rgb(0x4a2a18), rgb(0x4a2a18), rgb(0x4a2a18)};
    }
    for (const float x : {-4.6f, 4.6f}) {
        Obj& o = c.s.add(Kind::House, {x, 0.0f, 3.2f}, Pi);
        o.col = {candy(x > 0.0f ? 3 : 4, 0), candy(x > 0.0f ? 3 : 4, 1), candy(x > 0.0f ? 3 : 4, 2)};
        o.p[0] = 1.2f;
    }
    Obj& f = c.s.add(Kind::Fence, {-1.6f, 0.0f, -1.6f});
    f.p[0] = 0.88f;
    Obj& f2 = c.s.add(Kind::Fence, {1.6f, 0.0f, -1.6f});
    f2.p[0] = 0.88f;
    c.render();
    for (int i = 0; i < 60; ++i) {
        const float ph = fract(hashi(i, 24) + c.t * 0.8f);
        const float a = hashi(i, 25) * Tau;
        c.s.dot3(c.img, {std::cos(a) * 1.4f, y - 0.6f - y * ph, 0.6f + std::sin(a) * 1.1f}, 0.05f, V3{0.16f, 0.09f, 0.05f},
                 sat(tear * 3.0f) + 0.001f);
    }
    dust(c, {0.0f, 0.1f, -0.3f}, c.t - 132.82f, 70, 3.2f, V3{0.40f, 0.24f, 0.20f}, 0.16f);
}

// 2:16 Straight up from the road: the street's belongings going by.
void upstream(Ctx& c)
{
    c.s.look = eclipse(c.t);
    auto& l = c.s.look;
    l.sun_dir = {0.0f, 1.0f, 0.25f};
    l.sun_radius = 0.24f + 0.04f * pop(c.t, 139.49f, 0.4f);
    c.s.ground = false;
    c.s.cam.pos = {0.0f, 0.0f, 0.0f};
    c.s.cam.target = {0.0f, 1.0f, 0.25f};
    c.s.cam.fov = 1.3f;
    c.s.cam.roll = 0.35f * c.u;
    for (int i = 0; i < 20; ++i) {
        const float ph = fract(hashi(i, 26) + c.t * 0.21f);
        const float a = hashi(i, 27) * Tau + ph * 1.9f;
        const float y = -0.5f + 17.0f * ph * ph;
        const float r = (1.9f + 2.2f * hashi(i, 28)) * (1.0f - 0.72f * ph);
        const V3 at{std::cos(a) * r, y, std::sin(a) * r + 0.25f * y};
        const std::array<Kind, 7> kinds = {Kind::House, Kind::Car, Kind::Person, Kind::Tree, Kind::Fence, Kind::Mailbox, Kind::Person};
        const Kind kind = kinds[static_cast<size_t>(i % 7)];
        const float spin = c.t * (0.5f + hashi(i, 29)) + a;
        if (kind == Kind::Person) {
            Obj& n = neighbor(c, i, at, 0.0f, float_pose(c.t, hashi(i, 30)), FaceVoid);
            n.rot = euler(spin, 0.8f * std::sin(spin), spin * 0.5f);
            n.shadow = false;
            continue;
        }
        Obj& o = c.s.add(kind, at, 0.0f, kind == Kind::House ? 0.7f : 0.85f);
        o.rot = euler(spin, spin * 0.6f, 0.5f * std::sin(spin));
        o.col = {candy(i, 0), candy(i, 1), candy(i, 2)};
        if (kind == Kind::House) {
            o.p[0] = 1.6f;
            o.p[4] = 0.8f;
            o.radius = 2.9f;
            o.center = {0.0f, 1.0f, 0.0f};
        }
        if (kind == Kind::Car)
            o.p[0] = 1.5f;
        if (kind == Kind::Fence)
            o.p[0] = 0.8f;
        o.shadow = false;
    }
    c.render();
    for (int i = 0; i < 90; ++i) {
        const float ph = fract(hashi(i, 31) + c.t * 0.75f);
        const float a = hashi(i, 32) * Tau, r = 2.6f * hashi(i, 33) + 0.3f;
        const float y = 0.5f + 14.0f * ph;
        const V3 p{std::cos(a) * r, y, std::sin(a) * r + 0.25f * y};
        c.s.streak(c.img, p, p + V3{0.0f, 0.9f, 0.2f}, {0.35f, 0.26f, 0.38f}, 0.25f);
    }
}

// 2:21 From above it is a drain, and the neighborhood goes round it.
void maelstrom(Ctx& c)
{
    drain(c, 0.8f + 0.5f * drum(c.t));
    const float k = c.k();
    c.s.cam.pos = mix({0.0f, 10.5f, -7.5f}, {1.5f, 6.2f, -8.6f}, ss(0.0f, 1.0f, k));
    c.s.cam.target = {0.0f, 0.0f, 0.3f};
    c.s.cam.fov = 0.95f;
    c.s.cam.roll = 0.12f * c.u;
    for (int i = 0; i < 22; ++i) {
        const float ph = fract(hashi(i, 34) + c.t * 0.055f);
        const float r = 1.7f + 5.2f * (1.0f - ph);
        const float a = hashi(i, 35) * Tau + c.t * 0.5f + 5.5f * ph * ph;
        const V3 at{std::cos(a) * r, 0.25f + 0.2f * hashi(i, 36), std::sin(a) * r};
        const bool big = i % 3 != 2;
        Obj& o = c.s.add(big ? Kind::House : i % 2 ? Kind::Car : Kind::Tree, at, -a, big ? 0.42f : 0.5f);
        o.rot = euler(-a, 0.25f * std::sin(a), 0.5f * ph);
        o.col = {candy(i, 0), candy(i, 1), candy(i, 2)};
        if (big)
            o.p[0] = 1.8f;
    }
    c.render();
}

// 2:25 A carousel of masks sings round the black sun; they answer each other.
void carousel(Ctx& c)
{
    c.s.look = eclipse(c.t);
    auto& l = c.s.look;
    l.sun_dir = {0.0f, 0.0f, 1.0f};
    l.sun_radius = 0.24f;
    l.light_dir = {0.0f, 0.35f, -1.0f};
    l.key = l.key * 0.9f;
    l.point_pos = {0.0f, 0.0f, 2.2f};
    l.point_col = {5.0f, 2.4f, 0.7f};
    c.s.ground = false;
    c.s.cam.pos = {0.0f, 0.0f, -3.6f + 0.10f * c.u};
    c.s.cam.target = {0.0f, 0.0f, 0.0f};
    c.s.cam.fov = 0.95f;
    c.s.cam.roll = 0.06f * std::sin(c.t);
    const float turn = quarters(c.t) * Tau / 24.0f;
    const float answer = call(c.t);
    for (int ring = 0; ring < 2; ++ring) {
        const int n = ring == 0 ? 7 : 11;
        const float r = ring == 0 ? 0.98f : 1.78f;
        for (int i = 0; i < n; ++i) {
            const float a = static_cast<float>(i) * Tau / static_cast<float>(n) + (ring == 0 ? turn : -turn * 0.7f);
            const float in = pop(c.t, 145.35f + 0.06f * static_cast<float>(i + ring * 7), 0.4f);
            if (in < 0.02f)
                continue;
            Obj& m = c.s.add(Kind::Mask, {std::cos(a) * r, std::sin(a) * r, 0.3f * static_cast<float>(ring)}, Pi,
                             (ring == 0 ? 1.05f : 1.0f) * in);
            m.rot = euler(Pi + 0.25f * std::cos(a), -0.25f * std::sin(a),
                          0.12f * std::sin(c.t * 2.0f + a) + 0.25f * pulse(c.t, 4.0f) * (i % 2 ? 1.0f : -1.0f));
            const float lead = ring == 0 ? voice(c.t) : answer;
            m.p[1] = 1.0f;
            m.p[2] = 0.15f + 0.75f * lead;
            m.p[4] = ring == 0 ? 0.8f * drum(c.t) : 1.2f * answer;
            m.shadow = false;
        }
    }
    c.render();
    zoom(c.img, 1.0f + 0.04f * drum(c.t), 0.5f, 0.5f);
}

// 2:32 He hangs on to the last lamp post, flat out in the wind.
void lamp_post(Ctx& c)
{
    c.s.look = eclipse(c.t);
    auto& l = c.s.look;
    l.sun_dir = {0.72f, 0.42f, 0.85f};
    l.sun_radius = 0.27f;
    l.light_dir = {0.6f, 0.5f, -0.4f};
    c.s.cam.pos = {0.55f + 0.05f * c.u, 1.7f, -4.4f};
    c.s.cam.target = {0.75f, 1.95f, 0.0f};
    c.s.cam.fov = 1.02f;
    c.s.cam.roll = -0.10f + 0.03f * std::sin(c.t * 1.3f);
    const bool along_him = c.t > 154.98f;
    if (along_him) {  // second angle: past the post and his face into the hole
        const float push = ramp(c.t, 154.98f, 158.5f);
        l.sun_dir = {1.0f, 0.12f, 0.42f};
        l.sun_radius = 0.42f + 0.10f * push;
        l.light_dir = {-0.7f, 0.5f, -0.4f};
        c.s.cam.pos = {-1.75f + 0.2f * push, 1.70f, -1.35f};
        c.s.cam.target = {1.0f, 2.35f, 0.30f};
        c.s.cam.fov = 1.0f;
    }
    shake(c, 0.05f + 0.10f * drum(c.t));
    c.s.ground_mat = [](V3 p, float d) { return street({p.z, 0.0f, p.x}, d, 0.7f, 0.4f); };
    Obj& lamp = c.s.add(Kind::Lamp, {-0.45f, 0.0f, 0.0f}, -Pi * 0.5f);
    lamp.rot = euler(-Pi * 0.5f, -0.10f - 0.03f * std::sin(c.t * 9.0f));
    lamp.p[0] = std::sin(c.t * 41.0f) > -0.3f ? 1.8f : 0.2f;
    const float slip = 0.18f * pop(c.t, 154.78f, 0.3f) + 0.16f * pop(c.t, 156.95f, 0.3f);
    Pose p;
    p.arm = {2.95f, 3.05f};
    p.spread = {0.05f, 0.02f};
    p.elbow = {0.1f, 0.05f};
    p.leg = {0.25f * std::sin(c.t * 11.0f), 0.25f * std::sin(c.t * 11.0f + 2.0f)};
    p.knee = {0.35f, 0.25f + 0.2f * std::sin(c.t * 9.0f)};
    p.head_pitch = along_him ? -1.05f + 0.08f * std::sin(c.t * 8.0f) : -0.35f;
    const float torn = pop(c.t, 156.95f, 0.25f);  // one hand comes off
    p.arm[0] -= torn * (1.6f + 0.3f * std::sin(c.t * 13.0f));
    p.spread[0] += 0.5f * torn;
    Obj& h = hero(c, {0.0f, 0.0f, 0.0f}, 0.0f, p);
    // Lies along +x: head at the post, feet towards the hole
    const float flap = 0.10f * std::sin(c.t * 6.0f) + 0.12f;
    const V3 along = norm({-1.0f, -flap - 0.12f, 0.0f});
    h.rot = {{0.0f, 0.0f, 1.0f}, along, cross(V3{0.0f, 0.0f, 1.0f}, along)};
    const V3 grip{-0.35f + slip * 0.35f, 2.05f + slip * 0.9f, -0.05f};
    h.pos = V3{} - h.rot.to_world(mix((h.rig.hand[0] + h.rig.hand[1]) * 0.5f, h.rig.hand[1], torn)) + grip;
    h.p[1] = -0.5f;
    h.p[2] = 0.35f + 0.4f * voice(c.t);
    h.p[3] = 1.2f;
    // Umbrella streams from his foot side, inside out, tugging
    const float leave = std::max(0.0f, c.t - 155.54f);
    umbrella(c, h.world(h.rig.foot[1]) + V3{0.35f + 2.2f * leave, 0.25f + 1.1f * leave, 0.2f},
             norm({1.0f, 0.55f + 0.2f * std::sin(c.t * 5.0f), 0.2f}), 1.0f, 0.8f, 0.7f, c.t * 3.0f);
    c.render();
    for (int i = 0; i < 70; ++i) {
        const float ph = fract(hashi(i, 37) + c.t * (0.9f + 0.6f * hashi(i, 38)));
        const V3 a{-3.0f + 7.5f * ph, 0.2f + 2.6f * hashi(i, 39) + 1.6f * ph * ph, -1.8f + 4.0f * hashi(i, 40)};
        c.s.streak(c.img, a, a + V3{0.45f, 0.10f + 0.15f * ph, 0.0f}, {0.55f, 0.32f, 0.30f}, 0.3f);
    }
}

// 2:38 The road itself is reeled in, and we are on it.
void road_ribbon(Ctx& c)
{
    c.s.look = eclipse(c.t);
    auto& l = c.s.look;
    l.sun_dir = {0.0f, 1.0f, 0.75f};
    l.sun_radius = 0.30f;
    l.stars = 0.4f;
    l.fog = 0.010f;
    c.s.ground = false;
    // The road bends from level to the direction of the hole
    const auto track = [](float s, V3& at, V3& dir) {
        const float bend = 0.92f, r = 26.0f;
        const float a = std::clamp(s / r, 0.0f, bend);
        at = {0.0f, r * (1.0f - std::cos(a)), r * std::sin(a)};
        dir = {0.0f, std::sin(a), std::cos(a)};
        if (s > bend * r)
            at += dir * (s - bend * r);
        if (s < 0.0f)
            at = {0.0f, 0.0f, s};
        at.x = 0.9f * std::sin(s * 0.16f);
        dir = norm(dir + V3{0.144f * std::cos(s * 0.16f), 0.0f, 0.0f});
    };
    const float ride = 2.0f + 2.2f * c.u + 0.32f * c.u * c.u;
    V3 at, dir, ahead, ahead_dir;
    track(ride, at, dir);
    track(ride + 5.0f, ahead, ahead_dir);
    const V3 up = norm(cross(dir, {1.0f, 0.0f, 0.0f}));
    c.s.cam.pos = at + up * 1.35f;
    c.s.cam.target = ahead + norm(cross(ahead_dir, {1.0f, 0.0f, 0.0f})) * 1.15f;
    c.s.cam.fov = 1.2f;
    shake(c, 0.07f * drum(c.t));
    const float base = std::floor(ride / 2.0f) * 2.0f;
    for (int i = -1; i < 15; ++i) {
        const float s = base + 2.0f * static_cast<float>(i);
        V3 p, d;
        track(s, p, d);
        const float loose = ss(10.0f, 26.0f, s - ride);
        const int id = static_cast<int>(s);
        const float k = hashi(id, 3) - 0.5f;
        const V3 n = norm(cross(d, {1.0f, 0.0f, 0.0f}));
        Obj& o =
            c.s.add(Kind::Slab, p + n * (loose * 1.4f * std::sin(c.t * 1.6f + static_cast<float>(id))) + V3{loose * k * 1.5f, 0.0f, 0.0f});
        const V3 x = norm(cross(n, d));
        o.rot = {x, n, d};
        const M3 wob = euler(loose * k * 1.2f, loose * 0.6f * std::sin(c.t + static_cast<float>(id)), loose * 0.9f * k);
        o.rot = {o.rot.to_world(wob.x), o.rot.to_world(wob.y), o.rot.to_world(wob.z)};
        o.p = {1.55f, 0.10f, 0.97f - 0.06f * loose, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f};
        o.radius = 1.95f;
        o.col[0] = rgb(0x5a5260);
        if (i % 2 == 0 && i > 0) {
            const float side = (id / 4) % 2 ? 1.0f : -1.0f;
            Obj& h = c.s.add(Kind::House, p + x * (side * 3.3f) + n * (-0.2f + loose * k * 3.0f), 0.0f, 0.85f);
            h.rot = {d * side, n, x * -side};
            h.col = {candy(id, 0), candy(id, 1), candy(id, 2)};
            h.p[0] = 1.3f + 0.7f * drum(c.t);
            h.p[4] = 0.7f;
            h.radius = 2.9f;
            h.center = {0.0f, 1.0f, 0.0f};
            h.shadow = false;
        }
    }
    c.render();
    for (int i = 0; i < 60; ++i) {
        const float ph = fract(hashi(i, 41) + c.t * 0.9f);
        const V3 p = at + dir * (1.0f + 16.0f * ph) + V3{-4.0f + 8.0f * hashi(i, 42), -0.5f + 4.0f * hashi(i, 43), 0.0f};
        c.s.streak(c.img, p, p + dir * 1.0f, {0.45f, 0.30f, 0.40f}, 0.25f);
    }
}

// 2:45 He lets go. The fall gets longer, and so does he.
void lets_go(Ctx& c)
{
    c.s.look = eclipse(c.t);
    auto& l = c.s.look;
    const float in = ss(166.5f, 171.4f, c.t);
    l.sun_dir = {0.0f, 0.0f, 1.0f};
    l.sun_radius = 0.26f + 0.95f * in * in * in;
    l.stars = 0.5f;
    l.light_dir = {0.2f, 0.3f, -0.9f};
    l.rim = l.rim * 1.6f;
    c.s.ground = false;
    c.s.cam.pos = {0.0f, 0.0f, -3.0f};
    c.s.cam.target = {0.0f, 0.0f, 1.0f};
    c.s.cam.fov = 1.0f;
    c.s.cam.roll = 0.5f * c.u + 1.6f * in;
    Pose p = float_pose(c.t, 0.3f);
    const float free_fall = pop(c.t, 165.61f, 0.5f);
    p.arm = {mixf(3.0f, 1.7f, free_fall), mixf(3.0f, 1.7f, free_fall)};
    p.spread = {0.9f * free_fall, 0.9f * free_fall};
    Obj& h = hero(c, {0.0f, 0.0f, 0.0f}, 0.0f, p);
    const float away = -0.4f + 5.5f * in * in;
    const V3 feet = norm({0.35f * std::sin(c.t * 0.9f), -1.0f, 0.55f + 0.8f * in});
    h.rot = {{-1.0f, 0.0f, 0.0f}, -feet, cross(V3{-1.0f, 0.0f, 0.0f}, -feet)};
    h.pos = V3{0.0f, -0.1f, away} + feet * 0.95f;
    h.p[1] = -0.6f;
    h.p[2] = 0.7f;
    h.p[3] = 1.2f;
    for (int i = 0; i < 9; ++i) {
        const float a = static_cast<float>(i) * 0.7f + 0.4f * c.u;
        const float ph = fract(hashi(i, 44) + c.t * 0.16f);
        const float r = 3.4f * (1.0f - ph) + 1.5f;
        Obj& o = c.s.add(i % 2 ? Kind::House : Kind::Car, {std::cos(a) * r, std::sin(a) * r, 1.0f + 9.0f * ph}, 0.0f, 0.38f);
        o.rot = euler(c.t + a, a, c.t * 0.7f);
        o.col = {candy(i, 0), candy(i, 1), candy(i, 2)};
        o.p[0] = 1.5f;
        o.shadow = false;
    }
    c.render();
    // Tides: everything is drawn out towards the middle
    if (in > 0.0f) {
        static thread_local Image src;
        src = c.img;
        for (int y = 0; y < Size; ++y)
            for (int x = 0; x < Size; ++x) {
                const float dx = static_cast<float>(x) - 63.5f, dy = static_cast<float>(y) - 63.5f;
                const float r = std::hypot(dx, dy) / 64.0f;
                const float a = in * 1.0f * std::exp(-r * 2.2f);
                const float pull = std::pow(std::max(r, 0.01f), 0.30f * in);
                const float cs = std::cos(a) * pull, sn = std::sin(a) * pull;
                c.img.at(x, y) = src.sample(63.5f + dx * cs - dy * sn, 63.5f + dx * sn + dy * cs);
            }
    }
    fade(c.img, {0.0f, 0.0f, 0.0f}, ss(171.1f, 171.5f, c.t));
}

// ---- solo: inside -----------------------------------------------------------

V3 solo_hue(float t, float off)
{
    const auto n = static_cast<float>(hits_before(t));
    return hue(0.06f + n * 0.137f + off, 0.9f);
}

void falling_man(Ctx& c, V3 at, float scale, float speed)
{
    Obj& h = hero(c, at, 0.0f, float_pose(c.t * 1.6f, 0.4f));
    h.rot = euler(c.t * 0.9f * speed, c.t * 1.3f * speed, c.t * 0.6f * speed);
    h.scale = scale;
    h.pos = at - h.rot.to_world(h.center) * scale;
    h.p[1] = -0.4f;
    h.p[2] = 0.5f;
    for (auto& col : h.col) col = col * 1.6f;
}

// 2:52 A shaft of front rooms. Every snare turns the light another color.
void shaft(Ctx& c)
{
    auto& l = c.s.look;
    l = {};
    l.time = c.t;
    l.mode = SkyMode::Plain;
    l.vignette = 0.1f;
    l.saturation = 1.3f;
    l.cast_shadows = false;
    const V3 tint = solo_hue(c.t, 0.0f), other = solo_hue(c.t, 0.42f);
    l.light_dir = {0.3f, 0.5f, -0.8f};
    l.key = tint * 0.9f + V3{0.4f, 0.4f, 0.4f};
    l.rim = other * 1.6f;
    l.amb_up = {0.25f, 0.25f, 0.3f};
    c.s.ground = false;
    c.s.cam.pos = {0.0f, 0.0f, 0.0f};
    c.s.cam.target = {0.25f * std::sin(c.t * 0.9f), 0.25f * std::cos(c.t * 0.7f), 1.0f};
    c.s.cam.fov = 1.35f;
    c.s.cam.roll = 0.6f * c.u + 0.25f * drum(c.t);
    const float t = c.t, go = 5.0f * c.u + 0.25f * c.u * c.u, beat = drum(c.t), lead = guitar(c.t);
    c.s.sky = [=](V3 rd) {
        const float side = std::hypot(rd.x, rd.y);
        const float a = std::atan2(rd.y, rd.x);
        const float wob = 1.0f + 0.14f * std::sin(a * 3.0f + t * 1.5f);
        const float z = wob * 1.4f / std::max(side, 1e-3f) * rd.z;
        const float depth = std::exp(-z * 0.10f);
        const float v = z * 0.55f + go * 0.55f, u = (a / Tau + 0.05f * std::sin(z * 0.4f + t)) * 8.0f;
        const float cu = fract(u) - 0.5f, cv = fract(v) - 0.5f;
        const int id = static_cast<int>(std::floor(u)) * 31 + static_cast<int>(std::floor(v)) * 17;
        const V3 wall = mix(tint * 0.20f, other * 0.32f, hashi(id, 1)) * (0.8f + 0.3f * ss(0.4f, 0.5f, fract(cv * 5.0f)));
        V3 col = wall;
        if (std::fabs(cu) < 0.30f && std::fabs(cv) < 0.32f) {
            col = V3{0.85f, 0.80f, 0.75f} * 0.5f;
            if (std::fabs(cu) < 0.25f && std::fabs(cv) < 0.27f && std::fabs(cu) > 0.02f && std::fabs(cv) > 0.02f) {
                const float on = hashi(id, static_cast<int>(t * 3.5f)) > 0.45f ? 1.0f : 0.12f;
                col = V3{1.8f, 1.2f, 0.45f} * (on * (0.6f + 0.9f * beat));
                if (hashi(id, 2) > 0.6f && std::hypot(cu, (cv + 0.10f)) < 0.13f)
                    col = {0.02f, 0.0f, 0.02f};  // somebody at the window
            }
        }
        const float ring_light = std::exp(-std::pow(fract(z * 0.10f - t * 0.9f) * 3.0f, 2.0f)) * lead;
        return (col + tint * (0.5f * ring_light)) * depth + (V3{1.6f, 1.2f, 0.9f} * (0.4f + 0.6f * beat)) * std::pow(1.0f - depth, 9.0f);
    };
    falling_man(c, {0.35f * std::sin(c.t * 1.1f), 0.30f * std::cos(c.t * 0.8f), 3.0f}, 0.75f, 1.0f);
    for (int i = 0; i < 7; ++i) {
        const float ph = fract(hashi(i, 51) + go * 0.045f);
        const float a = hashi(i, 52) * Tau + 0.4f * c.t;
        const std::array<Kind, 4> k = {Kind::Duck, Kind::Mailbox, Kind::Cone, Kind::Car};
        Obj& o = c.s.add(k[static_cast<size_t>(i % 4)], {std::cos(a) * 0.95f, std::sin(a) * 0.95f, 13.0f - 13.0f * ph}, 0.0f, 0.45f);
        o.rot = euler(c.t * 2.0f + a, c.t + a, 0.0f);
        o.col = {candy(i, 0), candy(i, 1), candy(i, 2)};
    }
    c.render();
}

// 2:58 Eyes, wall to wall, and all of them follow him.
void eyes(Ctx& c)
{
    auto& l = c.s.look;
    l = {};
    l.time = c.t;
    l.mode = SkyMode::Plain;
    const V3 tint = solo_hue(c.t, 0.0f), other = solo_hue(c.t, 0.5f);
    l.sky_top = l.sky_low = l.sky_down = tint * 0.05f;
    l.light_dir = {0.4f, 0.7f, -0.8f};
    l.key = {1.0f, 0.95f, 0.9f};
    l.rim = tint * 1.1f;
    l.cast_shadows = false;
    l.saturation = 1.3f;
    c.s.ground = false;
    c.s.cam.pos = {0.0f, 0.0f, -4.6f + 0.22f * c.u};
    c.s.cam.target = {0.0f, 0.0f, 0.0f};
    c.s.cam.fov = 0.95f;
    c.s.cam.roll = 0.18f * std::sin(c.t * 0.8f) + 0.10f * drum(c.t, 0.12f);
    const V3 man{1.15f * std::sin(c.t * 1.35f), 0.95f * std::sin(c.t * 0.97f + 1.0f), -1.5f};
    const float beat = drum(c.t);
    for (int y = -3; y <= 3; ++y)
        for (int x = -3; x <= 3; ++x) {
            const float ox = (static_cast<float>(x) + (y & 1 ? 0.5f : 0.0f)) * 0.98f, oy = static_cast<float>(y) * 0.86f;
            const int id = (x + 9) * 13 + y + 9;
            const float d = std::hypot(ox, oy);
            const V3 at{ox, oy, 0.10f * d * d + 0.12f * std::sin(c.t * 3.0f - d * 2.0f)};
            Obj& e = c.s.add(Kind::Eye, at, Pi, 0.46f);
            e.rot = face_to(man - at);
            e.p[0] = 0.15f + 0.17f * beat + 0.04f * std::sin(static_cast<float>(id));
            e.p[1] = (((x + y) % 5) + 5) % 5 == hits_before(c.t) % 5 ? snare(c.t, 0.16f) : 0.0f;
            e.col[2] = tint * 0.45f;
            e.col[0] = id % 2 ? tint : other;
            e.col[1] = id % 2 ? other * 0.4f : tint * 0.4f;
        }
    falling_man(c, man, 0.62f, 1.4f);
    c.render();
}

// 3:04 Snakes that swallow themselves, ring inside ring.
void ouroboros(Ctx& c)
{
    auto& l = c.s.look;
    l = {};
    l.time = c.t;
    l.mode = SkyMode::Hole;
    const V3 tint = solo_hue(c.t, 0.1f), other = solo_hue(c.t, 0.6f);
    l.sun_dir = {0.0f, 0.0f, 1.0f};
    l.sun_radius = 0.12f + 0.05f * drum(c.t);
    l.sky_top = l.sky_low = l.sky_down = other * 0.10f;
    l.cloud_col = tint * 0.30f;
    l.clouds = 0.8f;
    l.swirl = 1.0f;
    l.corona_col = tint * 0.9f;
    l.corona_far = other * 0.15f;
    l.corona = 0.5f + 0.7f * drum(c.t);
    l.light_dir = {0.4f, 0.6f, -0.8f};
    l.key = {1.1f, 1.0f, 0.85f};
    l.rim = tint * 1.3f;
    l.cast_shadows = false;
    l.saturation = 1.3f;
    c.s.ground = false;
    c.s.cam.pos = {0.0f, 0.0f, -4.0f};
    c.s.cam.target = {0.0f, 0.0f, 0.0f};
    c.s.cam.fov = 1.05f;
    for (int ring = 0; ring < 4; ++ring) {
        const float ph = fract(static_cast<float>(ring) * 0.25f + c.u * 0.17f);
        const float z = 7.5f - 11.0f * ph;
        const float dir = ring % 2 ? 1.0f : -1.0f;
        const float r = 1.55f, spin = dir * (c.t * 1.5f + static_cast<float>(ring)) + dir * 0.3f * drum(c.t);
        const float tilt = 0.45f * std::sin(c.t * 0.9f + static_cast<float>(ring) * 1.7f);
        const auto path = [=](float s) {
            const float a = dir * s / r + spin;
            const V3 p{std::cos(a) * r, std::sin(a) * r, 0.10f * std::sin(a * 6.0f)};
            return V3{p.x, p.y * std::cos(tilt) - p.z * std::sin(tilt), z + p.y * std::sin(tilt) + p.z * std::cos(tilt)};
        };
        const auto first = c.s.objs.size();
        snake(c, path, 0.0f, r * Tau * 0.97f, 0.20f, 0.55f + 0.4f * drum(c.t), true);
        for (size_t i = first; i < c.s.objs.size(); ++i)
            if (c.s.objs[i].kind == Kind::Chain && c.s.objs[i].count > 4) {
                c.s.objs[i].col[0] = mix(tint, {0.05f, 0.05f, 0.05f}, 0.35f);
                c.s.objs[i].col[1] = other + V3{0.2f, 0.2f, 0.2f};
            }
    }
    falling_man(c, {0.0f, 0.0f, 0.6f}, 0.62f, 1.6f);
    c.render();
}

// 3:10 Kaleidoscope of screaming masks, umbrellas and roofs.
void mirrors(Ctx& c)
{
    auto& l = c.s.look;
    l = {};
    l.time = c.t;
    l.mode = SkyMode::Plain;
    const V3 tint = solo_hue(c.t, 0.0f), other = solo_hue(c.t, 0.45f);
    l.sky_top = tint * 0.16f;
    l.sky_low = other * 0.10f;
    l.sky_down = tint * 0.05f;
    l.light_dir = {0.3f, 0.6f, -0.8f};
    l.key = {1.15f, 1.05f, 0.95f};
    l.rim = other * 1.2f;
    l.cast_shadows = false;
    l.saturation = 1.35f;
    c.s.ground = false;
    c.s.cam.pos = {0.0f, 0.0f, -3.0f};
    c.s.cam.target = {0.0f, 0.0f, 0.0f};
    c.s.cam.fov = 1.1f;
    const float s = c.u * 0.55f;
    for (int i = 0; i < 16; ++i) {
        const float a = static_cast<float>(i) * 2.4f + s;
        const float r = 0.25f + 0.125f * static_cast<float>(i) + 0.15f * std::sin(c.t * 1.3f + static_cast<float>(i));
        const V3 at{std::cos(a) * r, std::sin(a) * r, 0.2f * std::sin(c.t + a)};
        if (i % 3 == 0) {
            Obj& u = umbrella(c, at, {std::sin(a), std::cos(a), -0.8f}, 1.0f, 0.0f, 0.5f, c.t * 2.0f);
            u.p[1] = 0.6f * snare(c.t, 0.2f);
        }
        else if (i % 3 == 1) {
            Obj& m = c.s.add(Kind::Mask, at, Pi, 1.5f);
            m.rot = euler(Pi, 0.0f, a + c.t * 0.5f);
            m.p[1] = -0.8f;
            m.p[2] = 0.35f + 0.6f * drum(c.t, 0.3f);
            m.p[3] = 1.25f;
            m.p[4] = 1.0f;
        }
        else {
            Obj& h = c.s.add(Kind::House, at, 0.0f, 0.30f);
            h.rot = euler(c.t + a, 0.7f, a);
            h.col = {candy(i, 0), candy(i, 1), candy(i, 2)};
            h.p[0] = 1.5f;
        }
    }
    c.render();
    kaleidoscope(c.img, 3 + hits_before(c.t) / 6 % 3, 0.35f * c.t, 1.05f + 0.18f * snare(c.t, 0.18f));
}

// 3:17 Faster, all of it at once, down to a point; then through.
void collapse(Ctx& c)
{
    drain(c, 1.0f + 0.7f * drum(c.t));
    auto& l = c.s.look;
    const float rush = c.k();
    l.point_col = l.point_col * 0.8f + solo_hue(c.t, 0.0f) * 6.0f;
    const float a = 0.8f * c.u + 0.12f * c.u * c.u;
    const float d = mixf(8.0f, 2.3f, ss(0.0f, 1.0f, rush));
    c.s.cam.pos = {std::cos(a) * d, mixf(3.6f, 2.6f, rush), std::sin(a) * d};
    c.s.cam.target = {0.0f, 0.1f - 0.8f * rush * rush, 0.0f};
    c.s.cam.fov = 1.05f;
    c.s.cam.roll = 0.4f * std::sin(c.t * 0.9f);
    shake(c, 0.12f * drum(c.t) + 0.12f * rush);
    Obj& ball = c.s.add(Kind::Ball, {0.0f, 0.0f, 0.0f}, 0.0f, 1.18f);
    ball.col[0] = {0.0f, 0.0f, 0.0f};
    for (int i = 0; i < 18; ++i) {
        const float ph = fract(hashi(i, 53) + c.t * (0.10f + 0.12f * rush));
        const float r = 1.35f + 4.5f * (1.0f - ph);
        const float b = hashi(i, 54) * Tau + c.t * 1.1f + 7.0f * ph * ph;
        const V3 at{std::cos(b) * r, 0.45f * (1.0f - ph) * (hashi(i, 55) + 0.4f), std::sin(b) * r};
        if (i % 4 == 0) {
            Obj& n = neighbor(c, i, at, 0.0f, float_pose(c.t, hashi(i, 56)), FaceVoid);
            n.rot = euler(b + c.t, 1.2f, c.t);
            n.scale = 0.5f;
        }
        else if (i % 4 == 1) {
            Obj& m = c.s.add(Kind::Mask, at, 0.0f, 0.9f);
            m.rot = euler(c.t * 2.0f + b, 0.0f, b);
            m.p[2] = 0.7f;
        }
        else {
            Obj& o = c.s.add(i % 4 == 2 ? Kind::House : Kind::Car, at, 0.0f, 0.32f);
            o.rot = euler(b, c.t + b, 0.0f);
            o.col = {candy(i, 0), candy(i, 1), candy(i, 2)};
            o.p[0] = 1.6f;
        }
    }
    c.render();
    zoom(c.img, 1.0f + 0.06f * drum(c.t));
    fade(c.img, {2.6f, 2.4f, 2.0f}, ss(202.6f, 203.65f, c.t));
}

}  // namespace

void act2(std::vector<Shot>& s)
{
    s.push_back({72.05f, comes_down});
    s.push_back({74.75f, stutter});
    s.push_back({76.97f, window_pane});
    s.push_back({79.55f, laundry});
    s.push_back({83.60f, sundial});
    s.push_back({88.20f, long_snake});
    s.push_back({93.27f, shoes});
    s.push_back({95.28f, sleepwalkers});
    s.push_back({97.80f, swing, 0.5f});
    s.push_back({101.95f, ascent});
    s.push_back({104.08f, below});
    s.push_back({106.35f, choir, 0.3f});
    s.push_back({110.47f, last_bird});
    s.push_back({113.03f, congregation});
    s.push_back({118.16f, unmasked});
    s.push_back({122.58f, holds_on});
    s.push_back({126.69f, taken_up});
    s.push_back({131.64f, house_leaves});
    s.push_back({136.60f, upstream});
    s.push_back({140.76f, maelstrom});
    s.push_back({145.30f, carousel});
    s.push_back({151.91f, lamp_post});
    s.push_back({158.52f, road_ribbon});
    s.push_back({165.10f, lets_go});
    s.push_back({171.50f, shaft});
    s.push_back({178.41f, eyes});
    s.push_back({184.47f, ouroboros});
    s.push_back({190.78f, mirrors});
    s.push_back({197.65f, collapse});
}

}  // namespace SongScenes::Suburb
