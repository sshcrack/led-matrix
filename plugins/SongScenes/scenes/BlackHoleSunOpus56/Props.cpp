// Shapes and paint of everything on the set: people, masks, houses, props.
// All distances are in the object's local space, y up, front towards +z.

#include "World.h"

namespace SongScenes::Suburb {

namespace {

float box(V3 p, V3 h, float r)
{
    const V3 q{std::fabs(p.x) - h.x + r, std::fabs(p.y) - h.y + r, std::fabs(p.z) - h.z + r};
    const V3 o{std::max(q.x, 0.0f), std::max(q.y, 0.0f), std::max(q.z, 0.0f)};
    return len(o) + std::min(std::max(q.x, std::max(q.y, q.z)), 0.0f) - r;
}
float capsule(V3 p, V3 a, V3 b, float r0, float r1)
{
    const V3 pa = p - a, ba = b - a;
    const float h = sat(dot(pa, ba) / std::max(dot(ba, ba), 1e-8f));
    return len(pa - ba * h) - mixf(r0, r1, h);
}
float ellipsoid(V3 p, V3 r)
{
    const float k0 = len({p.x / r.x, p.y / r.y, p.z / r.z});
    const float k1 = len({p.x / (r.x * r.x), p.y / (r.y * r.y), p.z / (r.z * r.z)});
    return k1 > 1e-6f ? k0 * (k0 - 1.0f) / k1 : -std::min(r.x, std::min(r.y, r.z));
}
float smin(float a, float b, float k)
{
    const float h = std::max(k - std::fabs(a - b), 0.0f) / k;
    return std::min(a, b) - h * h * k * 0.25f;
}
float cylinder(V3 p, float r, float h, float round)
{
    const float dx = std::sqrt(p.x * p.x + p.z * p.z) - r + round, dy = std::fabs(p.y) - h + round;
    const float ox = std::max(dx, 0.0f), oy = std::max(dy, 0.0f);
    return std::min(std::max(dx, dy), 0.0f) + std::sqrt(ox * ox + oy * oy) - round;
}
float torus(V3 p, float major, float minor)
{
    const float q = std::sqrt(p.x * p.x + p.z * p.z) - major;
    return std::sqrt(q * q + p.y * p.y) - minor;
}
/// Keeps the nearest part and its material.
struct Union {
    float d = 1e9f;
    int m = 0;
    void add(float dd, int mm)
    {
        if (dd < d) {
            d = dd;
            m = mm;
        }
    }
};

V3 bend_dir(float swing, float spread, float side)
{
    const float c = std::cos(spread);
    return {side * std::sin(spread), -std::cos(swing) * c, std::sin(swing) * c};
}

constexpr V3 HeadR{0.27f, 0.30f, 0.26f};

float head_dist(V3 h, float face, int& mat)
{
    Union u;
    if (face < 0.5f) {  // hood/hair behind, a mask plate in front
        u.add(ellipsoid(h, HeadR), 1);
        const float plate = ellipsoid(h - V3{0.0f, -0.01f, 0.015f}, HeadR * 1.08f);
        const float nose = ellipsoid(h - V3{0.0f, -0.03f, 0.295f}, {0.035f, 0.06f, 0.05f});
        u.add(std::max(smin(plate, nose, 0.05f), 0.045f - h.z), 0);
    }
    else if (face < 1.5f) {  // nobody inside: a hollow hood
        const float shell = std::max(ellipsoid(h, HeadR), -ellipsoid(h - V3{0.0f, 0.0f, 0.16f}, {0.215f, 0.245f, 0.27f}));
        u.add(shell, 1);
        u.add(ellipsoid(h, HeadR * 0.72f), 9);
    }
    else {  // the real face
        const float skull = ellipsoid(h, HeadR * 0.97f);
        const float jaw = ellipsoid(h - V3{0.0f, -0.13f, 0.05f}, {0.17f, 0.18f, 0.18f});
        const float nose = capsule(h, {0.0f, 0.03f, 0.245f}, {0.0f, -0.055f, 0.285f}, 0.022f, 0.036f);
        const float ears = ellipsoid({std::fabs(h.x) - 0.262f, h.y + 0.01f, h.z}, {0.03f, 0.06f, 0.045f});
        u.add(smin(smin(skull, jaw, 0.06f), std::min(nose, ears), 0.03f), 8);
        const float hair =
            std::max(ellipsoid(h - V3{0.0f, 0.035f, -0.03f}, HeadR * 1.09f), 0.10f - h.y - 0.9f * std::max(0.0f, -h.z + 0.02f));
        u.add(std::max(hair, h.z - 0.17f - 0.35f * (h.y - 0.10f)), 1);
    }
    mat = u.m;
    return u.d;
}

float umbrella_dist(V3 p, float open, float invert, int& mat)
{
    // Origin at the hand; the canopy hub sits one unit up the shaft.
    Union u;
    u.add(capsule(p, {0.0f, -0.12f, 0.0f}, {0.0f, 1.12f, 0.0f}, 0.022f, 0.016f), 1);
    const V3 hook{p.x - 0.07f, p.y + 0.12f, p.z};
    u.add(std::max(std::sqrt(std::pow(std::sqrt(hook.x * hook.x + hook.y * hook.y) - 0.07f, 2.0f) + hook.z * hook.z) - 0.024f, hook.y), 1);
    const float r = std::sqrt(p.x * p.x + p.z * p.z);
    if (open < 0.05f) {
        u.add(capsule(p, {0.0f, 0.18f, 0.0f}, {0.0f, 1.0f, 0.0f}, 0.075f, 0.03f), 0);
    }
    else {
        const float big = 0.16f + 0.86f * open;
        const float a = std::atan2(p.z, p.x);
        const float rib = std::fabs(std::sin(a * 4.0f));
        const float edge = big * (1.0f - 0.07f * rib);
        const float k = r / big;
        const float drop = mixf(0.80f, 0.40f, open) * mixf(1.0f, -1.15f, invert);
        const float y = 1.05f - drop * k * k - 0.03f * rib * k;
        const float slope = 2.0f * drop * k / big;
        float shell = (std::fabs(p.y - y)) / std::sqrt(1.0f + slope * slope) - 0.016f;
        shell = std::max(shell, r - edge);
        u.add(shell * 0.8f, 0);
    }
    mat = u.m;
    return u.d;
}

}  // namespace

float object_distance(const Obj& o, V3 q, const std::vector<V3>& points, int& mat);
Surface object_surface(const Obj& o, V3 q, int mat, V3 n, const std::vector<V3>& points);

float object_distance(const Obj& o, V3 q, const std::vector<V3>& points, int& mat)
{
    Union u;
    switch (o.kind) {
        case Kind::House: {
            const float tall = 0.9f + o.p[3];
            u.add(box(q - V3{0.0f, tall, 0.0f}, {1.25f, tall, 1.0f}, 0.04f), 0);
            // Gable roof, ridge along x.
            const V3 r = q - V3{0.0f, 2.0f * tall, 0.0f};
            const float slope = (std::fabs(r.z) * 0.62f + r.y * 0.78f) - 0.72f;
            const float roof = std::max(std::max(slope, -r.y - 0.04f), std::fabs(r.x) - 1.42f);
            u.add(roof, 1);
            u.add(box(q - V3{0.75f, 2.0f * tall + 0.75f, -0.35f}, {0.15f, 0.42f, 0.15f}, 0.02f), 2);
            u.add(box(q - V3{0.0f, 0.06f, 1.12f}, {0.34f, 0.07f, 0.2f}, 0.02f), 3);
            const float awning = box(q - V3{0.0f, 1.12f, 1.12f}, {0.38f, 0.035f, 0.2f}, 0.02f);
            u.add(awning, 1);
            if (o.p[4] > 0.0f) {
                const float lump = 0.16f * std::sin(q.x * 5.1f) * std::sin(q.z * 4.7f + 1.0f) + 0.10f * std::sin(q.y * 7.0f + q.x * 3.0f);
                u.add((ellipsoid(q - V3{0.0f, -0.05f, 0.0f}, {1.75f, 0.95f * o.p[4], 1.4f}) + lump) * 0.6f, q.y > -0.06f ? 5 : 4);
            }
            break;
        }
        case Kind::Tree: {
            const float s = o.p[0] * q.y;
            const V3 t{q.x - s, q.y, q.z};
            u.add(capsule(t, {0.0f, 0.0f, 0.0f}, {0.0f, 1.2f, 0.0f}, 0.13f, 0.08f), 1);
            float c = len(t - V3{0.0f, 1.75f, 0.0f}) - 0.72f;
            c = smin(c, len(t - V3{0.42f, 1.45f, 0.2f}) - 0.42f, 0.18f);
            c = smin(c, len(t - V3{-0.4f, 1.5f, -0.1f}) - 0.45f, 0.18f);
            u.add(c, 0);
            break;
        }
        case Kind::Sunflower: {
            const float w = o.p[0];
            const V3 a{0.0f, 0.0f, 0.0f}, b{0.03f, 0.95f - 0.1f * w, 0.02f + 0.08f * w};
            const float ang = mixf(0.35f, -2.0f, w);  // head pitch: up to hanging
            const V3 dir{0.0f, std::sin(ang), std::cos(ang)};
            const V3 c = b + V3{0.0f, 0.16f - 0.28f * w, 0.05f + 0.20f * w};
            u.add(capsule(q, a, b, 0.035f, 0.03f), 2);
            u.add(capsule(q, b, c, 0.03f, 0.03f), 2);
            u.add(ellipsoid(q - V3{0.16f, 0.45f - 0.12f * w, 0.03f}, {0.17f, 0.03f + 0.03f * w, 0.08f}), 2);
            u.add(ellipsoid(q - V3{-0.16f, 0.6f - 0.15f * w, 0.03f}, {0.17f, 0.03f + 0.03f * w, 0.08f}), 2);
            const V3 rel = q - c;
            const V3 side{1.0f, 0.0f, 0.0f};
            const V3 vert = cross(dir, side);
            const V3 h{dot(rel, side), dot(rel, vert), dot(rel, dir)};
            const float rr = std::sqrt(h.x * h.x + h.y * h.y);
            const float petals = 0.30f * (1.0f - 0.18f * w) + 0.045f * std::cos(std::atan2(h.y, h.x) * 11.0f);
            u.add(std::max(rr - petals, std::fabs(h.z + 0.25f * w * rr) - 0.022f) * 0.8f, 0);
            u.add(ellipsoid(h - V3{0.0f, 0.0f, 0.02f}, {0.15f, 0.15f, 0.055f}), 1);
            break;
        }
        case Kind::Person: {
            const Rig& r = o.rig;
            if (r.skirt) {
                const V3 a = r.pelvis + V3{0.0f, -0.28f, 0.0f};
                u.add(capsule(q, a, r.chest, 0.27f, 0.15f), 3);
                u.d = std::max(u.d, a.y - 0.06f - q.y);
            }
            else {
                float body = capsule(q, r.pelvis, r.chest, 0.15f, 0.185f);
                body = smin(body, capsule(q, r.shoulder[0], r.shoulder[1], 0.075f, 0.075f), 0.08f);
                u.add(body, 3);
            }
            u.add(capsule(q, r.chest, r.neck, 0.06f, 0.06f), 4);
            for (size_t i = 0; i < 2; ++i) {
                u.add(smin(capsule(q, r.shoulder[i], r.elbow[i], 0.066f, 0.055f), capsule(q, r.elbow[i], r.hand[i], 0.055f, 0.045f), 0.03f),
                      5);
                u.add(len(q - r.hand[i]) - 0.066f, 4);
                u.add(smin(capsule(q, r.hip[i], r.knee[i], 0.085f, 0.07f), capsule(q, r.knee[i], r.foot[i], 0.07f, 0.055f), 0.03f),
                      r.skirt ? 4 : 6);
                u.add(ellipsoid(q - r.foot[i] - V3{0.0f, -0.02f, 0.06f}, {0.075f, 0.055f, 0.14f}), 7);
            }
            const V3 h = r.head_rot.to_local(q - r.head);
            const float near_head = len(h) - 0.42f;
            if (near_head < 0.1f) {
                int m = 0;
                const float d = head_dist(h, o.p[0], m);
                u.add(d, m);
            }
            else {
                u.add(near_head, 1);
            }
            break;
        }
        case Kind::Mask: {
            const V3 h = q;
            const V3 r = HeadR * 1.08f;
            const float shell = std::max(std::max(ellipsoid(h, r), -ellipsoid(h, r * 0.9f)), 0.03f - h.z);
            const float nose = ellipsoid(h - V3{0.0f, -0.02f, 0.28f}, {0.035f, 0.06f, 0.05f});
            u.add(std::min(shell, nose), 0);
            break;
        }
        case Kind::Umbrella: {
            int m = 0;
            const float d = umbrella_dist(q, o.p[0], o.p[1], m);
            u.add(d, m);
            break;
        }
        case Kind::Duck: {
            float b = ellipsoid(q - V3{0.0f, 0.24f, 0.0f}, {0.30f, 0.23f, 0.42f});
            b = smin(b, ellipsoid(q - V3{0.0f, 0.36f, -0.36f}, {0.12f, 0.10f, 0.16f}), 0.12f);
            b = smin(b, len(q - V3{0.0f, 0.60f, 0.20f}) - 0.21f, 0.07f);
            u.add(b, 0);
            u.add(ellipsoid(q - V3{0.0f, 0.57f, 0.44f}, {0.10f, 0.04f, 0.11f}), 1);
            u.add(len(V3{std::fabs(q.x) - 0.115f, q.y - 0.67f, q.z - 0.34f}) - 0.036f, 2);
            break;
        }
        case Kind::Dog: {
            // p0: 0 sitting, 1 lying down; p1: ear and tail droop; p2: head pitch
            const float l = o.p[0];
            const V3 rump{0.0f, 0.24f - 0.06f * l, -0.30f};
            const V3 chest{0.0f, 0.55f - 0.34f * l, 0.12f + 0.10f * l};
            float b = capsule(q, rump, chest, 0.23f, 0.18f);
            u.add(b, 0);
            const V3 head{0.0f, 0.92f - 0.62f * l, 0.24f + 0.32f * l};
            const float cp = std::cos(o.p[2]), sp = std::sin(o.p[2]);
            const V3 r = q - head;
            const V3 h{r.x, r.y * cp + r.z * sp, r.z * cp - r.y * sp};
            u.add(capsule(q, chest, head, 0.13f, 0.12f), 0);
            float skull = ellipsoid(h, {0.19f, 0.17f, 0.19f});
            skull = smin(skull, capsule(h, {0.0f, -0.04f, 0.12f}, {0.0f, -0.06f, 0.30f}, 0.10f, 0.075f), 0.05f);
            u.add(skull, 0);
            u.add(len(h - V3{0.0f, -0.02f, 0.38f}) - 0.045f, 2);
            u.add(len(V3{std::fabs(h.x) - 0.085f, h.y - 0.055f, h.z - 0.165f}) - 0.03f, 2);
            u.add(capsule({std::fabs(h.x), h.y, h.z}, {0.15f, 0.09f, 0.0f}, {0.24f, -0.17f, 0.03f}, 0.05f, 0.075f), 1);
            const V3 fx{std::fabs(q.x), q.y, q.z};
            u.add(capsule(fx, {0.12f, chest.y - 0.08f, 0.16f + 0.1f * l}, {0.13f, 0.06f, 0.22f + 0.36f * l}, 0.07f, 0.06f), 0);
            u.add(capsule(fx, {0.2f, 0.15f, -0.3f}, {0.22f, 0.06f, 0.0f}, 0.11f, 0.06f), 0);
            u.add(capsule(q, {0.0f, 0.15f, -0.5f}, {0.15f, 0.10f + 0.25f * (1.0f - l), -0.78f}, 0.05f, 0.03f), 1);
            break;
        }
        case Kind::Bird: {
            // p0: wing angle (0 folded on a wire), p1: beak open, p2: spread
            u.add(ellipsoid(q - V3{0.0f, 0.13f, 0.0f}, {0.10f, 0.115f, 0.15f}), 0);
            u.add(len(q - V3{0.0f, 0.27f, 0.08f}) - 0.082f, 0);
            const float open = 0.045f * o.p[1];
            u.add(capsule(q, {0.0f, 0.27f + 0.3f * open, 0.14f}, {0.0f, 0.265f + open, 0.23f}, 0.028f, 0.008f), 1);
            u.add(capsule(q, {0.0f, 0.26f - 0.3f * open, 0.14f}, {0.0f, 0.255f - open, 0.22f}, 0.024f, 0.008f), 1);
            u.add(len(V3{std::fabs(q.x) - 0.052f, q.y - 0.295f, q.z - 0.135f}) - 0.018f, 2);
            u.add(capsule(q, {0.0f, 0.10f, -0.1f}, {0.0f, 0.02f, -0.30f}, 0.05f, 0.03f), 0);
            const float s = o.p[2];
            const V3 w{std::fabs(q.x), q.y, q.z};
            const V3 tip{0.10f + 0.42f * s * std::cos(o.p[0]), 0.10f + 0.06f * s + 0.42f * s * std::sin(o.p[0]), -0.10f};
            const float wing = capsule(w, {0.08f, 0.16f, 0.01f}, tip, 0.055f, 0.03f);
            u.add(wing, 3);
            break;
        }
        case Kind::Car: {
            const float body = box(q - V3{0.0f, 0.42f, 0.0f}, {0.62f, 0.26f, 1.3f}, 0.12f);
            const float cabin = box(q - V3{0.0f, 0.82f, -0.15f}, {0.52f, 0.26f, 0.78f}, 0.14f);
            u.add(body, 0);
            u.add(cabin, 1);
            const V3 w{std::fabs(q.x) - 0.56f, q.y - 0.22f, std::fabs(q.z) - 0.8f};
            u.add(cylinder({w.y, w.x, w.z}, 0.22f, 0.10f, 0.04f), 2);
            u.add(len(V3{std::fabs(q.x) - 0.40f, q.y - 0.46f, q.z - 1.27f}) - 0.10f, 3);
            break;
        }
        case Kind::Mailbox: {
            u.add(box(q - V3{0.0f, 0.4f, 0.0f}, {0.05f, 0.4f, 0.05f}, 0.01f), 1);
            u.add(capsule(q, {0.0f, 0.9f, -0.16f}, {0.0f, 0.9f, 0.16f}, 0.15f, 0.15f), 0);
            u.add(box(q - V3{0.17f, 1.0f, 0.02f}, {0.015f, 0.12f, 0.05f}, 0.01f), 2);
            break;
        }
        case Kind::Lamp: {
            u.add(capsule(q, {0.0f, 0.0f, 0.0f}, {0.0f, 2.7f, 0.0f}, 0.07f, 0.045f), 1);
            u.add(capsule(q, {0.0f, 2.7f, 0.0f}, {0.0f, 2.95f, 0.5f}, 0.04f, 0.04f), 1);
            u.add(ellipsoid(q - V3{0.0f, 2.9f, 0.62f}, {0.16f, 0.09f, 0.22f}), 0);
            break;
        }
        case Kind::Fence: {
            // Pickets along x, p0 = half length
            const float h = o.p[0];
            const float cell = std::clamp(std::round(q.x / 0.22f), -std::floor(h / 0.22f), std::floor(h / 0.22f));
            const V3 k{q.x - cell * 0.22f, q.y, q.z};
            float picket = box(k - V3{0.0f, 0.32f, 0.0f}, {0.07f, 0.32f, 0.025f}, 0.01f);
            picket = std::max(picket, (std::fabs(k.x) + k.y - 0.66f) * 0.7f);
            u.add(picket * 0.9f, 0);
            u.add(box(q - V3{0.0f, 0.42f, -0.03f}, {h, 0.035f, 0.02f}, 0.005f), 0);
            u.add(box(q - V3{0.0f, 0.18f, -0.03f}, {h, 0.035f, 0.02f}, 0.005f), 0);
            break;
        }
        case Kind::Balloon: {
            u.add(ellipsoid(q - V3{0.0f, 0.0f, 0.0f}, {0.30f, 0.36f, 0.30f}), 0);
            u.add(ellipsoid(q - V3{0.0f, -0.37f, 0.0f}, {0.05f, 0.04f, 0.05f}), 0);
            const V3 s{q.x - 0.03f * std::sin(q.y * 6.0f + o.p[0]), q.y, q.z};
            u.add(capsule(s, {0.0f, -0.38f, 0.0f}, {0.0f, -1.1f, 0.0f}, 0.012f, 0.012f) * 0.9f, 1);
            break;
        }
        case Kind::Swing: {
            // p0: swing angle. Seat hangs from a beam 2.6 up.
            const V3 a{std::fabs(q.x), q.y, q.z};
            u.add(capsule(a, {1.05f, 2.6f, 0.0f}, {1.25f, 0.0f, 0.7f}, 0.06f, 0.06f), 0);
            u.add(capsule(a, {1.05f, 2.6f, 0.0f}, {1.25f, 0.0f, -0.7f}, 0.06f, 0.06f), 0);
            u.add(capsule(q, {-1.05f, 2.6f, 0.0f}, {1.05f, 2.6f, 0.0f}, 0.06f, 0.06f), 0);
            const float s = std::sin(o.p[0]), c = std::cos(o.p[0]);
            const V3 seat{0.0f, 2.6f - 2.05f * c, 2.05f * s};
            u.add(capsule(a, {0.24f, 2.6f, 0.0f}, seat + V3{0.24f, 0.0f, 0.0f}, 0.02f, 0.02f), 1);
            u.add(capsule(q, seat - V3{0.27f, 0.0f, 0.0f}, seat + V3{0.27f, 0.0f, 0.0f}, 0.045f, 0.045f), 2);
            break;
        }
        case Kind::Pole: {
            u.add(capsule(q, {0.0f, 0.0f, 0.0f}, {0.0f, 4.2f, 0.0f}, 0.09f, 0.07f), 0);
            u.add(box(q - V3{0.0f, 3.9f, 0.0f}, {0.06f, 0.05f, 0.75f}, 0.01f), 0);
            break;
        }
        case Kind::Cone: {
            // Ice cream: p0 melt 0..1. Tip at the origin.
            const float r = std::sqrt(q.x * q.x + q.z * q.z);
            const float cone = std::max((r - q.y * 0.36f) * 0.94f, std::max(q.y - 0.8f, -q.y));
            u.add(cone, 1);
            u.add(torus(q - V3{0.0f, 0.8f, 0.0f}, 0.27f, 0.035f), 1);
            const float melt = o.p[0];
            const float a = std::atan2(q.z, q.x);
            float cream =
                ellipsoid(q - V3{0.0f, 1.02f - 0.14f * melt, 0.0f}, {0.36f + 0.08f * melt, 0.36f - 0.12f * melt, 0.36f + 0.08f * melt});
            cream = smin(cream, len(q - V3{0.03f, 1.38f - 0.42f * melt, 0.0f}) - 0.26f * (1.0f - 0.5f * melt), 0.1f);
            for (int i = 0; i < 6; ++i) {
                const float b = static_cast<float>(i) * 1.047f + 0.3f;
                const float l = melt * (0.35f + 0.75f * hashi(i, 5));
                const V3 top{std::cos(b) * 0.33f, 0.88f, std::sin(b) * 0.33f};
                const V3 end{std::cos(b) * (0.33f - l * 0.3f), 0.88f - l, std::sin(b) * (0.33f - l * 0.3f)};
                cream = smin(cream, capsule(q, top, end, 0.06f, 0.075f), 0.08f);
            }
            cream -= 0.012f * std::sin(a * 5.0f + q.y * 14.0f);
            u.add(cream * 0.85f, 0);
            u.add(len(q - V3{0.05f, 1.66f - 0.75f * melt, 0.06f}) - 0.09f, 2);
            break;
        }
        case Kind::Pool: {
            const float t = torus(q - V3{0.0f, 0.16f, 0.0f}, 1.5f, 0.17f);
            u.add(std::min(t, torus(q - V3{0.0f, 0.40f, 0.0f}, 1.5f, 0.15f)), 0);
            const float b = o.p[0];  // boil
            const float wave = b * 0.07f *
                               (std::sin(q.x * 9.0f + o.p[1] * 7.0f) * std::sin(q.z * 8.0f - o.p[1] * 6.0f) +
                                0.6f * std::sin(q.x * 17.0f - o.p[1] * 11.0f + q.z * 13.0f));
            u.add(std::max(q.y - 0.34f - wave, std::sqrt(q.x * q.x + q.z * q.z) - 1.45f) * 0.7f, 1);
            break;
        }
        case Kind::Chain: {
            // Rope of points: p0,p1 radii at its ends.
            float best = 1e9f;
            for (int i = 0; i + 1 < o.count; ++i) {
                const float k0 = static_cast<float>(i) / static_cast<float>(o.count - 1);
                const float k1 = static_cast<float>(i + 1) / static_cast<float>(o.count - 1);
                const auto at = static_cast<size_t>(o.first + i);
                best = smin(best, capsule(q, points[at], points[at + 1], mixf(o.p[0], o.p[1], k0), mixf(o.p[0], o.p[1], k1)), 0.02f);
            }
            u.add(best, 0);
            break;
        }
        case Kind::Slab:
            u.add(box(q, {o.p[0], o.p[1], o.p[2]}, 0.03f), 0);
            break;
        case Kind::Ball:
            u.add(ellipsoid(q, {1.0f, o.p[0] > 0.0f ? o.p[0] : 1.0f, 1.0f}), 0);
            break;
        case Kind::Planet: {
            const float n = 0.04f * vnoise(q * 3.0f);
            u.add((len(q) - 1.0f + n) * 0.9f, 0);
            break;
        }
        case Kind::Sheet: {
            // Laundry: hangs from y = 0 down, p0 half width, p1 length, p2 wind, p3 time
            const float k = sat(-q.y / o.p[1]);
            const float bow =
                o.p[2] * k * k * 1.1f + (0.05f + 0.16f * std::fabs(o.p[2])) * k * std::sin(q.x * 3.2f + k * 4.0f - o.p[3] * 6.0f);
            const float slim = 1.0f - 0.10f * k * std::fabs(o.p[2]);
            const V3 c{q.x, q.y + o.p[1] * 0.5f, q.z - bow};
            u.add(box(c, {o.p[0] * slim, o.p[1] * 0.5f, 0.025f}, 0.02f) * 0.55f, 0);
            break;
        }
        case Kind::Sprinkler:
            u.add(capsule(q, {0.0f, 0.0f, 0.0f}, {0.0f, 0.22f, 0.0f}, 0.04f, 0.03f), 0);
            u.add(capsule(q, {-0.12f, 0.22f, 0.0f}, {0.12f, 0.22f, 0.0f}, 0.03f, 0.03f), 0);
            break;
        case Kind::Eye:
            u.add(len(q) - 1.0f, 0);
            break;
        case Kind::Bubble:
            u.add(len(q) - 1.0f, 0);
            break;
    }
    mat = u.m;
    return u.d;
}

Surface paint_mask(float u, float v, V3 base, const FaceLook& f)
{
    Surface s;
    s.albedo = base;
    s.gloss = 0.35f;
    // Cheeks
    const float cheek = std::hypot(std::fabs(u) - 0.58f, (v + 0.12f) * 1.1f);
    s.albedo = mix(s.albedo, V3{0.85f, 0.18f, 0.20f}, 0.75f * ss(0.24f, 0.14f, cheek));
    // Brows, high and friendly; they tip when the smile goes
    const float bx = std::fabs(u) - 0.36f;
    const float by = v - 0.56f + 0.9f * bx * bx - 0.22f * (1.0f - f.smile) * -bx;
    if (std::fabs(bx) < 0.17f && std::fabs(by) < 0.035f)
        s.albedo = {0.05f, 0.03f, 0.04f};
    // Eye holes
    const float ex = (std::fabs(u) - 0.36f) / 0.17f;
    const float ey = (v - 0.20f) / (0.25f * std::max(0.10f, f.eyes));
    const float bend = f.eyes < 0.3f ? 0.35f * (1.0f - ex * ex) : 0.0f;
    if (ex * ex + (ey - bend) * (ey - bend) < 1.0f) {
        s.albedo = {0.006f, 0.004f, 0.008f};
        s.gloss = 0.0f;
        const float px = (std::fabs(u) - 0.36f - (u > 0.0f ? 1.0f : -1.0f) * f.gaze_x * 0.07f) / 0.055f;
        const float py = (v - 0.20f - f.gaze_y * 0.09f) / 0.07f;
        if (px * px + py * py < 1.0f)
            s.emission = V3{1.0f, 0.75f, 0.35f} * f.glow;
    }
    // Mouth: a crescent whose corners follow `smile`, opening into an O
    const float wide = mixf(0.56f, 0.30f, f.open);
    const float k = u / wide;
    if (std::fabs(k) < 1.0f) {
        const float curve = f.smile * (1.0f - f.open);
        const float top = -0.44f + 0.26f * curve * k * k + 0.24f * f.open * std::sqrt(1.0f - k * k);
        const float bottom =
            -0.44f - 0.20f * std::fabs(curve) * (1.0f - k * k) + 0.26f * curve * k * k - 0.40f * f.open * std::sqrt(1.0f - k * k) - 0.035f;
        if (v < top && v > bottom) {
            s.gloss = 0.0f;
            const bool lip = v > top - 0.035f || v < bottom + 0.035f || std::fabs(k) > 0.94f;
            const float cell = std::fabs(fract(u / 0.115f + 0.5f) - 0.5f);
            const bool teeth = f.open < 0.35f && !lip && cell < 0.42f && std::fabs(v - (top + bottom) * 0.5f) > 0.008f;
            s.albedo = teeth ? V3{0.95f, 0.92f, 0.82f} : V3{0.02f, 0.004f, 0.008f};
        }
    }
    return s;
}

Surface object_surface(const Obj& o, V3 q, int mat, V3 n, const std::vector<V3>& points)
{
    Surface s;
    const V3 dark{0.02f, 0.02f, 0.03f};
    switch (o.kind) {
        case Kind::House: {
            const V3 cream{0.85f, 0.80f, 0.70f};
            if (mat == 0) {
                s.albedo = o.col[0] * (0.90f + 0.10f * ss(0.40f, 0.5f, fract(q.y * 5.0f)));
                const float tall = 0.9f + o.p[3];
                const bool front = q.z > 0.97f, side = std::fabs(q.x) > 1.22f;
                const float a = side ? q.z : std::fabs(q.x) - (q.z < -0.97f ? 0.6f : 0.74f);
                if ((front && std::fabs(q.x) < 0.24f && q.y < 0.98f)) {
                    s.albedo = o.col[2];
                    if (std::hypot(q.x - 0.14f, q.y - 0.5f) < 0.045f)
                        s.albedo = {0.9f, 0.7f, 0.2f};
                    s.emission = V3{1.0f, 0.55f, 0.2f} * o.p[2];
                }
                else {
                    for (int storey = 0; storey < (tall > 1.2f ? 2 : 1); ++storey) {
                        const float b = q.y - (storey == 0 ? 1.0f : 2.05f);
                        if (std::fabs(a) < 0.33f && std::fabs(b) < 0.34f) {
                            s.albedo = cream;
                            if (std::fabs(a) < 0.26f && std::fabs(b) < 0.27f && std::fabs(a) > 0.025f && std::fabs(b) > 0.025f) {
                                s.albedo = V3{0.10f, 0.16f, 0.24f};
                                s.gloss = 0.7f;
                                s.emission = V3{1.25f, 0.72f, 0.24f} * o.p[0];
                            }
                        }
                    }
                }
            }
            else if (mat == 1) {
                s.albedo = o.col[1] * (0.82f + 0.18f * ss(0.25f, 0.35f, fract(q.y * 4.5f)));
            }
            else if (mat == 2) {
                s.albedo = {0.45f, 0.14f, 0.10f};
            }
            else if (mat == 3) {
                s.albedo = {0.6f, 0.58f, 0.55f};
            }
            else {
                s.albedo = mat == 5 ? V3{0.12f, 0.35f, 0.08f} : V3{0.20f, 0.10f, 0.055f} * (0.6f + 0.8f * vnoise(q * 5.0f));
            }
            break;
        }
        case Kind::Tree:
            s.albedo = mat == 0 ? o.col[0] * (0.75f + 0.5f * vnoise(q * 6.0f)) : o.col[1];
            break;
        case Kind::Sunflower:
            s.albedo = mat == 0 ? o.col[0] : mat == 1 ? V3{0.10f, 0.045f, 0.02f} : o.col[1];
            break;
        case Kind::Person: {
            const Rig& r = o.rig;
            const V3 h = r.head_rot.to_local(q - r.head);
            switch (mat) {
                case 0: {
                    FaceLook f{o.p[1], o.p[2], o.p[3], o.p[4], o.p[5], o.p[6]};
                    s = paint_mask(h.x / 0.27f, h.y / 0.31f, V3{0.90f, 0.84f, 0.76f}, f);
                    break;
                }
                case 1:
                    s.albedo = o.col[2];
                    break;
                case 3:
                    s.albedo = o.col[0];
                    if (!r.skirt) {  // shirt front and tie
                        const V3 c = q - r.chest;
                        if (c.z > 0.08f && std::fabs(c.x) < 0.075f + 0.25f * (c.y + 0.02f) && c.y > -0.22f)
                            s.albedo = std::fabs(c.x) < 0.032f ? V3{0.03f, 0.03f, 0.04f} : V3{0.8f, 0.78f, 0.75f};
                    }
                    else if (fract(q.x * 4.0f) < 0.5f && fract(q.y * 4.0f) < 0.5f && o.p[7] > 0.0f) {
                        s.albedo = {0.9f, 0.88f, 0.8f};
                    }
                    break;
                case 4:
                    s.albedo = o.p[0] < 1.5f ? V3{0.86f, 0.80f, 0.74f} : V3{0.62f, 0.36f, 0.24f};
                    break;
                case 5:
                    s.albedo = o.col[0];
                    break;
                case 6:
                    s.albedo = o.col[1];
                    break;
                case 7:
                    s.albedo = {0.03f, 0.02f, 0.02f};
                    s.gloss = 0.7f;
                    break;
                case 8: {
                    s.albedo = {0.66f, 0.38f, 0.25f};
                    const float ax = std::fabs(h.x);
                    const float lid = h.y - 0.035f + 1.6f * (ax - 0.105f) * (ax - 0.105f);
                    if (h.z > 0.0f) {
                        if (ax > 0.05f && ax < 0.16f) {
                            if (o.p[3] > 0.3f) {
                                const float e = std::hypot((ax - 0.105f) / 0.052f, (h.y - 0.045f) / (0.034f * o.p[3]));
                                if (e < 1.0f) {
                                    s.albedo = {0.85f, 0.85f, 0.82f};
                                    if (std::hypot(ax - 0.105f - 0.012f * o.p[5], h.y - 0.045f - 0.012f * o.p[6]) < 0.024f)
                                        s.albedo = {0.03f, 0.02f, 0.02f};
                                    s.emission = V3{1.0f, 0.7f, 0.3f} * (o.p[4] * ss(1.0f, 0.0f, e));
                                }
                            }
                            else if (std::fabs(lid) < 0.012f) {
                                s.albedo = {0.08f, 0.04f, 0.03f};
                            }
                        }
                        if (ax > 0.04f && ax < 0.17f && std::fabs(h.y - 0.112f + 0.9f * (ax - 0.08f) * (ax - 0.08f)) < 0.013f)
                            s.albedo = {0.06f, 0.035f, 0.02f};
                        const float mw = 0.075f - 0.03f * o.p[2];
                        if (std::hypot(h.x / mw, (h.y + 0.155f - 0.3f * o.p[1] * h.x * h.x * 10.0f) / (0.014f + 0.055f * o.p[2])) < 1.0f)
                            s.albedo = {0.20f, 0.05f, 0.05f};
                    }
                    break;
                }
                default: {  // nobody inside: a tiny black sun
                    const float rr = std::hypot(h.x, h.y - 0.01f);
                    s.albedo = {0.0f, 0.0f, 0.0f};
                    if (h.z > 0.0f)
                        s.emission = V3{1.4f, 0.6f, 0.15f} * (o.p[4] * std::exp(-std::pow((rr - 0.105f) / 0.022f, 2.0f)));
                    break;
                }
            }
            break;
        }
        case Kind::Mask: {
            FaceLook f{o.p[1], o.p[2], o.p[3], o.p[4], 0.0f, 0.0f};
            const V3 h = q;
            if (n.z > 0.0f && h.z > 0.04f && len({h.x / 0.27f, h.y / 0.31f, h.z / 0.27f}) > 0.97f)
                s = paint_mask(h.x / 0.27f, h.y / 0.31f, V3{0.90f, 0.84f, 0.76f}, f);
            else
                s.albedo = {0.30f, 0.24f, 0.20f};
            break;
        }
        case Kind::Umbrella: {
            if (mat == 0) {
                const float a = std::atan2(q.z, q.x);
                const float rib = std::fabs(std::sin(a * 4.0f));
                s.albedo = o.col[0] * (rib < 0.13f ? 0.45f : 1.0f);
                s.gloss = 0.25f;
            }
            else {
                s.albedo = {0.10f, 0.05f, 0.03f};
                s.gloss = 0.4f;
            }
            break;
        }
        case Kind::Duck:
            s.albedo = mat == 0 ? V3{0.98f, 0.66f, 0.03f} : mat == 1 ? V3{0.95f, 0.22f, 0.02f} : dark;
            s.gloss = 0.5f;
            break;
        case Kind::Dog:
            s.albedo = mat == 0 ? o.col[0] : mat == 1 ? o.col[1] : dark;
            if (mat == 0 && vnoise(q * 3.0f + V3{4.0f, 0.0f, 0.0f}) > 0.62f)
                s.albedo = o.col[1];
            break;
        case Kind::Bird:
            s.albedo = mat == 0 ? o.col[0] : mat == 1 ? V3{0.95f, 0.45f, 0.05f} : mat == 2 ? dark : o.col[1];
            break;
        case Kind::Car:
            if (mat == 0) {
                s.albedo = std::fabs(q.x) > 0.6f && q.y > 0.36f && q.y < 0.5f ? V3{0.35f, 0.18f, 0.08f} : o.col[0];
                s.gloss = 0.6f;
            }
            else if (mat == 1) {
                s.albedo = q.y > 1.0f ? o.col[0] : V3{0.05f, 0.08f, 0.12f};
                s.gloss = 0.9f;
            }
            else {
                s.albedo = mat == 2 ? (std::hypot(q.y - 0.22f, std::fabs(q.z) - 0.8f) < 0.1f ? V3{0.6f, 0.6f, 0.62f} : dark)
                                    : V3{0.9f, 0.85f, 0.7f};
                if (mat == 3)
                    s.emission = V3{1.6f, 1.3f, 0.8f} * o.p[0];
            }
            break;
        case Kind::Mailbox:
            s.albedo = mat == 0 ? o.col[0] : mat == 1 ? V3{0.6f, 0.55f, 0.5f} : V3{0.8f, 0.06f, 0.04f};
            break;
        case Kind::Lamp:
            s.albedo = mat == 0 ? V3{0.8f, 0.75f, 0.6f} : V3{0.10f, 0.11f, 0.12f};
            if (mat == 0)
                s.emission = V3{1.8f, 1.15f, 0.45f} * o.p[0];
            break;
        case Kind::Fence:
            s.albedo = {0.86f, 0.84f, 0.80f};
            break;
        case Kind::Balloon:
            s.albedo = mat == 0 ? o.col[0] : V3{0.7f, 0.7f, 0.7f};
            s.gloss = mat == 0 ? 0.9f : 0.0f;
            break;
        case Kind::Swing:
            s.albedo = mat == 0 ? o.col[0] : mat == 1 ? V3{0.5f, 0.5f, 0.5f} : V3{0.35f, 0.16f, 0.07f};
            break;
        case Kind::Pole:
            s.albedo = {0.13f, 0.08f, 0.055f};
            break;
        case Kind::Cone:
            if (mat == 0) {
                s.albedo = o.col[0];
                s.gloss = 0.5f;
            }
            else if (mat == 1) {
                const float a = std::atan2(q.z, q.x) * 3.0f;
                const bool line =
                    std::fabs(fract(a * 0.8f + q.y * 5.0f) - 0.5f) < 0.10f || std::fabs(fract(a * 0.8f - q.y * 5.0f) - 0.5f) < 0.10f;
                s.albedo = V3{0.80f, 0.42f, 0.13f} * (line ? 0.5f : 1.0f);
            }
            else {
                s.albedo = {0.75f, 0.02f, 0.03f};
                s.gloss = 0.9f;
            }
            break;
        case Kind::Pool:
            if (mat == 0) {
                s.albedo = fract(std::atan2(q.z, q.x) * 2.546f) < 0.5f ? o.col[0] : V3{0.9f, 0.9f, 0.9f};
                s.gloss = 0.4f;
            }
            else {
                s.albedo = o.col[1];
                s.gloss = 1.0f;
                const float r = vnoise({q.x * 5.0f, o.p[1] * 2.0f, q.z * 5.0f});
                s.albedo = mix(s.albedo, V3{0.9f, 0.95f, 0.95f}, ss(0.6f, 0.75f, r) * (0.3f + 0.7f * o.p[0]));
            }
            break;
        case Kind::Chain: {
            // Diamond pattern along the body
            float best = 1e9f, along = 0.0f, ang = 0.0f;
            float run = o.p[2];
            for (int i = 0; i + 1 < o.count; ++i) {
                const V3 a = points[static_cast<size_t>(o.first + i)], b = points[static_cast<size_t>(o.first + i + 1)];
                const V3 ba = b - a;
                const float l = len(ba);
                const float h = sat(dot(q - a, ba) / std::max(l * l, 1e-8f));
                const V3 off = q - a - ba * h;
                const float d = len(off);
                if (d < best) {
                    best = d;
                    along = run + h * l;
                    const V3 side = norm(cross(V3{0.0f, 1.0f, 0.0f}, ba));
                    const V3 up = norm(cross(ba, side));
                    ang = std::atan2(dot(off, side), dot(off, up));
                }
                run += l;
            }
            const float r = std::max(o.p[0], o.p[1]);
            const float k = std::fabs(fract(along / (r * o.p[3])) - 0.5f) * 2.0f + std::fabs(ang) * 0.55f;
            s.albedo = std::fabs(ang) > 2.1f ? o.col[2] : k < 0.75f ? o.col[1] : o.col[0];
            s.gloss = 0.7f;
            break;
        }
        case Kind::Slab: {
            s.albedo = o.col[0];
            if (n.y > 0.5f && o.p[3] > 0.0f) {  // a piece of street, dash along z
                s.albedo = o.col[0] * (0.85f + 0.3f * vnoise(q * 9.0f));
                if (std::fabs(q.x) < 0.07f && std::fabs(q.z) < o.p[2] * 0.55f)
                    s.albedo = {0.9f, 0.72f, 0.2f};
                if (std::fabs(q.x) > o.p[0] - 0.22f)
                    s.albedo = {0.5f, 0.48f, 0.46f};
            }
            else if (o.p[3] > 0.0f) {
                s.albedo = {0.16f, 0.09f, 0.06f};
            }
            break;
        }
        case Kind::Ball:
            s.albedo = o.col[0];
            s.gloss = o.p[1];
            break;
        case Kind::Planet: {
            const float road = std::fabs(q.x);
            s.albedo = mix(o.col[0], o.col[1], ss(0.45f, 0.6f, fbm(q * 2.5f, 3)));
            if (road < 0.16f)
                s.albedo = road < 0.02f && fract(std::atan2(q.y, q.z) * 4.0f) < 0.5f ? V3{0.9f, 0.7f, 0.2f} : V3{0.09f, 0.09f, 0.10f};
            else if (road < 0.21f)
                s.albedo = {0.5f, 0.48f, 0.46f};
            break;
        }
        case Kind::Sheet:
            s.albedo = o.col[0] * (o.p[4] > 0.0f && fract(q.x * o.p[4]) < 0.5f ? 1.0f : 1.0f);
            if (o.p[4] > 0.0f && fract(q.x * o.p[4]) < 0.5f)
                s.albedo = o.col[1];
            break;
        case Kind::Sprinkler:
            s.albedo = {0.7f, 0.5f, 0.15f};
            s.gloss = 0.8f;
            break;
        case Kind::Eye: {
            // Iris looks along +z; p0 pupil size
            const float r = std::hypot(q.x, q.y);
            s.albedo = {0.88f, 0.86f, 0.83f};
            s.gloss = 1.0f;
            if (q.z > 0.0f && r < 0.52f) {
                const float a = std::atan2(q.y, q.x);
                const float fib = vnoise({a * 9.0f, r * 7.0f, 1.0f});
                s.albedo = mix(o.col[0], o.col[1], ss(0.2f, 0.5f, r) * 0.6f + 0.5f * fib - 0.2f);
                if (r > 0.47f)
                    s.albedo = {0.03f, 0.03f, 0.05f};
                if (r < o.p[0])
                    s.albedo = {0.0f, 0.0f, 0.0f};
            }
            // p1: lids close from above and below
            if (o.p[1] > 0.01f && std::fabs(q.y) > 1.0f - o.p[1]) {
                s.albedo = o.col[2];
                s.gloss = 0.3f;
            }
            break;
        }
        case Kind::Bubble:
            s.albedo = {0.0f, 0.0f, 0.0f};
            s.gloss = 1.0f;
            s.emission = o.col[0] * std::pow(1.0f - std::fabs(n.z), 2.0f);
            break;
    }
    return s;
}

namespace {
struct Extent {
    V3 c;
    float r;
};
Extent extent(Kind k)
{
    switch (k) {
        case Kind::House:
            return {{0.0f, 1.35f, 0.0f}, 2.35f};
        case Kind::Tree:
            return {{0.0f, 1.2f, 0.0f}, 1.35f};
        case Kind::Sunflower:
            return {{0.0f, 0.65f, 0.1f}, 0.85f};
        case Kind::Person:
            return {{0.0f, 0.95f, 0.0f}, 1.15f};
        case Kind::Mask:
            return {{0.0f, 0.0f, 0.05f}, 0.36f};
        case Kind::Umbrella:
            return {{0.0f, 0.75f, 0.0f}, 1.35f};
        case Kind::Duck:
            return {{0.0f, 0.4f, 0.05f}, 0.62f};
        case Kind::Dog:
            return {{0.0f, 0.5f, -0.05f}, 0.95f};
        case Kind::Bird:
            return {{0.0f, 0.2f, -0.02f}, 0.6f};
        case Kind::Car:
            return {{0.0f, 0.5f, 0.0f}, 1.55f};
        case Kind::Mailbox:
            return {{0.0f, 0.55f, 0.0f}, 0.66f};
        case Kind::Lamp:
            return {{0.0f, 1.5f, 0.2f}, 1.75f};
        case Kind::Fence:
            return {{0.0f, 0.33f, 0.0f}, 1.0f};
        case Kind::Balloon:
            return {{0.0f, -0.35f, 0.0f}, 0.82f};
        case Kind::Swing:
            return {{0.0f, 1.4f, 0.0f}, 2.7f};
        case Kind::Pole:
            return {{0.0f, 2.1f, 0.0f}, 2.25f};
        case Kind::Cone:
            return {{0.0f, 0.75f, 0.0f}, 1.12f};
        case Kind::Pool:
            return {{0.0f, 0.3f, 0.0f}, 1.75f};
        case Kind::Sheet:
            return {{0.0f, -0.6f, 0.0f}, 1.6f};
        case Kind::Sprinkler:
            return {{0.0f, 0.1f, 0.0f}, 0.25f};
        case Kind::Planet:
            return {{0.0f, 0.0f, 0.0f}, 1.04f};
        default:
            return {{0.0f, 0.0f, 0.0f}, 1.02f};
    }
}
}  // namespace

Obj& Stage::add(Kind kind, V3 pos, float yaw, float scale)
{
    Obj o;
    o.kind = kind;
    o.pos = pos;
    o.rot = euler(yaw);
    o.scale = scale;
    const auto e = extent(kind);
    o.center = e.c;
    o.radius = e.r;
    if (kind == Kind::Person)
        o.p = {0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    if (kind == Kind::Mask)
        o.p = {0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    objs.push_back(o);
    return objs.back();
}

Obj& Stage::person(V3 pos, float yaw, const Pose& a, bool skirt, float scale)
{
    Obj& o = add(Kind::Person, pos, yaw, scale);
    Rig& r = o.rig;
    r.skirt = skirt;
    constexpr float Thigh = 0.36f, Shin = 0.36f, Upper = 0.28f, Lower = 0.27f, Spine = 0.42f;
    r.pelvis = {0.0f, 0.80f - a.crouch, 0.0f};
    const M3 torso = euler(a.twist, a.lean, a.side);
    r.chest = r.pelvis + torso.to_world({0.0f, Spine, 0.0f});
    r.neck = r.chest + torso.to_world({0.0f, 0.15f, 0.01f});
    const M3 head = euler(a.twist + a.head_yaw, a.lean + a.head_pitch, a.side + a.head_roll);
    r.head_rot = head;
    r.head = r.neck + head.to_world({0.0f, 0.24f, 0.03f});
    for (size_t i = 0; i < 2; ++i) {
        const float s = i == 0 ? -1.0f : 1.0f;
        r.shoulder[i] = r.chest + torso.to_world({s * 0.19f, 0.06f, 0.0f});
        r.elbow[i] = r.shoulder[i] + torso.to_world(norm(bend_dir(a.arm[i], a.spread[i], s))) * Upper;
        r.hand[i] = r.elbow[i] + torso.to_world(norm(bend_dir(a.arm[i] + a.elbow[i], a.spread[i] * 0.8f - a.fold[i], s))) * Lower;
        r.hip[i] = r.pelvis + V3{s * 0.09f, -0.03f, 0.0f};
        r.knee[i] = r.hip[i] + bend_dir(a.leg[i], 0.04f, s) * Thigh;
        r.foot[i] = r.knee[i] + bend_dir(a.leg[i] - a.knee[i], 0.02f, s) * Shin;
    }
    o.center = (r.pelvis + r.head) * 0.5f + V3{0.0f, -0.1f, 0.0f};
    float far = 0.0f;
    for (const V3& v : {r.head, r.hand[0], r.hand[1], r.foot[0], r.foot[1], r.elbow[0], r.elbow[1]}) far = std::max(far, len(v - o.center));
    o.radius = far + 0.36f;
    return o;
}

Obj& Stage::chain(const std::vector<V3>& pts, float r0, float r1, float offset)
{
    Obj& o = add(Kind::Chain, {0.0f, 0.0f, 0.0f});
    o.first = static_cast<int>(points.size());
    o.count = static_cast<int>(pts.size());
    points.insert(points.end(), pts.begin(), pts.end());
    V3 c;
    for (const V3& p : pts) c += p * (1.0f / static_cast<float>(pts.size()));
    float far = 0.0f;
    for (const V3& p : pts) far = std::max(far, len(p - c));
    o.center = c;
    o.radius = far + std::max(r0, r1) + 0.02f;
    o.p = {r0, r1, offset, 5.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    return o;
}

}  // namespace SongScenes::Suburb
