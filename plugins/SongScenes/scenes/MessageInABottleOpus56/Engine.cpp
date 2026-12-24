#include "Engine.h"

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>

namespace SongScenes::Miab56 {

// ---- camera and frame ----------------------------------------------------------

Camera Camera::look(const V3& from, const V3& target, float fov_deg, float roll)
{
    Camera c;
    c.pos = from;
    c.fwd = norm(target - from);
    const V3 guide = std::fabs(c.fwd.y) > 0.999f ? V3{0, 0, 1} : V3{0, 1, 0};
    c.right = norm(cross(guide, c.fwd));
    c.up = cross(c.fwd, c.right);
    const float cr = std::cos(roll), sr = std::sin(roll);
    const V3 r = c.right * cr + c.up * sr;
    c.up = c.up * cr - c.right * sr;
    c.right = r;
    c.tan_half = std::tan(rad(fov_deg) * 0.5f);
    return c;
}

V3 Camera::ray(float px, float py, int w, int h) const
{
    const float half = static_cast<float>(h) * 0.5f;
    const float x = (px - static_cast<float>(w) * 0.5f) / half * tan_half;
    const float y = (half - py) / half * tan_half;
    return norm(fwd + right * x + up * y);
}

bool Camera::project(const V3& p, int w, int h, float& x, float& y, float& z) const
{
    const V3 d = p - pos;
    z = dot(d, fwd);
    if (z < 0.02f)
        return false;
    const float half = static_cast<float>(h) * 0.5f;
    x = static_cast<float>(w) * 0.5f + dot(d, right) / (z * tan_half) * half;
    y = half - dot(d, up) / (z * tan_half) * half;
    return true;
}

void Frame::resize(int width, int height)
{
    w = width;
    h = height;
    const auto n = static_cast<size_t>(width) * static_cast<size_t>(height);
    px.assign(n, V3{});
    depth.assign(n, Far);
}

void Frame::fill(const V3& c)
{
    std::fill(px.begin(), px.end(), c);
    std::fill(depth.begin(), depth.end(), Far);
}

// ---- worker threads ---------------------------------------------------------------

namespace {
class Pool {
public:
    Pool()
    {
        const unsigned hw = std::max(2u, std::thread::hardware_concurrency());
        const unsigned n = std::clamp(hw > 4 ? hw - 3 : hw - 1, 1u, 10u);
        threads_.reserve(n);
        for (unsigned i = 0; i < n; ++i) threads_.emplace_back([this] { work(); });
    }
    ~Pool()
    {
        {
            const std::lock_guard lock(mutex_);
            stop_ = true;
        }
        wake_.notify_all();
        for (auto& t : threads_) t.join();
    }
    Pool(const Pool&) = delete;
    Pool& operator=(const Pool&) = delete;

    void run(int rows, const std::function<void(int)>& fn)
    {
        const std::lock_guard serial(serial_);
        {
            const std::lock_guard lock(mutex_);
            fn_ = &fn;
            rows_ = rows;
            next_.store(0);
            busy_ = static_cast<int>(threads_.size());
            ++job_;
        }
        wake_.notify_all();
        drain(rows, fn);
        std::unique_lock lock(mutex_);
        done_.wait(lock, [this] { return busy_ == 0; });
        fn_ = nullptr;
    }

private:
    void drain(int rows, const std::function<void(int)>& fn)
    {
        for (int r = next_.fetch_add(1); r < rows; r = next_.fetch_add(1)) fn(r);
    }
    void work()
    {
        std::uint64_t seen = 0;
        std::unique_lock lock(mutex_);
        for (;;) {
            wake_.wait(lock, [&] { return stop_ || job_ != seen; });
            if (stop_)
                return;
            seen = job_;
            const auto* fn = fn_;
            const int rows = rows_;
            lock.unlock();
            if (fn)
                drain(rows, *fn);
            lock.lock();
            if (--busy_ == 0)
                done_.notify_all();
        }
    }
    std::mutex serial_, mutex_;
    std::condition_variable wake_, done_;
    std::vector<std::thread> threads_;
    const std::function<void(int)>* fn_ = nullptr;
    std::atomic<int> next_{0};
    int rows_ = 0, busy_ = 0;
    std::uint64_t job_ = 0;
    bool stop_ = false;
};
}  // namespace

void parallel_rows(int rows, const std::function<void(int)>& fn)
{
    static Pool pool;
    pool.run(rows, fn);
}

// ---- sea and land ------------------------------------------------------------------

void World::prepare()
{
    float freq = 0.55f / std::max(0.05f, sea.scale), weight = 1.0f, total = 0.0f;
    totals_[0] = 1.0f;
    for (size_t i = 0; i < waves_.size(); ++i) {
        const float a = sea.wind + sea.spread * std::sin(static_cast<float>(i) * 2.4f + 0.7f);
        waves_[i] = {std::cos(a), std::sin(a), freq, std::sqrt(9.8f * freq) * 0.55f, weight};
        total += weight;
        totals_[i + 1] = total;
        freq *= 1.34f;
        weight *= 0.72f;
    }
}

float World::sea_height(float x, float z, int waves) const
{
    float sum = 0.0f;
    for (int i = 0; i < waves; ++i) {
        const auto& w = waves_[static_cast<size_t>(i)];
        const float ph = (x * w.dx + z * w.dz) * w.freq + sea.time * w.speed + static_cast<float>(i) * 1.7f;
        const float s = (3.0f + fsin(ph)) * 0.25f;
        const float crest = s * s * s;
        // Domain drag sharpens the crests of the bigger waves.
        const float d = crest * fcos(ph) * w.weight * 0.35f / w.freq;
        x -= w.dx * d;
        z -= w.dz * d;
        sum += crest * s * w.weight;
    }
    return sea.level + (sum / totals_[static_cast<size_t>(waves)] - 0.42f) * 2.0f * sea.amp;
}

V3 World::sea_normal(float x, float z, float eps, int waves) const
{
    const float h = sea_height(x, z, waves);
    const float hx = sea_height(x + eps, z, waves), hz = sea_height(x, z + eps, waves);
    return norm(V3{h - hx, eps, h - hz});
}

float World::land_height(float x, float z) const
{
    float h = -8.0f;
    for (int i = 0; i < land.count; ++i) {
        const auto& s = land.isles[static_cast<size_t>(i)];
        const float dx = x - s.x, dz = z - s.z;
        const float d2 = (dx * dx + dz * dz) / (s.r * s.r);
        if (d2 > 9.0f)
            continue;
        const float wob =
            1.0f + 0.28f * (noise2(dx / s.r * 1.6f + 9.0f, dz / s.r * 1.6f + 3.0f, static_cast<std::uint32_t>(i) + 5u) - 0.5f);
        const float q = d2 * wob;
        h = std::max(h, s.h * (1.0f - q) * (q < 1.0f ? 1.0f : 0.8f));
    }
    if (land.beach) {
        const float shore = land.shore_z + 1.4f * (noise2(x * 0.13f, 4.0f, 77u) - 0.5f) * land.rough;
        const float d = shore - z;
        float b = d * land.slope;
        if (d > 0.0f)
            b += land.rough * 0.25f * smoothstep(1.0f, 12.0f, d) * noise2(x * 0.22f, z * 0.3f, 78u);
        h = std::max(h, b);
    }
    return h;
}

// ---- islands scattered over the sea ---------------------------------------------------

bool IsleField::item(int ix, int iz, Item& out) const
{
    const std::uint32_t id = cell_id(ix, iz, 991u);
    if (hash1(id) > density)
        return false;
    out.r = 2.6f + 2.2f * hash1(id + 1u);
    const float room = cell * 0.5f - out.r - 2.0f;
    out.x = (static_cast<float>(ix) + 0.5f) * cell + (hash1(id + 2u) * 2 - 1) * room;
    out.z = (static_cast<float>(iz) + 0.5f) * cell + (hash1(id + 3u) * 2 - 1) * room;
    out.palm = 3.6f + 1.8f * hash1(id + 4u);
    out.lean = (hash1(id + 5u) * 2 - 1) * 1.1f;
    out.hue = hash1(id + 6u);
    out.lit_at = hash1(id + 7u);
    return len2(out.x - clear_x, out.z - clear_z) > clear_r;
}

namespace {

/// Island, palm and castaway of the scattered islands. `mat`: 0 sand, 1 trunk, 2 leaves, 3 figure, 4 skin.
float isle_dist(const V3& p, const IsleField::Item& it, float time, int* mat)
{
    const float sand = sd_ellipsoid(p - V3{0, -0.25f, 0}, {it.r, 0.85f, it.r});
    float best = sand;
    int m = 0;
    const V3 base{0.25f * it.r, 0.3f, 0.1f * it.r};
    const V3 top = base + V3{it.lean, it.palm, 0.3f};
    const V3 knee = mix(base, top, 0.5f) + V3{-it.lean * 0.25f, 0.2f, 0};
    const float trunk = std::min(sd_bone(p, base, knee, 0.22f, 0.17f), sd_bone(p, knee, top, 0.17f, 0.13f));
    if (trunk < best) {
        best = trunk;
        m = 1;
    }
    const V3 q = p - top;
    if (dot(q, q) < 9.0f) {
        for (int i = 0; i < 6; ++i) {
            const float a = static_cast<float>(i) * (Tau / 6.0f) + it.hue * 6.0f;
            const float sway = 0.12f * fsin(time * 1.3f + it.hue * 20.0f + static_cast<float>(i));
            const V3 mid{std::cos(a) * 0.95f, 0.45f + sway, std::sin(a) * 0.95f};
            const V3 tip{std::cos(a) * 1.9f, -0.35f + sway * 2, std::sin(a) * 1.9f};
            const float d = std::min(sd_bone(q, {0, 0, 0}, mid, 0.1f, 0.26f), sd_bone(q, mid, tip, 0.26f, 0.05f));
            if (d < best) {
                best = d;
                m = 2;
            }
        }
    }
    else {
        best = std::min(best, std::max(best * 0.0f + 0.4f, length(q) - 2.4f));
        if (length(q) - 2.4f < std::min(sand, trunk))
            m = 2;
    }
    const V3 f = p - V3{-0.3f * it.r, 0.45f, -0.25f * it.r};
    const float body = sd_bone(f, {0, 0.1f, 0}, {0, 0.95f, 0}, 0.27f, 0.2f);
    if (body < best) {
        best = body;
        m = 3;
    }
    const float head = length(f - V3{0, 1.42f, 0}) - 0.27f;
    if (head < best) {
        best = head;
        m = 4;
    }
    if (mat)
        *mat = m;
    return best;
}

struct Result {
    V3 color;
    float t = Far;
    bool hit = false;
};

V3 fog_mix(const World& w, const V3& c, float t)
{
    const float f = 1.0f - std::exp(-t / w.fog_at);
    return mix(c, w.fog, f);
}

float shadow_at(const World& w, const V3& p, const V3& dir)
{
    float lit = 1.0f;
    for (const Solid* s : w.solids) {
        if (!s->shadow)
            continue;
        float t0 = 0, t1 = 0;
        if (!ray_sphere(p, dir, s->center, s->radius, t0, t1))
            continue;
        float t = std::max(t0, 0.03f);
        for (int i = 0; i < 26 && t < t1; ++i) {
            const float d = s->dist(p + dir * t);
            lit = std::min(lit, 0.5f + 9.0f * d / std::max(t, 0.3f));
            if (lit < 0.02f)
                return 0.0f;
            t += std::max(d, 0.05f);
        }
    }
    return smooth(lit);
}

/// Direct, ambient, rim and point light on an opaque surface.
V3 light_surface(const World& w, const V3& p, const V3& n, const V3& v, const Surf& s, bool figure, bool shadows)
{
    const float ndl = dot(n, w.sky.sun_dir);
    // A soft two-tone ramp: reads as a drawing, not as plastic.
    float lit = smoothstep(-0.05f, 0.4f, ndl);
    if (lit > 0.0f && shadows && luma(w.sun_light) > 1e-3f)
        lit *= shadow_at(w, p + n * 0.03f, w.sky.sun_dir);
    V3 light = w.sun_light * lit;
    light += mix(w.bounce, w.ambient, clamp01(0.5f + 0.5f * n.y));
    V3 spec;
    for (const auto& l : w.lights) {
        const V3 d = l.pos - p;
        const float r2 = dot(d, d);
        const V3 ld = d * (1.0f / std::sqrt(std::max(1e-6f, r2)));
        const float fall = 1.0f / (1.0f + 3.0f * r2 / (l.reach * l.reach));
        light += l.color * (fall * clamp01(0.25f + 0.75f * dot(n, ld)));
    }
    if (s.gloss > 0.0f) {
        const V3 h = norm(w.sky.sun_dir + v);
        spec += w.sun_light * (s.gloss * std::pow(clamp01(dot(n, h)), 40.0f) * lit);
    }
    V3 c = s.albedo * light + s.emit + spec;
    if (figure) {
        const float rim = std::pow(1.0f - clamp01(dot(n, v)), 2.5f) * clamp01(0.45f + 0.55f * dot(n, w.sky.sun_dir));
        c += w.rim * rim;
    }
    return c;
}

/// First opaque hit with the solids.
const Solid* hit_solids(const World& w, const V3& ro, const V3& rd, float tmin, float& tmax, int steps)
{
    const Solid* best = nullptr;
    for (const Solid* s : w.solids) {
        float t0 = 0, t1 = 0;
        if (!ray_sphere(ro, rd, s->center, s->radius, t0, t1))
            continue;
        float t = std::max(t0, tmin);
        const float end = std::min(t1, tmax);
        for (int i = 0; i < steps && t < end; ++i) {
            const float d = s->dist(ro + rd * t);
            if (d < 0.0012f * std::max(1.0f, t)) {
                tmax = t;
                best = s;
                break;
            }
            t += d * s->step;
        }
    }
    return best;
}

/// Where the ray meets the sea or the sand, or Far.
float hit_ground(const World& w, const V3& ro, const V3& rd, float tmin, float tmax)
{
    if (!w.sea.on)
        return Far;
    float top = w.sea.level + w.sea.amp * 1.2f;
    float land_top = -9.0f, land_slope = 0.0f;
    for (int i = 0; i < w.land.count; ++i) {
        const auto& s = w.land.isles[static_cast<size_t>(i)];
        land_top = std::max(land_top, s.h * 1.02f);
        land_slope = std::max(land_slope, 2.4f * s.h / s.r);
    }
    if (w.land.beach) {
        land_top = std::max(land_top, 6.0f);
        land_slope = std::max(land_slope, w.land.slope + 0.12f);
    }
    top = std::max(top, land_top);
    float t = tmin;
    if (ro.y + rd.y * t > top) {
        if (rd.y >= -1e-5f)
            return Far;
        t = (top - ro.y) / rd.y;
    }
    const float sea_slope = w.sea.amp * 1.1f / std::max(0.4f, w.sea.scale) + 0.02f;
    const float horizon = 700.0f;
    float prev = t;
    for (int i = 0; i < 170; ++i) {
        if (t > tmax)
            return Far;
        if (t > horizon) {
            if (rd.y >= -1e-5f)
                return Far;
            return std::max(t, (w.sea.level - ro.y) / rd.y);
        }
        const V3 p = ro + rd * t;
        const float calm = clamp01(1.0f - t / 500.0f);
        float h = mix(w.sea.level, w.sea_height(p.x, p.z, t < 30.0f ? 6 : 4), calm);
        float slope = sea_slope;
        if (land_top > -8.0f) {
            const float lh = w.land_height(p.x, p.z);
            h = std::max(h, lh);
            if (lh > -1.5f || w.land.beach)
                slope = std::max(slope, land_slope);
            else if (p.y < land_top)
                slope = std::max(slope, 0.12f);
        }
        const float d = p.y - h;
        if (d < 0.0015f * t + 0.002f) {
            if (d < 0.0f && i > 0) {
                float a = prev, b = t;
                for (int k = 0; k < 6; ++k) {
                    const float m = 0.5f * (a + b);
                    const V3 q = ro + rd * m;
                    (q.y > std::max(w.sea_height(q.x, q.z, 6), w.land_height(q.x, q.z)) ? a : b) = m;
                }
                return a;
            }
            return t;
        }
        prev = t;
        t += std::max(d / (std::fabs(rd.y) + slope), 0.004f * t + 0.01f);
    }
    // Out of steps along a grazing ray: it is as good as touching.
    return t < 80.0f || rd.y < 1e-3f ? t : Far;
}

struct FieldHit {
    float t = Far;
    V3 n;
    V3 axis;
    std::uint32_t id = 0;
    float across = 0;  ///< 0 centre of the bottle .. 1 rim
    bool neck = false;
};

V3 glass_color(std::uint32_t id)
{
    static const std::array<V3, 6> Colors{rgb(0x2fae7a), rgb(0x37b7b0), rgb(0xd98a2b), rgb(0xa8dfd2), rgb(0x3f7fd6), rgb(0x7ac74a)};
    return Colors[hash_u(id * 7u + 3u) % Colors.size()];
}

/// First bottle of the field along the ray before the ground hit `t_ground`.
FieldHit hit_bottles(const World& w, const V3& ro, const V3& rd, float t_ground)
{
    FieldHit best;
    const auto& f = w.bottles;
    if (t_ground >= Far * 0.5f)
        return best;
    const float drop = std::max(0.02f, -rd.y + 0.03f);
    const float back = std::min(f.size * 1.2f / drop + f.cell * 2, f.cell * 26.0f);
    const float t0 = std::max(0.05f, t_ground - back);
    const V3 a = ro + rd * t0 - V3{f.shift_x, 0, f.shift_z};
    const float flat = std::max(1e-4f, len2(rd.x, rd.z));
    const float inv = 1.0f / f.cell;
    float gx = a.x * inv, gz = a.z * inv;
    int ix = ifloor(gx), iz = ifloor(gz);
    const float dx = rd.x * inv, dz = rd.z * inv;
    const int sx = dx >= 0 ? 1 : -1, sz = dz >= 0 ? 1 : -1;
    const float ddx = std::fabs(dx) > 1e-7f ? std::fabs(1 / dx) : Far, ddz = std::fabs(dz) > 1e-7f ? std::fabs(1 / dz) : Far;
    float tx = ddx * (dx >= 0 ? static_cast<float>(ix + 1) - gx : gx - static_cast<float>(ix));
    float tz = ddz * (dz >= 0 ? static_cast<float>(iz + 1) - gz : gz - static_cast<float>(iz));
    const int cells = static_cast<int>(back * flat * inv * 1.5f) + 4;
    const auto test = [&](int cx, int cz) {
        const std::uint32_t id = cell_id(cx, cz, 4242u);
        if (hash1(id) > f.density)
            return;
        const float x = (static_cast<float>(cx) + 0.28f + 0.44f * hash1(id + 1u)) * f.cell + f.shift_x;
        const float z = (static_cast<float>(cz) + 0.28f + 0.44f * hash1(id + 2u)) * f.cell + f.shift_z;
        if (z > f.front_z + 2.0f * hash1(id + 9u) || z < f.near_z || len2(x - f.clear_x, z - f.clear_z) < f.clear_r)
            return;
        const float land = w.land_height(x, z), sea = w.sea_height(x, z, 5);
        const bool afloat = sea > land;
        const float yaw = hash1(id + 3u) * Tau + (afloat ? 0.3f * fsin(f.time * 0.7f + hash1(id + 4u) * 9.0f) : 0.0f);
        const float tilt = afloat ? 0.55f + 0.2f * fsin(f.time * 1.6f + hash1(id + 5u) * 9.0f) : 0.12f;
        const V3 axis{fcos(yaw) * fcos(tilt), fsin(tilt), fsin(yaw) * fcos(tilt)};
        const float s = f.size * (0.8f + 0.4f * hash1(id + 6u));
        const V3 c{x, std::max(land, sea) + s * (afloat ? 0.1f : 0.2f), z};
        const V3 b0 = c - axis * (0.28f * s), b1 = c + axis * (0.25f * s), nk = c + axis * (0.72f * s);
        const float tb = ray_capsule(ro, rd, b0, b1, 0.24f * s);
        const float tn = ray_capsule(ro, rd, b1, nk, 0.1f * s);
        const bool neck = tn > 0 && (tb <= 0 || tn < tb);
        const float t = neck ? tn : tb;
        if (t > 0.02f && t < best.t && t < t_ground + 0.3f) {
            best.t = t;
            best.id = id;
            best.axis = axis;
            best.neck = neck;
            const V3 p = ro + rd * t;
            const V3 q0 = neck ? b1 : b0, q1 = neck ? nk : b1;
            const float h = clamp01(dot(p - q0, q1 - q0) / dot(q1 - q0, q1 - q0));
            best.n = norm(p - mix(q0, q1, h));
            best.across = 1.0f - clamp01(-dot(best.n, rd));
        }
    };
    for (int i = 0; i < cells; ++i) {
        test(ix, iz);
        if (best.t < Far * 0.5f && i > 1)
            break;
        if (tx < tz) {
            tx += ddx;
            ix += sx;
        }
        else {
            tz += ddz;
            iz += sz;
        }
    }
    return best;
}

V3 shade_bottle(const World& w, const FieldHit& h, const V3& rd)
{
    const V3 glass = glass_color(h.id);
    const V3 r = rd - h.n * (2.0f * dot(rd, h.n));
    V3 c = glass * (w.ambient * 0.7f + w.sun_light * (0.25f + 0.55f * clamp01(dot(h.n, w.sky.sun_dir))));
    // Light caught inside the far wall, bright rim, hard highlight.
    c += glass * w.sun_light * (0.5f * smoothstep(0.1f, 0.9f, clamp01(-dot(h.n, w.sky.sun_dir) + 0.4f)) * (1.0f - h.across));
    c += (glass * 0.5f + V3{0.3f, 0.3f, 0.3f}) * w.ambient * smoothstep(0.55f, 0.95f, h.across);
    c += w.sun_light * (3.0f * smoothstep(0.93f, 0.985f, dot(r, w.sky.sun_dir)));
    const float beat = 0.55f + 0.45f * fsin(w.bottles.time * 2.2f + hash1(h.id + 11u) * Tau);
    const float inside = (h.neck ? 0.25f : 1.0f) * (1.0f - 0.7f * h.across);
    static const V3 Inside = rgb(0xffa844);
    c += Inside * (inside * (w.bottles.glow * beat + w.bottles.pulse));
    return c;
}

struct IsleHit {
    float t = Far;
    IsleField::Item item;
    int mat = 0;
};

IsleHit hit_isles(const World& w, const V3& ro, const V3& rd, float t_ground)
{
    IsleHit best;
    const auto& f = w.isles;
    const float t_low = rd.y > 1e-4f ? (8.0f - ro.y) / rd.y : 900.0f;
    const float t_end = std::min(std::min(t_ground, 900.0f), rd.y > 0 ? std::max(0.0f, t_low) : 900.0f);
    const float t0 = ro.y > 8.0f && rd.y < -1e-4f ? (8.0f - ro.y) / rd.y : 0.0f;
    const V3 a = ro + rd * t0;
    const float inv = 1.0f / f.cell;
    const float gx = a.x * inv, gz = a.z * inv;
    int ix = ifloor(gx), iz = ifloor(gz);
    const float dx = rd.x * inv, dz = rd.z * inv;
    const int sx = dx >= 0 ? 1 : -1, sz = dz >= 0 ? 1 : -1;
    const float ddx = std::fabs(dx) > 1e-7f ? std::fabs(1 / dx) : Far, ddz = std::fabs(dz) > 1e-7f ? std::fabs(1 / dz) : Far;
    float tx = ddx * (dx >= 0 ? static_cast<float>(ix + 1) - gx : gx - static_cast<float>(ix));
    float tz = ddz * (dz >= 0 ? static_cast<float>(iz + 1) - gz : gz - static_cast<float>(iz));
    for (int i = 0; i < 24; ++i) {
        IsleField::Item it;
        if (f.item(ix, iz, it)) {
            float s0 = 0, s1 = 0;
            const V3 c{it.x, 0, it.z};
            if (ray_sphere(ro, rd, c + V3{0, 2.6f, 0}, std::max(it.r, 4.2f) + 1.0f, s0, s1) && s0 < t_end) {
                float t = std::max(s0, 0.05f);
                for (int k = 0; k < 48 && t < std::min(s1, t_ground); ++k) {
                    const float d = isle_dist(ro + rd * t - c, it, f.time, nullptr);
                    if (d < 0.002f * t + 0.01f) {
                        best.t = t;
                        best.item = it;
                        isle_dist(ro + rd * t - c, it, f.time, &best.mat);
                        return best;
                    }
                    t += d * 0.9f;
                }
            }
        }
        const float t_next = t0 + std::min(tx, tz);
        if (t_next > t_end + f.cell)
            break;
        if (tx < tz) {
            tx += ddx;
            ix += sx;
        }
        else {
            tz += ddz;
            iz += sz;
        }
    }
    return best;
}

V3 shade_isle(const World& w, const IsleHit& h, const V3& p, const V3& rd)
{
    const V3 q = p - V3{h.item.x, 0, h.item.z};
    const float e = 0.03f;
    const float d = isle_dist(q, h.item, w.isles.time, nullptr);
    const V3 n = norm(V3{isle_dist(q + V3{e, 0, 0}, h.item, w.isles.time, nullptr) - d,
                         isle_dist(q + V3{0, e, 0}, h.item, w.isles.time, nullptr) - d,
                         isle_dist(q + V3{0, 0, e}, h.item, w.isles.time, nullptr) - d});
    static const std::array<V3, 6> Clothes{rgb(0xe84a3a), rgb(0xf2c33a), rgb(0xf4f1e6), rgb(0x46b2e0), rgb(0xe97fb0), rgb(0x8fd05a)};
    static const std::array<V3, 4> Skins{rgb(0xf0c09a), rgb(0xc98a5c), rgb(0x8a5636), rgb(0xe2a87c)};
    Surf s;
    switch (h.mat) {
        case 0:
            s.albedo = w.land.sand;
            break;
        case 1:
            s.albedo = rgb(0x7a5232);
            break;
        case 2:
            s.albedo = rgb(0x2f8f46);
            break;
        case 3:
            s.albedo = Clothes[static_cast<size_t>(h.item.hue * 5.99f)];
            break;
        default:
            s.albedo = Skins[static_cast<size_t>(h.item.hue * 97.0f) % 4];
            break;
    }
    const bool on = w.isles.is_lit(h.item);
    if (on) {
        // Their lantern, at the figure's side.
        const V3 l = V3{-0.3f * h.item.r + 0.4f, 1.1f, -0.25f * h.item.r - 0.3f} - q;
        const float r2 = dot(l, l);
        s.emit = s.albedo * rgb(0xffb45a) * (w.isles.glow * 2.2f * clamp01(0.3f + 0.7f * dot(n, norm(l))) / (1.0f + 0.5f * r2));
    }
    return light_surface(w, p, n, -rd, s, true, false);
}

V3 shade_ground(const World& w, const V3& ro, const V3& rd, float t)
{
    const V3 p = ro + rd * t;
    const float land = w.land_height(p.x, p.z);
    const float sea = w.sea_height(p.x, p.z, 6);
    const V3 v = -rd;
    const float depth = sea - land;
    V3 sand;
    if (depth < 1.6f && land > -7.0f) {
        const float e = 0.12f + 0.004f * t;
        V3 n = norm(V3{land - w.land_height(p.x + e, p.z), e, land - w.land_height(p.x, p.z + e)});
        Surf s;
        const float grain = noise2(p.x * 9.0f, p.z * 9.0f, 3u) * 0.6f + noise2(p.x * 1.3f, p.z * 1.3f, 4u) * 0.4f;
        const float wet = smoothstep(0.20f, 0.03f, land - w.sea.level);
        s.albedo = mix(w.land.sand, w.land.wet, wet) * (1.0f + (grain - 0.5f) * 0.22f / (1.0f + t * 0.03f));
        s.gloss = wet * 0.5f;
        if (w.land.marks) {
            const SandMark m = (*w.land.marks)(p.x, p.z);
            s.albedo = s.albedo * (1.0f - 0.62f * m.groove);
            s.emit = m.glow;
        }
        sand = light_surface(w, p, n, v, s, false, true);
        if (depth <= 0.0f)
            return fog_mix(w, sand, t);
    }

    // Water. Distant normals flatten so the horizon stays quiet.
    const float eps = 0.03f + 0.0035f * t;
    V3 n = w.sea_normal(p.x, p.z, eps, t < 60.0f ? 9 : 7);
    const float flat = 1.0f / (1.0f + t * 0.006f);
    n = norm(V3{n.x * flat, n.y, n.z * flat});
    const float nv = clamp01(dot(n, v));
    const float fresnel = clamp01(0.03f + 0.97f * std::pow(1.0f - nv, 5.0f) + w.sea.mirror * (1.0f - nv * 0.6f));
    V3 r = rd - n * (2.0f * dot(rd, n));
    r.y = std::max(r.y, 0.015f);
    r = norm(r);

    // Body colour: deep blue, lit crests, turquoise over the sand.
    const float lift = clamp01((sea - w.sea.level) / (w.sea.amp * 1.6f + 0.02f) + 0.35f);
    V3 body = mix(w.sea.deep, w.sea.body, lift * lift);
    float shallow = 0.0f;
    if (land > -7.0f)
        shallow = std::exp(-std::max(0.0f, depth) * 1.1f);
    float foam = 0.0f;
    if (w.isles.on) {
        const float inv = 1.0f / w.isles.cell;
        const int cx = ifloor(p.x * inv), cz = ifloor(p.z * inv);
        IsleField::Item it;
        if (w.isles.item(cx, cz, it)) {
            const float d = len2(p.x - it.x, p.z - it.z);
            shallow = std::max(shallow, std::exp(-std::max(0.0f, d - it.r * 0.95f) * 0.55f));
            foam = smoothstep(0.5f, 0.12f, std::fabs(d - it.r * 1.06f - 0.18f * fsin(w.isles.time * 1.4f + it.hue * 9.0f)));
        }
        // Lamp light and call rings cross into the neighbouring cells.
        static const V3 Lamp = rgb(0xff9a3c);
        if (w.isles.lit > 0.0f)
            for (int gz = cz - 1; gz <= cz + 1; ++gz)
                for (int gx = cx - 1; gx <= cx + 1; ++gx) {
                    if (!w.isles.item(gx, gz, it) || !w.isles.is_lit(it))
                        continue;
                    const float d = len2(p.x - it.x, p.z - it.z);
                    const float fade = smoothstep(w.isles.cell, w.isles.cell * 0.6f, d);
                    body += Lamp * (w.isles.glow * 0.5f * fade / (1.0f + pow2(d / it.r) * 1.6f));
                    const float q = (d - w.isles.ring_r) / w.isles.ring_w;
                    if (w.isles.ring_r > 0.0f && std::fabs(q) < 3.0f)
                        body += w.isles.ring_color * (std::exp(-q * q) * fade);
                }
    }
    body = mix(body, w.sea.shallow * (w.sun_light * 0.8f + w.ambient), shallow * 0.85f);
    if (depth < 1.6f && land > -7.0f)
        body = mix(sand * V3{0.75f, 0.95f, 0.95f}, body, 1.0f - std::exp(-depth * 4.5f));

    V3 mirror = sky_color(w, r, true);
    if (w.reflect_solids && t < 60.0f) {
        float tr = 40.0f;
        if (const Solid* s = hit_solids(w, p + V3{0, 0.02f, 0}, r, 0.02f, tr, 28)) {
            const V3 q = p + r * tr;
            const V3 gn = norm(q - s->center);
            const Surf surf = s->surf(q, gn);
            mirror = light_surface(w, q, gn, -r, surf, false, false);
        }
    }
    V3 c = mix(body, mirror, fresnel);

    // Glitter: hard-edged sparkles of sun or moon.
    if (w.sea.glitter > 0.0f) {
        const float s = dot(r, w.sky.sun_dir);
        c += w.sky.sun * (w.sea.glitter * (0.8f * smoothstep(0.985f, 0.999f, s) + 0.05f * smoothstep(0.90f, 1.0f, s)));
    }
    for (const auto& l : w.lights) {
        const V3 d = l.pos - p;
        const float r2 = dot(d, d);
        const V3 ld = d * (1.0f / std::sqrt(std::max(1e-6f, r2)));
        const float fall = 1.0f / (1.0f + 3.0f * r2 / (l.reach * l.reach));
        c += l.color * (body * 2.0f + V3{0.03f, 0.03f, 0.03f}) * (fall * clamp01(0.3f + 0.7f * dot(n, ld)));
        if (l.streak)
            c += l.color * (0.55f * std::pow(clamp01(dot(r, ld)), 90.0f) / (1.0f + 0.25f * r2 / (l.reach * l.reach)));
    }
    for (const auto& ring : w.rings) {
        const float q = (len2(p.x - ring.x, p.z - ring.z) - ring.r) / ring.width;
        if (std::fabs(q) < 3.0f)
            c += ring.color * (std::exp(-q * q) * (0.75f + 0.5f * n.x));
    }

    if (depth < 1.6f && land > -7.0f && w.sea.shore_foam > 0.0f) {
        // Two lines of foam that breathe up and down the sand.
        const float ragged = noise2(p.x * 2.6f, p.z * 2.6f + w.sea.time * 0.4f, 21u);
        const float breathe = 0.05f + 0.035f * fsin(w.sea.time * 1.1f + p.x * 0.35f);
        foam = std::max(foam, smoothstep(breathe + 0.05f, breathe - 0.02f, depth + (ragged - 0.5f) * 0.07f));
        const float second = 0.26f + 0.07f * fsin(w.sea.time * 0.8f + 1.4f + p.z * 0.2f);
        foam = std::max(foam, 0.65f * smoothstep(0.05f, 0.015f, std::fabs(depth + (ragged - 0.5f) * 0.16f - second)));
        foam *= w.sea.shore_foam;
    }
    if (w.sea.crest > 0.0f) {
        const float h = (sea - w.sea.level) / std::max(0.05f, w.sea.amp);
        const float ragged = 0.55f * noise2(p.x * 1.9f, p.z * 1.9f - w.sea.time * 0.6f, 22u) + 0.45f * noise2(p.x * 5.3f, p.z * 5.3f, 23u);
        foam = std::max(foam, w.sea.crest * smoothstep(0.42f, 0.8f, h + (ragged - 0.5f) * 0.7f));
    }
    if (foam > 0.0f) {
        V3 l = w.sun_light * 0.7f + w.ambient;
        for (const auto& pl : w.lights) {
            const V3 d = pl.pos - p;
            l += pl.color * (1.0f / (1.0f + 3.0f * dot(d, d) / (pl.reach * pl.reach)));
        }
        c = mix(c, w.sea.foam * l, clamp01(foam));
    }
    return fog_mix(w, c, t);
}

Result trace(const World& w, const V3& ro, const V3& rd, float tmin, float tmax);

float glass_dist(const V3& q)
{
    // Lathe profile: round-shouldered body, neck, lip.
    const float r = len2(q.x, q.z);
    const V3 b{r, q.y, 0};
    const V3 half{0.30f, 0.42f, 1.0f};
    const float bx = r - half.x + 0.12f, by = std::fabs(b.y) - half.y + 0.12f;
    const float body = len2(std::max(bx, 0.0f), std::max(by, 0.0f)) + std::min(std::max(bx, by), 0.0f) - 0.12f;
    const float nx = r - 0.095f, ny = std::fabs(q.y - 0.55f) - 0.24f;
    const float neck = len2(std::max(nx, 0.0f), std::max(ny, 0.0f)) + std::min(std::max(nx, ny), 0.0f);
    const float lx = r - 0.125f, ly = std::fabs(q.y - 0.76f) - 0.035f;
    const float lip = len2(std::max(lx, 0.0f), std::max(ly, 0.0f)) + std::min(std::max(lx, ly), 0.0f) - 0.012f;
    return std::min(smin(body, neck, 0.2f), lip);
}

V3 glass_normal(const V3& q)
{
    const float e = 0.004f, d = glass_dist(q);
    return norm(V3{glass_dist(q + V3{e, 0, 0}) - d, glass_dist(q + V3{0, e, 0}) - d, glass_dist(q + V3{0, 0, e}) - d});
}

/// Put one bottle in front of `behind`.
void through_glass(const World& w, const Glass& g, const V3& ro, const V3& rd, Result& behind)
{
    float s0 = 0, s1 = 0;
    const float reach = 0.98f * g.size;
    if (!ray_sphere(ro, rd, g.pos + g.rot.y * (0.18f * g.size), reach, s0, s1))
        return;
    const V3 o = g.rot.to_local(ro - g.pos) * (1.0f / g.size);
    const V3 d = g.rot.to_local(rd);
    const float limit = std::min(s1, behind.t) / g.size;
    float t = std::max(s0, 0.0f) / g.size;
    const bool from_inside = s0 < 0.0f && glass_dist(o) < 0.0f;
    bool hit = from_inside;
    if (from_inside)
        t = 0.0f;
    for (int i = 0; i < 64 && !hit && t < limit; ++i) {
        const float q = glass_dist(o + d * t);
        if (q < 0.0015f)
            hit = true;
        else
            t += q;
    }
    if (g.cork) {
        const float tc = ray_capsule(o, d, {0, 0.79f, 0}, {0, 0.88f, 0}, 0.085f);
        if (tc > 0.0f && tc < limit && (!hit || tc < t)) {
            const V3 p = o + d * tc;
            const V3 n = g.rot.to_world(norm(V3{p.x, 0.2f * (p.y - 0.8f), p.z}));
            behind.color = light_surface(w, g.pos + g.rot.to_world(p * g.size), n, -rd, {rgb(0xb8834e), {}, 0.0f}, true, false);
            behind.t = tc * g.size;
            behind.hit = true;
            if (!hit || t > tc)
                return;
        }
    }
    if (!hit)
        return;
    const V3 entry = o + d * t;
    const V3 n = from_inside ? V3{0, 1, 0} : glass_normal(entry);
    const float nv = from_inside ? 1.0f : clamp01(-dot(n, d));

    // Walk to the far wall.
    float u = t + 0.02f;
    for (int i = 0; i < 48; ++i) {
        const float q = -glass_dist(o + d * u);
        if (q < 0.002f)
            break;
        u += std::max(q, 0.004f);
    }
    const float t_exit = std::min(u, limit);
    const V3 exit = o + d * t_exit;
    const float path = t_exit - t;

    V3 c = behind.color;
    bool solid = false;
    if (g.inner) {
        const float k = g.inner_scale;
        const V3 io = g.inner_rot.to_local(entry - g.inner_offset) * (1.0f / k);
        const V3 id = g.inner_rot.to_local(d);
        const float wall = from_inside ? 0.0f : 0.012f;
        const Result in = trace(*g.inner, io, id, wall / k, std::max(0.0f, path - 0.012f) / k);
        if (in.hit) {
            c = in.color;
            solid = true;
        }
        else
            c = mix(c, sky_color(*g.inner, id), g.inner_air);
    }
    if (!solid) {
        const float absorb = clamp01(path * 0.9f + 0.12f);
        c = mix(c, c * g.tint * 1.15f, absorb);
        c += g.tint * w.ambient * (0.10f * path / 0.6f);
    }
    if (g.letter > 0.0f && !solid) {
        const float tl = ray_capsule(o, d, {0.05f, -0.26f, 0.02f}, {-0.04f, 0.26f, 0.0f}, 0.075f);
        if (tl > t && tl < t_exit) {
            const V3 p = o + d * tl;
            const V3 ln = norm(V3{p.x, 0, p.z});
            const float band = std::fabs(p.y + 0.0f) < 0.035f ? 1.0f : 0.0f;
            const V3 paper = mix(rgb(0xf3dfb0), rgb(0xd8402f), band);
            const V3 lc = light_surface(w, g.pos + g.rot.to_world(p * g.size), g.rot.to_world(ln), -rd,
                                        {paper, paper * g.glow * 0.35f, 0.0f}, false, false);
            c = mix(c, lc, g.letter);
        }
    }
    // The light of the message fills the glass, densest near the axis.
    if (luma(g.glow) > 0.0f) {
        const V3 m = o + d * std::clamp(-(o.x * d.x + o.z * d.z) / std::max(1e-3f, d.x * d.x + d.z * d.z), t, t_exit);
        const float r2 = m.x * m.x + m.z * m.z + 0.5f * pow2(std::max(0.0f, std::fabs(m.y) - 0.12f));
        c += g.glow * (1.1f * std::exp(-r2 * 26.0f) + 0.22f * clamp01(path * 1.6f));
    }
    if (!from_inside) {
        // Rims and highlights make it glass.
        const V3 wn = g.rot.to_world(n);
        const float rim = std::pow(1.0f - nv, 2.2f);
        const V3 r = rd - wn * (2.0f * dot(rd, wn));
        const V3 env = sky_color(w, r.y > 0.0f ? r : V3{r.x, -r.y * 0.3f, r.z}, true);
        c = mix(c, env * 0.8f + g.tint * (w.ambient + w.sun_light * 0.25f) * 0.5f, clamp01(rim * 0.85f));
        c += w.sun_light * (2.2f * smoothstep(0.93f, 0.99f, dot(r, w.sky.sun_dir)));
        // A soft window of sky light along the shoulder.
        c += (w.ambient + w.rim * 0.5f) * (0.9f * smoothstep(0.80f, 0.9f, dot(wn, norm(V3{-0.45f, 0.75f, -0.5f}))) * (1.0f - rim));
        const V3 back = glass_normal(exit);
        c += g.tint * w.rim * (0.35f * std::pow(1.0f - clamp01(dot(back, d)), 2.0f));
        for (const auto& l : w.lights) {
            const V3 ld = norm(l.pos - g.pos);
            c += l.color * (0.12f * smoothstep(0.9f, 0.98f, dot(r, ld)));
        }
    }
    behind.color = c;
    behind.t = std::min(behind.t, t * g.size);
    behind.hit = true;
}

Result trace(const World& w, const V3& ro, const V3& rd, float tmin, float tmax)
{
    Result res;
    float t_best = tmax;
    const Solid* solid = hit_solids(w, ro, rd, tmin, t_best, 90);
    const float t_ground = hit_ground(w, ro, rd, tmin, t_best);
    bool ground = t_ground < t_best;
    if (ground)
        t_best = t_ground;
    FieldHit bottle;
    if (w.bottles.on && ground) {
        bottle = hit_bottles(w, ro, rd, t_best);
        if (bottle.t < t_best) {
            t_best = bottle.t;
            ground = false;
        }
        else
            bottle.t = Far;
    }
    IsleHit isle;
    if (w.isles.on) {
        isle = hit_isles(w, ro, rd, t_best);
        if (isle.t < t_best) {
            t_best = isle.t;
            ground = false;
            bottle.t = Far;
        }
        else
            isle.t = Far;
    }
    if (isle.t < Far) {
        res = {fog_mix(w, shade_isle(w, isle, ro + rd * isle.t, rd), isle.t), isle.t, true};
    }
    else if (bottle.t < Far) {
        res = {fog_mix(w, shade_bottle(w, bottle, rd), bottle.t), bottle.t, true};
    }
    else if (ground) {
        res = {shade_ground(w, ro, rd, t_best), t_best, true};
    }
    else if (solid) {
        const V3 p = ro + rd * t_best;
        const float e = 0.0015f * std::max(1.0f, t_best) + 0.002f;
        const V3 k1{1, -1, -1}, k2{-1, -1, 1}, k3{-1, 1, -1}, k4{1, 1, 1};
        const V3 n =
            norm(k1 * solid->dist(p + k1 * e) + k2 * solid->dist(p + k2 * e) + k3 * solid->dist(p + k3 * e) + k4 * solid->dist(p + k4 * e));
        const Surf s = solid->surf(p, n);
        res = {fog_mix(w, light_surface(w, p, n, -rd, s, true, true), t_best), t_best, true};
    }
    else {
        res.color = sky_color(w, rd);
        if (w.sky.kind == Sky::Kind::Under && rd.y > 0.01f && ro.y < w.water_y) {
            // The surface from below: a bright rippling window overhead.
            const float ts = (w.water_y - ro.y) / rd.y;
            const V3 p = ro + rd * ts;
            const float a = noise2(p.x * 0.8f + w.sky.time * 0.7f, p.z * 0.8f, 31u),
                        b = noise2(p.x * 1.7f, p.z * 1.7f - w.sky.time * 0.9f, 32u);
            const float ripple = 1.0f - std::fabs(a + b - 1.0f) * 2.4f;
            const float window = smoothstep(0.25f, 0.8f, rd.y);
            const V3 surface = mix(w.sky.mid, w.sky.top * 1.6f, window) + w.sun_light * (0.5f * window * smoothstep(0.55f, 1.0f, ripple));
            res.color = mix(surface, res.color, 1.0f - std::exp(-ts / w.fog_at));
        }
    }
    for (const auto& g : w.glasses) through_glass(w, g, ro, rd, res);
    return res;
}

}  // namespace

// ---- sky ---------------------------------------------------------------------------

V3 sky_color(const World& w, const V3& rd, bool simple)
{
    const Sky& s = w.sky;
    if (s.kind == Sky::Kind::Under) {
        const float k = 0.5f + 0.5f * rd.y;
        V3 c = k > 0.5f ? mix(s.mid, s.top, smooth(k * 2 - 1)) : mix(s.low, s.mid, smooth(k * 2));
        if (s.shafts > 0.0f && !simple) {
            const float az = std::atan2(rd.x, rd.z);
            const float beam =
                noise2(az * 7.0f + s.time * 0.15f, 1.0f + s.time * 0.1f, 41u) * noise2(az * 17.0f - s.time * 0.2f, 5.0f, 42u);
            c += s.halo * (s.shafts * smoothstep(0.22f, 0.6f, beam) * smoothstep(-0.55f, 0.75f, rd.y));
        }
        return c;
    }
    const float y = std::max(rd.y, 0.0f);
    V3 c = y < s.mid_at ? mix(s.low, s.mid, smooth(y / s.mid_at)) : mix(s.mid, s.top, smooth((y - s.mid_at) / (1.0f - s.mid_at)));
    const float mu = dot(rd, s.sun_dir);
    const float ang = std::acos(std::clamp(mu, -1.0f, 1.0f));
    c += s.halo * std::exp(-ang / s.halo_r * 2.2f);
    if (s.aurora > 0.0f) {
        const float az = std::atan2(rd.x, rd.z);
        for (int i = 0; i < 2; ++i) {
            const float k = static_cast<float>(i);
            const float base =
                0.22f + 0.16f * k + 0.09f * fsin(az * (2.1f + k) + s.time * 0.25f + k * 2) + 0.05f * fsin(az * 5.3f - s.time * 0.4f);
            const float up = (rd.y - base) / 0.34f;
            if (up > -0.08f && up < 1.0f) {
                const float curtain = 0.45f + 0.55f * noise2(az * 26.0f + s.time * 0.8f, k * 7 + s.time * 0.2f, 51u);
                const float body = smoothstep(-0.08f, 0.04f, up) * pow2(1.0f - std::max(0.0f, up));
                c += mix(rgb(0x2cf08e), rgb(0x9a4bf0), clamp01(up * 1.5f)) * (s.aurora * body * curtain);
            }
        }
    }
    float cloud = 0.0f;
    if (s.overcast > 0.0f && rd.y > 0.0f) {
        const float k = 1.0f / (rd.y + 0.16f);
        const float a = fbm2(rd.x * k * 1.3f + s.cloud_drift, rd.z * k * 1.3f + s.cloud_seed, simple ? 2 : 4, 61u);
        const float b = fbm2(rd.x * k * 1.3f + s.cloud_drift + 0.18f, rd.z * k * 1.3f + s.cloud_seed + 0.12f, simple ? 2 : 4, 61u);
        cloud = s.overcast * smoothstep(0.30f, 0.62f, a);
        c = mix(c, mix(s.cloud_dark, s.cloud_lit, clamp01(0.45f + (a - b) * 3.2f)), cloud);
    }
    if (luma(s.sun) > 0.0f) {
        const float disc = smoothstep(s.sun_r + 0.006f, s.sun_r - 0.006f, ang);
        if (disc > 0.0f) {
            V3 face = s.sun;
            if (s.moon) {
                const V3 rx = norm(cross(V3{0, 1, 0}, s.sun_dir));
                const V3 uy = cross(s.sun_dir, rx);
                const float mx = dot(rd, rx) / s.sun_r, my = dot(rd, uy) / s.sun_r;
                const float seas = smoothstep(0.45f, 0.65f, fbm2(mx * 1.5f + 5.2f, my * 1.5f + 1.7f, 3, 71u));
                face = face * (1.0f - 0.45f * seas);
            }
            c = mix(c, face, disc * (1.0f - cloud * 0.85f));
        }
    }
    if (s.cumulus > 0.0f && rd.y > -0.02f && !simple) {
        // Heaped clouds over the horizon: clusters of puffs on a flat base,
        // lit from the sun's side in two soft tones.
        const float az = std::atan2(rd.x, rd.z), el = rd.y;
        if (el < s.cumulus * 1.5f) {
            constexpr float Width = 0.62f;
            const float sx = az + s.cloud_drift * 0.6f + s.cloud_seed;
            const int cell = ifloor(sx / Width);
            const float side = std::clamp((std::atan2(s.sun_dir.x, s.sun_dir.z) - az) * 1.5f, -0.8f, 0.8f);
            float cover = 0.0f, front = -1.0f, lit = 0.0f;
            for (int k = cell - 1; k <= cell + 1; ++k) {
                const std::uint32_t id = cell_id(k, 7, 81u);
                if (hash1(id) < 0.22f)
                    continue;
                const float mid = (static_cast<float>(k) + 0.3f + 0.4f * hash1(id + 1u)) * Width;
                const float big = s.cumulus * (0.30f + 0.70f * pow2(hash1(id + 2u)));
                const float base = s.cumulus * (0.05f + 0.22f * hash1(id + 3u));
                for (std::uint32_t j = 0; j < 9; ++j) {
                    const float u = hash1(id + 10u + j * 3u) * 2 - 1;
                    const float r = big * (0.22f + 0.24f * hash1(id + 11u + j * 3u)) * (1.0f - 0.35f * std::fabs(u));
                    const float px = mid + u * big * 0.95f;
                    const float py = base + r * 0.4f + big * 0.75f * (1.0f - std::fabs(u)) * hash1(id + 12u + j * 3u);
                    const float dx = (sx - px) / r, dy = (el - py) / r;
                    const float d2 = dx * dx + dy * dy;
                    if (d2 >= 1.0f || el < base)
                        continue;
                    const float z = std::sqrt(1.0f - d2);
                    const float depth = z * r + hash1(id + 40u + j) * 0.02f;
                    cover = std::max(cover, smoothstep(0.0f, 0.18f, 1.0f - std::sqrt(d2)) * smoothstep(base, base + 0.012f, el));
                    if (depth > front) {
                        front = depth;
                        lit = smoothstep(-0.05f, 0.5f, dy * 0.75f + dx * side + z * 0.25f + 0.25f * (el - base) / big);
                    }
                }
            }
            if (cover > 0.0f)
                c = mix(c, mix(s.cloud_dark, s.cloud_lit, lit), cover);
        }
    }
    return c;
}

// ---- rendering -----------------------------------------------------------------------

void render(const World& world, const Camera& cam, Frame& f)
{
    const int w = f.w, h = f.h;
    static thread_local std::vector<V3> first;
    first.assign(f.px.size(), V3{});
    auto& base = first;
    parallel_rows(h, [&](int y) {
        for (int x = 0; x < w; ++x) {
            const V3 rd = cam.ray(static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f, w, h);
            const Result r = trace(world, cam.pos, rd, 0.03f, Far);
            base[f.at(x, y)] = r.color;
            f.depth[f.at(x, y)] = r.hit ? r.t : Far;
        }
    });
    // Second pass: more rays where neighbours differ.
    const auto curve = [](const V3& c) { return V3{c.x / (c.x + 0.6f), c.y / (c.y + 0.6f), c.z / (c.z + 0.6f)}; };
    parallel_rows(h, [&](int y) {
        for (int x = 0; x < w; ++x) {
            const size_t i = f.at(x, y);
            const V3 c = curve(base[i]);
            float diff = 0.0f;
            for (const auto& [dx, dy] : {std::pair{1, 0}, std::pair{-1, 0}, std::pair{0, 1}, std::pair{0, -1}}) {
                if (!f.inside(x + dx, y + dy))
                    continue;
                const V3 q = curve(base[f.at(x + dx, y + dy)]);
                diff = std::max(diff, std::max(std::fabs(q.x - c.x), std::max(std::fabs(q.y - c.y), std::fabs(q.z - c.z))));
            }
            if (diff < 0.035f) {
                f.px[i] = base[i];
                continue;
            }
            V3 sum = c;
            constexpr std::array<std::pair<float, float>, 4> Spots{{{0.15f, 0.35f}, {0.65f, 0.15f}, {0.85f, 0.65f}, {0.35f, 0.85f}}};
            for (const auto& [ox, oy] : Spots) {
                const V3 rd = cam.ray(static_cast<float>(x) + ox, static_cast<float>(y) + oy, w, h);
                sum += curve(trace(world, cam.pos, rd, 0.03f, Far).color);
            }
            // Average in display-like space, so one hot sparkle does not own the pixel.
            sum *= 0.2f;
            f.px[i] = {0.6f * sum.x / (1.001f - sum.x), 0.6f * sum.y / (1.001f - sum.y), 0.6f * sum.z / (1.001f - sum.z)};
        }
    });
}

// ---- painting on top ---------------------------------------------------------------------

void glow(Frame& f, float x, float y, float r, const V3& c)
{
    if (r <= 0.0f)
        return;
    const float reach = r * 2.6f;
    for (int yy = std::max(0, static_cast<int>(y - reach)); yy <= std::min(f.h - 1, static_cast<int>(y + reach)); ++yy)
        for (int xx = std::max(0, static_cast<int>(x - reach)); xx <= std::min(f.w - 1, static_cast<int>(x + reach)); ++xx) {
            const float d2 = (pow2(static_cast<float>(xx) + 0.5f - x) + pow2(static_cast<float>(yy) + 0.5f - y)) / (r * r);
            if (d2 < 6.7f)
                f.px[f.at(xx, yy)] += c * (std::exp(-d2) - 0.0012f);
        }
}

void dot_at(Frame& f, float x, float y, const V3& c)
{
    x -= 0.5f;
    y -= 0.5f;
    const int ix = ifloor(x), iy = ifloor(y);
    const float fx = x - static_cast<float>(ix), fy = y - static_cast<float>(iy);
    f.add(ix, iy, c * ((1 - fx) * (1 - fy)));
    f.add(ix + 1, iy, c * (fx * (1 - fy)));
    f.add(ix, iy + 1, c * ((1 - fx) * fy));
    f.add(ix + 1, iy + 1, c * (fx * fy));
}

void streak(Frame& f, float x0, float y0, float x1, float y1, float width, const V3& c, bool additive)
{
    const float half = width * 0.5f, dx = x1 - x0, dy = y1 - y0, l2 = dx * dx + dy * dy;
    for (int y = std::max(0, static_cast<int>(std::min(y0, y1) - half - 1));
         y <= std::min(f.h - 1, static_cast<int>(std::max(y0, y1) + half + 1)); ++y)
        for (int x = std::max(0, static_cast<int>(std::min(x0, x1) - half - 1));
             x <= std::min(f.w - 1, static_cast<int>(std::max(x0, x1) + half + 1)); ++x) {
            const float px = static_cast<float>(x) + 0.5f - x0, py = static_cast<float>(y) + 0.5f - y0;
            const float u = l2 > 0.0f ? clamp01((px * dx + py * dy) / l2) : 0.0f;
            const float a = clamp01(half + 0.5f - len2(px - u * dx, py - u * dy));
            if (a <= 0.0f)
                continue;
            if (additive)
                f.px[f.at(x, y)] += c * a;
            else
                f.blend(x, y, c, a);
        }
}

void glow3(Frame& f, const Camera& cam, const V3& p, float radius, const V3& c, bool occlude)
{
    float x = 0, y = 0, z = 0;
    if (!cam.project(p, f.w, f.h, x, y, z))
        return;
    if (occlude) {
        const int ix = std::clamp(static_cast<int>(x), 0, f.w - 1), iy = std::clamp(static_cast<int>(y), 0, f.h - 1);
        const float d = length(p - cam.pos);
        if (f.depth[f.at(ix, iy)] < d - std::max(0.8f, radius) && f.inside(static_cast<int>(x), static_cast<int>(y)))
            return;
    }
    const float r = radius / (z * cam.tan_half) * static_cast<float>(f.h) * 0.5f;
    glow(f, x, y, std::clamp(r, 0.7f, 90.0f), c * std::min(1.0f, pow2(std::max(r, 0.15f) / 0.7f)));
}

void dot3(Frame& f, const Camera& cam, const V3& p, const V3& c, bool occlude)
{
    float x = 0, y = 0, z = 0;
    if (!cam.project(p, f.w, f.h, x, y, z) || x < 0 || y < 0 || x >= static_cast<float>(f.w) || y >= static_cast<float>(f.h))
        return;
    if (occlude && f.depth[f.at(static_cast<int>(x), static_cast<int>(y))] < length(p - cam.pos) - 0.15f)
        return;
    dot_at(f, x, y, c);
}

void stars(Frame& f, const Camera& cam, float amount, float time, float turn, float mirror)
{
    if (amount <= 0.0f)
        return;
    const float ct = std::cos(turn), st = std::sin(turn);
    for (std::uint32_t i = 0; i < 900; ++i) {
        const float y = hash1(i * 5u + 1u);
        const float a = hash1(i * 5u + 2u) * Tau;
        const float r = std::sqrt(1.0f - y * y);
        const V3 d0{std::cos(a) * r, y, std::sin(a) * r};
        const V3 d{d0.x * ct - d0.y * st, d0.x * st + d0.y * ct, d0.z};
        const float m = hash1(i * 5u + 3u);
        const float mag = 0.12f + 1.1f * m * m * m * m * m;
        const float twinkle = 0.75f + 0.25f * fsin(time * (1.5f + 3.0f * hash1(i * 5u + 4u)) + static_cast<float>(i));
        const V3 tone = mix(rgb(0x9fc4ff), rgb(0xffe2b8), hash1(i * 11u + 7u));
        for (int k = 0; k < (mirror > 0.0f ? 2 : 1); ++k) {
            const V3 dir = k ? V3{d.x, -d.y, d.z} : d;
            float x = 0, sy = 0, z = 0;
            if (!cam.project(cam.pos + dir * 100.0f, f.w, f.h, x, sy, z) || x < 0 || sy < 0 || x >= static_cast<float>(f.w) ||
                sy >= static_cast<float>(f.h))
                continue;
            const float dep = f.depth[f.at(static_cast<int>(x), static_cast<int>(sy))];
            if ((k == 0 && dep < Far * 0.5f) || (k == 1 && dep > Far * 0.5f) || (k == 1 && dep < 1.0f))
                continue;
            const float wob = k ? 0.8f * fsin(time * 1.7f + static_cast<float>(i)) : 0.0f;
            dot_at(f, x + wob, sy, tone * (amount * mag * twinkle * (k ? mirror : 1.0f)));
        }
    }
}

void rain(Frame& f, float amount, float time, const V3& c, float slant)
{
    const int n = static_cast<int>(amount * 130.0f);
    const float w = static_cast<float>(f.w), h = static_cast<float>(f.h);
    for (int i = 0; i < n; ++i) {
        const auto id = static_cast<std::uint32_t>(i);
        const float near = 0.5f + 0.5f * hash1(id * 3u + 1u);
        const float fall = time * (1.6f + 1.4f * near) + hash1(id * 3u + 2u) * 9.0f;
        const float cycle = std::floor(fall);
        const float y = (fall - cycle) * h * 1.3f - 0.15f * h;
        const float x = hash1(id * 3u + 5u + static_cast<std::uint32_t>(cycle) * 977u) * w * 1.4f - 0.2f * w - slant * y;
        streak(f, x, y, x - slant * 7.0f * near, y + 7.0f * near, 0.7f, c * (0.25f + 0.55f * near));
    }
}

void fire(Frame& f, const Camera& cam, const V3& p, float size, float time, float power)
{
    float x = 0, y = 0, z = 0;
    if (!cam.project(p, f.w, f.h, x, y, z) || power <= 0.0f)
        return;
    const float s = size / (z * cam.tan_half) * static_cast<float>(f.h) * 0.5f;
    const float depth = length(p - cam.pos);
    for (int yy = std::max(0, static_cast<int>(y - s * 1.4f)); yy <= std::min(f.h - 1, static_cast<int>(y + s * 0.15f)); ++yy)
        for (int xx = std::max(0, static_cast<int>(x - s * 0.7f)); xx <= std::min(f.w - 1, static_cast<int>(x + s * 0.7f)); ++xx) {
            if (f.depth[f.at(xx, yy)] < depth - size * 0.5f - 0.1f)
                continue;
            const float v = (y - static_cast<float>(yy)) / s;
            const float u = (static_cast<float>(xx) + 0.5f - x) / s;
            const float wob = (fbm2(u * 3.0f + 4.0f, v * 2.2f - time * 2.6f, 3, 91u) - 0.5f) * (0.35f + 0.5f * v);
            const float shape =
                0.34f * std::sqrt(std::max(0.0f, v + 0.12f)) * std::max(0.0f, 1.15f - v) - std::fabs(u + wob * 0.6f) + wob * 0.18f;
            if (shape <= 0.0f)
                continue;
            const float k = smoothstep(0.0f, 0.13f, shape);
            const V3 hot = mix(rgb(0xff4a12), rgb(0xffd45a), smoothstep(0.04f, 0.2f, shape - v * 0.09f));
            f.px[f.at(xx, yy)] = mix(f.px[f.at(xx, yy)], hot * (1.7f * power), k * std::min(1.0f, power));
        }
    glow(f, x, y - s * 0.4f, s * 1.1f, rgb(0xff8a34) * (0.22f * power));
}

// ---- finishing ---------------------------------------------------------------------------

void finish(Frame& f, const Look& look)
{
    const int w = f.w, h = f.h;
    static thread_local std::vector<V3> a, b;
    a.assign(f.px.size(), V3{});
    b.assign(f.px.size(), V3{});
    if (look.bloom > 0.0f) {
        for (size_t i = 0; i < f.px.size(); ++i) {
            const V3 c = f.px[i] * look.exposure;
            const float l = std::max(c.x, std::max(c.y, c.z));
            const float k = std::max(0.0f, l - look.bloom_from) / std::max(1e-4f, l);
            a[i] = c * std::min(k, 3.0f / std::max(l, 1e-3f));
        }
        for (const int radius : {2, 6}) {
            const float s = static_cast<float>(radius);
            std::array<float, 13> kernel{};
            float total = 0.0f;
            const int reach = radius == 2 ? 4 : 12;
            for (int k = 0; k <= reach; ++k) {
                kernel[static_cast<size_t>(k)] = std::exp(-0.5f * pow2(static_cast<float>(k) / s));
                total += kernel[static_cast<size_t>(k)] * (k ? 2.0f : 1.0f);
            }
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x) {
                    V3 sum;
                    for (int k = -reach; k <= reach; ++k)
                        if (x + k >= 0 && x + k < w)
                            sum += a[f.at(x + k, y)] * kernel[static_cast<size_t>(std::abs(k))];
                    b[f.at(x, y)] = sum * (1.0f / total);
                }
            const float gain = look.bloom * (radius == 2 ? 0.55f : 0.75f);
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x) {
                    V3 sum;
                    for (int k = -reach; k <= reach; ++k)
                        if (y + k >= 0 && y + k < h)
                            sum += b[f.at(x, y + k)] * kernel[static_cast<size_t>(std::abs(k))];
                    f.px[f.at(x, y)] += sum * (gain / (total * look.exposure));
                }
        }
    }
    const float half = static_cast<float>(w) * 0.5f;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            V3 c = f.px[f.at(x, y)] * look.exposure * look.tint + look.flash;
            const float dx = (static_cast<float>(x) + 0.5f - half) / half, dy = (static_cast<float>(y) + 0.5f - half) / half;
            c *= 1.0f - look.vignette * smoothstep(0.5f, 1.6f, dx * dx + dy * dy);
            // Filmic shoulder: linear in the shade, rolls off above.
            const auto tone = [](float v) {
                v = std::max(0.0f, v);
                return v < 0.5f ? v : 0.5f + 0.5f * (1.0f - std::exp(-(v - 0.5f) * 1.55f));
            };
            c = {tone(c.x), tone(c.y), tone(c.z)};
            const float l = luma(c);
            c = mix(V3{l, l, l}, c, look.saturation);
            const auto shape = [&](float v) {
                v = clamp01(v);
                const float s = smooth(std::sqrt(v));
                return clamp01(mix(v, s * s, (look.contrast - 1.0f) * 2.0f)) * look.fade;
            };
            f.px[f.at(x, y)] = {shape(c.x), shape(c.y), shape(c.z)};
        }
}

}  // namespace SongScenes::Miab56
