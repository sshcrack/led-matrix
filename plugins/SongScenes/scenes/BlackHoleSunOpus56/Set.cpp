#include "Set.h"

#include "Track.h"

namespace SongScenes::Suburb {

// ---- music ----------------------------------------------------------------
namespace {
template <typename List>
float since(const List& list, float t)
{
    const auto it = std::upper_bound(list.begin(), list.end(), t);
    return it == list.begin() ? 99.0f : t - *(it - 1);
}
float envelope(std::string_view s, float t)
{
    const float x = std::max(0.0f, t * 20.0f - 0.5f);
    const auto i = static_cast<size_t>(x);
    if (i + 1 >= s.size())
        return 0.0f;
    return mixf(static_cast<float>(s[i] - 'A'), static_cast<float>(s[i + 1] - 'A'), x - static_cast<float>(i)) / 25.0f;
}
/// Starts of the long refrain lines; the backing calls answer inside each.
constexpr std::array<float, 11> Refrains = {145.35f, 152.08f, 158.62f, 165.35f, 249.40f, 256.12f,
                                            262.80f, 269.45f, 276.00f, 282.70f, 289.28f};
}  // namespace

float snare(float t, float decay)
{
    return std::exp(-since(Track::Snares, t) / decay);
}
float kick(float t, float decay)
{
    return std::exp(-since(Track::Kicks, t) / decay);
}
float drum(float t, float decay)
{
    return std::max(snare(t, decay), 0.85f * kick(t, decay));
}
float voice(float t)
{
    return envelope(Track::Voice, t);
}
float guitar(float t)
{
    return envelope(Track::Guitar, t);
}
float bass(float t)
{
    return envelope(Track::Bass, t);
}
int hits_before(float t)
{
    return static_cast<int>(std::upper_bound(Track::Snares.begin(), Track::Snares.end(), t) - Track::Snares.begin());
}
float quarters(float t)
{
    const auto& q = Track::Quarters;
    if (t < q.front())
        return (t - q.front()) / 1.145f;
    const auto it = std::upper_bound(q.begin(), q.end(), t);
    const auto i = static_cast<size_t>(it - q.begin()) - 1;
    if (i + 1 >= q.size())
        return static_cast<float>(i) + (t - q.back()) / 1.11f;
    return static_cast<float>(i) + (t - q[i]) / (q[i + 1] - q[i]);
}
float pulse(float t, float sharp)
{
    return std::exp(-fract(quarters(t)) * sharp);
}
float call(float t)
{
    float level = 0.0f;
    for (const float r : Refrains)
        for (const float at : {2.10f, 2.72f, 3.30f, 4.45f, 5.00f, 5.45f})
            level = std::max(level, hit(t, r + at, 0.35f) * ss(r + at, r + at + 0.05f, t));
    return level;
}

// ---- looks ----------------------------------------------------------------
Look day(float sick)
{
    Look l;
    l.sun_dir = {0.25f, 0.42f, 0.86f};
    l.light_dir = {0.45f, 0.75f, -0.45f};
    l.key = mix({1.05f, 0.90f, 0.68f}, {1.10f, 0.70f, 0.28f}, sick);
    l.sky_top = mix(rgb(0x0a72c0), rgb(0x7a4a12), sick);
    l.sky_low = mix(rgb(0x7fd0d8), rgb(0xc87420), sick);
    l.sky_down = mix(rgb(0x7fb58a), rgb(0x8a6a2a), sick);
    l.amb_up = mix({0.20f, 0.29f, 0.40f}, {0.32f, 0.21f, 0.09f}, sick);
    l.amb_down = mix({0.17f, 0.15f, 0.12f}, {0.19f, 0.10f, 0.04f}, sick);
    l.fog_col = mix(rgb(0x8cc8cc), rgb(0xb8702a), sick);
    l.fog = 0.010f + 0.012f * sick;
    l.cloud_col = mix({0.85f, 0.70f, 0.66f}, {0.75f, 0.36f, 0.12f}, sick);
    l.clouds = 0.85f;
    l.rim = mix({0.30f, 0.28f, 0.25f}, {0.7f, 0.35f, 0.05f}, sick);
    l.sun_col = mix({1.9f, 1.25f, 0.35f}, {2.0f, 0.75f, 0.10f}, sick);
    l.saturation = 1.2f;
    return l;
}

Look eclipse(float t)
{
    Look l;
    const float hitk = drum(t), sing = voice(t);
    l.mode = SkyMode::Hole;
    l.sun_dir = {0.0f, 0.42f, 0.9f};
    l.light_dir = {0.12f, 0.55f, 0.75f};
    l.key = V3{1.35f, 0.66f, 0.24f} * (0.85f + 0.35f * hitk);
    l.sky_top = rgb(0x160a30);
    l.sky_low = rgb(0x4a1238);
    l.sky_down = rgb(0x1a0a1c);
    l.amb_up = {0.30f, 0.16f, 0.40f};
    l.amb_down = {0.20f, 0.10f, 0.12f};
    l.fog_col = rgb(0x3c1230);
    l.fog = 0.014f;
    l.rim = V3{1.6f, 0.8f, 0.28f} * (0.8f + 0.5f * hitk);
    l.clouds = 0.6f;
    l.cloud_col = rgb(0x74203e);
    l.swirl = 1.0f;
    // The second refrain burns violet instead of crimson
    const float violet = ss(112.6f, 113.6f, t);
    l.cloud_col = mix(l.cloud_col, rgb(0x4a2a96), violet);
    l.sky_top = mix(l.sky_top, rgb(0x0a0a34), violet);
    l.sky_low = mix(l.sky_low, rgb(0x2a1460), violet);
    l.fog_col = mix(l.fog_col, rgb(0x241450), violet);
    l.amb_up = mix(l.amb_up, {0.20f, 0.20f, 0.46f}, violet);
    l.corona_far = mix(l.corona_far, {0.22f, 0.03f, 0.16f}, violet);
    l.reach = mixf(1.0f, 0.72f, violet);
    l.sun_radius = 0.20f;
    l.corona = 0.75f + 0.45f * hitk + 0.35f * sing;
    l.ring = 0.8f + 0.5f * hitk + 0.4f * sing;
    l.saturation = 1.25f;
    l.vignette = 0.3f;
    return l;
}

Look damp()
{
    Look l;
    l.mode = SkyMode::Plain;
    l.sun_dir = {0.2f, 0.5f, 0.8f};
    l.light_dir = {-0.35f, 0.8f, -0.3f};
    l.key = {0.36f, 0.50f, 0.62f};
    l.sky_top = rgb(0x24404c);
    l.sky_low = rgb(0x6d8f92);
    l.sky_down = rgb(0x2b4045);
    l.amb_up = {0.17f, 0.27f, 0.33f};
    l.amb_down = {0.08f, 0.12f, 0.13f};
    l.fog_col = rgb(0x5d8084);
    l.fog = 0.045f;
    l.cloud_col = rgb(0x3b5a64);
    l.clouds = 0.8f;
    l.rim = {0.20f, 0.30f, 0.34f};
    l.saturation = 1.15f;
    return l;
}

// ---- places ---------------------------------------------------------------
V3 candy(int i, int part)
{
    static const std::array<std::array<V3, 3>, 6> c = {{
        {rgb(0xff8fa8), rgb(0x3f6f9f), rgb(0xfff0c0)},
        {rgb(0x8fe0c8), rgb(0xc2473d), rgb(0xffd23f)},
        {rgb(0xffe08a), rgb(0x3d8f7a), rgb(0xe0483e)},
        {rgb(0xa6c8ff), rgb(0x8a4a9a), rgb(0xffffff)},
        {rgb(0xffb27a), rgb(0x4a5fa8), rgb(0x2f7f6f)},
        {rgb(0xd7a8ff), rgb(0xb8543a), rgb(0x3aa0c0)},
    }};
    return c[static_cast<size_t>(((i % 6) + 6) % 6)][static_cast<size_t>(part)];
}

Surface lawn(V3 p, float drab)
{
    Surface s;
    const bool stripe = fract(p.x * 0.42f + 0.21f) < 0.5f;
    const V3 a = stripe ? rgb(0x55c24a) : rgb(0x3aa23c);
    const V3 b = stripe ? rgb(0x4a6b52) : rgb(0x3d5b48);
    s.albedo = mix(a, b, drab) * (0.75f + 0.5f * vnoise({p.x * 7.0f, 0.0f, p.z * 7.0f}));
    return s;
}

Surface street(V3 p, float dist, float wet, float drab)
{
    const float ax = std::fabs(p.x);
    Surface s;
    if (ax < 1.95f) {
        s.albedo = mix(rgb(0x6a6470), rgb(0x3c4448), std::max(drab, wet)) * (0.85f + 0.3f * vnoise({p.x * 6.0f, 1.0f, p.z * 6.0f}));
        if (ax < 0.07f && fract(p.z / 2.4f) < 0.5f)
            s.albedo = mix(rgb(0xffd84a), rgb(0xb8a458), drab);
    }
    else if (ax < 2.15f) {
        s.albedo = mix(rgb(0xe8e0d8), rgb(0x8a9698), drab);
    }
    else if (ax < 3.0f) {
        s.albedo = mix(rgb(0xd8c0b0), rgb(0x76868a), drab) * (fract(p.z * 0.8f) < 0.04f ? 0.7f : 1.0f);
    }
    else {
        s = lawn(p, drab);
        const float path = fract((p.z + 0.35f) / 6.0f);
        if (ax < 4.5f && path < 0.117f)
            s.albedo = mix(rgb(0xf0d8c0), rgb(0x86969a), drab);
    }
    if (wet > 0.0f) {
        const float n = fbm({p.x * 0.8f, 3.0f, p.z * 0.5f}, 3);
        s.mirror = wet * (ax < 1.95f ? mixf(0.45f, 0.95f, ss(0.45f, 0.56f, n)) : 0.18f);
        const float w = 0.012f * sat(1.0f - dist * 0.05f);
        s.bump = V3{vnoise(p * 9.0f) - 0.5f, 0.0f, vnoise(p * 9.0f + V3{40.0f, 0.0f, 0.0f}) - 0.5f} * w;
        s.albedo = s.albedo * (1.0f - 0.45f * wet);
    }
    return s;
}

void town(Ctx& c, const Town& w)
{
    for (int i = 0; i < w.rows; ++i)
        for (const int side : {-1, 1}) {
            const int id = i * 2 + (side > 0 ? 1 : 0);
            const float z = w.z0 + static_cast<float>(i) * w.step;
            const float sx = static_cast<float>(side);
            const V3 grey{0.28f, 0.36f, 0.38f};
            Obj& h = c.s.add(Kind::House, {sx * w.side, 0.0f, z}, -sx * Pi * 0.5f);
            for (size_t p = 0; p < 3; ++p) h.col[p] = mix(candy(id * 5 + 1, static_cast<int>(p)), grey, w.tint * 0.72f);
            h.p[0] = w.windows * (hashi(id, 3) > 0.25f ? 1.0f : 0.15f);
            h.p[3] = id % 3 == 1 ? 0.35f : 0.0f;
            if (h.p[3] > 0.2f)
                h.p[3] = 0.55f;
            if (w.each)
                w.each(h, id);
            if (w.trees) {
                Obj& t =
                    c.s.add(Kind::Tree, {sx * (w.side - 0.6f), 0.0f, z + w.step * 0.5f}, hashi(id) * 6.0f, 0.95f + 0.35f * hashi(id, 9));
                t.col[0] = mix(id % 2 ? rgb(0x3fae5a) : rgb(0xff9ab8), rgb(0x3c564c), w.tint * 0.9f);
                t.col[1] = rgb(0x6a4030);
            }
            if (w.props) {
                Obj& m = c.s.add(Kind::Mailbox, {sx * 3.15f, 0.0f, z - 0.9f}, -sx * Pi * 0.5f);
                m.col[0] = mix(candy(id + 2, 0), grey, w.tint * 0.7f);
            }
        }
}

namespace {
/// Whirl of light and dust in the plane y = 0 around the origin.
V3 whirl(V3 p, float t, float hot)
{
    const float r = std::hypot(p.x, p.z);
    const float a = std::atan2(p.z, p.x) + 5.0f * std::log(r + 0.2f) + t * 1.3f;
    const float n = fbm({std::cos(a) * 2.0f, std::sin(a) * 2.0f, r * 0.9f + t * 0.8f}, 4);
    const float arm = 0.5f + 0.5f * std::cos(a * 2.0f);
    const float k = ss(0.35f, 0.75f, n * 0.75f + arm * 0.25f);
    const V3 col = mix({1.7f, 0.95f, 0.30f}, {0.55f, 0.06f, 0.30f}, ss(1.0f, 6.0f, r));
    return col * (k * hot * std::exp(-r * 0.20f)) + V3{2.2f, 1.6f, 0.9f} * std::exp(-std::pow((r - 1.28f) / 0.09f, 2.0f));
}

}  // namespace

void drain(Ctx& c, float hot)
{
    c.s.look = eclipse(c.t);
    auto& l = c.s.look;
    l.mode = SkyMode::Plain;
    l.clouds = 0.0f;
    l.stars = 0.5f;
    l.sky_top = l.sky_low = l.sky_down = rgb(0x0c0618);
    l.fog = 0.0f;
    l.light_dir = {0.0f, 1.0f, -0.3f};
    l.point_pos = {0.0f, 0.6f, 0.0f};
    l.point_col = V3{16.0f, 8.0f, 2.8f} * hot;
    l.key = {0.35f, 0.22f, 0.30f};
    l.cast_shadows = false;
    const float t = c.t;
    c.s.ground_y = 0.0f;
    c.s.ground_mat = [=](V3 p, float) {
        Surface s;
        s.albedo = {0.0f, 0.0f, 0.0f};
        const float r = std::hypot(p.x, p.z);
        s.emission = r < 1.2f ? V3{} : whirl(p, t, hot) + rgb(0x0c0618);
        return s;
    };
}

// ---- cast -----------------------------------------------------------------
Pose stand(float t, float seed)
{
    Pose p;
    p.head_roll = 0.05f * std::sin(t * 1.1f + seed * 7.0f);
    p.lean = 0.02f * std::sin(t * 1.4f + seed * 3.0f);
    return p;
}

Pose walk(float phase, float stride)
{
    // One step per unit of phase.
    Pose p;
    const float a = phase * Pi;
    const float s = std::sin(a);
    p.leg = {s * stride, -s * stride};
    p.knee = {stride * 1.3f * sat(-std::cos(a)) + 0.08f, stride * 1.3f * sat(std::cos(a)) + 0.08f};
    p.arm = {-s * stride * 0.7f, s * stride * 0.7f};
    p.elbow = {0.35f, 0.35f};
    p.crouch = 0.05f * std::fabs(s) * stride * 1.6f;
    p.lean = 0.07f;
    p.twist = 0.12f * s;
    return p;
}

Pose float_pose(float t, float seed)
{
    Pose p;
    const float w = t * 1.3f + seed * 11.0f;
    p.arm = {1.9f + 0.5f * std::sin(w), 2.1f + 0.5f * std::sin(w * 0.9f + 1.0f)};
    p.spread = {0.75f + 0.25f * std::sin(w * 0.7f), 0.75f + 0.25f * std::cos(w * 0.8f)};
    p.elbow = {0.4f, 0.3f + 0.2f * std::sin(w)};
    p.leg = {0.35f * std::sin(w * 1.1f) - 0.1f, -0.35f * std::sin(w * 1.1f) - 0.1f};
    p.knee = {0.5f + 0.3f * std::sin(w), 0.5f - 0.3f * std::sin(w)};
    p.head_pitch = -0.45f;
    return p;
}

Pose wave_pose(float t, float seed)
{
    Pose p = stand(t, seed);
    p.arm[1] = 2.6f;
    p.spread[1] = 0.45f;
    p.elbow[1] = 0.35f + 0.35f * std::sin(quarters(t) * Tau + seed);
    p.head_roll += 0.10f * std::sin(quarters(t) * Pi);
    return p;
}

Obj& hero(Ctx& c, V3 pos, float yaw, const Pose& pose, Face face)
{
    Obj& o = c.s.person(pos, yaw, pose);
    o.p[0] = static_cast<float>(face);
    o.col = {rgb(0x2a3050), rgb(0x232840), rgb(0x201512)};
    return o;
}

Obj& neighbor(Ctx& c, int who, V3 pos, float yaw, const Pose& pose, Face face)
{
    static const std::array<V3, 6> clothes = {rgb(0xff5f8f), rgb(0xffc531), rgb(0x35b8a8), rgb(0xff7a3a), rgb(0x6f8fff), rgb(0xb06fe0)};
    static const std::array<V3, 4> hair = {rgb(0xd8a040), rgb(0x5a2f1a), rgb(0x8a3a1a), rgb(0x2a1a18)};
    const auto k = static_cast<size_t>(((who % 6) + 6) % 6);
    Obj& o = c.s.person(pos, yaw, pose, who % 2 == 0);
    o.p[0] = static_cast<float>(face);
    o.p[7] = who % 4 == 0 ? 1.0f : 0.0f;
    o.p[4] = face == FaceVoid ? 1.0f : 0.0f;
    o.col = {clothes[k], rgb(0xd8ccb8), hair[static_cast<size_t>(((who % 4) + 4) % 4)]};
    return o;
}

M3 aim(V3 dir, float spin)
{
    const V3 y = norm(dir);
    const V3 ref = std::fabs(y.z) > 0.9f ? V3{1.0f, 0.0f, 0.0f} : V3{0.0f, 0.0f, 1.0f};
    const V3 x = norm(cross(y, ref));
    const V3 z = cross(x, y);
    const float cs = std::cos(spin), sn = std::sin(spin);
    return {x * cs + z * sn, y, z * cs - x * sn};
}
M3 face_to(V3 dir, float roll)
{
    const V3 z = norm(dir);
    const V3 ref = std::fabs(z.y) > 0.98f ? V3{0.0f, 0.0f, 1.0f} : V3{0.0f, 1.0f, 0.0f};
    const V3 x = norm(cross(ref, z));
    const V3 y = cross(z, x);
    const float cs = std::cos(roll), sn = std::sin(roll);
    return {x * cs + y * sn, y * cs - x * sn, z};
}

Obj& umbrella(Ctx& c, V3 hand, V3 dir, float open, float invert, float scale, float spin)
{
    Obj& o = c.s.add(Kind::Umbrella, hand, 0.0f, scale);
    o.rot = aim(dir, spin);
    o.p[0] = open;
    o.p[1] = invert;
    o.col[0] = rgb(0xe8101c);
    o.glow = 0.12f;
    return o;
}

void snake(Ctx& c, const std::function<V3(float)>& path, float head, float length, float radius, float mouth, bool bright)
{
    const float seg = radius * 1.7f;
    const int n = std::max(8, static_cast<int>(length / seg));
    std::vector<V3> chunk;
    constexpr int Per = 7;
    const auto body = [&](Obj& o) {
        o.col = bright ? std::array<V3, 3>{rgb(0x1f9a3a), rgb(0xf4e04a), rgb(0xd8e8a0)}
                       : std::array<V3, 3>{rgb(0x0f4a34), rgb(0x8fbf4a), rgb(0x9ab088)};
    };
    for (int i = 0; i < n; i += Per) {
        chunk.clear();
        for (int j = 0; j <= Per; ++j) chunk.push_back(path(head - static_cast<float>(std::min(i + j, n)) * seg));
        const auto rad = [&](int k) {
            const float q = static_cast<float>(std::min(k, n)) / static_cast<float>(n);
            return radius * (0.72f + 0.45f * ss(0.0f, 0.12f, q)) * (1.0f - 0.85f * ss(0.7f, 1.0f, q));
        };
        body(c.s.chain(chunk, rad(i), rad(i + Per), static_cast<float>(i) * seg));
        if (i + Per >= n)
            break;
    }
    const V3 at = path(head), fwd = norm(at - path(head - seg * 1.2f));
    const M3 rot = face_to(fwd);
    for (const float jaw : {1.0f, -1.0f}) {
        Obj& h = c.s.add(Kind::Ball, at + rot.to_world({0.0f, jaw * radius * 0.28f, radius * 0.6f}), 0.0f, radius * 1.45f);
        const float a = jaw * mouth * -0.55f;
        const V3 z = rot.to_world({0.0f, -std::sin(a), std::cos(a)});
        h.rot = {rot.x, cross(z, rot.x), z};
        h.p[0] = 0.46f;
        h.p[1] = 0.7f;
        h.col[0] = jaw > 0.0f ? (bright ? rgb(0x1f9a3a) : rgb(0x0f4a34)) : rgb(0xd8e8a0);
    }
    for (const float side : {-1.0f, 1.0f}) {
        Obj& e = c.s.add(Kind::Ball, at + rot.to_world({side * radius * 0.75f, radius * 0.92f + mouth * radius * 0.35f, radius * 0.85f}),
                         0.0f, radius * 0.36f);
        e.col[0] = rgb(0xffb400);
        e.glow = 1.2f;
        Obj& p = c.s.add(Kind::Ball, at + rot.to_world({side * radius * 0.86f, radius * 0.97f + mouth * radius * 0.35f, radius * 1.12f}),
                         0.0f, radius * 0.17f);
        p.col[0] = {0.0f, 0.0f, 0.0f};
    }
    const float flick = sat(0.5f + std::sin(c.t * 17.0f)) * (0.5f + mouth);
    const V3 tip = at + rot.to_world({0.0f, 0.0f, radius * (2.0f + 1.6f * flick)});
    for (const float side : {-1.0f, 1.0f}) {
        Obj& f =
            c.s.chain({at + fwd * (radius * 1.4f), tip, tip + rot.to_world({side * radius * 0.4f, radius * 0.1f, radius * 0.7f * flick})},
                      radius * 0.09f, radius * 0.06f);
        f.col = {rgb(0xff1030), rgb(0xff1030), rgb(0xff1030)};
        f.glow = 0.5f;
    }
}

void rising(Ctx& c, float from, int count, float spread, float speed, float depth)
{
    for (int i = 0; i < count; ++i) {
        const float leave = from + 3.2f * hashi(i, 91);
        const float age = std::max(0.0f, c.t - leave);
        const float a = hashi(i, 92) * Tau;
        const float y = 0.1f + speed * age * (0.5f + 0.25f * age);
        if (y > 14.0f)
            continue;
        const float r = spread * (0.35f + 0.65f * hashi(i, 93)) / (1.0f + 0.08f * y);
        const V3 p{std::cos(a + 0.12f * y) * r, y, depth + std::sin(a + 0.12f * y) * r * 0.8f + 0.5f * y};
        const float spin = age * (1.0f + 2.0f * hashi(i, 94));
        Kind kind = Kind::Duck;
        switch (i % 6) {
            case 0:
                kind = Kind::Duck;
                break;
            case 1:
                kind = Kind::Mailbox;
                break;
            case 2:
                kind = Kind::Fence;
                break;
            case 3:
                kind = Kind::Sunflower;
                break;
            case 4:
                kind = Kind::Balloon;
                break;
            default:
                kind = Kind::Tree;
                break;
        }
        Obj& o = c.s.add(kind, p, a, kind == Kind::Tree ? 0.6f : 0.85f);
        o.rot = euler(a + spin, 0.6f * std::sin(spin), 0.7f * std::sin(spin * 0.7f + a));
        if (kind == Kind::Fence)
            o.p[0] = 0.6f;
        if (kind == Kind::Mailbox)
            o.col[0] = candy(i, 0);
        if (kind == Kind::Balloon)
            o.col[0] = candy(i, 2);
        if (kind == Kind::Tree) {
            o.col[0] = rgb(0x3fae5a);
            o.col[1] = rgb(0x6a4030);
        }
        if (kind == Kind::Sunflower) {
            o.col[0] = rgb(0xffc400);
            o.col[1] = rgb(0x2f8f2a);
        }
        o.shadow = false;
    }
}

// ---- particles and picture work -------------------------------------------
void rain(Ctx& c, float flow, float amount, V3 color, float streak_len)
{
    const int n = static_cast<int>(520.0f * amount);
    const V3 o = c.s.cam.pos;
    const V3 f = norm(c.s.cam.target - o);
    constexpr float Box = 14.0f, High = 11.0f;
    for (int i = 0; i < n; ++i) {
        const float speed = 0.8f + 0.4f * hashi(i, 4);
        const float x = (hashi(i, 1) - 0.5f) * Box, z = (hashi(i, 2) - 0.5f) * Box;
        const V3 mid = o + f * 6.5f;
        const float y = High * (1.0f - fract(hashi(i, 3) + flow * speed / High)) - 0.2f;
        const V3 p{mid.x + x, y, mid.z + z};
        c.s.streak(c.img, p, p + V3{0.0f, streak_len * speed, 0.0f}, color * (0.6f + 0.6f * hashi(i, 6)), 0.35f);
    }
}

void bubbles(Ctx& c, V3 at, int count, float rise, float spread, V3 color, float size)
{
    for (int i = 0; i < count; ++i) {
        const float ph = fract(hashi(i, 21) + c.t * rise * (0.6f + 0.8f * hashi(i, 22)));
        const float a = hashi(i, 23) * Tau;
        const V3 p =
            at + V3{std::cos(a) * spread * hashi(i, 24) + 0.12f * std::sin(c.t * 3.0f + a), ph * 3.6f, std::sin(a) * spread * hashi(i, 25)};
        c.s.dot3(c.img, p, size * (0.4f + 0.9f * hashi(i, 26)), color * (1.0f - ph));
    }
}

void dust(Ctx& c, V3 at, float age, int count, float speed, V3 color, float size)
{
    if (age < 0.0f)
        return;
    for (int i = 0; i < count; ++i) {
        const V3 d = norm({hashi(i, 31) - 0.5f, hashi(i, 32) * 0.7f, hashi(i, 33) - 0.5f});
        const float r = speed * (1.0f - std::exp(-age * 2.2f)) * (0.4f + 0.8f * hashi(i, 34));
        c.s.dot3(c.img, at + d * r + V3{0.0f, -0.25f * age * age, 0.0f}, size * (0.5f + hashi(i, 35)), color,
                 std::exp(-age * 1.3f) * 0.9f + 0.001f);
    }
}

void ripple(Image& img, float amount, float freq, float phase)
{
    static thread_local Image src;
    src = img;
    for (int y = 0; y < Size; ++y) {
        const float fy = static_cast<float>(y);
        const float off = amount * (std::sin(fy * freq + phase) + 0.5f * std::sin(fy * freq * 2.3f - phase * 1.7f));
        for (int x = 0; x < Size; ++x) img.at(x, y) = src.sample(static_cast<float>(x) + off, fy);
    }
}

void shake(Ctx& c, float amount)
{
    const V3 o{(vnoise({c.t * 17.0f, 0.0f, 0.0f}) - 0.5f) * amount, (vnoise({c.t * 19.0f, 5.0f, 0.0f}) - 0.5f) * amount, 0.0f};
    c.s.cam.pos += o;
    c.s.cam.target += V3{-o.y, o.x, 0.0f};
    c.s.cam.roll += (vnoise({c.t * 13.0f, 9.0f, 0.0f}) - 0.5f) * amount * 0.4f;
}

void zoom(Image& img, float scale, float cx, float cy, float turn)
{
    static thread_local Image src;
    src = img;
    const float ox = cx * Size, oy = cy * Size, cs = std::cos(turn) / scale, sn = std::sin(turn) / scale;
    for (int y = 0; y < Size; ++y)
        for (int x = 0; x < Size; ++x) {
            const float dx = static_cast<float>(x) - ox, dy = static_cast<float>(y) - oy;
            img.at(x, y) = src.sample(ox + dx * cs - dy * sn, oy + dx * sn + dy * cs);
        }
}

void fade(Image& img, V3 color, float k)
{
    if (k <= 0.0f)
        return;
    for (V3& p : img.px) p = mix(p, color, sat(k));
}

void kaleidoscope(Image& img, int n, float turn, float scale)
{
    static thread_local Image src;
    src = img;
    const float wedge = Pi / static_cast<float>(n);
    for (int y = 0; y < Size; ++y)
        for (int x = 0; x < Size; ++x) {
            const float dx = static_cast<float>(x) - 63.5f, dy = static_cast<float>(y) - 63.5f;
            const float r = std::hypot(dx, dy) / scale;
            float a = std::atan2(dy, dx) / wedge + 0.5f * turn;
            a = std::fabs(fract(a * 0.5f) * 2.0f - 1.0f) * wedge + turn;
            img.at(x, y) = src.sample(63.5f + std::cos(a) * r, 63.5f + std::sin(a) * r);
        }
}

void blur(Image& img, float radius)
{
    static thread_local Image src;
    for (int pass = 0; pass < 2; ++pass) {
        src = img;
        for (int y = 0; y < Size; ++y)
            for (int x = 0; x < Size; ++x) {
                V3 sum;
                for (int k = -2; k <= 2; ++k) {
                    const float o = static_cast<float>(k) * radius * 0.5f;
                    sum += src.sample(static_cast<float>(x) + (pass == 0 ? o : 0.0f), static_cast<float>(y) + (pass == 0 ? 0.0f : o));
                }
                img.at(x, y) = sum * 0.2f;
            }
    }
}

void ring2d(Image& img, float cx, float cy, float r, float w, V3 color)
{
    for (int y = 0; y < Size; ++y)
        for (int x = 0; x < Size; ++x) {
            const float d = std::fabs(std::hypot(static_cast<float>(x) - cx, static_cast<float>(y) - cy) - r);
            img.at(x, y) += color * sat(1.0f - d / w);
        }
}

}  // namespace SongScenes::Suburb
