#pragma once

// Cast and props of the film, as distance-field solids: a jointed castaway,
// palms, a liner, whales, the bottle raft, and the places other castaways
// live in.

#include <array>
#include <cstdint>

#include "Engine.h"

namespace SongScenes::Miab56 {

/// One limb: degrees. pitch 0 hangs down, 90 points forward, 180 up.
struct Limb {
    float pitch = 0.0f;
    float spread = 8.0f;  ///< away from the body
    float bend = 10.0f;   ///< elbow or knee
};

struct Pose {
    float lean = 0.0f;  ///< torso forward, degrees
    float side = 0.0f;  ///< torso sideways
    float twist = 0.0f;
    float nod = 0.0f;   ///< head down
    float turn = 0.0f;  ///< head to the figure's left
    float tilt = 0.0f;
    Limb arm_l, arm_r;
    Limb leg_l{0, 4, 4}, leg_r{0, 4, 4};
    float lift = 0.0f;  ///< metres above the ground contact
    float roll = 0.0f;  ///< whole body, forward tumble in degrees
};
Pose mix(const Pose& a, const Pose& b, float t);

namespace Poses {
Pose stand(float time);
Pose walk(float phase);
Pose run(float phase);
Pose sit(float time);       ///< on the ground, knees hugged
Pose wave(float time);      ///< both arms over the head
Pose call(float time);      ///< one arm up, waving
Pose kneel(float slump);    ///< on the knees; slump 0..1
Pose hold(float raise);     ///< something held in front with both hands; 0 belly .. 1 above the head
Pose throw_at(float p);     ///< 0 wind-up .. 1 follow-through
Pose sink(float time);      ///< drifting in water
Pose cling(float time);     ///< arms round a trunk
Pose sit_edge(float time);  ///< seated, legs dangling, looking ahead
}  // namespace Poses

struct Outfit {
    V3 skin, shirt, trousers, hair;
    float beard = 0.0f;  ///< 0 shaven .. 1 a year's growth
    float torn = 0.0f;
    enum class Hat { None, Band, Hood, Rain } hat = Hat::Band;
    V3 hat_color;
    bool long_hair = false;
    bool dress = false;
};
namespace Cast {
Outfit castaway(float beard);
Outfit sailor_woman();
Outfit polar();
Outfit keeper();
Outfit city();
}  // namespace Cast

struct Face {
    float open = 1.0f;  ///< eyes
    float look_x = 0.0f, look_y = 0.0f;
    float mouth = 0.0f;   ///< open
    float smile = 0.0f;   ///< -1 .. 1
    float brow = 0.0f;    ///< raised > 0
    float detail = 0.0f;  ///< 0 far, 1 close-up
    V3 shine;             ///< light mirrored in the eyes
};

class Person final : public Solid {
public:
    Person(const Pose& pose, const Outfit& outfit, const V3& feet, float yaw, float scale = 1.0f, const Face& face = {});
    [[nodiscard]] float dist(const V3& p) const override;
    [[nodiscard]] Surf surf(const V3& p, const V3& n) const override;
    /// Middle between the hands and each hand, in world space.
    [[nodiscard]] V3 hands() const { return to_world((hand_l_ + hand_r_) * 0.5f); }
    [[nodiscard]] V3 left_hand() const { return to_world(hand_l_); }
    [[nodiscard]] V3 right_hand() const { return to_world(hand_r_); }
    [[nodiscard]] V3 head() const { return to_world(head_); }
    [[nodiscard]] V3 chest() const { return to_world(chest_); }
    [[nodiscard]] const M3& frame() const { return rot_; }

private:
    [[nodiscard]] V3 to_world(const V3& q) const { return base_ + rot_.to_world(q) * scale_; }
    float eval(const V3& q, int* mat) const;
    Outfit look_;
    Face face_;
    V3 base_;
    M3 rot_, head_rot_;
    float scale_ = 1.0f;
    V3 pelvis_, chest_, head_;
    V3 shoulder_l_, shoulder_r_, elbow_l_, elbow_r_, hand_l_, hand_r_;
    V3 hip_l_, hip_r_, knee_l_, knee_r_, foot_l_, foot_r_, toe_l_, toe_r_;
    V3 body_center_;
    float body_radius_ = 1.0f;
};

class Palm final : public Solid {
public:
    Palm(const V3& base, float height, float lean, float yaw, float wind, float time, int coconuts = 3);
    [[nodiscard]] float dist(const V3& p) const override;
    [[nodiscard]] Surf surf(const V3& p, const V3& n) const override;
    [[nodiscard]] V3 crown() const { return top_; }
    [[nodiscard]] V3 trunk(float u) const;

private:
    float eval(const V3& p, int* mat) const;
    static constexpr int Segments = 6;
    static constexpr int Fronds = 9;
    std::array<V3, Segments + 1> spine_{};
    struct Frond {
        float dx = 0, dz = 0, rise = 0, droop = 0, len = 0;
    };
    std::array<Frond, Fronds> fronds_{};
    V3 top_;
    float size_ = 1.0f;
    int coconuts_ = 3;
};

/// Ocean liner, 60 m long, bow towards +x before yaw.
class Liner final : public Solid {
public:
    Liner(const V3& pos, float yaw, float scale, float lights);
    [[nodiscard]] float dist(const V3& p) const override;
    [[nodiscard]] Surf surf(const V3& p, const V3& n) const override;
    [[nodiscard]] V3 funnel(int i) const;

private:
    V3 pos_;
    M3 rot_;
    float scale_, lights_;
};

class Whale final : public Solid {
public:
    /// Swims along `rot`'s z axis; `stroke` is the tail phase in radians.
    Whale(const V3& pos, const M3& rot, float scale, float stroke);
    [[nodiscard]] float dist(const V3& p) const override;
    [[nodiscard]] Surf surf(const V3& p, const V3& n) const override;

private:
    V3 pos_;
    M3 rot_;
    float scale_;
    std::array<V3, 5> tail_{};
};

class Jelly final : public Solid {
public:
    Jelly(const V3& pos, float scale, float squeeze, const V3& glow_color);
    [[nodiscard]] float dist(const V3& p) const override;
    [[nodiscard]] Surf surf(const V3& p, const V3& n) const override;

private:
    V3 pos_;
    float scale_, squeeze_;
    V3 glow_;
};

/// Raft of lashed bottles with a mast and a patched sail; +z is forward.
class Raft final : public Solid {
public:
    Raft(const V3& pos, const M3& rot, float belly, float built = 1.0f, float glow = 0.4f);
    [[nodiscard]] float dist(const V3& p) const override;
    [[nodiscard]] Surf surf(const V3& p, const V3& n) const override;
    [[nodiscard]] V3 lantern() const { return pos_ + rot_.to_world({0.0f, 2.05f, 0.95f}); }
    [[nodiscard]] V3 deck(float x, float z) const { return pos_ + rot_.to_world({x, 0.36f, z}); }

private:
    float eval(const V3& q, int* mat) const;
    V3 pos_;
    M3 rot_;
    float belly_, built_, glow_;
};

/// Logs, lean-to and similar small things on the beach.
class Camp final : public Solid {
public:
    enum class Kind { Logs, LeanTo, Slab };
    Camp(Kind kind, const V3& pos, float yaw, float scale = 1.0f, float heat = 0.0f, float count = 0.0f);
    [[nodiscard]] float dist(const V3& p) const override;
    [[nodiscard]] Surf surf(const V3& p, const V3& n) const override;

private:
    Kind kind_;
    V3 pos_;
    M3 rot_;
    float scale_, heat_, count_;
};

/// Sea rock with a striped lighthouse.
class Lighthouse final : public Solid {
public:
    Lighthouse(const V3& pos, float scale, float lamp);
    [[nodiscard]] float dist(const V3& p) const override;
    [[nodiscard]] Surf surf(const V3& p, const V3& n) const override;
    [[nodiscard]] V3 lamp() const { return pos_ + V3{0, 9.7f, 0} * scale_; }
    [[nodiscard]] V3 gallery() const { return pos_ + V3{0, 8.75f, -1.35f} * scale_; }

private:
    float eval(const V3& q, int* mat) const;
    V3 pos_;
    float scale_, lamp_;
};

class Floe final : public Solid {
public:
    Floe(const V3& pos, float yaw, float scale);
    [[nodiscard]] float dist(const V3& p) const override;
    [[nodiscard]] Surf surf(const V3& p, const V3& n) const override;

private:
    V3 pos_;
    M3 rot_;
    float scale_;
};

class Penguin final : public Solid {
public:
    Penguin(const V3& pos, float yaw, float scale, float flap);
    [[nodiscard]] float dist(const V3& p) const override;
    [[nodiscard]] Surf surf(const V3& p, const V3& n) const override;

private:
    float eval(const V3& q, int* mat) const;
    V3 pos_;
    M3 rot_;
    float scale_, flap_;
};

/// Endless blocks with lit windows around one tower at the origin cell.
class City final : public Solid {
public:
    City(float roof, float time, float windows);
    [[nodiscard]] float dist(const V3& p) const override;
    [[nodiscard]] Surf surf(const V3& p, const V3& n) const override;
    static constexpr float Cell = 13.0f;

private:
    [[nodiscard]] float height(int ix, int iz) const;
    float roof_, time_, windows_;
};

/// The whole water world from outside, its night side full of small lights.
class Planet final : public Solid {
public:
    struct Wave {
        float at = -1.0f;  ///< seconds since the call, < 0 = none
        float strength = 1.0f;
    };
    Planet(const V3& pos, float r, float spin, float lit, float time, std::array<Wave, 6> waves);
    [[nodiscard]] float dist(const V3& p) const override { return length(p - pos_) - r_; }
    [[nodiscard]] Surf surf(const V3& p, const V3& n) const override;

private:
    V3 pos_;
    float r_, lit_, time_;
    M3 rot_;
    std::array<Wave, 6> waves_;
};

/// Gull as two wing strokes, flapping by phase.
void gull(Frame& f, float x, float y, float size, float flap, const V3& c);

}  // namespace SongScenes::Miab56
