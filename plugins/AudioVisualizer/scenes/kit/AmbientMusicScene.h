#pragma once

// Base class of every "ambient music" scene: an audio-reactive place rather
// than a meter. Provides the float frame buffer, an auto-gain spectrum
// follower, exactly-once beat/onset/drop/section events and a shared
// sensitivity property. Subclasses call begin_frame() first in render().

#include <shared/matrix/audio_kit.h>
#include <shared/matrix/painter/Painter.h>

#include <random>

#include "AudioRest.h"
#include "shared/matrix/Scene.h"
#include "shared/matrix/plugin/property.h"
#include "shared/matrix/wrappers.h"

namespace Scenes {

class AmbientMusicScene : public Scene {
public:
    std::string get_category() const override { return "Audio Reactive"; }
    tmillis_t get_default_duration() override { return 45000; }
    int get_default_weight() override { return 5; }
    bool needs_desktop_app() override { return true; }
    [[nodiscard]] Previews::SceneSpec get_preview_spec() const override
    {
        return Previews::SceneSpec::with_inputs({Previews::Inputs::Audio});
    }
    SceneCapabilities get_capabilities() const override
    {
        auto caps = Scene::get_capabilities();
        caps.requires_audio = true;
        caps.supports_audio = true;
        return caps;
    }
    [[nodiscard]] bool supports_virtual_time() const override { return true; }

protected:
    PropertyPointer<float> sensitivity_ = MAKE_PROPERTY_MINMAX("sensitivity", float, 1.0f, 0.2f, 3.0f);
    AudioKit::Buffer buf_;
    AudioKit::SpectrumFollower spectrum_{32};
    AudioKit::EventTracker events_;
    std::mt19937 rng_{0xA0D10u};
    float time_ = 0.0f;
    // Set in the constructor by scenes with a painted picture (Painter.h): the
    // buffer is then always 128x128 and present_picture() scales it to the panel.
    bool art_canvas_ = false;

    // Copies a painted picture (0..1) into the frame buffer.
    void show(const Painting::Canvas& picture)
    {
        for (size_t i = 0; i < buf_.px.size(); ++i)
            buf_.px[i] = AudioKit::RGB{picture.px[i * 3], picture.px[i * 3 + 1], picture.px[i * 3 + 2]} * 255.0f;
    }
    void present_picture(rgb_matrix::FrameCanvas* canvas)
    {
        if (buf_.w == matrix_width && buf_.h == matrix_height)
            return buf_.blit(canvas);
        scaled_.w = matrix_width;
        scaled_.h = matrix_height;
        scaled_.px.resize(static_cast<size_t>(matrix_width * matrix_height));
        for (int y = 0; y < matrix_height; ++y)
            for (int x = 0; x < matrix_width; ++x) scaled_.at(x, y) = buf_.at(x * buf_.w / matrix_width, y * buf_.h / matrix_height);
        scaled_.blit(canvas);
    }

    float rnd() { return std::uniform_real_distribution<float>(0.0f, 1.0f)(rng_); }
    // Lattice step for Buffer::add_field(): per pixel at full quality (desktop
    // worker, previews, an unloaded Pi), coarser as the Pi's adaptive quality
    // drops. The Pi then offloads the scene to a compatible desktop worker.
    [[nodiscard]] int field_step() const { return AudioKit::field_step(render_quality_scale()); }
    // Shared per-frame prologue. Returns false when no analysis is available.
    bool begin_frame(AudioState::Snapshot& audio, float& dt);
    // The same for scenes that keep their picture when the audio stops: they
    // always paint a frame and return this value from render().
    bool begin_or_rest(AudioState::Snapshot& audio, float& dt);

private:
    AudioKit::AudioRest rest_;
    AudioKit::Buffer scaled_;
};

/// Shorthand for the per-scene plugin wrapper.
template <typename SceneT>
class AmbientSceneWrapper final : public Plugins::SceneWrapper {
public:
    std::unique_ptr<Scenes::Scene> create() override { return std::make_unique<SceneT>(); }
};

}  // namespace Scenes
