#include "ReactionDiffusionScene.h"

#include <shared/matrix/audio_state.h>
#include <shared/matrix/media_artwork_state.h>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace GenerativeScenes {
namespace {
using Color = std::array<float, 3>;

constexpr float DiffusionU = 0.16f;
constexpr float DiffusionV = 0.08f;
constexpr float Trace = 1e-14f;  // keeps empty regions out of slow denormal numbers
constexpr int StepsBeforeFirstFrame = 500;
constexpr int WarmUpStepsPerFrame = 260;
constexpr float Tau = 6.2831853f;

struct Stop {
    float at;
    Color color;
};
using Ramp = std::array<Stop, 5>;

/// One family of patterns: its place in the Gray-Scott parameter space, how
/// far the rates may wander from there, and two colourings to drift between.
struct Chemistry {
    float feed, kill;
    float feed_range, kill_range;
    int cells;    // grid cells across a 128 pixel panel
    int steps;    // per 1/30 s at normal speed
    int warm_up;  // steps simulated ahead, the first of them before the first frame
    int seeds;
    float gain;    // chemical concentration -> height
    float relief;  // strength of the light on the slopes
    float gloss;
    Ramp day, dusk;
};

constexpr std::array<Chemistry, 4> Chemistries{{
    // Coral: thick branching ridges over deep water.
    {0.0545f,
     0.0620f,
     0.0035f,
     0.0006f,
     68,
     7,
     1400,
     49,
     2.35f,
     1.15f,
     60.0f,
     {{{0.0f, {4, 26, 58}}, {0.26f, {8, 62, 98}}, {0.46f, {150, 38, 72}}, {0.78f, {240, 88, 66}}, {1.0f, {255, 164, 104}}}},
     {{{0.0f, {12, 18, 62}}, {0.26f, {24, 48, 112}}, {0.46f, {130, 36, 116}}, {0.78f, {232, 70, 120}}, {1.0f, {255, 150, 150}}}}},
    // Labyrinth: long, even hedges of jade.
    {0.0300f,
     0.0570f,
     0.0025f,
     0.0004f,
     88,
     5,
     1400,
     16,
     2.65f,
     1.25f,
     34.0f,
     {{{0.0f, {5, 20, 30}}, {0.30f, {8, 52, 58}}, {0.52f, {18, 108, 88}}, {0.80f, {52, 170, 108}}, {1.0f, {164, 222, 130}}}},
     {{{0.0f, {8, 18, 38}}, {0.30f, {12, 46, 74}}, {0.52f, {22, 96, 120}}, {0.80f, {48, 156, 160}}, {1.0f, {150, 220, 196}}}}},
    // Leopard: dark rosettes with an amber heart on golden fur.
    {0.0305f,
     0.0618f,
     0.0016f,
     0.0003f,
     72,
     7,
     1400,
     16,
     2.75f,
     0.45f,
     0.0f,
     {{{0.0f, {250, 176, 72}}, {0.20f, {234, 146, 48}}, {0.36f, {48, 18, 16}}, {0.90f, {56, 20, 16}}, {1.0f, {196, 100, 32}}}},
     {{{0.0f, {244, 158, 88}}, {0.20f, {226, 122, 62}}, {0.36f, {46, 14, 26}}, {0.90f, {56, 16, 28}}, {1.0f, {204, 86, 48}}}}},
    // Waves: crescents that chase each other and never come to rest.
    {0.0180f,
     0.0510f,
     0.0015f,
     0.0004f,
     72,
     6,
     200,
     9,
     2.7f,
     0.9f,
     80.0f,
     {{{0.0f, {10, 8, 44}}, {0.22f, {44, 18, 112}}, {0.48f, {38, 92, 220}}, {0.76f, {64, 214, 236}}, {1.0f, {240, 252, 255}}}},
     {{{0.0f, {22, 8, 48}}, {0.22f, {82, 14, 104}}, {0.48f, {206, 34, 142}}, {0.76f, {255, 122, 112}}, {1.0f, {255, 238, 196}}}}},
}};

Color sample_ramp(const Ramp& ramp, float t)
{
    size_t s = 0;
    while (s + 2 < ramp.size() && t > ramp[s + 1].at) ++s;
    const float k = std::clamp((t - ramp[s].at) / (ramp[s + 1].at - ramp[s].at), 0.0f, 1.0f);
    const float e = k * k * (3.0f - 2.0f * k);
    Color c;
    for (size_t i = 0; i < 3; ++i) c[i] = ramp[s].color[i] + (ramp[s + 1].color[i] - ramp[s].color[i]) * e;
    return c;
}

/// Plain pointers in their own function let the compiler vectorise the loop.
void react_row(int n, int stride, const float* __restrict u, const float* __restrict v, float* __restrict u_out, float* __restrict v_out,
               const float* __restrict feed_x, const float* __restrict kill_x, float feed_y, float kill_y)
{
    for (int x = 0; x < n; ++x) {
        const float a = u[x], b = v[x];
        const float feed = feed_x[x] + feed_y;
        const float reaction = a * b * b;
        u_out[x] = a + DiffusionU * (u[x - 1] + u[x + 1] + u[x - stride] + u[x + stride] - 4.0f * a) - reaction + feed * (1.0f - a);
        v_out[x] = b + DiffusionV * (v[x - 1] + v[x + 1] + v[x - stride] + v[x + stride] - 4.0f * b) + reaction -
                   (feed + kill_x[x] + kill_y) * b + Trace;
    }
}
}  // namespace

ReactionDiffusionScene::ReactionDiffusionScene()
{
    set_target_fps(30);
}

void ReactionDiffusionScene::register_properties()
{
    pattern_prop_->label("Pattern").description("Coral ridges, a labyrinth, leopard fur or travelling waves.").group("Appearance");
    simulation_speed_->label("Simulation speed").description("How quickly the chemical pattern evolves.").group("Motion").step(0.05);
    color_speed_->label("Color drift").description("Speed of the slow drift between two palettes.").group("Appearance").step(0.05);
    contrast_->label("Pattern contrast")
        .description("Separates the background from the active chemical regions.")
        .group("Appearance")
        .step(0.05);
    audio_reactive_->label("Audio reactive").description("Let music reshape, accelerate and seed the reaction pattern.").group("Audio");
    useSpotifyArtwork_->label("Use Spotify artwork colors")
        .description("Color the chemical pattern with the current Spotify cover when available.")
        .group("Appearance");
    audio_strength_->label("Audio strength")
        .description("Overall amount of music-driven modulation and beat seeding.")
        .group("Audio")
        .visible_if("audio_reactive", true)
        .step(0.05);

    add_property(pattern_prop_);
    add_property(simulation_speed_);
    add_property(color_speed_);
    add_property(contrast_);
    add_property(audio_reactive_);
    add_property(audio_strength_);
    add_property(useSpotifyArtwork_);
}

void ReactionDiffusionScene::initialize(int width, int height)
{
    Scene::initialize(width, height);
    ready_ = false;
}

void ReactionDiffusionScene::setup()
{
    // Previews are reproducible; on the panel every start looks different.
    rng_.seed(seed_ ? *seed_ : frame_context().deterministic ? 7u : std::random_device{}());
    pattern_ = pattern_prop_->get().get();
    const auto& chem = Chemistries[static_cast<size_t>(pattern_)];
    const float cells_per_pixel = static_cast<float>(chem.cells) / 128.0f;
    grid_w_ = std::max(8, static_cast<int>(std::lround(static_cast<float>(matrix_width) * cells_per_pixel)));
    grid_h_ = std::max(8, static_cast<int>(std::lround(static_cast<float>(matrix_height) * cells_per_pixel)));
    stride_ = grid_w_ + 2;
    const auto size = static_cast<size_t>(stride_ * (grid_h_ + 2));
    u_cur_.assign(size, 1.0f);
    u_next_.assign(size, 1.0f);
    for (auto* field : {&v_cur_, &v_next_, &height_, &light_}) field->assign(size, 0.0f);
    feed_x_.assign(static_cast<size_t>(grid_w_), 0.0f);
    kill_x_ = feed_x_;
    feed_y_.assign(static_cast<size_t>(grid_h_), 0.0f);
    kill_y_ = feed_y_;
    // Smooth random patches, about three cells wide, break the leopard's rings.
    gaps_.assign(size, 1.0f);
    if (pattern_ == ReactionPattern::LEOPARD) {
        const float a = 6.0f * unit(), b = 6.0f * unit();
        for (int y = 0; y < grid_h_; ++y)
            for (int x = 0; x < grid_w_; ++x) {
                const auto fx = static_cast<float>(x), fy = static_cast<float>(y);
                const float n =
                    std::sin(fx * 0.95f + a + 1.3f * std::sin(fy * 0.47f)) * std::sin(fy * 0.85f + b + 1.4f * std::sin(fx * 0.41f));
                gaps_[cell(x, y)] = std::clamp((0.42f - n) * 3.0f, 0.0f, 1.0f);
            }
        wrap_border(gaps_);
    }
    column_.assign(static_cast<size_t>(matrix_width), 0);
    column_mix_.assign(static_cast<size_t>(matrix_width), 0.0f);
    frame_.assign(static_cast<size_t>(matrix_width * matrix_height * 3), 0);

    ticks_ = 0;
    next_wave_ = 0;
    evolution_ = 60.0f * unit();
    drift_x_ = drift_y_ = 0.0f;
    color_phase_ = 0.0f;
    audio_bass_ = audio_mids_ = audio_treble_ = audio_balance_ = 0.0f;
    beat_pulse_ = drop_pulse_ = swell_ = 0.0f;
    const auto audio = AudioState::snapshot();
    last_beat_counter_ = audio.beat_counter;
    last_drop_counter_ = audio.drop_counter;
    simulation_.reset();

    // The seeds have grown together after a few hundred steps; the rest of the
    // warm-up is spread over the next frames, so none is held up on the Pi.
    seed_patches(chem.seeds);
    vary_rates(0.0f, 0.0f);
    warm_up_left_ = chem.warm_up;
    for (int i = std::min(warm_up_left_, StepsBeforeFirstFrame); i > 0; --i, --warm_up_left_) simulation_step();
    build_palette();
    ready_ = true;
}

void ReactionDiffusionScene::seed_patch(float center_x, float center_y, float radius, float concentration)
{
    const int reach = static_cast<int>(std::ceil(radius));
    const int cx = static_cast<int>(center_x), cy = static_cast<int>(center_y);
    for (int dy = -reach; dy <= reach; ++dy)
        for (int dx = -reach; dx <= reach; ++dx) {
            const float inside = 1.0f - static_cast<float>(dx * dx + dy * dy) / (radius * radius);
            if (inside <= 0.0f)
                continue;
            const int x = ((cx + dx) % grid_w_ + grid_w_) % grid_w_, y = ((cy + dy) % grid_h_ + grid_h_) % grid_h_;
            const size_t i = cell(x, y);
            const float k = std::min(1.0f, inside * 2.0f) * concentration;
            v_cur_[i] = std::max(v_cur_[i], 0.35f * k);
            u_cur_[i] = std::min(u_cur_[i], 1.0f - 0.5f * k);
        }
}

void ReactionDiffusionScene::seed_patches(int count)
{
    // A jittered grid without holes. More seeds are not better: crowded ones use
    // up the feed chemical together and all die out.
    const int across = std::max(1, static_cast<int>(std::lround(std::sqrt(static_cast<float>(count)))));
    const float step_x = static_cast<float>(grid_w_) / static_cast<float>(across),
                step_y = static_cast<float>(grid_h_) / static_cast<float>(across);
    for (int y = 0; y < across; ++y)
        for (int x = 0; x < across; ++x)
            seed_patch((static_cast<float>(x) + 0.1f + 0.8f * unit()) * step_x, (static_cast<float>(y) + 0.1f + 0.8f * unit()) * step_y,
                       1.8f + 1.2f * unit(), 1.0f);
}

void ReactionDiffusionScene::wrap_border(std::vector<float>& field) const
{
    for (int y = 0; y < grid_h_; ++y) {
        field[cell(-1, y)] = field[cell(grid_w_ - 1, y)];
        field[cell(grid_w_, y)] = field[cell(0, y)];
    }
    const size_t bytes = static_cast<size_t>(stride_) * sizeof(float);
    std::memcpy(&field[cell(-1, -1)], &field[cell(-1, grid_h_ - 1)], bytes);
    std::memcpy(&field[cell(-1, grid_h_)], &field[cell(-1, 0)], bytes);
}

void ReactionDiffusionScene::vary_rates(float feed_shift, float kill_shift)
{
    // Gentle hills of feed and kill travel over the panel, so ridges here
    // slowly break into islands there and join up again.
    const auto& chem = Chemistries[static_cast<size_t>(pattern_)];
    const float t = evolution_;
    for (int x = 0; x < grid_w_; ++x) {
        const float a = Tau * static_cast<float>(x) / static_cast<float>(grid_w_);
        feed_x_[static_cast<size_t>(x)] = chem.feed + feed_shift + 0.5f * chem.feed_range * std::sin(a + t * 0.050f);
        kill_x_[static_cast<size_t>(x)] = chem.kill + kill_shift + 0.5f * chem.kill_range * std::sin(a * 2.0f - t * 0.037f);
    }
    for (int y = 0; y < grid_h_; ++y) {
        const float a = Tau * static_cast<float>(y) / static_cast<float>(grid_h_);
        feed_y_[static_cast<size_t>(y)] = 0.5f * chem.feed_range * std::sin(a - t * 0.043f);
        kill_y_[static_cast<size_t>(y)] = 0.5f * chem.kill_range * std::sin(a + t * 0.061f);
    }
}

void ReactionDiffusionScene::simulation_step()
{
    wrap_border(u_cur_);
    wrap_border(v_cur_);
    for (int y = 0; y < grid_h_; ++y) {
        const size_t row = cell(0, y);
        react_row(grid_w_, stride_, &u_cur_[row], &v_cur_[row], &u_next_[row], &v_next_[row], feed_x_.data(), kill_x_.data(),
                  feed_y_[static_cast<size_t>(y)], kill_y_[static_cast<size_t>(y)]);
    }
    std::swap(u_cur_, u_next_);
    std::swap(v_cur_, v_next_);
}

void ReactionDiffusionScene::dissolve()
{
    // Two wandering spots wear the pattern away; it regrows in their wake.
    const float radius = static_cast<float>(std::min(grid_w_, grid_h_)) * 0.13f;
    const int reach = static_cast<int>(radius);
    for (int spot = 0; spot < 2; ++spot) {
        const float p = evolution_ * 0.085f + static_cast<float>(spot) * 2.4f;
        const int cx = static_cast<int>(static_cast<float>(grid_w_) * (0.5f + 0.42f * std::sin(p * 1.3f + static_cast<float>(spot))));
        const int cy = static_cast<int>(static_cast<float>(grid_h_) * (0.5f + 0.42f * std::cos(p)));
        for (int dy = -reach; dy <= reach; ++dy)
            for (int dx = -reach; dx <= reach; ++dx) {
                const float inside = 1.0f - static_cast<float>(dx * dx + dy * dy) / (radius * radius);
                if (inside <= 0.0f)
                    continue;
                const int x = ((cx + dx) % grid_w_ + grid_w_) % grid_w_, y = ((cy + dy) % grid_h_ + grid_h_) % grid_h_;
                v_cur_[cell(x, y)] *= 1.0f - 0.055f * inside;
            }
    }
}

void ReactionDiffusionScene::inject_audio_event(bool drop)
{
    const auto w = static_cast<float>(grid_w_), h = static_cast<float>(grid_h_);
    const int count = drop ? 3 : 1;
    for (int i = 0; i < count; ++i)
        seed_patch(w * (1.0f + unit() + audio_balance_ * 0.18f), h * unit(), (drop ? 3.6f : 2.6f) + unit(), 0.6f);
}

void ReactionDiffusionScene::update_audio(float dt)
{
    if (!audio_reactive_->get()) {
        audio_bass_ = audio_mids_ = audio_treble_ = audio_balance_ = 0.0f;
        beat_pulse_ = drop_pulse_ = 0.0f;
        return;
    }

    const auto audio = AudioState::snapshot();
    const bool fresh = audio.fresh();
    const float response = 1.0f - std::exp(-dt * 8.5f);
    const float target_bass =
        fresh ? 0.5f * (audio.feature(AudioProtocol::Feature::SubBass) + audio.feature(AudioProtocol::Feature::Bass)) : 0.0f;
    const float target_mids = fresh ? (audio.feature(AudioProtocol::Feature::LowMid) + audio.feature(AudioProtocol::Feature::Mid) +
                                       audio.feature(AudioProtocol::Feature::HighMid)) /
                                          3.0f
                                    : 0.0f;
    const float target_treble =
        fresh ? 0.5f * (audio.feature(AudioProtocol::Feature::Treble) + audio.feature(AudioProtocol::Feature::Air)) : 0.0f;
    const float target_balance = fresh ? audio.feature(AudioProtocol::Feature::StereoBalance) : 0.0f;
    audio_bass_ += (target_bass - audio_bass_) * response;
    audio_mids_ += (target_mids - audio_mids_) * response;
    audio_treble_ += (target_treble - audio_treble_) * response;
    audio_balance_ += (target_balance - audio_balance_) * response;

    if (fresh && audio.beat_counter != last_beat_counter_) {
        last_beat_counter_ = audio.beat_counter;
        beat_pulse_ = std::max(beat_pulse_, 0.55f + audio.feature(AudioProtocol::Feature::Kick) * 0.45f);
        if (audio.feature(AudioProtocol::Feature::Kick) > 0.28f)
            inject_audio_event(false);
    }
    if (fresh && audio.drop_counter != last_drop_counter_) {
        last_drop_counter_ = audio.drop_counter;
        drop_pulse_ = 1.0f;
        inject_audio_event(true);
    }

    beat_pulse_ = std::max(0.0f, beat_pulse_ - dt * 2.2f);
    drop_pulse_ = std::max(0.0f, drop_pulse_ - dt * 0.9f);
}

void ReactionDiffusionScene::build_palette()
{
    const auto& chem = Chemistries[static_cast<size_t>(pattern_)];
    const float mix = 0.5f - 0.5f * std::cos(Tau * color_phase_);
    const float contrast = std::clamp(contrast_->get(), 0.5f, 2.0f);
    const auto artwork = useSpotifyArtwork_->get() ? MediaArtworkState::snapshot() : MediaArtworkState::Snapshot{};
    for (size_t i = 0; i < lut_.size(); ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(lut_.size() - 1);
        const float h = std::clamp((t - 0.45f) * contrast + 0.45f, 0.0f, 1.0f);
        if (artwork.valid) {
            const auto c = MediaArtworkState::sample(artwork, color_phase_ + h * 0.82f);
            const float k = 0.16f + 0.84f * h;
            lut_[i] = {static_cast<float>(c.r) * k, static_cast<float>(c.g) * k, static_cast<float>(c.b) * k};
            continue;
        }
        const Color a = sample_ramp(chem.day, h), b = sample_ramp(chem.dusk, h);
        for (size_t c = 0; c < 3; ++c) lut_[i][c] = a[c] + (b[c] - a[c]) * mix;
    }
}

void ReactionDiffusionScene::build_relief()
{
    const auto& chem = Chemistries[static_cast<size_t>(pattern_)];
    float total = 0.0f;
    for (int y = 0; y < grid_h_; ++y) {
        const size_t row = cell(0, y);
        for (size_t i = row; i < row + static_cast<size_t>(grid_w_); ++i) {
            const float t = std::min(1.0f, v_cur_[i] * chem.gain);
            total += t;
            height_[i] = t * t * (3.0f - 2.0f * t);
        }
    }
    wrap_border(height_);
    const auto stride = static_cast<size_t>(stride_);
    for (int y = 0; y < grid_h_; ++y) {
        const size_t row = cell(0, y);
        for (size_t i = row; i < row + static_cast<size_t>(grid_w_); ++i)
            light_[i] =
                1.0f + chem.relief * (0.42f * (height_[i + 1] - height_[i - 1]) + 0.58f * (height_[i + stride] - height_[i - stride]));
    }
    wrap_border(light_);
    // Safety net: whatever the settings did, a dying reaction is seeded again.
    const float cover = total / static_cast<float>(grid_w_ * grid_h_);
    if (cover < 0.03f)
        seed_patches(9);
    else if (pattern_ == ReactionPattern::WAVES && cover < 0.17f && ticks_ >= next_wave_) {
        // Waves can burn out for a moment: start another one in a random place.
        next_wave_ = ticks_ + 12;
        seed_patch(static_cast<float>(grid_w_) * unit(), static_cast<float>(grid_h_) * unit(), 3.8f, 0.9f);
    }
}

bool ReactionDiffusionScene::render(rgb_matrix::FrameCanvas* canvas)
{
    if (!ready_ || pattern_ != pattern_prop_->get().get())
        setup();

    const auto& chem = Chemistries[static_cast<size_t>(pattern_)];
    const float dt = std::clamp(static_cast<float>(frame_context().delta_seconds), 0.0f, 0.20f);
    update_audio(dt);

    const float strength = audio_reactive_->get() ? audio_strength_->get() : 0.0f;
    const float speed = simulation_speed_->get() * (1.0f + audio_bass_ * strength * 0.42f + drop_pulse_ * strength * 0.22f);
    simulation_.configure(30.0 * speed, 4);
    const int steps = std::max(1, static_cast<int>(std::lround(static_cast<float>(chem.steps) * (0.35f + 0.65f * render_quality_scale()))));
    simulation_.advance(dt, [&](double) {
        evolution_ += 1.0f / 30.0f;
        if (ticks_++ % 10 == 0)
            vary_rates(std::clamp((audio_mids_ - 0.35f) * strength, -0.5f, 0.5f) * 0.0016f,
                       std::clamp((audio_treble_ - audio_bass_) * strength, -0.5f, 0.5f) * 0.0008f);
        dissolve();
        for (int step = 0; step < steps; ++step) simulation_step();
    });
    for (int i = std::min(warm_up_left_, WarmUpStepsPerFrame); i > 0; --i, --warm_up_left_) simulation_step();
    build_relief();

    const float cruise = 0.35f * simulation_speed_->get();  // the whole relief drifts, in cells per second
    drift_x_ = std::fmod(drift_x_ + dt * cruise, static_cast<float>(grid_w_));
    drift_y_ = std::fmod(drift_y_ + dt * cruise * 0.6f, static_cast<float>(grid_h_));
    color_phase_ = std::fmod(color_phase_ + dt * (0.012f * color_speed_->get() + audio_treble_ * strength * 0.010f), 1.0f);
    build_palette();

    // Each panel pixel blends the four cells around it.
    const float scale_x = static_cast<float>(grid_w_) / static_cast<float>(matrix_width);
    const float scale_y = static_cast<float>(grid_h_) / static_cast<float>(matrix_height);
    for (int x = 0; x < matrix_width; ++x) {
        float gx = (static_cast<float>(x) + 0.5f) * scale_x + drift_x_;
        if (gx >= static_cast<float>(grid_w_))
            gx -= static_cast<float>(grid_w_);
        const int cx = std::min(grid_w_ - 1, static_cast<int>(gx));
        column_[static_cast<size_t>(x)] = static_cast<uint16_t>(cx);
        column_mix_[static_cast<size_t>(x)] = gx - static_cast<float>(cx);
    }
    // Beats swell the light over a few frames instead of flashing.
    swell_ += (std::min(0.14f, (beat_pulse_ * 0.05f + drop_pulse_ * 0.09f) * strength) - swell_) * (1.0f - std::exp(-dt * 4.0f));
    const float boost = 1.0f + swell_;
    const auto stride = static_cast<size_t>(stride_);
    uint8_t* out = frame_.data();
    for (int y = 0; y < matrix_height; ++y) {
        float gy = (static_cast<float>(y) + 0.5f) * scale_y + drift_y_;
        if (gy >= static_cast<float>(grid_h_))
            gy -= static_cast<float>(grid_h_);
        const int cy = std::min(grid_h_ - 1, static_cast<int>(gy));
        const float fy = gy - static_cast<float>(cy);
        const float* h = &height_[cell(0, cy)];
        const float* l = &light_[cell(0, cy)];
        const float* gap = pattern_ == ReactionPattern::LEOPARD ? &gaps_[cell(0, cy)] : nullptr;
        for (int x = 0; x < matrix_width; ++x, out += 3) {
            const size_t i = column_[static_cast<size_t>(x)];
            const float fx = column_mix_[static_cast<size_t>(x)];
            const float w11 = fx * fy, w10 = fx - w11, w01 = fy - w11, w00 = 1.0f - fx - w01;
            const float height = h[i] * w00 + h[i + 1] * w10 + h[i + stride] * w01 + h[i + stride + 1] * w11;
            const float light = l[i] * w00 + l[i + 1] * w10 + l[i + stride] * w01 + l[i + stride + 1] * w11;
            Color color = lut_[static_cast<size_t>(std::clamp(height, 0.0f, 1.0f) * 255.0f)];
            if (gap && height > 0.1f) {
                // Where a ring is broken, fur shades straight into the rosette's heart.
                const float ink = gap[i] * w00 + gap[i + 1] * w10 + gap[i + stride] * w01 + gap[i + stride + 1] * w11;
                for (size_t c = 0; c < 3; ++c) {
                    const float plain = lut_.front()[c] + (lut_.back()[c] - lut_.front()[c]) * std::min(1.0f, height);
                    color[c] = plain + (color[c] - plain) * ink;
                }
            }
            const float k = std::max(0.35f, light) * boost;
            const float shine = std::max(0.0f, light - 1.28f) * chem.gloss * 3.0f;
            for (int c = 0; c < 3; ++c) out[c] = static_cast<uint8_t>(std::min(255.0f, color[static_cast<size_t>(c)] * k + shine));
        }
    }
    canvas->SetRGB(0, 0, matrix_width, matrix_height, frame_.data());
    wait_until_next_frame();
    return true;
}

}  // namespace GenerativeScenes

Scenes::SceneDescriptor GenerativeScenes::ReactionDiffusionScene::get_descriptor() const {
    auto d = Scene::get_descriptor(); d.automatic_eligible = true;
    d.family = "organic";
    d.tags = {"generative", "organic", "simulation", "texture", "audio-reactive"};
    d.intensity = 0.35f;
    d.motion = 0.30f;
    d.music_affinity = 0.52f;
    d.performance_cost = 0.62f;
    d.variants = {
        {"calm",
         "Jade labyrinth",
         "Long jade hedges that slowly rejoin into new paths",
         {{"pattern", "LABYRINTH"}, {"simulation_speed", 0.55f}, {"color_speed", 0.45f}, {"contrast", 1.0f}, {"audio_reactive", false}},
         {"calm", "texture"},
         0.20f,
         0.18f,
         0.12f,
         0.55f},
        {"vivid",
         "Leopard",
         "Dark rosettes grow, split and wander over golden fur",
         {{"pattern", "LEOPARD"}, {"simulation_speed", 1.3f}, {"color_speed", 1.8f}, {"contrast", 1.15f}},
         {"vivid", "dense"},
         0.66f,
         0.52f,
         0.35f,
         0.68f},
        {"music",
         "Reactive chemistry",
         "Glowing waves chase each other; beats start new ones",
         {{"pattern", "WAVES"}, {"simulation_speed", 1.0f}, {"audio_reactive", true}, {"audio_strength", 1.15f}},
         {"music", "beat-driven"},
         0.62f,
         0.52f,
         1.0f,
         0.62f},
    };
    Scenes::set_off_by_default(d, {"vivid"});
    return d;
}
