#include "Actors.h"

namespace SongScenes::Miab56 {

// ---- poses --------------------------------------------------------------------

namespace {
Limb mix_limb(const Limb& a, const Limb& b, float t)
{
    return {mix(a.pitch, b.pitch, t), mix(a.spread, b.spread, t), mix(a.bend, b.bend, t)};
}
}  // namespace

Pose mix(const Pose& a, const Pose& b, float t)
{
    Pose r;
    r.lean = mix(a.lean, b.lean, t);
    r.side = mix(a.side, b.side, t);
    r.twist = mix(a.twist, b.twist, t);
    r.nod = mix(a.nod, b.nod, t);
    r.turn = mix(a.turn, b.turn, t);
    r.tilt = mix(a.tilt, b.tilt, t);
    r.arm_l = mix_limb(a.arm_l, b.arm_l, t);
    r.arm_r = mix_limb(a.arm_r, b.arm_r, t);
    r.leg_l = mix_limb(a.leg_l, b.leg_l, t);
    r.leg_r = mix_limb(a.leg_r, b.leg_r, t);
    r.lift = mix(a.lift, b.lift, t);
    r.roll = mix(a.roll, b.roll, t);
    return r;
}

namespace Poses {
Pose stand(float time)
{
    Pose p;
    const float b = std::sin(time * 1.6f);
    p.lean = 1.5f + b;
    p.arm_l = {4.0f + 2 * b, 10, 12};
    p.arm_r = {2.0f - 2 * b, 10, 12};
    p.leg_l.spread = p.leg_r.spread = 6;
    return p;
}
Pose walk(float phase)
{
    Pose p;
    const float s = std::sin(phase), c = std::cos(phase);
    p.lean = 5;
    p.leg_l = {26 * s, 3, 6 + 34 * std::max(0.0f, c)};
    p.leg_r = {-26 * s, 3, 6 + 34 * std::max(0.0f, -c)};
    p.arm_l = {-24 * s, 8, 18};
    p.arm_r = {24 * s, 8, 18};
    p.twist = -5 * s;
    return p;
}
Pose run(float phase)
{
    Pose p;
    const float s = std::sin(phase), c = std::cos(phase);
    p.lean = 16;
    p.leg_l = {48 * s + 8, 3, 18 + 70 * std::max(0.0f, c)};
    p.leg_r = {-48 * s + 8, 3, 18 + 70 * std::max(0.0f, -c)};
    p.arm_l = {-52 * s, 10, 80};
    p.arm_r = {52 * s, 10, 80};
    p.twist = -9 * s;
    p.lift = 0.10f * std::fabs(s);
    p.nod = -8;
    return p;
}
Pose sit(float time)
{
    Pose p;
    const float b = std::sin(time * 1.3f);
    p.lean = 16 + b;
    p.nod = 12 + 1.5f * b;
    p.arm_l = {66, -6, 26};
    p.arm_r = {66, -6, 26};
    p.leg_l = {128, 7, 122};
    p.leg_r = {128, 7, 122};
    return p;
}
Pose wave(float time)
{
    Pose p;
    const float s = std::sin(time);
    p.lean = -4;
    p.nod = -10;
    p.side = 5 * s;
    p.arm_l = {176, 34 + 24 * s, 8};
    p.arm_r = {176, 34 - 24 * s, 8};
    p.leg_l.spread = p.leg_r.spread = 11;
    p.lift = 0.05f * std::max(0.0f, std::sin(time * 2));
    return p;
}
Pose call(float time)
{
    Pose p = stand(time * 0.2f);
    p.arm_r = {172, 24 + 24 * std::sin(time), 14};
    p.side = -3;
    p.nod = -6;
    return p;
}
Pose kneel(float slump)
{
    Pose p;
    p.lean = mix(4, 44, slump);
    p.nod = mix(-4, 38, slump);
    p.leg_l = {12, 9, 104};
    p.leg_r = {12, 9, 104};
    p.arm_l = {mix(18, 40, slump), 12, mix(20, 30, slump)};
    p.arm_r = {mix(18, 40, slump), 12, mix(20, 30, slump)};
    return p;
}
Pose hold(float raise)
{
    Pose p;
    p.lean = mix(6, -5, raise);
    p.nod = mix(22, -22, raise);
    p.arm_l = {mix(38, 158, raise), mix(-10, -3, raise), mix(62, 14, raise)};
    p.arm_r = p.arm_l;
    p.leg_l.spread = p.leg_r.spread = 7;
    return p;
}
Pose throw_at(float x)
{
    Pose back;
    back.lean = -16;
    back.twist = -38;
    back.side = -8;
    back.nod = -14;
    back.arm_r = {-150, 22, 42};
    back.arm_l = {84, 18, 8};
    back.leg_l = {34, 5, 12};
    back.leg_r = {-22, 6, 22};
    Pose top = back;
    top.lean = 4;
    top.twist = 4;
    top.arm_r = {172, 16, 16};
    top.arm_l = {30, 26, 20};
    top.leg_l = {24, 5, 16};
    top.leg_r = {-28, 5, 8};
    // The arm comes over the top, so unwrap the wind-up angle to 210 degrees.
    back.arm_r.pitch = 214;
    Pose end;
    end.lean = 34;
    end.twist = 34;
    end.nod = -26;
    end.arm_r = {52, -6, 8};
    end.arm_l = {-46, 24, 24};
    end.leg_l = {28, 5, 26};
    end.leg_r = {-42, 5, 20};
    end.lift = 0.02f;
    return x < 0.5f ? mix(back, top, x * 2) : mix(top, end, x * 2 - 1);
}
Pose sink(float time)
{
    Pose p;
    const float s = std::sin(time * 1.1f), c = std::cos(time * 0.9f);
    p.lean = -14 + 4 * s;
    p.nod = -26;
    p.arm_l = {128 + 12 * s, 48, 22};
    p.arm_r = {118 - 12 * c, 52, 26};
    p.leg_l = {22 + 14 * c, 10, 34};
    p.leg_r = {-6 - 14 * c, 10, 40};
    return p;
}
Pose cling(float time)
{
    Pose p;
    const float s = std::sin(time * 9.0f);
    p.lean = 6;
    p.nod = 20;
    p.arm_l = {92, -8, 34};
    p.arm_r = {104, -8, 34};
    p.leg_l = {-8 + 12 * s, 8, 16 + 10 * s};
    p.leg_r = {-12 - 12 * s, 8, 20 - 10 * s};
    return p;
}
Pose sit_edge(float time)
{
    Pose p;
    const float s = std::sin(time * 1.5f);
    p.lean = 8;
    p.nod = 6;
    p.arm_l = {24, 12, 18};
    p.arm_r = {24, 12, 18};
    p.leg_l = {84, 5, 78 + 9 * s};
    p.leg_r = {84, 5, 78 - 9 * s};
    return p;
}
}  // namespace Poses

namespace Cast {
Outfit castaway(float beard)
{
    Outfit o;
    o.skin = rgb(0xe8a878);
    o.shirt = rgb(0xe2402f);
    o.trousers = rgb(0xe9dcc0);
    o.hair = rgb(0x4a2a18);
    o.beard = beard;
    o.torn = beard;
    o.hat = Outfit::Hat::Band;
    o.hat_color = rgb(0xf4c23c);
    return o;
}
Outfit sailor_woman()
{
    Outfit o;
    o.skin = rgb(0xa8683f);
    o.shirt = rgb(0xf6c02c);
    o.trousers = o.shirt;
    o.hair = rgb(0x1c1420);
    o.hat = Outfit::Hat::None;
    o.long_hair = true;
    o.dress = true;
    return o;
}
Outfit polar()
{
    Outfit o;
    o.skin = rgb(0xd99a70);
    o.shirt = rgb(0xf08a24);
    o.trousers = rgb(0x2d4a7c);
    o.hair = rgb(0x20161a);
    o.hat = Outfit::Hat::Hood;
    o.hat_color = rgb(0xf08a24);
    return o;
}
Outfit keeper()
{
    Outfit o;
    o.skin = rgb(0xf0c0a0);
    o.shirt = rgb(0xf7d53a);
    o.trousers = rgb(0x394a5c);
    o.hair = rgb(0xdedede);
    o.beard = 0.6f;
    o.hat = Outfit::Hat::Rain;
    o.hat_color = rgb(0xf7d53a);
    return o;
}
Outfit city()
{
    Outfit o;
    o.skin = rgb(0x7a4a30);
    o.shirt = rgb(0x35c0c8);
    o.trousers = rgb(0x2c2f52);
    o.hair = rgb(0x120d12);
    o.hat = Outfit::Hat::None;
    return o;
}
}  // namespace Cast

// ---- person --------------------------------------------------------------------------

namespace {
/// Direction of a limb: pitch forward and up, spread to the side (s = +1 left).
V3 limb_dir(float pitch, float spread, float s)
{
    const float a = rad(pitch), b = rad(spread);
    return {s * std::sin(b), -std::cos(b) * std::cos(a), std::cos(b) * std::sin(a)};
}
enum Mat { Skin, Shirt, Trousers, Hair, HeadSkin, Shoe, HatMat };
}  // namespace

Person::Person(const Pose& pose, const Outfit& outfit, const V3& feet, float yaw, float scale, const Face& face)
    : look_(outfit), face_(face), base_(feet), rot_(rot_y(yaw)), scale_(scale)
{
    const M3 body = rot_x(rad(pose.lean)) * rot_z(rad(pose.side)) * rot_y(rad(pose.twist));
    pelvis_ = {0, 0, 0};
    chest_ = body.to_world({0, 0.40f, 0});
    head_rot_ = body * rot_y(rad(pose.turn)) * rot_x(rad(pose.nod)) * rot_z(rad(pose.tilt));
    head_ = chest_ + body.to_world({0, 0.15f, 0.01f}) + head_rot_.to_world({0, 0.21f, 0.03f});
    const auto arm = [&](const Limb& l, float s, V3& sh, V3& el, V3& ha) {
        sh = chest_ + body.to_world({s * 0.185f, 0.05f, 0});
        el = sh + body.to_world(limb_dir(l.pitch, l.spread, s)) * 0.25f;
        ha = el + body.to_world(limb_dir(l.pitch + l.bend, l.spread * 0.6f, s)) * 0.27f;
    };
    arm(pose.arm_l, 1.0f, shoulder_l_, elbow_l_, hand_l_);
    arm(pose.arm_r, -1.0f, shoulder_r_, elbow_r_, hand_r_);
    const auto leg = [&](const Limb& l, float s, V3& hip, V3& kn, V3& fo, V3& toe) {
        hip = V3{s * 0.10f, -0.03f, 0};
        kn = hip + limb_dir(l.pitch, l.spread, s) * 0.34f;
        fo = kn + limb_dir(l.pitch - l.bend, l.spread * 0.5f, s) * 0.34f;
        const float flat = std::clamp(l.pitch - l.bend, -70.0f, 40.0f);
        toe = fo + limb_dir(flat + 82.0f, l.spread * 0.5f, s) * 0.13f;
    };
    leg(pose.leg_l, 1.0f, hip_l_, knee_l_, foot_l_, toe_l_);
    leg(pose.leg_r, -1.0f, hip_r_, knee_r_, foot_r_, toe_r_);
    // Stand on whatever is lowest: feet, knees or the seat.
    const float low = std::min({foot_l_.y - 0.06f, foot_r_.y - 0.06f, toe_l_.y - 0.05f, toe_r_.y - 0.05f, knee_l_.y - 0.08f,
                                knee_r_.y - 0.08f, pelvis_.y - 0.17f});
    if (std::fabs(pose.roll) > 0.01f) {
        const M3 r = rot_x(rad(pose.roll));
        for (V3* v : {&pelvis_, &chest_, &head_, &shoulder_l_, &shoulder_r_, &elbow_l_, &elbow_r_, &hand_l_, &hand_r_, &hip_l_, &hip_r_,
                      &knee_l_, &knee_r_, &foot_l_, &foot_r_, &toe_l_, &toe_r_})
            *v = r.to_world(*v);
        head_rot_ = r * head_rot_;
    }
    const V3 up{0, pose.lift - low, 0};
    V3 lo{9, 9, 9}, hi{-9, -9, -9};
    for (V3* v : {&pelvis_, &chest_, &head_, &shoulder_l_, &shoulder_r_, &elbow_l_, &elbow_r_, &hand_l_, &hand_r_, &hip_l_, &hip_r_,
                  &knee_l_, &knee_r_, &foot_l_, &foot_r_, &toe_l_, &toe_r_}) {
        *v += up;
        lo = {std::min(lo.x, v->x), std::min(lo.y, v->y), std::min(lo.z, v->z)};
        hi = {std::max(hi.x, v->x), std::max(hi.y, v->y), std::max(hi.z, v->z)};
    }
    body_center_ = (lo + hi) * 0.5f;
    body_radius_ = length(hi - lo) * 0.5f + 0.34f;
    center = to_world(body_center_);
    radius = body_radius_ * scale_;
}

float Person::eval(const V3& q, int* mat) const
{
    float best = Far;
    int m = Skin;
    const auto take = [&](float d, int which) {
        if (d < best) {
            best = d;
            m = which;
        }
    };
    const V3 belly = mix(pelvis_, chest_, 0.35f);
    float trunk = smin(sd_bone(q, belly, chest_, 0.155f, 0.175f), sd_bone(q, shoulder_l_, shoulder_r_, 0.085f, 0.085f), 0.08f);
    take(trunk, Shirt);
    if (look_.dress) {
        const V3 hem = mix((knee_l_ + knee_r_) * 0.5f, pelvis_, 0.05f);
        take(sd_bone(q, belly, hem, 0.15f, 0.27f), Shirt);
        take(std::min(sd_bone(q, knee_l_, foot_l_, 0.062f, 0.05f), sd_bone(q, knee_r_, foot_r_, 0.062f, 0.05f)), Skin);
        take(std::min(sd_bone(q, foot_l_, toe_l_, 0.06f, 0.045f), sd_bone(q, foot_r_, toe_r_, 0.06f, 0.045f)), Skin);
    }
    else {
        const float cuff = 0.55f + 0.42f * (1.0f - look_.torn);
        const V3 cl = mix(knee_l_, foot_l_, cuff), cr = mix(knee_r_, foot_r_, cuff);
        float legs = std::min(smin(sd_bone(q, hip_l_, knee_l_, 0.105f, 0.085f), sd_bone(q, knee_l_, cl, 0.085f, 0.09f), 0.04f),
                              smin(sd_bone(q, hip_r_, knee_r_, 0.105f, 0.085f), sd_bone(q, knee_r_, cr, 0.085f, 0.09f), 0.04f));
        legs = smin(legs, sd_bone(q, hip_l_, hip_r_, 0.12f, 0.12f), 0.06f);
        take(legs, Trousers);
        take(std::min(sd_bone(q, cl, foot_l_, 0.055f, 0.05f), sd_bone(q, cr, foot_r_, 0.055f, 0.05f)), Skin);
        const int shoe = look_.torn > 0.0f || look_.hat == Outfit::Hat::Band ? Skin : Shoe;
        take(std::min(sd_bone(q, foot_l_, toe_l_, 0.062f, 0.05f), sd_bone(q, foot_r_, toe_r_, 0.062f, 0.05f)), shoe);
    }
    // Sleeves end above the elbow, or at the wrist for people in coats.
    const bool coat = look_.hat == Outfit::Hat::Hood || look_.hat == Outfit::Hat::Rain;
    for (int i = 0; i < 2; ++i) {
        const V3& sh = i ? shoulder_r_ : shoulder_l_;
        const V3& el = i ? elbow_r_ : elbow_l_;
        const V3& ha = i ? hand_r_ : hand_l_;
        take(sd_bone(q, el, ha, 0.055f, 0.048f), coat ? Shirt : Skin);
        take(sd_bone(q, sh, el, 0.062f, 0.055f), coat ? Shirt : Skin);
        take(sd_bone(q, sh, mix(sh, el, 0.62f), 0.082f, 0.084f), Shirt);
        take(length(q - ha) - 0.066f, Skin);
    }
    take(sd_bone(q, chest_, head_, 0.07f, 0.07f), Skin);

    const V3 h = head_rot_.to_local(q - head_);
    float skull = sd_ellipsoid(h, {0.205f, 0.235f, 0.21f});
    skull = smin(skull, length(h - V3{0, -0.035f, 0.215f}) - 0.034f, 0.03f);
    skull = std::min(skull, std::min(length(h - V3{0.205f, -0.01f, 0}) - 0.045f, length(h - V3{-0.205f, -0.01f, 0}) - 0.045f));
    take(skull, HeadSkin);
    const float grown = look_.torn;
    float hair = sd_ellipsoid(h - V3{0, 0.035f, -0.03f}, {0.228f + 0.02f * grown, 0.245f + 0.015f * grown, 0.222f + 0.02f * grown});
    hair = std::max(hair, (h.z - 0.07f - 0.62f * (h.y - 0.10f)) * 0.8f);
    if (look_.long_hair)
        hair = smin(hair, sd_ellipsoid(h - V3{0, -0.17f, -0.14f}, {0.19f, 0.30f, 0.10f}), 0.06f);
    if (grown > 0.3f)
        hair = smin(hair, sd_ellipsoid(h - V3{0, -0.10f, -0.13f}, {0.19f, 0.17f, 0.10f}), 0.05f);
    take(hair, Hair);
    if (look_.beard > 0.02f) {
        const float b = look_.beard;
        const float taper = 1.0f + 1.1f * b * std::max(0.0f, -h.y - 0.16f);
        float beard = sd_ellipsoid(V3{h.x * taper, h.y, h.z} - V3{0, -0.15f - 0.09f * b, 0.09f},
                                   {0.155f + 0.015f * b, 0.09f + 0.14f * b, 0.11f + 0.02f * b}) *
                      0.85f;
        // Leave the mouth free.
        beard = std::max(beard, 0.03f - length(h - V3{0, -0.10f, 0.23f}));
        take(beard, Hair);
    }
    if (look_.hat == Outfit::Hat::Band) {
        const float ring = std::fabs(h.y - 0.105f - 0.12f * h.z) - 0.040f;
        const float shell = sd_ellipsoid(h - V3{0, 0.03f, -0.022f}, {0.238f + 0.02f * grown, 0.262f, 0.246f + 0.018f * grown});
        take(std::max(shell, ring), HatMat);
        take(std::min(length(h - V3{0.03f, 0.08f, -0.26f}) - 0.045f,
                      sd_bone(h, {0.03f, 0.08f, -0.26f}, {0.10f, -0.08f, -0.33f}, 0.03f, 0.018f)),
             HatMat);
    }
    else if (look_.hat == Outfit::Hat::Hood) {
        const float hood = std::max(length(h - V3{0, 0.01f, -0.03f}) - 0.285f, -(length(h - V3{0, -0.01f, 0.24f}) - 0.19f));
        take(hood, HatMat);
        const float open = len2(len2(h.x, h.y + 0.005f) - 0.185f, h.z - 0.135f) - 0.045f;
        take(open, Hair);
    }
    else if (look_.hat == Outfit::Hat::Rain) {
        take(std::max(sd_ellipsoid(h - V3{0, 0.10f, -0.02f}, {0.25f, 0.20f, 0.25f}), 0.06f - h.y), HatMat);
        take(sd_ellipsoid(h - V3{0, 0.075f, -0.05f}, {0.35f, 0.035f, 0.36f}), HatMat);
    }
    if (mat)
        *mat = m;
    return best;
}

float Person::dist(const V3& p) const
{
    const V3 q = rot_.to_local(p - base_) * (1.0f / scale_);
    return eval(q, nullptr) * scale_;
}

Surf Person::surf(const V3& p, const V3&) const
{
    const V3 q = rot_.to_local(p - base_) * (1.0f / scale_);
    int m = 0;
    eval(q, &m);
    Surf s;
    switch (m) {
        case Shirt:
            s.albedo = look_.shirt;
            if (look_.hat == Outfit::Hat::Band) {
                // Sailor stripes and, after a year, holes.
                const V3 axis = norm(chest_ - pelvis_);
                const float v = dot(q - pelvis_, axis);
                if (std::fmod(v * 13.0f + 10.0f, 1.0f) > 0.62f)
                    s.albedo = rgb(0xf6ead2);
                if (look_.torn > 0.2f && noise2(q.x * 15.0f + 5.0f, q.y * 15.0f, 7u) < 0.30f * look_.torn)
                    s.albedo = look_.skin * 0.8f;
            }
            break;
        case Trousers:
            s.albedo = look_.trousers;
            break;
        case Hair:
            s.albedo = look_.hat == Outfit::Hat::Hood ? rgb(0xf3e6cc) : look_.hair;
            break;
        case Shoe:
            s.albedo = rgb(0x2a2228);
            break;
        case HatMat:
            s.albedo = look_.hat_color;
            break;
        case HeadSkin: {
            s.albedo = look_.skin;
            const V3 h = head_rot_.to_local(q - head_);
            if (h.z < 0.02f)
                break;
            const float close = face_.detail;
            const float cheeks = std::exp(-(pow2(std::fabs(h.x) - 0.115f) + pow2(h.y + 0.07f)) * 700.0f);
            s.albedo = mix(s.albedo, s.albedo * V3{1.15f, 0.62f, 0.58f}, cheeks * 0.55f);
            const float ex = std::fabs(h.x) - 0.082f, ey = h.y - 0.018f;
            const float open = std::max(0.02f, face_.open);
            const float white_r = pow2(ex / 0.058f) + pow2(ey / (0.066f * open));
            if (close > 0.5f) {
                if (white_r < 1.0f) {
                    s.albedo = rgb(0xfbf8f0);
                    const float side = h.x > 0 ? 1.0f : -1.0f;
                    const float ix = ex * side - face_.look_x * 0.022f, iy = ey - face_.look_y * 0.022f;
                    const float r = len2(ix, iy);
                    if (r < 0.043f)
                        s.albedo = r < 0.025f ? rgb(0x08060a) : (r < 0.038f ? rgb(0x2a86b8) : rgb(0x123a58));
                    if (len2(ix + 0.012f, iy - 0.014f) < 0.0105f)
                        s.emit = V3{1, 1, 1};
                    if (r > 0.025f && r < 0.038f)
                        s.emit += face_.shine * V3{0.10f, 0.16f, 0.20f} * smoothstep(0.01f, -0.03f, iy);
                    if (len2(ix - 0.013f, iy + 0.013f) < 0.0065f)
                        s.emit += face_.shine;
                }
                else if (white_r < 1.35f)
                    s.albedo = s.albedo * 0.45f;
            }
            else if (pow2(ex / 0.034f) + pow2(ey / (0.052f * open + 0.004f)) < 1.0f)
                s.albedo = rgb(0x140c10);
            const float brow_y = 0.108f + 0.03f * face_.brow - 0.25f * std::fabs(ex) * (1.0f - face_.brow * 0.5f);
            if (std::fabs(ex) < 0.052f && std::fabs(h.y - brow_y) < 0.013f)
                s.albedo = look_.hair;
            const float my = h.y + 0.105f - face_.smile * (h.x * h.x * 6.0f - 0.012f);
            const float half = 0.05f + 0.012f * std::fabs(face_.smile);
            const float gape = 0.007f + 0.045f * face_.mouth;
            if (std::fabs(h.x) < half && std::fabs(my) < gape * std::sqrt(std::max(0.0f, 1.0f - pow2(h.x / half))) + 0.002f)
                s.albedo = face_.mouth > 0.2f ? rgb(0x5a1420) : s.albedo * 0.35f;
            break;
        }
        default:
            s.albedo = look_.skin;
            break;
    }
    return s;
}

// ---- palm ------------------------------------------------------------------------------

Palm::Palm(const V3& base, float height, float lean, float yaw, float wind, float time, int coconuts)
    : size_(height / 4.6f), coconuts_(coconuts)
{
    const float cy = std::cos(yaw), sy = std::sin(yaw);
    const float bend = lean + wind * 0.55f + 0.05f * std::sin(time * 1.4f) * (0.4f + wind);
    for (int i = 0; i <= Segments; ++i) {
        const float u = static_cast<float>(i) / static_cast<float>(Segments);
        const float off = bend * height * (0.25f * u + 0.35f * u * u);
        spine_[static_cast<size_t>(i)] = base + V3{off * cy, height * (u - 0.12f * u * u * std::fabs(bend)) - 0.15f, off * sy};
    }
    top_ = spine_[Segments];
    for (int i = 0; i < Fronds; ++i) {
        const auto id = static_cast<std::uint32_t>(i);
        const float a = static_cast<float>(i) * (Tau / Fronds) + 0.5f * hash1(id + 40u);
        Frond f;
        float dx = std::cos(a), dz = std::sin(a);
        // Wind sweeps the fronds to leeward.
        dx += cy * wind * 1.1f;
        dz += sy * wind * 1.1f;
        const float l = std::max(0.2f, len2(dx, dz));
        f.dx = dx / l;
        f.dz = dz / l;
        const float sway = std::sin(time * (1.7f + wind * 7.0f) + static_cast<float>(i) * 1.9f) * (0.05f + 0.10f * wind);
        f.rise = 0.62f + 0.35f * hash1(id + 60u) + sway;
        f.droop = 0.62f + 0.22f * hash1(id + 80u) - 0.25f * wind;
        f.len = 1.75f + 0.45f * hash1(id + 90u);
        fronds_[static_cast<size_t>(i)] = f;
    }
    const V3 lo = spine_[0];
    center = (lo + top_) * 0.5f;
    radius = length(top_ - lo) * 0.5f + 2.3f * size_;
    step = 0.62f;
}

V3 Palm::trunk(float u) const
{
    const float x = clamp01(u) * Segments;
    const int i = std::min(Segments - 1, static_cast<int>(x));
    return mix(spine_[static_cast<size_t>(i)], spine_[static_cast<size_t>(i + 1)], x - static_cast<float>(i));
}

float Palm::eval(const V3& p, int* mat) const
{
    float best = Far;
    int m = 0;
    for (int i = 0; i < Segments; ++i) {
        const float ra = (0.17f - 0.012f * static_cast<float>(i)) * size_;
        best = std::min(best, sd_bone(p, spine_[static_cast<size_t>(i)], spine_[static_cast<size_t>(i + 1)], ra * 1.12f, ra * 0.88f));
    }
    const V3 q = (p - top_) * (1.0f / size_);
    const float far = length(q) - 2.35f;
    if (far > 0.3f) {
        if (far * size_ < best) {
            best = far * size_;
            m = 1;
        }
    }
    else {
        for (const auto& f : fronds_) {
            const float u = q.x * f.dx + q.z * f.dz;
            if (u < -0.2f || u > f.len + 0.3f)
                continue;
            const float w = std::fabs(q.x * f.dz - q.z * f.dx);
            const float spine = f.rise * u - f.droop * u * u;
            const float along = clamp01(u / f.len);
            const float comb = 0.62f + 0.38f * std::fabs(fsin((u + w * 0.8f) * 11.0f));
            const float width = 0.36f * std::sqrt(along * 6.0f > 1.0f ? 1.0f : along * 6.0f) * (1.0f - along * along * 0.92f) * comb;
            const float dv = std::fabs(q.y - spine + w * 0.55f) - 0.025f;
            const float du = u - f.len;
            const float d = std::max({dv * 0.62f, w - width, du}) * size_;
            if (d < best) {
                best = d;
                m = 1;
            }
        }
        for (int i = 0; i < coconuts_; ++i) {
            const float a = static_cast<float>(i) * 2.2f + 0.6f;
            const float d = (length(q - V3{0.17f * std::cos(a), -0.17f, 0.17f * std::sin(a)}) - 0.13f) * size_;
            if (d < best) {
                best = d;
                m = 2;
            }
        }
    }
    if (mat)
        *mat = m;
    return best;
}

float Palm::dist(const V3& p) const
{
    return eval(p, nullptr);
}

Surf Palm::surf(const V3& p, const V3& n) const
{
    int m = 0;
    eval(p, &m);
    Surf s;
    if (m == 0) {
        s.albedo = mix(rgb(0x6b4428), rgb(0xa87a4a), 0.5f + 0.5f * fsin(p.y * 17.0f / size_));
    }
    else if (m == 2) {
        s.albedo = rgb(0x5c3a1e);
    }
    else {
        const float r = length(p - top_) / size_;
        s.albedo = mix(rgb(0x1d7a3c), rgb(0x86c23c), clamp01(r * 0.45f)) * (n.y > 0 ? 1.0f : 0.6f);
        s.gloss = 0.15f;
    }
    return s;
}

// ---- liner ---------------------------------------------------------------------------------

Liner::Liner(const V3& pos, float yaw, float scale, float lights) : pos_(pos), rot_(rot_y(yaw)), scale_(scale), lights_(lights)
{
    center = pos_ + V3{0, 6, 0} * scale_;
    radius = 33.0f * scale_;
}

V3 Liner::funnel(int i) const
{
    return pos_ + rot_.to_world(V3{static_cast<float>(i) * 9.0f - 6.0f, 17.5f, 0}) * scale_;
}

namespace {
float liner_dist(const V3& q, int* mat)
{
    // Hull with a raked bow at +x and a rounded stern.
    const float bow = clamp01((q.x - 12.0f) / 18.0f);
    const float half = 4.3f * (1.0f - bow * bow) * (0.72f + 0.28f * clamp01((q.y + 2.0f) / 7.0f));
    const float hull =
        std::max({std::fabs(q.z) - half, q.y - 5.0f - 1.2f * bow, -3.0f - q.y, q.x - 27.0f - 0.45f * q.y, -q.x - 26.0f - 0.2f * q.y}) *
        0.8f;
    float best = hull;
    int m = 0;
    const auto take = [&](float d, int which) {
        if (d < best) {
            best = d;
            m = which;
        }
    };
    take(sd_box(q - V3{-3, 6.5f, 0}, {19, 1.7f, 3.6f}, 0.3f), 1);
    take(sd_box(q - V3{-3, 9.4f, 0}, {15, 1.4f, 3.0f}, 0.3f), 1);
    take(sd_box(q - V3{9, 11.3f, 0}, {3, 1.0f, 3.0f}, 0.3f), 1);
    for (int i = 0; i < 3; ++i) {
        const V3 f = q - V3{static_cast<float>(i) * 7.5f - 13.0f, 13.0f, 0};
        const float d = std::max(len2((f.x + 0.25f * f.y) * 0.8f, f.z) - 1.5f, std::fabs(f.y) - 3.6f);
        take(d, f.y > 2.2f ? 3 : 2);
    }
    take(std::max(len2(q.x - 19.0f, q.z) - 0.2f, std::fabs(q.y - 10.0f) - 6.0f), 3);
    if (mat)
        *mat = m;
    return best;
}
}  // namespace

float Liner::dist(const V3& p) const
{
    return liner_dist(rot_.to_local(p - pos_) * (1.0f / scale_), nullptr) * scale_;
}

Surf Liner::surf(const V3& p, const V3& n) const
{
    const V3 q = rot_.to_local(p - pos_) * (1.0f / scale_);
    int m = 0;
    liner_dist(q, &m);
    Surf s;
    static const V3 Lit = rgb(0xffd68a);
    if (m == 0) {
        s.albedo = q.y > 4.3f ? rgb(0xf4f0e6) : (q.y < -0.4f ? rgb(0xa3262a) : rgb(0x1d2740));
        if (std::fabs(n.y) < 0.5f && std::fabs(q.y - 2.6f) < 0.42f && std::fmod(std::fabs(q.x) + 0.3f, 2.4f) < 1.0f)
            s.emit = Lit * (1.6f * lights_);
    }
    else if (m == 1) {
        s.albedo = rgb(0xf4f0e6);
        const float fy = std::fmod(q.y * 0.5f + 50.2f, 1.45f);
        if (std::fabs(n.y) < 0.5f && fy > 0.3f && fy < 0.85f && std::fmod(std::fabs(q.x) + 0.2f, 1.9f) < 1.15f) {
            s.albedo = rgb(0x3a4c66);
            s.emit = Lit * (2.2f * lights_);
        }
    }
    else if (m == 2)
        s.albedo = rgb(0xd8392c);
    else
        s.albedo = rgb(0x16161c);
    return s;
}

// ---- whale -----------------------------------------------------------------------------------

Whale::Whale(const V3& pos, const M3& rot, float scale, float stroke) : pos_(pos), rot_(rot), scale_(scale)
{
    for (size_t i = 0; i < tail_.size(); ++i) {
        const float k = static_cast<float>(i);
        tail_[i] = {0, 0.1f + 0.16f * k * k * 0.35f * std::sin(stroke - k * 0.55f), -1.6f - 1.25f * k};
    }
    center = pos_ + rot_.to_world({0, 0, -1.4f}) * scale_;
    radius = 6.4f * scale_;
}

namespace {
float whale_dist(const V3& q, const std::array<V3, 5>& t)
{
    float d = sd_ellipsoid(q - V3{0, 0, 0.9f}, {1.25f, 1.15f, 3.1f});
    d = smin(d, sd_ellipsoid(q - V3{0, -0.35f, 2.3f}, {1.0f, 0.72f, 2.0f}), 0.5f);
    d = smin(d, sd_bone(q, t[0], t[1], 0.95f, 0.62f), 0.5f);
    d = smin(d, sd_bone(q, t[1], t[2], 0.62f, 0.38f), 0.3f);
    d = smin(d, sd_bone(q, t[2], t[3], 0.38f, 0.2f), 0.2f);
    const V3 f = q - t[4];
    const float side = std::fabs(f.x);
    d = smin(d, sd_ellipsoid(V3{side - 0.85f, f.y, f.z + 0.35f * side - 0.5f}, {1.05f, 0.11f, 0.42f}), 0.25f);
    const float fx = std::fabs(q.x);
    d = smin(d, sd_bone(V3{fx, q.y, q.z}, {0.9f, -0.5f, 1.4f}, {2.5f, -1.3f, 0.1f}, 0.32f, 0.12f), 0.2f);
    d = smin(d, sd_ellipsoid(q - V3{0, 1.1f, -1.2f}, {0.09f, 0.35f, 0.45f}), 0.2f);
    return d;
}
}  // namespace

float Whale::dist(const V3& p) const
{
    return whale_dist(rot_.to_local(p - pos_) * (1.0f / scale_), tail_) * scale_;
}

Surf Whale::surf(const V3& p, const V3&) const
{
    const V3 q = rot_.to_local(p - pos_) * (1.0f / scale_);
    Surf s;
    const float belly = smoothstep(-0.2f, -0.55f, q.y + 0.12f * noise2(q.x * 2, q.z * 2, 8u));
    s.albedo = mix(rgb(0x37587c), rgb(0xd3dfe2), belly);
    if (belly > 0.5f && q.z > 0.3f && std::fmod(std::fabs(q.x) * 6.0f, 1.0f) < 0.35f)
        s.albedo = s.albedo * 0.6f;
    if (len2(q.z - 2.5f, q.y + 0.18f) < 0.11f)
        s.albedo = rgb(0x05060a);
    s.gloss = 0.4f;
    return s;
}

// ---- jellyfish ---------------------------------------------------------------------------

Jelly::Jelly(const V3& pos, float scale, float squeeze, const V3& glow_color)
    : pos_(pos), scale_(scale), squeeze_(squeeze), glow_(glow_color)
{
    center = pos_;
    radius = 1.25f * scale_;
    step = 0.7f;
}

float Jelly::dist(const V3& p) const
{
    const V3 q = (p - pos_) * (1.0f / scale_);
    const float wide = 1.0f - 0.22f * squeeze_, tall = 0.72f + 0.2f * squeeze_;
    const float bell = sd_ellipsoid(q, {wide, tall, wide});
    const float hollow = sd_ellipsoid(q + V3{0, 0.22f, 0}, {wide * 0.86f, tall * 0.85f, wide * 0.86f});
    const float hem = q.y + 0.08f + 0.05f * fsin(std::atan2(q.x, q.z) * 8.0f);
    return std::max({bell, -hollow, -hem}) * 0.8f * scale_;
}

Surf Jelly::surf(const V3& p, const V3& n) const
{
    const V3 q = (p - pos_) * (1.0f / scale_);
    Surf s;
    s.albedo = glow_ * 0.4f;
    const float ribs = 0.5f + 0.5f * fsin(std::atan2(q.x, q.z) * 8.0f);
    s.emit = glow_ * (0.35f + 0.5f * smoothstep(0.25f, -0.1f, q.y) + 0.35f * ribs * clamp01(1.0f - n.y));
    return s;
}

// ---- raft --------------------------------------------------------------------------------------

Raft::Raft(const V3& pos, const M3& rot, float belly, float built, float glow_amount)
    : pos_(pos), rot_(rot), belly_(belly), built_(built), glow_(glow_amount)
{
    center = pos_ + rot_.to_world({0, 1.4f, 0});
    radius = 3.1f;
    step = 0.8f;
}

float Raft::eval(const V3& q, int* mat) const
{
    float best = Far;
    int m = 0;
    const auto take = [&](float d, int which) {
        if (d < best) {
            best = d;
            m = which;
        }
    };
    // Two rows of eight bottles, necks outwards; they arrive one by one.
    const float k = std::clamp(std::round(q.x / 0.34f + 0.5f), -3.0f, 4.0f) - 0.5f;
    for (int j = -1; j <= 1; j += 2) {
        const float s = static_cast<float>(j);
        const float order = (k + 3.5f + (j > 0 ? 8.0f : 0.0f)) / 16.0f;
        if (order > built_ * 1.35f)
            continue;
        const V3 b = q - V3{k * 0.34f, 0.12f, 0};
        take(sd_bone(b, {0, 0, s * 0.2f}, {0, 0, s * 0.85f}, 0.165f, 0.165f), 0);
        take(sd_bone(b, {0, 0, s * 0.85f}, {0, 0, s * 1.35f}, 0.09f, 0.055f), 1);
    }
    if (built_ > 0.55f) {
        const V3 d{q.x, q.y - 0.3f, std::fabs(std::fabs(q.z) - 0.55f)};
        take(sd_box(d, {1.45f, 0.045f, 0.10f}, 0.02f), 2);
        take(sd_box(q - V3{0, 0.32f, 0}, {1.0f, 0.03f, 0.75f}, 0.02f), 2);
    }
    if (built_ > 0.75f) {
        take(sd_bone(q, {0, 0.2f, 0.1f}, {0, 2.75f, 0.1f}, 0.055f, 0.04f), 2);
        const float up = clamp01((built_ - 0.75f) * 5.0f);
        const float top = 2.55f, bottom = mix(2.45f, 0.95f, up);
        const V3 c = q - V3{0, (top + bottom) * 0.5f, 0.12f};
        const float hy = (top - bottom) * 0.5f, hx = 0.78f + 0.25f * (0.5f - 0.5f * c.y / std::max(0.05f, hy));
        const float bulge = belly_ * (1.0f - pow2(c.x / 1.1f)) * (1.0f - pow2(c.y / std::max(0.1f, hy + 0.12f)));
        const float d = std::max({std::fabs(c.z - bulge) - 0.02f, std::fabs(c.x) - hx, std::fabs(c.y) - hy});
        take(d * 0.75f, 3);
        take(sd_bone(q, {-0.85f, top + 0.03f, 0.12f}, {0.85f, top + 0.03f, 0.12f}, 0.035f, 0.035f), 2);
        take(sd_bone(q, {0, 2.3f, 0.1f}, {0, 2.3f, 0.95f}, 0.025f, 0.02f), 2);
        take(sd_box(q - V3{0, 2.08f, 0.95f}, {0.085f, 0.12f, 0.085f}, 0.03f), 4);
    }
    if (mat)
        *mat = m;
    return best;
}

float Raft::dist(const V3& p) const
{
    return eval(rot_.to_local(p - pos_), nullptr);
}

Surf Raft::surf(const V3& p, const V3& n) const
{
    const V3 q = rot_.to_local(p - pos_);
    int m = 0;
    eval(q, &m);
    Surf s;
    switch (m) {
        case 0: {
            const auto id = static_cast<std::uint32_t>(static_cast<int>(std::floor(q.x / 0.34f)) + 40 + (q.z > 0 ? 100 : 0));
            static const std::array<V3, 5> Glass{rgb(0x2fae7a), rgb(0x37b7b0), rgb(0xd98a2b), rgb(0xa8dfd2), rgb(0x3f7fd6)};
            s.albedo = Glass[hash_u(id) % Glass.size()];
            const float core = std::exp(-pow2((std::fabs(q.z) - 0.52f) * 3.6f));
            s.emit = (s.albedo * 0.4f + rgb(0xffb24d) * 0.8f) * (glow_ * (0.25f + core) * clamp01(0.4f + 0.6f * n.y));
            s.gloss = 1.0f;
            break;
        }
        case 1:
            s.albedo = std::fabs(q.z) > 1.27f ? rgb(0xb8834e) : rgb(0x6fd0b4);
            s.gloss = 0.8f;
            break;
        case 2:
            s.albedo = rgb(0x9a6a3c);
            break;
        case 3: {
            s.albedo = rgb(0xf5ead0);
            // Sewn from the red shirt, a yellow dress and sailcloth.
            const int px = ifloor(q.x * 1.6f + 3.2f), py = ifloor(q.y * 1.7f);
            const float pick = hash2(px, py, 19u);
            if (pick > 0.72f)
                s.albedo = rgb(0xe2402f);
            else if (pick > 0.52f)
                s.albedo = rgb(0xf4b92c);
            s.emit = s.albedo * rgb(0xffb45a) * (0.10f * glow_);
            break;
        }
        default:
            s.albedo = rgb(0xffd080);
            s.emit = rgb(0xffb04a) * (2.0f * glow_ + 0.6f);
            break;
    }
    return s;
}

// ---- camp --------------------------------------------------------------------------------------

Camp::Camp(Kind kind, const V3& pos, float yaw, float scale, float heat, float count)
    : kind_(kind), pos_(pos), rot_(rot_y(yaw)), scale_(scale), heat_(heat), count_(count)
{
    center = pos_ + V3{0, 0.8f, 0} * scale_;
    radius = (kind == Kind::Logs ? 1.2f : 2.4f) * scale_;
}

float Camp::dist(const V3& p) const
{
    const V3 q = rot_.to_local(p - pos_) * (1.0f / scale_);
    float d = Far;
    switch (kind_) {
        case Kind::Logs:
            for (int i = 0; i < 5; ++i) {
                const float a = static_cast<float>(i) * (Tau / 5.0f);
                d = std::min(d, sd_bone(q, {std::cos(a) * 0.55f, 0.03f, std::sin(a) * 0.55f},
                                        {-std::cos(a) * 0.08f, 0.55f, -std::sin(a) * 0.08f}, 0.075f, 0.055f));
            }
            break;
        case Kind::LeanTo: {
            // Sloping roof of leaves on two posts.
            const float c = std::cos(0.62f), s = std::sin(0.62f);
            const V3 r = q - V3{0, 1.05f, 0};
            const V3 t{r.x, r.y * c - r.z * s, r.y * s + r.z * c};
            const float shaggy = 0.05f * std::fabs(fsin(t.x * 9.0f)) + 0.06f * fsin(t.z * 7.0f);
            d = sd_box(t, {1.55f, 0.07f + shaggy * 0.5f, 1.35f}, 0.04f) * 0.8f;
            d = std::min(d, std::min(sd_bone(q, {-1.35f, 0, 0.95f}, {-1.35f, 1.85f, 0.95f}, 0.06f, 0.05f),
                                     sd_bone(q, {1.35f, 0, 0.95f}, {1.35f, 1.85f, 0.95f}, 0.06f, 0.05f)));
            break;
        }
        case Kind::Slab:
            d = sd_ellipsoid(q - V3{0, 0.5f, 0}, {1.6f, 1.35f, 0.5f}) - 0.05f * noise2(q.x * 3.0f, q.y * 3.0f, 12u);
            d = std::max(d, q.z - 0.42f);
            break;
    }
    return d * scale_;
}

Surf Camp::surf(const V3& p, const V3& n) const
{
    const V3 q = rot_.to_local(p - pos_) * (1.0f / scale_);
    Surf s;
    switch (kind_) {
        case Kind::Logs:
            s.albedo = rgb(0x4a2c1a);
            s.emit = rgb(0xff5a1a) * (heat_ * smoothstep(0.2f, 0.6f, q.y));
            break;
        case Kind::LeanTo:
            s.albedo = q.z > 0.85f && std::fabs(q.x) > 1.2f && n.y < 0.5f ? rgb(0x7a5232)
                                                                          : mix(rgb(0x6f8a34), rgb(0xb59a4e), noise2(q.x * 5, q.z * 9, 6u));
            break;
        case Kind::Slab: {
            s.albedo = mix(rgb(0x565b6c), rgb(0x6a6f80), noise2(q.x * 7, q.y * 7, 13u));
            // Tallied days: four strokes and a slash.
            const float gx = (q.x + 1.12f) / 0.56f, gy = (1.42f - q.y) / 0.46f;
            const int cx = ifloor(gx), cy = ifloor(gy);
            if (rot_.to_local(n).z > 0.4f && cx >= 0 && cx < 4 && cy >= 0 && cy < 3) {
                const float fx = gx - static_cast<float>(cx), fy = gy - static_cast<float>(cy);
                const float done = count_ - static_cast<float>(cy * 20 + cx * 5);
                for (int i = 0; i < 4; ++i)
                    if (done > static_cast<float>(i) && std::fabs(fx - 0.18f - 0.19f * static_cast<float>(i)) < 0.055f && fy > 0.12f &&
                        fy < 0.86f)
                        s.albedo = rgb(0xf6f1e2);
                if (done > 4.0f && std::fabs(fy - 0.78f + 0.62f * fx) < 0.075f && fx > 0.04f && fx < 0.92f)
                    s.albedo = rgb(0xf6f1e2);
            }
            break;
        }
    }
    return s;
}

// ---- lighthouse --------------------------------------------------------------------------------------

Lighthouse::Lighthouse(const V3& pos, float scale, float lamp_power) : pos_(pos), scale_(scale), lamp_(lamp_power)
{
    center = pos_ + V3{0, 4.5f, 0} * scale_;
    radius = 7.5f * scale_;
}

float Lighthouse::eval(const V3& q, int* mat) const
{
    float rock = sd_ellipsoid(q - V3{0, -0.6f, 0}, {4.2f, 1.7f, 3.4f});
    rock = smin(rock, sd_ellipsoid(q - V3{2.2f, 0.0f, -0.8f}, {1.8f, 1.3f, 1.4f}), 0.4f);
    rock = smin(rock, sd_ellipsoid(q - V3{-2.4f, -0.2f, 0.6f}, {1.5f, 1.2f, 1.6f}), 0.4f);
    rock -= 0.35f * noise2(q.x * 1.6f + q.y, q.z * 1.6f, 15u);
    float best = rock * 0.8f;
    int m = 0;
    const auto take = [&](float d, int which) {
        if (d < best) {
            best = d;
            m = which;
        }
    };
    const float r = len2(q.x, q.z);
    take(std::max(r - (1.45f - 0.075f * q.y), std::max(q.y - 8.4f, -q.y)), 1);
    take(std::max(r - 1.6f, std::fabs(q.y - 8.5f) - 0.14f), 2);
    take(std::max(r - 0.72f, std::fabs(q.y - 9.6f) - 0.95f), 3);
    take(sd_ellipsoid(q - V3{0, 10.55f, 0}, {1.0f, 0.75f, 1.0f}), 4);
    take(std::max(std::fabs(r - 1.55f) - 0.03f, std::fabs(q.y - 9.1f) - 0.05f), 2);
    if (mat)
        *mat = m;
    return best;
}

float Lighthouse::dist(const V3& p) const
{
    return eval((p - pos_) * (1.0f / scale_), nullptr) * scale_;
}

Surf Lighthouse::surf(const V3& p, const V3&) const
{
    const V3 q = (p - pos_) * (1.0f / scale_);
    int m = 0;
    eval(q, &m);
    Surf s;
    switch (m) {
        case 0:
            s.albedo = mix(rgb(0x3b4250), rgb(0x6a7280), noise2(q.x * 3, q.z * 3 + q.y, 16u));
            break;
        case 1:
            s.albedo = std::fmod(q.y + 0.4f, 2.8f) < 1.4f ? rgb(0xf2ede0) : rgb(0xd23a30);
            break;
        case 2:
            s.albedo = rgb(0x22262e);
            break;
        case 3:
            s.albedo = rgb(0xffe6a8);
            s.emit = rgb(0xffd070) * (0.5f + 3.0f * lamp_);
            break;
        default:
            s.albedo = rgb(0xb02c28);
            break;
    }
    return s;
}

// ---- ice ---------------------------------------------------------------------------------------------

Floe::Floe(const V3& pos, float yaw, float scale) : pos_(pos), rot_(rot_y(yaw)), scale_(scale)
{
    center = pos_ + V3{0, 0.8f, 0} * scale_;
    radius = 5.4f * scale_;
    step = 0.7f;
}

float Floe::dist(const V3& p) const
{
    const V3 q = rot_.to_local(p - pos_) * (1.0f / scale_);
    const float edge = 0.6f * noise2(q.x * 0.9f + 3, q.z * 0.9f, 25u);
    float d = sd_box(q - V3{0, 0.05f, 0}, {3.3f + edge, 0.38f, 2.5f + edge}, 0.12f);
    // A broken ridge of ice at the back.
    const float ridge = std::max(std::fabs(q.x + 0.8f) * 0.62f + (q.y - 2.6f + 0.6f * noise2(q.x * 1.8f, 1.0f, 26u)) * 0.6f,
                                 std::fabs(q.z - 1.6f + 0.2f * q.y) - 0.55f + 0.12f * q.y);
    d = std::min(d, ridge * 0.8f);
    const float ridge2 = std::max(std::fabs(q.x - 1.9f) * 0.8f + (q.y - 1.5f) * 0.5f, std::fabs(q.z - 1.5f) - 0.4f);
    return std::min(d, ridge2 * 0.8f) * scale_;
}

Surf Floe::surf(const V3& p, const V3& n) const
{
    const V3 q = rot_.to_local(p - pos_) * (1.0f / scale_);
    Surf s;
    s.albedo = mix(rgb(0x74c4e6), rgb(0xf3faff), smoothstep(0.0f, 0.6f, n.y + 0.25f * noise2(q.x * 3, q.y * 3 + q.z, 27u)));
    s.emit = rgb(0x1c6a9a) * (0.10f * clamp01(1.0f - n.y));
    s.gloss = 0.5f;
    return s;
}

Penguin::Penguin(const V3& pos, float yaw, float scale, float flap) : pos_(pos), rot_(rot_y(yaw)), scale_(scale), flap_(flap)
{
    center = pos_ + V3{0, 0.45f, 0} * scale_;
    radius = 0.75f * scale_;
}

float Penguin::eval(const V3& q, int* mat) const
{
    float best = smin(sd_ellipsoid(q - V3{0, 0.36f, 0}, {0.20f, 0.34f, 0.19f}), length(q - V3{0, 0.76f, 0.02f}) - 0.14f, 0.12f);
    int m = 0;
    const V3 a{std::fabs(q.x), q.y, q.z};
    const float wing = sd_bone(a, {0.17f, 0.52f, 0}, {0.23f + 0.22f * flap_, 0.22f + 0.24f * flap_, 0}, 0.055f, 0.035f);
    if (wing < best)
        best = wing;
    const float orange = std::min(sd_bone(q, {0, 0.74f, 0.12f}, {0, 0.72f, 0.24f}, 0.035f, 0.012f),
                                  sd_ellipsoid(a - V3{0.08f, 0.03f, 0.08f}, {0.08f, 0.035f, 0.12f}));
    if (orange < best) {
        best = orange;
        m = 1;
    }
    if (mat)
        *mat = m;
    return best;
}

float Penguin::dist(const V3& p) const
{
    return eval(rot_.to_local(p - pos_) * (1.0f / scale_), nullptr) * scale_;
}

Surf Penguin::surf(const V3& p, const V3&) const
{
    const V3 q = rot_.to_local(p - pos_) * (1.0f / scale_);
    int m = 0;
    eval(q, &m);
    Surf s;
    if (m == 1)
        s.albedo = rgb(0xf39a24);
    else {
        const bool front = q.z > 0.05f && std::fabs(q.x) < 0.14f && q.y < 0.62f;
        const bool cheek = q.z > 0.04f && std::fabs(std::fabs(q.x) - 0.06f) < 0.05f && std::fabs(q.y - 0.77f) < 0.05f;
        s.albedo = front || cheek ? rgb(0xf6f6f2) : rgb(0x1b2030);
    }
    return s;
}

// ---- city ---------------------------------------------------------------------------------------------

City::City(float roof, float time, float windows) : roof_(roof), time_(time), windows_(windows)
{
    center = {0, 0, 0};
    radius = 260.0f;
    step = 0.9f;
    shadow = false;
}

float City::height(int ix, int iz) const
{
    if (ix == 0 && iz == 0)
        return roof_;
    const float h = hash2(ix, iz, 33u);
    const float near = static_cast<float>(std::abs(ix) + std::abs(iz)) < 2.5f ? 0.72f : 1.0f;
    return (roof_ - 6.0f + (h * h * 30.0f - 11.0f)) * near;
}

float City::dist(const V3& p) const
{
    const int ix = ifloor(p.x / Cell + 0.5f), iz = ifloor(p.z / Cell + 0.5f);
    const float cx = static_cast<float>(ix) * Cell, cz = static_cast<float>(iz) * Cell;
    const float half = ix == 0 && iz == 0 ? 3.4f : 3.6f + 1.4f * hash2(ix, iz, 34u);
    const float h = height(ix, iz);
    float d = sd_box(p - V3{cx, h * 0.5f - 20.0f, cz}, {half, h * 0.5f + 20.0f, half});
    if (ix == 0 && iz == 0) {
        // Parapet, stairwell and water tank.
        d = std::min(d, std::max(sd_box(p - V3{0, h + 0.3f, 0}, {half, 0.35f, half}),
                                 -sd_box(p - V3{0, h + 0.5f, 0}, {half - 0.25f, 0.9f, half - 0.25f})));
        d = std::min(d, sd_box(p - V3{1.9f, h + 1.0f, 1.9f}, {1.0f, 1.0f, 1.0f}));
    }
    // Neighbouring cells are at least this far away.
    const float edge = Cell * 0.5f - std::max(std::fabs(p.x - cx), std::fabs(p.z - cz)) + 1.4f;
    return std::min(d, std::max(edge, 0.35f));
}

Surf City::surf(const V3& p, const V3& n) const
{
    const int ix = ifloor(p.x / Cell + 0.5f), iz = ifloor(p.z / Cell + 0.5f);
    Surf s;
    const float tone = hash2(ix, iz, 35u);
    s.albedo = mix(rgb(0x2a3050), rgb(0x55496e), tone);
    if (n.y > 0.5f)
        return s;
    const float u = std::fabs(n.x) > 0.5f ? p.z : p.x;
    const float gx = u / 1.05f, gy = p.y / 1.5f;
    const int cx = ifloor(gx), cy = ifloor(gy);
    const float fx = gx - static_cast<float>(cx), fy = gy - static_cast<float>(cy);
    if (fx > 0.25f && fx < 0.8f && fy > 0.25f && fy < 0.75f && !(ix == 0 && iz == 0 && p.y > roof_ - 0.4f)) {
        const std::uint32_t id = cell_id(cx + ix * 57, cy + iz * 131, std::fabs(n.x) > 0.5f ? 36u : 37u);
        const float on = hash1(id);
        const float blink = hash1(id + 3u) > 0.93f ? smoothstep(-0.2f, 0.2f, fsin(time_ * 0.9f + on * 60.0f)) : 1.0f;
        if (on < windows_)
            s.emit =
                mix(rgb(0xffb75c), rgb(0x9fd2ff), hash1(id + 1u) > 0.8f ? 1.0f : 0.0f) * (0.9f * blink * (0.5f + 0.7f * hash1(id + 2u)));
        else
            s.albedo = s.albedo * 0.45f;
    }
    return s;
}

// ---- planet -----------------------------------------------------------------------------------------------

Planet::Planet(const V3& pos, float r, float spin, float lit, float time, std::array<Wave, 6> waves)
    : pos_(pos), r_(r), lit_(lit), time_(time), rot_(rot_z(0.35f) * rot_y(spin)), waves_(waves)
{
    center = pos_;
    radius = r_ * 1.01f;
    step = 1.0f;
    shadow = false;
}

Surf Planet::surf(const V3&, const V3& n) const
{
    const V3 q = rot_.to_local(n);
    Surf s;
    const float swirl = fbm2(q.x * 3.0f + 2.0f * q.y + 7.0f, q.z * 3.0f - q.y * 2.5f, 4, 201u);
    const float cloud = smoothstep(0.52f, 0.72f, swirl);
    s.albedo = mix(mix(rgb(0x0a3f8c), rgb(0x1a78b8), fbm2(q.x * 5, q.z * 5 + q.y * 4, 2, 203u)), rgb(0xf2f6ff), cloud * 0.8f);
    // Islands and their lamps, one per cell of a cube map.
    const V3 a{std::fabs(q.x), std::fabs(q.y), std::fabs(q.z)};
    float u = 0, v = 0;
    std::uint32_t face = 0;
    if (a.x >= a.y && a.x >= a.z) {
        u = q.y / a.x;
        v = q.z / a.x;
        face = q.x > 0 ? 1u : 2u;
    }
    else if (a.y >= a.z) {
        u = q.x / a.y;
        v = q.z / a.y;
        face = q.y > 0 ? 3u : 4u;
    }
    else {
        u = q.x / a.z;
        v = q.y / a.z;
        face = q.z > 0 ? 5u : 6u;
    }
    constexpr float Cells = 13.0f;
    const float gx = (std::atan(u) / (Pi * 0.25f)) * Cells, gy = (std::atan(v) / (Pi * 0.25f)) * Cells;
    const int cx = ifloor(gx), cy = ifloor(gy);
    // Calls spread from the point facing us at spin 0.
    const float away = std::acos(std::clamp(-q.z, -1.0f, 1.0f));
    float wave = 0.0f;
    for (const auto& w : waves_)
        if (w.at >= 0.0f && w.at < 4.0f)
            wave += w.strength * std::exp(-pow2((away - w.at * 1.05f) / 0.13f)) * std::exp(-w.at * 0.35f);
    const std::uint32_t id = cell_id(cx, cy, 300u + face);
    const float crowd = noise2(q.x * 2.3f + 5.0f, q.z * 2.3f + q.y * 1.9f, 205u);
    if (hash1(id) < 0.25f + 0.75f * crowd) {
        const float dx = gx - static_cast<float>(cx) - 0.14f - 0.72f * hash1(id + 1u),
                    dy = gy - static_cast<float>(cy) - 0.14f - 0.72f * hash1(id + 2u);
        const float d2 = dx * dx + dy * dy;
        if (hash1(id + 3u) < lit_) {
            const float twinkle = 0.75f + 0.25f * fsin(time_ * 3.0f + hash1(id + 4u) * Tau);
            const V3 tone = mix(rgb(0xffa03c), rgb(0xffd890), hash1(id + 5u));
            s.emit = tone * (twinkle * (0.35f + 0.9f * hash1(id + 6u)) * (1.0f + 3.4f * wave) *
                             (1.5f * std::exp(-d2 * 48.0f) + 0.14f * std::exp(-d2 * 8.0f)) *
                             smoothstep(0.0f, 0.12f,
                                        std::min({gx - static_cast<float>(cx), static_cast<float>(cx + 1) - gx, gy - static_cast<float>(cy),
                                                  static_cast<float>(cy + 1) - gy})));
        }
    }
    s.emit += rgb(0xff9a40) * (0.055f * wave);
    s.emit += rgb(0x0a2a66) * 0.10f;
    s.gloss = 0.4f;
    return s;
}

// ---- gull ------------------------------------------------------------------------------------------------

void gull(Frame& f, float x, float y, float size, float flap, const V3& c)
{
    const float lift = 0.55f * std::sin(flap);
    for (const float s : {-1.0f, 1.0f}) {
        const float ex = x + s * size * 0.5f, ey = y - size * (0.22f + 0.3f * lift);
        streak(f, x, y, ex, ey, std::max(0.9f, size * 0.16f), c, false);
        streak(f, ex, ey, x + s * size, y - size * (0.05f - 0.2f * lift), std::max(0.8f, size * 0.11f), c, false);
    }
}

}  // namespace SongScenes::Miab56
