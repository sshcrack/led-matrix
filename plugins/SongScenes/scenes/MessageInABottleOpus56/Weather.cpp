#include "Stage.h"

namespace SongScenes::Miab56 {

namespace {
V3 dir(float az, float el)
{
    return {std::sin(az) * std::cos(el), std::sin(el), std::cos(az) * std::cos(el)};
}
}  // namespace

void noon(World& w, float t)
{
    auto& s = w.sky;
    s.top = rgb(0x0f63c4);
    s.mid = rgb(0x3aa0ec);
    s.low = rgb(0xa9e4f4);
    s.mid_at = 0.35f;
    s.sun_dir = dir(-0.6f, 0.95f);
    s.sun = V3{1.0f, 0.95f, 0.8f} * 3.0f;
    s.sun_r = 0.10f;
    s.halo = rgb(0xfff0c0) * 0.35f;
    s.halo_r = 0.5f;
    s.cumulus = 0.42f;
    s.cloud_lit = rgb(0xffffff);
    s.cloud_dark = rgb(0x9cc6e6);
    s.cloud_drift = t * 0.01f;
    s.time = t;
    w.sea.time = t;
    w.sea.deep = rgb(0x05538f);
    w.sea.body = rgb(0x0d93b8);
    w.sea.shallow = rgb(0x3fe0cf);
    w.sea.foam = {0.95f, 1.0f, 1.0f};
    w.sea.amp = 0.12f;
    w.land.sand = rgb(0xf7dfa0);
    w.land.wet = rgb(0xc89a5e);
    w.sun_light = V3{1.0f, 0.93f, 0.78f} * 0.95f;
    w.ambient = rgb(0x9fd4f7) * 0.45f;
    w.bounce = rgb(0xe8cf9a) * 0.28f;
    w.rim = V3{1, 1, 0.9f} * 0.25f;
    w.fog = rgb(0xa9e4f4);
    w.fog_at = 260.0f;
}

void sunset(World& w, float t, float down)
{
    auto& s = w.sky;
    s.top = mix(rgb(0x3a4fa8), rgb(0x2a1f6b), down);
    s.mid = mix(rgb(0xf08c5a), rgb(0xc8386e), down);
    s.low = mix(rgb(0xffd98a), rgb(0xff8a3a), down);
    s.mid_at = 0.30f;
    s.sun_dir = dir(0.0f, mix(0.30f, 0.05f, down));
    s.sun = mix(V3{1.0f, 0.75f, 0.35f} * 2.6f, V3{1.0f, 0.42f, 0.16f} * 2.2f, down);
    s.sun_r = 0.17f;
    s.halo = rgb(0xffa050) * 0.55f;
    s.halo_r = 0.55f;
    s.cumulus = 0.30f;
    s.cloud_lit = mix(rgb(0xffd09a), rgb(0xff7a5a), down);
    s.cloud_dark = mix(rgb(0xb0608a), rgb(0x5a2a6a), down);
    s.cloud_drift = t * 0.01f;
    s.time = t;
    w.sea.time = t;
    w.sea.deep = mix(rgb(0x2a3a7a), rgb(0x1c1a52), down);
    w.sea.body = mix(rgb(0x7a4a86), rgb(0x5a2466), down);
    w.sea.shallow = rgb(0xd87a7a);
    w.sea.foam = rgb(0xffe0c8);
    w.sea.amp = 0.12f;
    w.land.sand = rgb(0xe0a070);
    w.land.wet = rgb(0x8a5058);
    w.sun_light = mix(V3{1.0f, 0.62f, 0.32f} * 1.1f, V3{1.0f, 0.38f, 0.2f} * 0.8f, down);
    w.ambient = mix(rgb(0x8a78b8), rgb(0x5a468e), down) * 0.42f;
    w.bounce = rgb(0xa05060) * 0.25f;
    w.rim = V3{1.0f, 0.6f, 0.3f} * 0.9f;
    w.fog = s.low * 0.8f;
    w.fog_at = 320.0f;
}

void dusk(World& w, float t)
{
    sunset(w, t, 1.0f);
    auto& s = w.sky;
    s.top = rgb(0x12124a);
    s.mid = rgb(0x5a2f86);
    s.low = rgb(0xe8688a);
    s.sun = {};
    s.sun_dir = dir(0.0f, 0.08f);
    s.halo = rgb(0xff8a6a) * 0.3f;
    s.cloud_lit = rgb(0xc05a90);
    s.cloud_dark = rgb(0x3a2468);
    w.sea.deep = rgb(0x0e1444);
    w.sea.body = rgb(0x2a2a6e);
    w.sea.shallow = rgb(0x4a5aa0);
    w.land.sand = rgb(0x9a7a90);
    w.land.wet = rgb(0x5a4a70);
    w.sun_light = rgb(0xff8a80) * 0.35f;
    w.ambient = rgb(0x6a62b0) * 0.45f;
    w.rim = rgb(0xff90a0) * 0.5f;
    w.fog = rgb(0x9a4a80);
}

void night(World& w, float t, float moon_az, float moon_el, float moon_r)
{
    auto& s = w.sky;
    s.top = rgb(0x050a26);
    s.mid = rgb(0x0e2454);
    s.low = rgb(0x24598a);
    s.mid_at = 0.35f;
    s.sun_dir = dir(moon_az, moon_el);
    s.sun = V3{0.90f, 0.93f, 0.92f} * 0.82f;
    s.sun_r = moon_r;
    s.moon = true;
    s.halo = rgb(0x6aa0e0) * 0.30f;
    s.halo_r = 0.45f;
    s.cumulus = 0.22f;
    s.cloud_lit = rgb(0x4a78a8);
    s.cloud_dark = rgb(0x16305a);
    s.cloud_drift = t * 0.01f;
    s.time = t;
    w.sea.time = t;
    w.sea.deep = rgb(0x04143a);
    w.sea.body = rgb(0x0c3a68);
    w.sea.shallow = rgb(0x2a7a9a);
    w.sea.foam = rgb(0xb8dcf4);
    w.sea.amp = 0.14f;
    w.sea.glitter = 0.9f;
    w.land.sand = rgb(0x9a9ab8);
    w.land.wet = rgb(0x4a5880);
    w.sun_light = rgb(0x9cc4ff) * 0.42f;
    w.ambient = rgb(0x4a78b8) * 0.32f;
    w.bounce = rgb(0x2a4070) * 0.25f;
    w.rim = rgb(0x9fd0ff) * 0.45f;
    w.fog = rgb(0x24598a) * 0.8f;
    w.fog_at = 260.0f;
}

void storm(World& w, float t, float flash)
{
    auto& s = w.sky;
    s.top = rgb(0x14243a);
    s.mid = rgb(0x2c4a60);
    s.low = rgb(0x5c8a94);
    s.mid_at = 0.3f;
    s.sun_dir = dir(0.4f, 0.6f);
    s.sun = {};
    s.halo = {};
    s.cumulus = 0.0f;
    s.overcast = 1.0f;
    s.cloud_lit = mix(rgb(0x6a90a2), rgb(0xe8f4ff) * 1.6f, flash);
    s.cloud_dark = mix(rgb(0x1a2c42), rgb(0x5a7a9a), flash);
    s.cloud_drift = t * 0.12f;
    s.time = t;
    w.sea.time = t * 1.25f;
    w.sea.amp = 1.9f;
    w.sea.scale = 2.5f;
    w.sea.spread = 0.6f;
    w.sea.crest = 0.9f;
    w.sea.glitter = 0.0f;
    w.sea.deep = mix(rgb(0x0a3444), rgb(0x1a5468), flash);
    w.sea.body = mix(rgb(0x2a8c98), rgb(0x5ac0c8), flash);
    w.sea.shallow = rgb(0x2a8a8a);
    w.sea.foam = rgb(0xe6f4f4);
    w.land.sand = rgb(0x8a8272);
    w.land.wet = rgb(0x4a4a48);
    w.sun_light = mix(rgb(0x8ab0c0) * 0.25f, rgb(0xe0f0ff) * 1.3f, flash);
    w.ambient = mix(rgb(0x8ab0c0) * 0.62f, rgb(0xa0c0e0) * 0.8f, flash);
    w.bounce = rgb(0x2a4048) * 0.3f;
    w.rim = rgb(0xa0d0e0) * 0.35f;
    w.fog = mix(rgb(0x47707c), rgb(0x90b0c0), flash * 0.6f);
    w.fog_at = 90.0f;
}

void dawn(World& w, float t, float up)
{
    auto& s = w.sky;
    s.top = mix(rgb(0x1a2a6a), rgb(0x3a7ad0), up);
    s.mid = mix(rgb(0x7a5aa8), rgb(0xf0a8b0), up);
    s.low = mix(rgb(0xff9a7a), rgb(0xffe6b0), up);
    s.mid_at = 0.34f;
    s.sun_dir = dir(0.0f, mix(-0.10f, 0.22f, up));
    s.sun = V3{1.0f, 0.78f, 0.45f} * 2.6f;
    s.sun_r = 0.12f;
    s.halo = rgb(0xffb870) * 0.6f;
    s.halo_r = 0.6f;
    s.cumulus = 0.26f;
    s.cloud_lit = mix(rgb(0xff9a9a), rgb(0xffe8d0), up);
    s.cloud_dark = mix(rgb(0x6a4a8a), rgb(0xd090b0), up);
    s.cloud_drift = t * 0.01f;
    s.time = t;
    w.sea.time = t;
    w.sea.deep = mix(rgb(0x1a2a62), rgb(0x17608f), up);
    w.sea.body = mix(rgb(0x5a4a86), rgb(0x3aa0b0), up);
    w.sea.shallow = mix(rgb(0x8a7aa8), rgb(0x7ae0d0), up);
    w.sea.foam = rgb(0xfff0e4);
    w.sea.amp = 0.10f;
    w.land.sand = mix(rgb(0xb08a90), rgb(0xf4cf9a), up);
    w.land.wet = mix(rgb(0x6a5a78), rgb(0xb88868), up);
    w.sun_light = V3{1.0f, 0.72f, 0.45f} * mix(0.35f, 1.05f, up);
    w.ambient = mix(rgb(0x7a78b8), rgb(0xb0c0e8), up) * 0.45f;
    w.bounce = rgb(0xc08870) * 0.28f;
    w.rim = V3{1.0f, 0.75f, 0.5f} * 0.7f;
    w.fog = mix(rgb(0xc07a88), rgb(0xffdcb4), up);
    w.fog_at = 300.0f;
}

void under(World& w, float t, float depth)
{
    auto& s = w.sky;
    s.kind = Sky::Kind::Under;
    s.top = mix(rgb(0x5ae8e8), rgb(0x0d4a86), depth);
    s.mid = mix(rgb(0x0f86b0), rgb(0x062a5c), depth);
    s.low = mix(rgb(0x04345e), rgb(0x020a22), depth);
    s.halo = rgb(0x8af0f0) * 0.5f;
    s.shafts = 1.0f - 0.55f * depth;
    s.sun_dir = norm(V3{0.15f, 1.0f, 0.1f});
    s.time = t;
    w.sea.on = false;
    w.sun_light = mix(rgb(0xa0f4f0) * 0.7f, rgb(0x4a90d0) * 0.35f, depth);
    w.ambient = mix(rgb(0x4ac0d8) * 0.5f, rgb(0x1a5090) * 0.4f, depth);
    w.bounce = mix(rgb(0x0a5a80), rgb(0x041a40), depth) * 0.5f;
    w.rim = mix(rgb(0x9af8f8), rgb(0x3a80d0), depth) * 0.5f;
    w.fog = mix(rgb(0x0f7aa8), rgb(0x052252), depth);
    w.fog_at = mix(26.0f, 18.0f, depth);
    w.water_y = 1e5f;
}

void clock_weather(World& w, float t, float day)
{
    const float a = (day - std::floor(day)) * Tau;
    const float el = std::sin(a);
    World d, g, n;
    noon(d, t);
    sunset(g, t, 0.5f);
    night(n, t, 0.0f, 0.4f);
    w.sky.kind = Sky::Kind::Air;
    w.sea = d.sea;
    World low;
    low.sea = d.sea;
    blend_weather(low, n, g, smoothstep(-0.22f, 0.10f, el));
    blend_weather(w, low, d, smoothstep(0.08f, 0.55f, el));
    const float side = -std::cos(a);
    const bool up = el > -0.12f;
    w.sky.moon = !up;
    w.sky.sun_dir = norm(V3{(up ? side : -side) * 0.95f, up ? el * 0.85f + 0.02f : -el * 0.85f, 0.75f});
    w.sky.sun = up ? mix(g.sky.sun, d.sky.sun, clamp01(el)) : n.sky.sun;
    w.sky.sun_r = up ? 0.11f : 0.08f;
}

void blend_weather(World& o, const World& a, const World& b, float k)
{
    const auto c = [k](const V3& x, const V3& y) { return mix(x, y, k); };
    const auto n = [k](float x, float y) { return mix(x, y, k); };
    const Sky &p = a.sky, &q = b.sky;
    Sky& s = o.sky;
    s.top = c(p.top, q.top);
    s.mid = c(p.mid, q.mid);
    s.low = c(p.low, q.low);
    s.mid_at = n(p.mid_at, q.mid_at);
    s.halo = c(p.halo, q.halo);
    s.halo_r = n(p.halo_r, q.halo_r);
    s.cumulus = n(p.cumulus, q.cumulus);
    s.overcast = n(p.overcast, q.overcast);
    s.cloud_lit = c(p.cloud_lit, q.cloud_lit);
    s.cloud_dark = c(p.cloud_dark, q.cloud_dark);
    s.cloud_drift = n(p.cloud_drift, q.cloud_drift);
    s.sun = c(p.sun, q.sun);
    s.sun_r = n(p.sun_r, q.sun_r);
    s.sun_dir = norm(c(p.sun_dir, q.sun_dir));
    s.moon = k < 0.5f ? p.moon : q.moon;
    o.sea.deep = c(a.sea.deep, b.sea.deep);
    o.sea.body = c(a.sea.body, b.sea.body);
    o.sea.shallow = c(a.sea.shallow, b.sea.shallow);
    o.sea.foam = c(a.sea.foam, b.sea.foam);
    o.sea.amp = n(a.sea.amp, b.sea.amp);
    o.sea.crest = n(a.sea.crest, b.sea.crest);
    o.sea.glitter = n(a.sea.glitter, b.sea.glitter);
    o.land.sand = c(a.land.sand, b.land.sand);
    o.land.wet = c(a.land.wet, b.land.wet);
    o.sun_light = c(a.sun_light, b.sun_light);
    o.ambient = c(a.ambient, b.ambient);
    o.bounce = c(a.bounce, b.bounce);
    o.rim = c(a.rim, b.rim);
    o.fog = c(a.fog, b.fog);
    o.fog_at = n(a.fog_at, b.fog_at);
}

Palm& home(Stage& s, World& w, float t, float wind, float palm_height)
{
    w.land.isles[0] = {0, 0, 6.0f, 0.95f};
    w.land.count = 1;
    w.prepare();
    return s.put_in<Palm>(w, on_ground(w, 1.6f, 1.4f), palm_height, 0.28f, -0.5f, wind, t);
}

V3 on_ground(const World& w, float x, float z)
{
    return {x, w.land_height(x, z), z};
}

float call_light(const Letters& l, float t)
{
    const auto letter = [t](float at, float hold) {
        const float x = t - at;
        return x < 0.0f ? 0.0f : (x < hold ? 1.0f : std::exp(-(x - hold) / 0.10f));
    };
    return std::max({letter(l.s1, 0.07f), letter(l.o, 0.24f), letter(l.s2, 0.07f)});
}

void call_rings(World& w, const Letters& l, float t, float x, float z, float speed, const V3& color, float width)
{
    const auto ring = [&](float at, float thick) {
        const float age = t - at;
        if (age < 0.0f || age > 4.0f)
            return;
        const float r = speed * age;
        w.rings.push_back({x, z, r, width * thick * (1.0f + 0.25f * age), color * (std::exp(-age * 0.75f) * smoothstep(0.0f, 0.08f, age))});
    };
    ring(l.s1, 1.0f);
    ring(l.o, 2.2f);
    ring(l.s2, 1.0f);
}

V3 ember(float power)
{
    return rgb(0xffb24a) * power;
}

void splash(Stage& s, const V3& at, float since, float size, const V3& c, std::uint32_t seed)
{
    if (since < 0.0f || since > 1.6f)
        return;
    for (std::uint32_t i = 0; i < 70; ++i) {
        const float a = hash1(seed + i * 4u) * Tau;
        const float out = (0.25f + 0.9f * hash1(seed + i * 4u + 1u)) * size;
        const float up = (1.6f + 3.4f * hash1(seed + i * 4u + 2u)) * std::sqrt(size);
        const V3 p = at + V3{std::cos(a) * out * since, up * since - 4.9f * since * since, std::sin(a) * out * since};
        if (p.y < at.y - 0.05f)
            continue;
        dot3(s.f, s.cam, p, c * (1.0f - since / 1.6f));
    }
}

}  // namespace SongScenes::Miab56
