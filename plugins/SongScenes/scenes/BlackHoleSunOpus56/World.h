#pragma once

// The film's miniature-set renderer: a list of toy objects (signed distance
// fields with bounding spheres) on an optional ground plane under a sky that
// carries the sun or the black hole. Everything is built anew every frame from
// the song time, so any second can be rendered on its own.

#include <array>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

#include "Vec.h"

namespace SongScenes::Suburb {

inline constexpr int Size = 128;

struct Image {
    std::vector<V3> px = std::vector<V3>(Size * Size);
    std::vector<float> depth = std::vector<float>(Size * Size, 1e9f);
    V3& at(int x, int y) { return px[static_cast<size_t>(y * Size + x)]; }
    [[nodiscard]] const V3& at(int x, int y) const { return px[static_cast<size_t>(y * Size + x)]; }
    /// Bilinear, clamped at the border.
    [[nodiscard]] V3 sample(float x, float y) const;
};

/// Threads that share the rows of a frame. Started on first use.
class Workers {
public:
    Workers() = default;
    ~Workers();
    Workers(const Workers&) = delete;
    Workers& operator=(const Workers&) = delete;
    void rows(int n, const std::function<void(int)>& fn);

private:
    void start();
    void loop();
    bool take(int& row);
    std::vector<std::thread> threads_;
    std::mutex mutex_;
    std::condition_variable wake_, done_;
    const std::function<void(int)>* fn_ = nullptr;
    int next_ = 0, count_ = 0, busy_ = 0;
    bool quit_ = false;
};

enum class Kind : std::uint8_t {
    House,
    Tree,
    Sunflower,
    Person,
    Mask,
    Umbrella,
    Duck,
    Dog,
    Bird,
    Car,
    Mailbox,
    Lamp,
    Fence,
    Balloon,
    Swing,
    Pole,
    Cone,
    Pool,
    Chain,
    Slab,
    Ball,
    Planet,
    Sheet,
    Sprinkler,
    Eye,
    Bubble,
};

/// Joint angles of a person, radians. 0 everywhere = standing, arms down.
struct Pose {
    float lean = 0.0f, side = 0.0f, twist = 0.0f;
    float head_yaw = 0.0f, head_pitch = 0.0f, head_roll = 0.0f;
    std::array<float, 2> arm{}, spread{0.12f, 0.12f}, elbow{0.15f, 0.15f};
    std::array<float, 2> fold{};  ///< forearms turn inwards
    std::array<float, 2> leg{}, knee{};
    float crouch = 0.0f;
};

struct Rig {
    V3 pelvis, chest, neck, head;
    M3 head_rot;
    std::array<V3, 2> shoulder, elbow, hand, hip, knee, foot;
    bool skirt = false;
};

enum Face : std::uint8_t { FaceMask, FaceVoid, FaceReal };

struct Obj {
    Kind kind = Kind::Ball;
    V3 pos;
    M3 rot;
    float scale = 1.0f;
    float radius = 1.0f;  ///< bounding radius around `center`, local units
    V3 center;            ///< bounding center, local
    std::array<V3, 3> col{V3{0.8f, 0.8f, 0.8f}, V3{0.5f, 0.5f, 0.5f}, V3{0.3f, 0.3f, 0.3f}};
    std::array<float, 8> p{};  ///< per kind, see World.cpp
    Rig rig;
    int first = 0, count = 0;  ///< Chain: points in Stage::points
    float glow = 0.0f;         ///< adds albedo as emission
    bool shadow = true;
    [[nodiscard]] V3 world(V3 local) const { return pos + rot.to_world(local) * scale; }
};

struct Surface {
    V3 albedo{0.5f, 0.5f, 0.5f};
    V3 emission;
    float gloss = 0.0f;   ///< specular strength
    float mirror = 0.0f;  ///< 0..1, reflects the scene (ground only)
    V3 bump;              ///< added to the normal
};

enum class SkyMode : std::uint8_t { Sun, Hole, Water, Plain };

struct Look {
    V3 sun_dir{0.3f, 0.6f, 0.7f};    ///< normalized by Stage
    V3 light_dir{0.0f, 0.0f, 0.0f};  ///< key light, defaults to sun_dir
    V3 key{1.0f, 1.0f, 1.0f};
    V3 sky_top{0.2f, 0.5f, 0.9f}, sky_low{0.9f, 0.8f, 0.7f}, sky_down{0.2f, 0.2f, 0.2f};
    V3 amb_up{0.3f, 0.35f, 0.45f}, amb_down{0.15f, 0.12f, 0.1f};
    V3 fog_col{0.8f, 0.7f, 0.7f};
    float fog = 0.0f;
    V3 rim{0.0f, 0.0f, 0.0f};
    SkyMode mode = SkyMode::Sun;
    float sun_radius = 0.09f;  ///< angular radius, radians
    V3 sun_col{1.6f, 1.35f, 0.8f};
    float bite = 0.0f;    ///< Sun mode: black spot growing inside the disc, 0..1
    float corona = 1.0f;  ///< Hole mode: brightness of ring and corona
    float ring = 1.0f;
    float reach = 1.0f;  ///< how far the corona spreads
    float swirl = 0.0f;  ///< clouds wind around the hole
    V3 corona_col{1.3f, 0.36f, 0.06f}, corona_far{0.30f, 0.03f, 0.05f};
    float clouds = 0.5f;
    V3 cloud_col{1.0f, 0.95f, 0.9f};
    float stars = 0.0f;
    V3 point_pos, point_col;  ///< one point light
    float exposure = 1.0f, saturation = 1.1f, vignette = 0.25f;
    float time = 0.0f;
    bool cast_shadows = true;
};

struct Camera3 {
    V3 pos{0.0f, 1.5f, -5.0f};
    V3 target{0.0f, 1.0f, 0.0f};
    float fov = 0.9f;  ///< vertical, radians
    float roll = 0.0f;
    float shift_y = 0.0f;
};

struct Stage {
    Look look;
    Camera3 cam;
    std::vector<Obj> objs;
    std::vector<V3> points;
    bool ground = true;
    float ground_y = 0.0f;
    std::function<Surface(V3 p, float dist)> ground_mat;
    std::function<V3(V3 rd)> sky;  ///< replaces the built-in sky

    void reset();
    /// The reference stays valid until the next add.
    Obj& add(Kind kind, V3 pos, float yaw = 0.0f, float scale = 1.0f);
    Obj& person(V3 pos, float yaw, const Pose& pose, bool skirt = false, float scale = 1.0f);
    Obj& chain(const std::vector<V3>& pts, float r0, float r1, float offset = 0.0f);

    void render(Image& out, Workers& workers);
    [[nodiscard]] V3 sky_color(V3 rd) const;

    // Drawn on top of the rendered image with its depth, in linear light.
    void dot3(Image& img, V3 p, float radius, V3 color, float solid = 0.0f) const;
    /// Soft round cloud of color; k is its opacity in the middle.
    void puff(Image& img, V3 p, float radius, V3 color, float k) const;
    void streak(Image& img, V3 a, V3 b, V3 color, float width = 0.7f) const;
    /// Pixel position and depth; false when behind the camera.
    bool project(V3 p, float& sx, float& sy, float& depth) const;

private:
    struct Span {
        const Obj* o;
        float a, b;
    };
    struct Hit {
        float t = 1e9f;
        const Obj* o = nullptr;
        int mat = 0;
    };
    void set_camera();
    int cull(V3 ro, V3 rd, float tmax, std::array<Span, 48>& out, bool shadow) const;
    [[nodiscard]] Hit trace(V3 ro, V3 rd, float tmax, int steps) const;
    [[nodiscard]] float shade_shadow(V3 p, V3 n) const;
    [[nodiscard]] float occlusion(V3 p, V3 n, const Obj* self) const;
    [[nodiscard]] V3 light(V3 p, V3 n, V3 rd, const Surface& s, const Obj* self, bool full) const;
    [[nodiscard]] V3 ray(V3 ro, V3 rd, float& depth, const void*& id, int bounce) const;
    [[nodiscard]] float dist(const Obj& o, V3 q, int& mat) const;
    [[nodiscard]] Surface surface(const Obj& o, V3 q, int mat, V3 n) const;
    std::vector<const void*> ids_;  ///< what each pixel saw, for edge detection
    std::vector<V3> base_;
    V3 right_, up_, fwd_;
    float focal_ = 1.0f;
};

/// Painted face used by the masks and by flat close-ups: u, v in -1..1.
struct FaceLook {
    float smile = 1.0f, open = 0.0f, eyes = 1.0f, glow = 0.0f;
    float gaze_x = 0.0f, gaze_y = 0.0f;
};
Surface paint_mask(float u, float v, V3 base, const FaceLook& f);

/// Finish: exposure, tone curve, saturation, vignette; to display 0..255.
void grade(const Image& in, const Look& look, std::vector<std::array<std::uint8_t, 3>>& out);

}  // namespace SongScenes::Suburb
