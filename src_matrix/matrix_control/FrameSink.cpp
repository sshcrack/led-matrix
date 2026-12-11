#include "FrameSink.h"

#include <algorithm>
#include <chrono>
#include <thread>
#include <vector>

#include "LiveFrameSnapshot.h"
#include "halo/halo_service.h"
#include "shared/matrix/diagnostics.h"
#include "spdlog/spdlog.h"

FrameSink::FrameSink(RGBMatrixBase* matrix, TimeSource* time_source, PostProcessor* post_processor, MatrixPresenter* presenter)
    : matrix_(matrix), time_source_(time_source), post_processor_(post_processor), presenter_(presenter)
{
}

void FrameSink::present(FrameCanvas*& canvas, const int target_fps)
{
    if (post_processor_)
        post_processor_->apply_effects(canvas);

    apply_scheduled_brightness();
    // Some scenes prime with black. Bound retries so a deliberately dark
    // scene cannot trigger full-frame reads indefinitely or mute fixed mode.
    if (wake_attempts_ > 0) {
        if (fade(canvas, true)) wake_attempts_ = 0;
        else if (--wake_attempts_ == 0) Halo::Service::instance().set_power_gain(255);
    }
    LiveFrame::SnapshotStore::instance().capture_if_requested(canvas, matrix_->width(), matrix_->height());
    Halo::Service::instance().offer(canvas, matrix_->width(), matrix_->height());

    FrameCanvas* const shown = canvas;
    canvas = matrix_->SwapOnVSync(canvas, 1);
    visible_ = shown;
    presenter_->present();
    Diagnostics::RuntimeDiagnostics::instance().record_presentation(target_fps);
}

void FrameSink::apply_scheduled_brightness()
{
    if (!brightness_provider_)
        return;
    const auto now_ms = time_source_->now_ms();
    if (now_ms < next_brightness_check_ms_)
        return;
    next_brightness_check_ms_ = now_ms + 1000;

    const auto desired = brightness_provider_();
    if (!desired.has_value()) {
        // Schedule switched off: restore the brightness the matrix had before we took over (--led-brightness).
        if (brightness_takeover_ && brightness_takeover_->restore_to > 0) {
            matrix_->SetBrightness(static_cast<uint8_t>(brightness_takeover_->restore_to));
            spdlog::debug("Brightness schedule disabled, restored {}%", brightness_takeover_->restore_to);
        }
        brightness_takeover_.reset();
        return;
    }
    const int brightness = std::clamp(*desired, 1, 100);
    if (brightness_takeover_ && brightness == brightness_takeover_->applied)
        return;
    if (!brightness_takeover_)
        brightness_takeover_ = BrightnessTakeover{.applied = 0, .restore_to = matrix_->brightness()};

    matrix_->SetBrightness(static_cast<uint8_t>(brightness));
    brightness_takeover_->applied = brightness;
    spdlog::debug("Scheduled brightness set to {}%", brightness);
}

// Freeze the composed image once. Even swap counts return the original front
// buffer to the panel and keep the scratch buffer out of the scene's pool.
bool FrameSink::fade(FrameCanvas* source, bool rising)
{
    using namespace std::chrono;
    const int w = matrix_->width(), h = matrix_->height();
    std::vector<uint8_t> rgb(size_t(w) * h * 3);
    source->GetRGB(0, 0, w, h, rgb.data());
    if (std::ranges::all_of(rgb, [](auto v) { return v == 0; }))
        return false;
    if (!scratch_) scratch_ = matrix_->CreateFrameCanvas();
    auto& halo = Halo::Service::instance();
    if (rising) halo.offer(source, w, h);
    auto pixels = rgb;
    const auto start = steady_clock::now();
    const int steps = rising ? 18 : 12;
    for (int step = 1; step <= steps; ++step) {
        const float t = float(step) / steps;
        const float eased = t * t * (3 - 2 * t);
        const int gain = int(255 * (rising ? eased : 1 - eased) + 0.5f);
        std::transform(rgb.begin(), rgb.end(), pixels.begin(), [gain](int c) { return (c * gain + 127) / 255; });
        scratch_->SetRGB(0, 0, w, h, pixels.data());
        LiveFrame::SnapshotStore::instance().capture_if_requested(scratch_, w, h);
        halo.set_power_gain(gain);
        scratch_ = matrix_->SwapOnVSync(scratch_, 1);
        presenter_->present();
        std::this_thread::sleep_until(start + milliseconds(25 * step));
    }
    return true;
}

void FrameSink::fade_out()
{
    if (visible_) fade(visible_, false);
    visible_ = nullptr;
    Halo::Service::instance().set_power_gain(0);
    Halo::Service::instance().submit_black();
    arm_wake();
}
