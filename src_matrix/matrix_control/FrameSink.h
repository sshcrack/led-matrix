#pragma once

#include <functional>
#include <optional>
#include <vector>

#include "MatrixPresenter.h"
#include "PowerAnimation.h"
#include "led-matrix.h"
#include "shared/common/timesource/TimeSource.h"
#include "shared/common/utils/utils.h"
#include "shared/matrix/config/data.h"
#include "shared/matrix/halo/layer.h"
#include "shared/matrix/post_processor.h"

using rgb_matrix::FrameCanvas;
using rgb_matrix::RGBMatrixBase;

/// The one place a composed frame becomes the frame on the panel.
///
/// `present()` applies post-effects, serves a pending live-preview request,
/// applies the scheduled brightness, swaps the canvas onto the matrix, calls
/// the presenter hook and records presentation diagnostics. SceneRenderer and
/// TransitionEngine both present through it, so they cannot drift apart, and
/// the composition used for transitions (`visible()`) is tracked in the same place it changes.
///
/// Render thread only. Live capture stays pull-based: ordinary frames incur no extra
/// read for power transitions. Wake and sleep snapshot the source once.
class FrameSink {
public:
    FrameSink(RGBMatrixBase* matrix, TimeSource* time_source, PostProcessor* post_processor, MatrixPresenter* presenter);

    // Only the hardware loop arms this. Preset changes use normal transitions.
    void arm_wake(PowerAnimation::Kind kind)
    {
        wake_kind_ = kind;
        wake_from_ = 0;
        wake_attempts_ = 8;
        next_brightness_check_ms_ = 0;
    }
    /// Plays the turn-off animation from the frame on the panel and arms the turn-on one.
    void fade_out();
    /// What a wake animation has to make way for. `Stop` (switched off, shutdown) ends it at once.
    /// `Restart` (another scene is due, e.g. because the desktop app connected) lets the startup
    /// animation finish its opening, which goes on with the next scene.
    enum class Interrupt { None, Restart, Stop };
    void set_interrupt_check(std::function<Interrupt()> check) { interrupt_check_ = std::move(check); }

    /// Supplies the desired panel brightness in percent, or -1 to leave it untouched.
    /// Polled at most once per second from the render thread.
    void set_brightness_provider(std::function<ConfigData::BrightnessSchedule::Output()> provider)
    {
        brightness_provider_ = std::move(provider);
    }

    /// Presents `canvas`. On return `canvas` is the buffer the caller renders into next.
    /// `halo` paints the light the frame's scene adds behind the display; it is only called
    /// when the halo takes a sample.
    void present(FrameCanvas*& canvas, int target_fps, const Halo::Painter& halo = {});

    /// Most recent composition before display tint, nullptr before the first present().
    /// Valid until the next present(); read at scene-transition boundaries to recover the
    /// outgoing frame without a per-frame framebuffer copy.
    [[nodiscard]] FrameCanvas* visible() const { return visible_; }

private:
    RGBMatrixBase* matrix_;
    TimeSource* time_source_;
    PostProcessor* post_processor_;
    MatrixPresenter* presenter_;
    FrameCanvas* visible_ = nullptr;
    std::function<ConfigData::BrightnessSchedule::Output()> brightness_provider_;
    int warmth_ = 0;
    FrameCanvas* spare_ = nullptr;
    std::vector<uint8_t> rgb_;
    FrameCanvas* shown_ = nullptr;  // Actual panel image, including night warmth.
    FrameCanvas* scratch_ = nullptr;
    int wake_attempts_ = 0;
    PowerAnimation::Kind wake_kind_ = PowerAnimation::Kind::On;
    float wake_from_ = 0;  // seconds into the animation
    std::function<Interrupt()> interrupt_check_;
    enum class Played { Nothing, Interrupted, Finished };
    /// `Nothing`: the frame is still black. `Interrupted`: `source` now holds the frame it stopped at,
    /// and `from` is where the next scene goes on (0 = with the quick animation).
    Played play(PowerAnimation::Kind kind, FrameCanvas* source, float& from);
    void offer_halo(FrameCanvas* canvas, const Halo::Painter& halo);
    /// The display's own white (night warmth).
    [[nodiscard]] Halo::Rgb white() const;
    tmillis_t next_brightness_check_ms_ = 0;
    /// Present while a brightness schedule controls the panel. `restore_to`
    /// is the brightness from before the takeover, restored when it ends.
    struct BrightnessTakeover {
        int applied = 0;
        int restore_to = 0;
    };
    std::optional<BrightnessTakeover> brightness_takeover_;

    void apply_scheduled_brightness(FrameCanvas* canvas);
};
