// The spectrum shown directly: hot bars mirrored around the middle with flying
// peaks. A drop turns them into a full wall of blocks racing outwards.
#include "PartyScenes.h"

namespace Scenes {
using namespace AudioKit;

bool PartyScene::listen(float& dt)
{
    AudioState::Snapshot audio;
    const bool keep = begin_or_rest(audio, dt);
    pulse_.update(audio, events_, dt, audio.fresh() && !audio.event(AudioProtocol::Silent));
    return keep;
}

void PartyScene::present(rgb_matrix::FrameCanvas* canvas, float bloom, float gain)
{
    light_.develop(buf_, bloom, gain);
    present_picture(canvas);
}

SceneDescriptor PartyScene::describe(std::string family, std::vector<std::string> looks) const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = std::move(family);
    d.tags = {"music",     "abstract",       "audio-reactive", "beat-driven", "drop-reactive",
              "energetic", "music-showcase", "style:party",    "style:edm"};
    d.tags.insert(d.tags.end(), looks.begin(), looks.end());
    d.music_affinity = 1.0f;
    d.performance_cost = 0.35f;
    return d;
}

void AudioSpectrumWallScene::draw_wall()
{
    const bool slanted = pulse_.cycle & 1;
    const float hue = static_cast<float>(pulse_.cycle) * 0.19f + 0.93f;
    for (int j = 0; j < 16; ++j)
        for (int i = 0; i < Bands; ++i) {
            const int age =
                std::min(History - 1, static_cast<int>(static_cast<float>(j) * 1.6f + (slanted ? static_cast<float>(i) * 0.7f : 0.0f)));
            const auto& then = history_[static_cast<size_t>((head_ + age) % History)];
            // Only single peaks burn white; a full spectrum stays coloured.
            const float v = std::pow(then.bands[static_cast<size_t>(i)], 1.7f),
                        k = v * (1.7f - 0.6f * then.crowd) * (1.0f - static_cast<float>(j) * 0.02f);
            if (k < 0.03f)
                continue;
            const float white = std::max(0.0f, v - 0.75f) * 1.6f * (1.0f - then.crowd);
            const RGB c = neon(hue + static_cast<float>(j) * 0.02f + static_cast<float>(i) * 0.012f) * k + RGB{white, white, white};
            for (const int x : {64 + i * 4, 60 - i * 4})
                for (const int y : {64 + j * 4, 60 - j * 4}) light_.rect(x, y, 3, 3, c);
        }
}

void AudioSpectrumWallScene::draw_bars(float dt)
{
    const float hue = static_cast<float>(pulse_.cycle) * 0.19f, build = pulse_.build;
    const float pitch = 4.0f - 2.4f * smoothstep(0.0f, 1.0f, build);  // the bars close ranks
    const int width = std::max(1, static_cast<int>(pitch * 0.78f));
    const auto left = [&](int band, bool right) {
        return static_cast<int>(64.5f + (right ? static_cast<float>(band) : -static_cast<float>(band + 1)) * pitch);
    };
    for (int i = 0; i < Bands; ++i) {
        const auto b = static_cast<size_t>(i);
        const float v = level_[b], lift = v * build * 20.0f, height = std::max(1.0f, v * 60.0f + lift);
        for (int y = 0; static_cast<float>(y) < height; ++y) {
            if (y % 4 == 3)
                continue;
            const float g = static_cast<float>(y) / 62.0f, k = (0.55f + 0.6f * g) * (1.0f + 0.08f * pulse_.kick);
            const float white = std::max(0.0f, g - 0.8f) * 1.5f + build * 0.25f;
            const RGB c = neon(hue + 0.62f + g * 0.42f) * k + RGB{white, white, white};
            for (const bool right : {false, true}) {
                light_.rect(left(i, right), 63 - y, width, 1, c);
                light_.rect(left(i, right), 64 + y, width, 1, c);
            }
        }
        const int y = static_cast<int>(peak_[b] + lift) + 2;
        for (const bool right : {false, true}) {
            light_.rect(left(i, right), 63 - y, width, 2, {1, 1, 1});
            light_.rect(left(i, right), 63 + y, width, 2, {1, 1, 1});
        }
    }
    for (auto& block : blocks_) {
        block.y += block.speed * dt;
        for (const bool right : {false, true})
            light_.rect(left(block.band, right), 64 + static_cast<int>(static_cast<float>(block.side) * block.y), width, 2,
                        neon(hue + 0.1f));
    }
    std::erase_if(blocks_, [](const Block& block) { return block.y > 66.0f; });
}

bool AudioSpectrumWallScene::render(rgb_matrix::FrameCanvas* canvas)
{
    float dt = 0;
    const double before = pulse_.beats;
    const bool keep = listen(dt);
    light_.clear();

    scroll_ += dt * (60.0f + 40.0f * pulse_.build);
    for (; scroll_ > 1.0f; scroll_ -= 1.0f) {
        head_ = (head_ + History - 1) % History;
        auto& now = history_[static_cast<size_t>(head_)];
        now.bands = pulse_.bands;
        float sum = 0.0f;
        for (const float v : now.bands) sum += v;
        now.crowd = smoothstep(0.3f, 0.6f, sum / static_cast<float>(Bands));
    }

    // Two bars of wall after a drop. A track that just keeps driving gets one
    // now and then as well, on the first beat of a bar.
    wallLeft_ -= static_cast<float>(pulse_.beats - before);
    const bool bar = static_cast<int>(pulse_.beats / 4.0) != static_cast<int>(before / 4.0);
    if (pulse_.dropHit || (bar && pulse_.energy > 0.62f && pulse_.build < 0.1f && pulse_.beats - lastWall_ > 40.0)) {
        wallLeft_ = 8.0f;
        lastWall_ = pulse_.beats;
        blocks_.clear();
    }
    const bool wall = wallLeft_ > 0.0f;

    const float hold = pulse_.hush > 0.5f ? 9.0f : std::max(0.6f, 3.2f - 5.0f * pulse_.build);
    for (size_t i = 0; i < level_.size(); ++i) {
        level_[i] = std::max(pulse_.bands[i], level_[i] * std::exp(-dt * hold));
        const float height = level_[i] * 60.0f;
        if (height > peak_[i]) {
            peak_[i] = height;
            fall_[i] = 0.0f;
            if (level_[i] > 0.8f && !wall && blocks_.size() < 90 && rnd() < 0.3f)
                blocks_.push_back({static_cast<int>(i), height, 50.0f + 60.0f * rnd(), rnd() < 0.5f ? -1 : 1});
        }
        else {
            fall_[i] += 90.0f * dt;
            peak_[i] = std::max(1.0f, peak_[i] - fall_[i] * dt);
        }
    }
    if (wall)
        draw_wall();
    else
        draw_bars(dt);
    present(canvas, 0.5f);
    return keep;
}

SceneDescriptor AudioSpectrumWallScene::get_descriptor() const
{
    auto d = describe("spectrum-wall", {"spectrum", "bars", "vivid", "dense"});
    d.intensity = 0.95f;
    d.motion = 0.90f;
    return d;
}
}  // namespace Scenes
