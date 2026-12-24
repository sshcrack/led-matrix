#include "World.h"

namespace SongScenes::Suburb {

float object_distance(const Obj& o, V3 q, const std::vector<V3>& points, int& mat);
Surface object_surface(const Obj& o, V3 q, int mat, V3 n, const std::vector<V3>& points);

// ---- threads --------------------------------------------------------------

Workers::~Workers()
{
    {
        const std::lock_guard lock(mutex_);
        quit_ = true;
    }
    wake_.notify_all();
    for (auto& t : threads_) t.join();
}

void Workers::start()
{
    const unsigned cores = std::thread::hardware_concurrency();
    const unsigned extra = std::clamp(cores, 2u, 12u) - 1u;
    threads_.reserve(extra);
    for (unsigned i = 0; i < extra; ++i) threads_.emplace_back([this] { loop(); });
}

bool Workers::take(int& row)
{
    const std::lock_guard lock(mutex_);
    if (next_ >= count_)
        return false;
    row = next_++;
    ++busy_;
    return true;
}

void Workers::loop()
{
    for (;;) {
        {
            std::unique_lock lock(mutex_);
            wake_.wait(lock, [this] { return quit_ || next_ < count_; });
            if (quit_)
                return;
        }
        int row = 0;
        while (take(row)) {
            (*fn_)(row);
            const std::lock_guard lock(mutex_);
            if (--busy_ == 0 && next_ >= count_)
                done_.notify_all();
        }
    }
}

void Workers::rows(int n, const std::function<void(int)>& fn)
{
    if (threads_.empty())
        start();
    {
        const std::lock_guard lock(mutex_);
        fn_ = &fn;
        next_ = 0;
        count_ = n;
    }
    wake_.notify_all();
    int row = 0;
    while (take(row)) {
        fn(row);
        const std::lock_guard lock(mutex_);
        --busy_;
    }
    std::unique_lock lock(mutex_);
    done_.wait(lock, [this] { return busy_ == 0; });
    count_ = 0;
}

V3 Image::sample(float x, float y) const
{
    x = std::clamp(x, 0.0f, static_cast<float>(Size - 1));
    y = std::clamp(y, 0.0f, static_cast<float>(Size - 1));
    const int x0 = static_cast<int>(x), y0 = static_cast<int>(y);
    const int x1 = std::min(x0 + 1, Size - 1), y1 = std::min(y0 + 1, Size - 1);
    const float u = x - static_cast<float>(x0), v = y - static_cast<float>(y0);
    return mix(mix(at(x0, y0), at(x1, y0), u), mix(at(x0, y1), at(x1, y1), u), v);
}

// ---- tracing --------------------------------------------------------------

float Stage::dist(const Obj& o, V3 q, int& mat) const
{
    return object_distance(o, q, points, mat);
}
Surface Stage::surface(const Obj& o, V3 q, int mat, V3 n) const
{
    return object_surface(o, q, mat, n, points);
}

int Stage::cull(V3 ro, V3 rd, float tmax, std::array<Span, 48>& out, bool shadow) const
{
    int n = 0;
    for (const Obj& o : objs) {
        if (shadow && !o.shadow)
            continue;
        const V3 c = o.world(o.center) - ro;
        const float r = o.radius * o.scale, b = dot(c, rd), h = r * r - (dot(c, c) - b * b);
        if (h <= 0.0f)
            continue;
        const float s = std::sqrt(h);
        if (b + s <= 0.0f || b - s >= tmax)
            continue;
        out[static_cast<size_t>(n++)] = {&o, std::max(0.0f, b - s), b + s};
        if (n == static_cast<int>(out.size()))
            break;
    }
    return n;
}

Stage::Hit Stage::trace(V3 ro, V3 rd, float tmax, int steps) const
{
    std::array<Span, 48> spans;
    const int n = cull(ro, rd, tmax, spans, false);
    Hit hit_out;
    if (n == 0)
        return hit_out;
    float t = 1e9f;
    for (int i = 0; i < n; ++i) t = std::min(t, spans[static_cast<size_t>(i)].a);
    t = std::max(t, 0.02f);
    for (int s = 0; s < steps && t < tmax; ++s) {
        const V3 p = ro + rd * t;
        float d = 1e9f;
        const Obj* who = nullptr;
        int mat = 0;
        for (int i = 0; i < n; ++i) {
            const Span& sp = spans[static_cast<size_t>(i)];
            if (t > sp.b)
                continue;
            if (t < sp.a) {
                if (sp.a - t + 2e-3f < d) {  // not there yet: walk up to its bounds
                    d = sp.a - t + 2e-3f;
                    who = nullptr;
                }
                continue;
            }
            int m = 0;
            const float dd = dist(*sp.o, sp.o->rot.to_local(p - sp.o->pos) * (1.0f / sp.o->scale), m) * sp.o->scale;
            if (dd < d) {
                d = dd;
                who = sp.o;
                mat = m;
            }
        }
        if (d > 1e8f)
            return hit_out;
        if (who && d < 0.0008f + 0.0012f * t) {
            hit_out = {t, who, mat};
            return hit_out;
        }
        t += std::max(d * 0.92f, 0.0015f);
    }
    return hit_out;
}

float Stage::shade_shadow(V3 p, V3 n) const
{
    const V3 dir = look.light_dir, ro = p + n * 0.02f;
    std::array<Span, 48> spans;
    const int c = cull(ro, dir, 40.0f, spans, true);
    if (c == 0)
        return 1.0f;
    float sh = 1.0f, t = 1e9f;
    for (int i = 0; i < c; ++i) t = std::min(t, spans[static_cast<size_t>(i)].a);
    t = std::max(t, 0.02f);
    for (int s = 0; s < 28; ++s) {
        const V3 q = ro + dir * t;
        float d = 1e9f;
        for (int i = 0; i < c; ++i) {
            const Span& sp = spans[static_cast<size_t>(i)];
            if (t > sp.b)
                continue;
            if (t < sp.a) {
                d = std::min(d, sp.a - t + 0.01f);
                continue;
            }
            int m = 0;
            const float dd = dist(*sp.o, sp.o->rot.to_local(q - sp.o->pos) * (1.0f / sp.o->scale), m) * sp.o->scale;
            sh = std::min(sh, 9.0f * dd / t);
            d = std::min(d, dd);
        }
        if (sh < 0.01f)
            return 0.0f;
        if (d > 1e8f)
            break;
        t += std::clamp(d, 0.02f, 3.0f);
    }
    return sat(sh);
}

float Stage::occlusion(V3 p, V3 n, const Obj* self) const
{
    float o = 0.0f;
    if (ground && self)
        o += 0.35f * sat(1.0f - (p.y - ground_y) / 0.5f) * sat(0.6f - 0.4f * n.y);
    for (const float h : {0.12f, 0.35f}) {
        const V3 q = p + n * h;
        for (const Obj& b : objs) {
            if (&b == self && b.kind != Kind::Person && b.kind != Kind::House)
                continue;
            const V3 c = b.world(b.center) - q;
            const float r = b.radius * b.scale;
            if (dot(c, c) > (r + h) * (r + h))
                continue;
            int m = 0;
            const float d = dist(b, b.rot.to_local(q - b.pos) * (1.0f / b.scale), m) * b.scale;
            o += std::max(0.0f, h - d) / h * 0.30f;
        }
    }
    return sat(1.0f - o);
}

V3 Stage::light(V3 p, V3 n, V3 rd, const Surface& s, const Obj* self, bool full) const
{
    const float ndl = sat(dot(n, look.light_dir));
    const float sh = ndl > 0.0f && full && look.cast_shadows ? shade_shadow(p, n) : 1.0f;
    const float ao = full ? occlusion(p, n, self) : 1.0f;
    V3 c = s.albedo * (look.key * (ndl * sh) + mix(look.amb_down, look.amb_up, 0.5f + 0.5f * n.y) * ao);
    if (look.point_col.x + look.point_col.y + look.point_col.z > 0.0f) {
        const V3 l = look.point_pos - p;
        const float d2 = dot(l, l);
        c += s.albedo * look.point_col * (sat(dot(n, norm(l))) / (0.3f + d2) * ao);
    }
    const V3 half = norm(look.light_dir - rd);
    c += look.key * (s.gloss * 0.8f * sh * std::pow(sat(dot(n, half)), 40.0f));
    if (self) {
        const float edge = std::pow(1.0f - sat(-dot(n, rd)), 3.0f);
        c += look.rim * (edge * (0.35f + 0.65f * sat(0.5f + 0.5f * dot(n, look.sun_dir))) * mixf(0.5f, 1.0f, ao));
        c += s.albedo * self->glow;
    }
    return c + s.emission;
}

V3 Stage::ray(V3 ro, V3 rd, float& depth, const void*& id, int bounce) const
{
    float tg = 1e9f;
    if (ground && rd.y < -1e-4f && ro.y > ground_y)
        tg = (ground_y - ro.y) / rd.y;
    const Hit h = trace(ro, rd, std::min(tg, 90.0f), bounce == 0 ? 110 : 50);
    V3 c;
    if (h.o) {
        const V3 p = ro + rd * h.t;
        const V3 q = h.o->rot.to_local(p - h.o->pos) * (1.0f / h.o->scale);
        const float e = std::max(0.0015f, 0.0012f * h.t / h.o->scale);
        int m = 0;
        const V3 k1{1.0f, -1.0f, -1.0f}, k2{-1.0f, -1.0f, 1.0f}, k3{-1.0f, 1.0f, -1.0f}, k4{1.0f, 1.0f, 1.0f};
        const V3 nl = norm(k1 * dist(*h.o, q + k1 * e, m) + k2 * dist(*h.o, q + k2 * e, m) + k3 * dist(*h.o, q + k3 * e, m) +
                           k4 * dist(*h.o, q + k4 * e, m));
        const V3 n = h.o->rot.to_world(nl);
        c = light(p, n, rd, surface(*h.o, q, h.mat, nl), h.o, bounce == 0);
        depth = h.t;
        id = h.o;
    }
    else if (tg < 200.0f) {
        const V3 p = ro + rd * tg;
        const Surface s = ground_mat ? ground_mat(p, tg) : Surface{};
        const V3 n = norm(V3{0.0f, 1.0f, 0.0f} + s.bump);
        c = light(p, n, rd, s, nullptr, bounce == 0 && tg < 60.0f);
        if (s.mirror > 0.0f && bounce == 0) {
            const V3 r = norm(rd - n * (2.0f * dot(rd, n)));
            float unused_depth = 0.0f;
            const void* unused_id = nullptr;
            const V3 up = norm({r.x, std::max(r.y, 0.01f), r.z});
            const float fresnel = 0.25f + 0.75f * std::pow(1.0f - sat(-dot(rd, n)), 3.0f);
            c = mix(c, ray(p + V3{0.0f, 0.01f, 0.0f}, up, unused_depth, unused_id, 1), s.mirror * fresnel);
        }
        depth = tg;
        id = this;
    }
    else {
        depth = 1e9f;
        id = nullptr;
        return sky ? sky(rd) : sky_color(rd);
    }
    if (look.fog > 0.0f)
        c = mix(c, look.fog_col, 1.0f - std::exp(-depth * look.fog));
    return c;
}

// ---- sky ------------------------------------------------------------------

V3 Stage::sky_color(V3 rd) const
{
    const Look& l = look;
    if (l.mode == SkyMode::Water) {
        const float up = 0.5f + 0.5f * rd.y;
        V3 c = mix(l.sky_down, l.sky_low, ss(0.0f, 0.55f, up));
        c = mix(c, l.sky_top, ss(0.5f, 1.0f, up));
        // Light shafts fan out from the surface overhead
        const float a = std::atan2(rd.x, rd.z + 1.6f);
        const float shaft = vnoise({a * 9.0f, l.time * 0.25f, 0.0f}) * vnoise({a * 21.0f, l.time * 0.4f, 7.0f});
        return c + l.sun_col * (ss(0.18f, 0.6f, shaft) * std::pow(up, 3.0f) * 0.9f);
    }
    V3 c = rd.y >= 0.0f ? mix(l.sky_low, l.sky_top, std::pow(rd.y, 0.55f)) : mix(l.sky_low, l.sky_down, std::pow(-rd.y, 0.4f));
    const V3 sx = norm(cross({0.0f, 1.0f, 0.001f}, l.sun_dir)), sy = cross(l.sun_dir, sx);
    const float front = dot(rd, l.sun_dir);
    const float r = std::acos(std::clamp(front, -1.0f, 1.0f));
    const float a = std::atan2(dot(rd, sy), dot(rd, sx));
    if (l.stars > 0.0f) {
        const V3 g{rd.x * 34.0f, rd.y * 34.0f, rd.z * 34.0f};
        const int gx = static_cast<int>(std::floor(g.x)), gy = static_cast<int>(std::floor(g.y)), gz = static_cast<int>(std::floor(g.z));
        const float k = hashi(gx, gy, gz);
        if (k > 0.93f) {
            const V3 at{fract(g.x) - 0.5f, fract(g.y) - 0.5f, fract(g.z) - 0.5f};
            c += V3{1.0f, 0.9f, 0.8f} * (l.stars * ss(0.35f, 0.05f, len(at)) * (0.6f + 0.4f * std::sin(l.time * 3.0f + k * 900.0f)));
        }
    }
    if (l.clouds > 0.0f) {
        float d = 0.0f;
        if (l.swirl > 0.0f) {
            const float w = a + l.swirl / (r + 0.25f) + l.time * 0.12f;
            const float rr = 2.2f * std::log(r + 0.12f) + l.time * 0.22f;
            d = fbm({std::cos(w) * 1.7f + 5.0f, std::sin(w) * 1.7f, rr * 1.6f}, 4);
        }
        if (l.swirl < 1.0f && rd.y > 0.0f) {
            const V3 p{rd.x / (rd.y + 0.18f), l.time * 0.02f, rd.z / (rd.y + 0.18f)};
            d = mixf(fbm({p.x * 1.1f + l.time * 0.05f, p.y, p.z * 1.7f}, 4), d, l.swirl);
        }
        c = mix(c, l.cloud_col,
                l.clouds * ss(0.48f, 0.72f, d) * (rd.y < 0.0f && l.swirl < 1.0f ? l.swirl : 1.0f) *
                    ss(-0.02f, 0.10f, std::max(rd.y, l.swirl * 0.1f)));
    }
    const float big = l.sun_radius;
    if (l.mode == SkyMode::Sun) {
        const float glow = std::exp(-std::max(0.0f, r - big) / (big * 0.8f + 0.02f)) * 0.45f + std::exp(-r * 2.6f) * 0.12f;
        c += l.sun_col * glow;
        const float edge = ss(big * 1.04f, big * 0.94f, r);
        c = mix(c, l.sun_col * 1.6f, edge);
        if (l.bite > 0.0f) {
            const float wob = 1.0f + 0.05f * (std::sin(a * 5.0f + l.time * 2.0f) + std::sin(a * 3.0f - l.time * 3.1f)) * (1.0f - l.bite);
            c = mix(c, V3{0.0f, 0.0f, 0.0f}, ss(big * l.bite * 1.05f * wob, big * l.bite * 0.88f * wob, r) * ss(0.0f, 0.1f, l.bite));
        }
    }
    else if (l.mode == SkyMode::Hole) {
        const float x = r / big;
        const float turn = a + 1.8f / (x + 0.4f) - l.time * 0.55f;
        const float streak = fbm({std::cos(turn) * 3.2f, std::sin(turn) * 3.2f, x * 1.4f + l.time * 0.9f}, 3);
        const float fall = std::exp(-std::max(0.0f, x - 1.0f) * 1.7f / l.reach);
        const float far = std::exp(-std::max(0.0f, x - 1.0f) * 0.62f / l.reach);
        c += l.corona_far * (far * l.corona);
        c += l.corona_col * (fall * l.corona * ss(0.25f, 0.75f, streak) * 1.5f);
        const float rim = std::exp(-std::pow((x - 1.05f) / (0.035f + 0.012f / big * 0.35f), 2.0f));
        c += V3{2.3f, 1.75f, 1.05f} * (rim * l.ring * (0.75f + 0.25f * std::sin(a + 0.9f)));
        c = mix(c, V3{0.0f, 0.0f, 0.0f}, ss(1.03f, 0.965f, x));
    }
    return c;
}

// ---- frame ----------------------------------------------------------------

void Stage::reset()
{
    look = {};
    cam = {};
    objs.clear();
    points.clear();
    ground = true;
    ground_y = 0.0f;
    ground_mat = nullptr;
    sky = nullptr;
}

void Stage::set_camera()
{
    look.sun_dir = norm(look.sun_dir);
    look.light_dir = len(look.light_dir) > 0.01f ? norm(look.light_dir) : look.sun_dir;
    fwd_ = norm(cam.target - cam.pos);
    const V3 ref = std::fabs(fwd_.y) > 0.999f ? V3{0.0f, 0.0f, 1.0f} : V3{0.0f, 1.0f, 0.0f};
    const V3 r = norm(cross(ref, fwd_)), u = cross(fwd_, r);
    const float c = std::cos(cam.roll), s = std::sin(cam.roll);
    right_ = r * c + u * s;
    up_ = u * c - r * s;
    focal_ = 0.5f * static_cast<float>(Size) / std::tan(cam.fov * 0.5f);
}

void Stage::render(Image& out, Workers& workers)
{
    set_camera();
    const float mid = 0.5f * static_cast<float>(Size);
    const auto shoot = [&](float x, float y, float& depth, const void*& id) {
        const V3 rd = norm(fwd_ * focal_ + right_ * (x - mid) + up_ * (mid - y + cam.shift_y * mid));
        return ray(cam.pos, rd, depth, id, 0);
    };
    ids_.assign(static_cast<size_t>(Size * Size), nullptr);
    auto* id_row = ids_.data();
    const std::function<void(int)> first = [&](int y) {
        for (int x = 0; x < Size; ++x) {
            const auto i = static_cast<size_t>(y * Size + x);
            out.px[i] = shoot(static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f, out.depth[i], id_row[i]);
        }
    };
    workers.rows(Size, first);
    // Second pass: four more samples wherever an edge or a texture is near.
    base_ = out.px;
    const V3* src = base_.data();
    const std::function<void(int)> second = [&](int y) {
        for (int x = 0; x < Size; ++x) {
            const auto i = static_cast<size_t>(y * Size + x);
            const V3 c = src[i];
            bool rough = false;
            for (const auto& [ox, oy] : {std::pair{-1, 0}, std::pair{1, 0}, std::pair{0, -1}, std::pair{0, 1}}) {
                const int nx = x + ox, ny = y + oy;
                if (nx < 0 || ny < 0 || nx >= Size || ny >= Size)
                    continue;
                const auto j = static_cast<size_t>(ny * Size + nx);
                const V3 d = src[j] - c;
                const float big = 0.02f + 0.10f * std::max({c.x, c.y, c.z});
                if (id_row[j] != id_row[i] || std::fabs(d.x) + std::fabs(d.y) + std::fabs(d.z) > big)
                    rough = true;
            }
            if (!rough)
                continue;
            const auto soft = [](V3 v) { return v * (1.0f / (1.0f + std::max({v.x, v.y, v.z}))); };
            V3 sum = soft(c);
            for (const auto& [ox, oy] :
                 {std::pair{0.13f, 0.38f}, std::pair{0.62f, 0.13f}, std::pair{0.87f, 0.62f}, std::pair{0.38f, 0.87f}}) {
                float depth = 0.0f;
                const void* id = nullptr;
                sum += soft(shoot(static_cast<float>(x) + ox, static_cast<float>(y) + oy, depth, id));
            }
            sum = sum * 0.2f;
            out.px[i] = sum * (1.0f / std::max(0.05f, 1.0f - std::max({sum.x, sum.y, sum.z})));
        }
    };
    workers.rows(Size, second);
}

bool Stage::project(V3 p, float& sx, float& sy, float& depth) const
{
    const V3 d = p - cam.pos;
    const float z = dot(d, fwd_);
    if (z < 0.05f)
        return false;
    const float mid = 0.5f * static_cast<float>(Size);
    sx = mid + dot(d, right_) / z * focal_ - 0.5f;
    sy = mid - dot(d, up_) / z * focal_ - 0.5f + cam.shift_y * mid;
    depth = len(d);
    return true;
}

void Stage::dot3(Image& img, V3 p, float radius, V3 color, float solid) const
{
    float x = 0.0f, y = 0.0f, d = 0.0f;
    if (!project(p, x, y, d))
        return;
    float r = radius * focal_ / d;
    float gain = 1.0f;
    if (r < 0.6f) {
        gain = std::max(0.15f, r / 0.6f);
        r = 0.6f;
    }
    if (r > 40.0f)
        return;
    const int x0 = std::max(0, static_cast<int>(x - r - 1.0f)), x1 = std::min(Size - 1, static_cast<int>(x + r + 1.0f));
    const int y0 = std::max(0, static_cast<int>(y - r - 1.0f)), y1 = std::min(Size - 1, static_cast<int>(y + r + 1.0f));
    for (int j = y0; j <= y1; ++j)
        for (int i = x0; i <= x1; ++i) {
            const auto k = static_cast<size_t>(j * Size + i);
            if (img.depth[k] < d - radius)
                continue;
            const float a = sat(r + 0.5f - std::hypot(static_cast<float>(i) - x, static_cast<float>(j) - y)) * gain;
            if (a > 0.0f)
                img.px[k] = solid > 0.0f ? mix(img.px[k], color, a * solid) : img.px[k] + color * a;
        }
}

void Stage::puff(Image& img, V3 p, float radius, V3 color, float k) const
{
    float x = 0.0f, y = 0.0f, d = 0.0f;
    if (k <= 0.0f || !project(p, x, y, d))
        return;
    const float r = std::clamp(radius * focal_ / d, 0.8f, 60.0f);
    const int x0 = std::max(0, static_cast<int>(x - r)), x1 = std::min(Size - 1, static_cast<int>(x + r + 1.0f));
    const int y0 = std::max(0, static_cast<int>(y - r)), y1 = std::min(Size - 1, static_cast<int>(y + r + 1.0f));
    for (int j = y0; j <= y1; ++j)
        for (int i = x0; i <= x1; ++i) {
            const auto at = static_cast<size_t>(j * Size + i);
            if (img.depth[at] < d)
                continue;
            const float q = std::hypot(static_cast<float>(i) - x, static_cast<float>(j) - y) / r;
            const float a = sat(1.0f - q * q);
            img.px[at] = mix(img.px[at], color, a * a * k);
        }
}

void Stage::streak(Image& img, V3 a, V3 b, V3 color, float width) const
{
    float ax = 0.0f, ay = 0.0f, ad = 0.0f, bx = 0.0f, by = 0.0f, bd = 0.0f;
    if (!project(a, ax, ay, ad) || !project(b, bx, by, bd))
        return;
    const float dx = bx - ax, dy = by - ay;
    const float l2 = std::max(dx * dx + dy * dy, 1e-4f);
    if (l2 > 90000.0f)
        return;
    const int x0 = std::max(0, static_cast<int>(std::min(ax, bx) - width - 1.0f)),
              x1 = std::min(Size - 1, static_cast<int>(std::max(ax, bx) + width + 1.0f));
    const int y0 = std::max(0, static_cast<int>(std::min(ay, by) - width - 1.0f)),
              y1 = std::min(Size - 1, static_cast<int>(std::max(ay, by) + width + 1.0f));
    for (int j = y0; j <= y1; ++j)
        for (int i = x0; i <= x1; ++i) {
            const float px = static_cast<float>(i) - ax, py = static_cast<float>(j) - ay;
            const float h = sat((px * dx + py * dy) / l2);
            const auto k = static_cast<size_t>(j * Size + i);
            if (img.depth[k] < mixf(ad, bd, h))
                continue;
            const float cover = sat(width + 0.5f - std::hypot(px - dx * h, py - dy * h));
            if (cover > 0.0f)
                img.px[k] += color * cover;
        }
}

void grade(const Image& in, const Look& look, std::vector<std::array<std::uint8_t, 3>>& out)
{
    out.resize(static_cast<size_t>(Size * Size));
    for (int y = 0; y < Size; ++y)
        for (int x = 0; x < Size; ++x) {
            const float u = (static_cast<float>(x) + 0.5f) / Size * 2.0f - 1.0f, v = (static_cast<float>(y) + 0.5f) / Size * 2.0f - 1.0f;
            V3 c = in.at(x, y) * (look.exposure * (1.0f - look.vignette * ss(0.7f, 1.5f, std::hypot(u, v))));
            const float l = dot(c, {0.25f, 0.65f, 0.10f});
            c = mix({l, l, l}, c, look.saturation);
            const auto curve = [](float k) {
                k = std::max(0.0f, k);
                k = k * (2.51f * k + 0.03f) / (k * (2.43f * k + 0.59f) + 0.14f);
                return static_cast<std::uint8_t>(std::lround(255.0f * std::pow(sat(k), 1.0f / 2.2f)));
            };
            out[static_cast<size_t>(y * Size + x)] = {curve(c.x), curve(c.y), curve(c.z)};
        }
}

}  // namespace SongScenes::Suburb
