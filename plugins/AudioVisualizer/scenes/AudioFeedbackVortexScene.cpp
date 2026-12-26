// A spinning wireframe solid filmed by its own camera: every frame shows the
// last one a little larger and turned, so each edge leaves an endless trail.
// A build-up reverses the camera and pulls everything into the middle.
#include "PartyScenes.h"

namespace Scenes {
using namespace AudioKit;

namespace {
constexpr int Size = GlowCanvas::Size;

struct Solid {
    std::vector<std::array<float, 3>> points;
    std::vector<std::array<size_t, 2>> edges;

    explicit Solid(std::vector<std::array<float, 3>> corners) : points(std::move(corners))
    {
        const auto gap = [&](size_t a, size_t b) {
            const float x = points[a][0] - points[b][0], y = points[a][1] - points[b][1], z = points[a][2] - points[b][2];
            return std::sqrt(x * x + y * y + z * z);
        };
        const float radius = std::sqrt(points[0][0] * points[0][0] + points[0][1] * points[0][1] + points[0][2] * points[0][2]);
        for (auto& p : points)
            for (auto& v : p) v /= radius;
        float shortest = 9.0f;
        for (size_t i = 0; i < points.size(); ++i)
            for (size_t j = i + 1; j < points.size(); ++j) shortest = std::min(shortest, gap(i, j));
        for (size_t i = 0; i < points.size(); ++i)
            for (size_t j = i + 1; j < points.size(); ++j)
                if (gap(i, j) < shortest * 1.05f)
                    edges.push_back({i, j});
    }
};

// Tetrahedron, octahedron, cube, icosahedron.
const std::array<Solid, 4>& solids()
{
    static const auto all = [] {
        constexpr float Phi = 1.618034f;
        std::vector<std::array<float, 3>> cube, ico;
        for (const float a : {-1.0f, 1.0f})
            for (const float b : {-1.0f, 1.0f}) {
                for (const float c : {-1.0f, 1.0f}) cube.push_back({a, b, c});
                ico.push_back({0, a, b * Phi});
                ico.push_back({a, b * Phi, 0});
                ico.push_back({b * Phi, 0, a});
            }
        return std::array<Solid, 4>{Solid({{1, 1, 1}, {1, -1, -1}, {-1, 1, -1}, {-1, -1, 1}}),
                                    Solid({{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}}), Solid(cube), Solid(ico)};
    }();
    return all;
}
}  // namespace

// Films the last picture: zoomed, turned and slightly dimmed.
void AudioFeedbackVortexScene::feed_back(float dt)
{
    const float frames = dt * 60.0f;
    const float zoom = inward_ ? 1.028f : 1.0f / (1.035f + 0.045f * pulse_.kick + 0.03f * pulse_.drop);
    const float scale = std::pow(zoom, frames), keep = std::pow(inward_ ? 0.95f : 0.965f, frames), cut = 0.004f * frames;
    const float co = std::cos(twist_ * frames) * scale, si = std::sin(twist_ * frames) * scale;
    trail_.swap(light_.px);
    constexpr float Middle = 63.5f;
    for (int y = 0; y < Size; ++y) {
        const float v = static_cast<float>(y) - Middle;
        float sx = Middle - Middle * co - v * si, sy = Middle - Middle * si + v * co;
        RGB* out = &light_.px[static_cast<size_t>(y * Size)];
        for (int x = 0; x < Size; ++x, sx += co, sy += si) {
            if (sx < 0.0f || sy < 0.0f || sx >= Size - 1.0f || sy >= Size - 1.0f) {
                out[x] = {};
                continue;
            }
            const int x0 = static_cast<int>(sx), y0 = static_cast<int>(sy);
            const float fx = sx - static_cast<float>(x0), fy = (sy - static_cast<float>(y0)) * keep, up = keep - fy;
            const float a = (1.0f - fx) * up, b = fx * up, c = (1.0f - fx) * fy, d = fx * fy;
            const RGB* p = &trail_[static_cast<size_t>(y0 * Size + x0)];
            const RGB* q = p + Size;
            out[x] = {std::max(0.0f, p[0].r * a + p[1].r * b + q[0].r * c + q[1].r * d - cut),
                      std::max(0.0f, p[0].g * a + p[1].g * b + q[0].g * c + q[1].g * d - cut),
                      std::max(0.0f, p[0].b * a + p[1].b * b + q[0].b * c + q[1].b * d - cut)};
        }
    }
}

void AudioFeedbackVortexScene::draw_solid()
{
    const auto& solid = solids()[static_cast<size_t>((pulse_.beat() / 8 + pulse_.cycle) % 4)];
    const float radius = inward_ ? 62.0f + 26.0f * pulse_.build : 17.0f + 13.0f * pulse_.kick + 6.0f * pulse_.bass;
    const float cx = inward_ ? 64.0f : 64.0f + std::sin(turn_ * 0.7f) * 12.0f,
                cy = inward_ ? 64.0f : 64.0f + std::cos(turn_ * 0.9f) * 10.0f;
    const float c1 = std::cos(turn_), s1 = std::sin(turn_), c2 = std::cos(turn_ * 0.7f), s2 = std::sin(turn_ * 0.7f);
    std::array<std::array<float, 3>, 12> at{};
    for (size_t i = 0; i < solid.points.size(); ++i) {
        const auto& p = solid.points[i];
        const float x = p[0] * c1 - p[2] * s1, z1 = p[0] * s1 + p[2] * c1;
        const float y = p[1] * c2 - z1 * s2, z = p[1] * s2 + z1 * c2, k = radius * 2.6f / (2.6f + z);
        at[i] = {cx + x * k, cy + y * k, z};
    }
    const float hue = hue_ + static_cast<float>(pulse_.cycle) * 0.3f, bright = (0.55f + 0.6f * pulse_.kick) * (1.0f - pulse_.hush);
    for (size_t n = 0; n < solid.edges.size(); ++n) {
        const auto &a = at[solid.edges[n][0]], &b = at[solid.edges[n][1]];
        light_.line(a[0], a[1], b[0], b[1], neon(hue + static_cast<float>(n % 3) * 0.11f) * (bright * (1.0f - 0.25f * (a[2] + b[2]))),
                    0.6f);
    }
    // White corners; in the gap before a drop they are all that is left.
    const float corner = inward_ ? 0.7f * pulse_.hush : 1.2f - 0.5f * pulse_.hush;
    for (size_t i = 0; i < solid.points.size(); ++i) light_.dot(at[i][0], at[i][1], RGB{corner, corner, corner});
}

bool AudioFeedbackVortexScene::render(rgb_matrix::FrameCanvas* canvas)
{
    float dt = 0;
    const bool keep = listen(dt);
    if (pulse_.dropHit)
        direction_ = -direction_;
    inward_ = pulse_.build > (inward_ ? 0.04f : 0.18f);
    const float sway = pulse_.beat() % 8 < 4 ? 0.018f : -0.018f;
    const float twist = (inward_ ? 0.012f + 0.045f * pulse_.build : sway + 0.02f * pulse_.drop) * direction_;
    twist_ += (twist - twist_) * std::min(1.0f, dt * 5.0f);

    // Trails are dense at 60 pictures a second; at a lower frame rate the
    // camera films twice per frame unless the Pi is short of time.
    const int shots = render_quality_scale() >= 0.95f ? std::clamp(static_cast<int>(std::lround(dt * 60.0f)), 1, 2) : 1;
    const float step = dt / static_cast<float>(shots);
    for (int shot = 0; shot < shots; ++shot) {
        turn_ += step * (1.0f + pulse_.energy + pulse_.build * 4.0f + pulse_.kick * 2.0f);
        hue_ += step * (0.16f + 0.25f * pulse_.build);
        feed_back(step);
        // The solid covers its own trail instead of adding to it, or the middle
        // would burn out to white.
        trail_.swap(light_.px);
        light_.clear();
        draw_solid();
        for (size_t i = 0; i < trail_.size(); ++i) {
            auto& p = light_.px[i];
            const auto& t = trail_[i];
            p = {std::max(std::min(p.r, 1.1f), t.r), std::max(std::min(p.g, 1.1f), t.g), std::max(std::min(p.b, 1.1f), t.b)};
        }
    }
    present(canvas, 0.25f, 1.1f);
    return keep;
}

SceneDescriptor AudioFeedbackVortexScene::get_descriptor() const
{
    auto d = describe("feedback-vortex", {"geometric", "tunnel", "depth", "vivid"});
    d.intensity = 0.88f;
    d.motion = 0.92f;
    return d;
}
}  // namespace Scenes
