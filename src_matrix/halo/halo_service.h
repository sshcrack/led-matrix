#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <nlohmann/json.hpp>
#include <span>
#include <string>
#include <thread>
#include <vector>

#include "shared/matrix/halo/layer.h"
#include "shared/matrix/halo/protocol.h"
#include "shared/matrix/halo/sampler.h"
#include "shared/matrix/halo/settings.h"

namespace rgb_matrix {
class FrameCanvas;
}

namespace Halo {
NLOHMANN_JSON_SERIALIZE_ENUM(TestStep, {{TestStep::markers, "markers"},
                                        {TestStep::count, "count"},
                                        {TestStep::start, "start"},
                                        {TestStep::direction, "direction"},
                                        {TestStep::sides, "sides"}})

/// Drives the rear halo light: sends checksummed colour frames to the Pro
/// Micro over a UART at ~15 Hz (also the firmware's heartbeat).
///
/// "match" mode costs nothing in the render path unless it is active: the
/// render thread only does one relaxed atomic load per presented frame, and
/// reads a few edge pixels of the *already composed* canvas (no /live_frame
/// capture involved) when the sender thread asked for a new sample, at most
/// once per send tick.
class Service {
public:
    static Service& instance();

    /// Opens the UART before the matrix drops root: the library's privilege
    /// drop (setresgid/setresuid, no initgroups) leaves the process without
    /// the `dialout` group, so /dev/serial0 could not be opened afterwards.
    /// Reads "halo.device" from the config file, defaulting to /dev/serial0.
    /// Silently does nothing when the device does not exist.
    void preopen(const std::string& config_file);

    void start(const Settings& settings);
    void stop();
    void update_settings(const Settings& settings);
    struct Alignment {
        int led_count = 0;
        int first_led = -1;
        bool reverse = false;
        TestStep step = TestStep::markers;
        int protocol = 0;  ///< 0 uses the saved one
    };
    /// Temporarily show a setup pattern. A count of zero ends the test.
    void test_alignment(Alignment alignment);
    /// Asks the firmware to show its status on the strip. Returns a reason when it cannot.
    std::string show_firmware_status();
    [[nodiscard]] nlohmann::json status();

    /// Render-thread hook, called with the composed canvas about to be shown. `layer` paints
    /// the light the shown scene adds, if any; a frame offered without one has none, so a
    /// layer never outlives its scene. `tint` is the display's own white (night warmth).
    void offer(rgb_matrix::FrameCanvas* canvas, int width, int height, const Painter& layer = {}, Rgb tint = {255, 255, 255})
    {
        if (sample_wanted_.load(std::memory_order_relaxed))
            sample(canvas, width, height, layer, tint);
    }
    /// Whether scene layers are shown right now ("match" mode, not switched off, no setup test).
    [[nodiscard]] bool layer_wanted() const { return layer_wanted_.load(std::memory_order_relaxed); }
    /// The display is blanked (matrix turned off): match mode follows to black.
    void submit_black();
    // Display lifecycle only. Alignment tests deliberately bypass the envelope.
    void set_power_gain(int gain) { power_gain_.store(std::clamp(gain, 0, 255), std::memory_order_relaxed); }
    /// Latest edge colours and scene layer; also what offer() stores. Public for tests.
    void submit_zones(const Zones& zones, const Layer& layer = {});

private:
    Service() = default;
    void sample(rgb_matrix::FrameCanvas* canvas, int width, int height, const Painter& layer, Rgb tint);
    void set_layer_wanted(bool wanted);
    void run();
    void tick();
    void ensure_open(const std::string& device);
    void close_fd();
    void send(std::uint8_t brightness, int led_count, std::span<const Rgb> zones);
    /// Version 2 frame with evenly spaced colours along the strip, at most kMaxColors.
    void send_lights(std::uint8_t brightness, int led_count, std::span<const Light> lights);
    void send_test(const Alignment& alignment, int protocol);
    /// Writes one frame. False when it was not sent.
    bool write_frame(const std::uint8_t* data, size_t size);
    void note_error(const std::string& message, bool warn);

    std::mutex mutex_;
    std::condition_variable cv_;
    Settings settings_;
    Alignment alignment_;
    std::chrono::steady_clock::time_point test_until_{};
    bool stop_ = true;
    std::thread thread_;

    std::atomic<bool> sample_wanted_{false};
    std::mutex zones_mutex_;
    Zones latest_{};
    Layer latest_layer_{};
    std::atomic<bool> layer_wanted_{false};

    // Used by the sender thread (and start/stop around it).
    int fd_ = -1;
    std::string fd_device_;
    std::chrono::steady_clock::time_point next_open_try_{};
    int off_frames_left_ = 0;
    unsigned test_tick_ = 0;
    std::atomic<int> status_requests_{0};
    std::atomic<int> power_gain_{255};
    MatchMixer mixer_;
    std::atomic<bool> layer_lit_{false};

    int preopened_fd_ = -1;
    std::string preopened_device_;

    std::atomic<std::uint64_t> frames_sent_{0};
    std::atomic<bool> running_open_{false};
    std::mutex status_mutex_;
    std::string last_error_;
    // What the last frame carried, for GET /halo.
    std::uint8_t sent_brightness_ = 0;
    std::vector<Rgb> sent_colors_;
};

}  // namespace Halo
