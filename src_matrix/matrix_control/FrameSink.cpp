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

void FrameSink::present(FrameCanvas*& canvas, const int target_fps, const Halo::Painter& halo)
{
    if (post_processor_)
        post_processor_->apply_effects(canvas);

    apply_scheduled_brightness(canvas);
    visible_ = canvas;
    if (warmth_ > 0) {
        // Keep the untinted composition for held-frame transitions. Rotate one
        // extra matrix-owned buffer so the next blend cannot apply warmth twice.
        if (!spare_)
            spare_ = matrix_->CreateFrameCanvas();
        const int w = matrix_->width(), h = matrix_->height();
        rgb_.resize(static_cast<size_t>(w) * h * 3);
        canvas->GetRGB(0, 0, w, h, rgb_.data());
        const int green = 1000 - 2 * warmth_;
        const int blue = 1000 - 5 * warmth_;
        for (size_t i = 0; i < rgb_.size(); i += 3) {
            rgb_[i + 1] = static_cast<uint8_t>((rgb_[i + 1] * green + 500) / 1000);
            rgb_[i + 2] = static_cast<uint8_t>((rgb_[i + 2] * blue + 500) / 1000);
        }
        spare_->SetRGB(0, 0, w, h, rgb_.data());
        std::swap(canvas, spare_);
    }
    // Some scenes prime with black. Bound retries so a deliberately dark
    // scene cannot trigger full-frame reads indefinitely or mute fixed mode.
    if (wake_attempts_ > 0) {
        if (fade(canvas, true, halo))
            wake_attempts_ = 0;
        else if (--wake_attempts_ == 0)
            Halo::Service::instance().set_power_gain(255);
    }
    LiveFrame::SnapshotStore::instance().capture_if_requested(canvas, matrix_->width(), matrix_->height());
    offer_halo(canvas, halo);

    shown_ = canvas;
    canvas = matrix_->SwapOnVSync(canvas, 1);
    presenter_->present();
    Diagnostics::RuntimeDiagnostics::instance().record_presentation(target_fps);
}

void FrameSink::offer_halo(FrameCanvas* canvas, const Halo::Painter& halo)
{
    // The edge colours already carry the night warmth; the scene's own light gets it here.
    const auto channel = [this](int per_mille) { return static_cast<std::uint8_t>(255 * (1000 - per_mille * warmth_) / 1000); };
    Halo::Service::instance().offer(canvas, matrix_->width(), matrix_->height(), halo, {255, channel(2), channel(5)});
}

void FrameSink::apply_scheduled_brightness(FrameCanvas* canvas)
{
    if (!brightness_provider_)
        return;
    const auto now_ms = time_source_->now_ms();
    if (now_ms < next_brightness_check_ms_)
        return;
    next_brightness_check_ms_ = now_ms + 1000;

    // GPIO bitplanes encode brightness at draw time. Decode the first frame
    // with its old setting and re-encode it only when the level changes, so
    // a wake fade never ends with a frame at the startup brightness.
    const auto set_level = [&](int level) {
        if (matrix_->brightness() == level)
            return;
        const int w = matrix_->width(), h = matrix_->height();
        rgb_.resize(static_cast<size_t>(w) * h * 3);
        canvas->GetRGB(0, 0, w, h, rgb_.data());
        matrix_->SetBrightness(static_cast<uint8_t>(level));
        canvas->SetRGB(0, 0, w, h, rgb_.data());
    };
    const auto desired = brightness_provider_();
    warmth_ = desired.warmth;
    if (desired.brightness < 0) {
        // Schedule switched off: restore the brightness the matrix had before we took over (--led-brightness).
        if (brightness_takeover_ && brightness_takeover_->restore_to > 0) {
            set_level(brightness_takeover_->restore_to);
            spdlog::debug("Brightness schedule disabled, restored {}%", brightness_takeover_->restore_to);
        }
        brightness_takeover_.reset();
        return;
    }
    const int brightness = std::clamp(desired.brightness, 1, 100);
    if (brightness_takeover_ && brightness == brightness_takeover_->applied)
        return;
    if (!brightness_takeover_)
        brightness_takeover_ = BrightnessTakeover{.applied = 0, .restore_to = matrix_->brightness()};

    set_level(brightness);
    brightness_takeover_->applied = brightness;
    spdlog::debug("Scheduled brightness set to {}%", brightness);
}

// Freeze the composed image once. Even swap counts return the original front
// buffer to the panel and keep the scratch buffer out of the scene's pool.
bool FrameSink::fade(FrameCanvas* source, bool rising, const Halo::Painter& halo_layer)
{
    using namespace std::chrono;
    const int w = matrix_->width(), h = matrix_->height();
    std::vector<uint8_t> rgb(size_t(w) * h * 3);
    source->GetRGB(0, 0, w, h, rgb.data());
    if (std::ranges::all_of(rgb, [](auto v) { return v == 0; }))
        return false;
    if (!scratch_)
        scratch_ = matrix_->CreateFrameCanvas();
    auto& halo = Halo::Service::instance();
    if (rising)
        offer_halo(source, halo_layer);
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
    if (shown_)
        fade(shown_, false);
    shown_ = nullptr;
    visible_ = nullptr;
    Halo::Service::instance().set_power_gain(0);
    Halo::Service::instance().submit_black();
    arm_wake();
}
