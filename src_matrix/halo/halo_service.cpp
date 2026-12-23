#include "halo_service.h"

#include <fcntl.h>
#include <fmt/format.h>
#include <spdlog/spdlog.h>
#include <termios.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <fstream>

#include "led-matrix.h"
#include "mini_uart.h"
#include "shared/matrix/remote_render.h"

namespace Halo {

namespace {
constexpr auto kTick = std::chrono::milliseconds(66);  // ~15 frames/s
constexpr auto kIdle = std::chrono::milliseconds(1000);
constexpr auto kAlignmentTime = std::chrono::seconds(20);
constexpr auto kReopenDelay = std::chrono::seconds(10);
// "off" frames after the halo is switched off, so the firmware fades out at
// once instead of waiting for its failsafe timeout.
constexpr int kOffFrames = 20;

// Opens a serial port write-only. Refuses names outside is_allowed_device() and
// anything that is not a tty: preopen() runs as root, so a bad setting must never
// make the daemon write frames into a regular file.
int open_uart(const std::string& device, int& error)
{
    if (!is_allowed_device(device)) {
        error = EPERM;
        return -1;
    }
    const int fd = ::open(device.c_str(), O_WRONLY | O_NOCTTY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) {
        error = errno;
        return -1;
    }
    termios tio{};
    if (!::isatty(fd) || tcgetattr(fd, &tio) != 0) {
        ::close(fd);
        error = ENOTTY;
        return -1;
    }
    cfmakeraw(&tio);
    cfsetospeed(&tio, B115200);
    cfsetispeed(&tio, B115200);
    tio.c_cflag |= CLOCAL | CREAD;
    tio.c_cflag &= ~static_cast<tcflag_t>(CRTSCTS);
    tcsetattr(fd, TCSANOW, &tio);
    return fd;
}
}  // namespace

Service& Service::instance()
{
    static Service service;
    return service;
}

void Service::preopen(const std::string& config_file)
{
    std::string device = Settings{}.device;
    bool enabled = false;
    try {
        std::ifstream in(config_file);
        if (in) {
            const auto j = nlohmann::json::parse(in, nullptr, false);
            if (j.is_object() && j.contains("halo") && j["halo"].is_object()) {
                const auto& halo = j["halo"];
                if (halo.contains("device") && halo["device"].is_string())
                    device = halo["device"].get<std::string>();
                enabled = halo.contains("enabled") && halo["enabled"].is_boolean() && halo["enabled"].get<bool>();
            }
        }
    }
    catch (...) {
    }
    // An open UART costs CPU even when nothing is sent: on a 64-row panel GPIO15
    // (the UART's RX) is the E address line, so the receiver sees a break every
    // character (~12k interrupts/s on a Pi 3B). The halo only transmits, so the
    // mini UART's receiver is switched off while we are still root (it stays off
    // until reboot, so enabling the halo later is covered too), and the UART is
    // only held while the halo is on.
    if (is_allowed_device(device))
        if (const auto line = disable_mini_uart_receiver(device); !line.empty())
            spdlog::info("{}", line);
    if (!enabled)
        return;
    int error = 0;
    const int fd = open_uart(device, error);
    if (fd < 0) {
        spdlog::info("Halo: no UART at {} ({}), halo output stays off until it exists", device, std::strerror(error));
        return;
    }
    preopened_fd_ = fd;
    preopened_device_ = device;
    spdlog::info("Halo: opened {} before the privilege drop", device);
}

void Service::start(const Settings& settings)
{
    std::lock_guard lock(mutex_);
    if (thread_.joinable())
        return;
    settings_ = settings;
    test_until_ = {};
    stop_ = false;
    next_open_try_ = {};
    off_frames_left_ = 0;
    mixer_.reset();
    if (preopened_fd_ >= 0) {
        fd_ = preopened_fd_;
        fd_device_ = preopened_device_;
        preopened_fd_ = -1;
    }
    thread_ = std::thread([this] { run(); });
}

void Service::stop()
{
    {
        std::lock_guard lock(mutex_);
        if (!thread_.joinable())
            return;
        stop_ = true;
    }
    cv_.notify_all();
    thread_.join();
    sample_wanted_ = false;
    set_layer_wanted(false);
    if (preopened_fd_ >= 0) {
        ::close(preopened_fd_);
        preopened_fd_ = -1;
    }
}

void Service::update_settings(const Settings& settings)
{
    {
        std::lock_guard lock(mutex_);
        settings_ = settings;
    }
    cv_.notify_all();
}

void Service::test_alignment(Alignment alignment)
{
    {
        std::lock_guard lock(mutex_);
        alignment_ = alignment;
        test_until_ = alignment.led_count > 0 ? std::chrono::steady_clock::now() + kAlignmentTime : std::chrono::steady_clock::time_point{};
    }
    cv_.notify_all();
}

nlohmann::json Service::status()
{
    nlohmann::json j;
    {
        std::lock_guard lock(mutex_);
        j["settings"] = settings_;
        const bool active = std::chrono::steady_clock::now() < test_until_;
        j["test_active"] = active;
        j["test_first_led"] = active ? alignment_.first_led : -1;
        j["test_step"] = active ? nlohmann::json(alignment_.step) : nlohmann::json(nullptr);
    }
    {
        std::lock_guard lock(status_mutex_);
        j["error"] = last_error_.empty() ? nlohmann::json(nullptr) : nlohmann::json(last_error_);
        auto colors = nlohmann::json::array();
        for (const auto& c : sent_colors_) colors.push_back(fmt::format("#{:02x}{:02x}{:02x}", c.r, c.g, c.b));
        j["last_frame"] = {{"brightness", sent_brightness_}, {"colors", std::move(colors)}};
    }
    j["frames_sent"] = frames_sent_.load();
    j["device_open"] = running_open_.load();
    j["scene_lights_active"] = layer_lit_.load();
    return j;
}

void Service::set_layer_wanted(bool wanted)
{
    if (layer_wanted_.exchange(wanted) != wanted)
        RemoteRender::set_halo_layer_wanted(wanted);  // a desktop-rendered scene sends its layer along
}

void Service::submit_zones(const Zones& zones, const Layer& layer)
{
    std::lock_guard lock(zones_mutex_);
    latest_ = zones;
    latest_layer_ = layer;
    sample_wanted_.store(false, std::memory_order_relaxed);
}

void Service::submit_black()
{
    submit_zones(Zones{});
}

void Service::sample(rgb_matrix::FrameCanvas* canvas, int width, int height, const Painter& layer, Rgb tint)
{
    if (!canvas)
        return;
    int columns, depth;
    {
        std::lock_guard lock(mutex_);
        columns = settings_.sample_columns;
        depth = settings_.sample_depth;
    }
    const auto zones = sample_zones(
        width, height,
        [canvas](int x, int y) {
            Rgb c;
            canvas->GetPixel(x, y, &c.r, &c.g, &c.b);
            return c;
        },
        columns, depth);
    Layer light;
    if (layer && layer_wanted()) {
        try {
            layer(light);
            light.filter(to_light(tint));
        }
        catch (const std::exception& e) {
            spdlog::debug("Halo: scene layer failed: {}", e.what());
            light.clear();
        }
    }
    submit_zones(zones, light);
}

void Service::note_error(const std::string& message, bool warn)
{
    {
        std::lock_guard lock(status_mutex_);
        if (last_error_ == message)
            return;
        last_error_ = message;
    }
    if (warn)
        spdlog::warn("Halo: {}", message);
    else
        spdlog::info("Halo: {}", message);
}

void Service::close_fd()
{
    if (fd_ >= 0)
        ::close(fd_);
    fd_ = -1;
    running_open_ = false;
}

void Service::ensure_open(const std::string& device)
{
    if (fd_ >= 0 && fd_device_ != device) {
        close_fd();
        next_open_try_ = {};
    }
    if (fd_ >= 0) {
        running_open_ = true;
        return;
    }
    const auto now = std::chrono::steady_clock::now();
    if (now < next_open_try_)
        return;
    next_open_try_ = now + kReopenDelay;
    int error = 0;
    fd_ = open_uart(device, error);
    if (fd_ < 0) {
        // ENOENT is the normal state on the emulator and dev machines.
        note_error(std::string(error == ENOENT ? "no UART device " : "cannot open ") + device + ": " + std::strerror(error),
                   error != ENOENT);
        return;
    }
    fd_device_ = device;
    running_open_ = true;
    {
        std::lock_guard lock(status_mutex_);
        last_error_.clear();
    }
    spdlog::info("Halo: sending to {}", device);
}

void Service::send(std::uint8_t brightness, int led_count, std::span<const Rgb> zones)
{
    if (fd_ < 0)
        return;
    std::uint8_t rgb[3 * kMaxZones];
    for (size_t i = 0; i < zones.size(); ++i) {
        rgb[3 * i] = zones[i].r;
        rgb[3 * i + 1] = zones[i].g;
        rgb[3 * i + 2] = zones[i].b;
    }
    std::uint8_t buf[kMaxFrameBytes];
    const size_t n = encode(buf, brightness, static_cast<std::uint8_t>(led_count), static_cast<std::uint8_t>(zones.size()), rgb);
    if (n == 0 || !write_frame(buf, n))
        return;
    std::lock_guard lock(status_mutex_);
    sent_brightness_ = brightness;
    sent_colors_.assign(zones.begin(), zones.end());
}

void Service::send_lights(std::uint8_t brightness, int led_count, std::span<const Light> lights)
{
    const int count = static_cast<int>(lights.size());
    std::vector<Rgb> linear;
    std::uint8_t rgb[3 * kMaxColors];
    for (int i = 0; i < count; ++i) {
        const Light light = lights[i];
        const Rgb c = to_bytes(light, true);
        rgb[3 * i] = c.r;
        rgb[3 * i + 1] = c.g;
        rgb[3 * i + 2] = c.b;
        linear.push_back(to_bytes(light, false));
    }
    // The firmware may update the strip until 10 ms before the next frame (margin for a
    // sender that wakes up early). The fade spans that time, so the strip moves evenly.
    const int wire_ms = (kMaxFrameBytes2 - 3 * (kMaxColors - count)) * 10 * 1000 / static_cast<int>(kBaud) + 1;
    const auto quiet = static_cast<std::uint8_t>(kTick.count() - wire_ms - 10);
    std::uint8_t buf[kMaxFrameBytes2];
    const size_t n = encode_colors(buf, brightness, static_cast<std::uint8_t>(led_count), static_cast<std::uint8_t>(count), kSquareRoot,
                                   static_cast<std::uint8_t>(quiet / 10), quiet, rgb);
    if (n == 0 || !write_frame(buf, n))
        return;
    std::lock_guard lock(status_mutex_);
    sent_brightness_ = brightness;
    sent_colors_ = std::move(linear);
}

void Service::send_test(const Alignment& alignment, int protocol)
{
    constexpr std::uint8_t kTestBrightness = 80;
    const int count = protocol < 2 ? kMaxZones : std::min<int>(alignment.led_count, kMaxColors);
    std::vector<Rgb> colors;
    for (int i = 0; i < count; ++i)
        colors.push_back(
            test_color(alignment.step, i, count, alignment.led_count, std::max(0, alignment.first_led), alignment.reverse, test_tick_));
    ++test_tick_;
    if (protocol < 2) {
        send(kTestBrightness, alignment.led_count, colors);
        return;
    }
    std::vector<Light> lights;
    for (const Rgb c : colors) lights.push_back({c.r / 255.f, c.g / 255.f, c.b / 255.f});
    send_lights(kTestBrightness, alignment.led_count, lights);
}

bool Service::write_frame(const std::uint8_t* data, size_t size)
{
    if (fd_ < 0)
        return false;
    const ssize_t written = ::write(fd_, data, size);
    if (written == static_cast<ssize_t>(size)) {
        ++frames_sent_;
        return true;
    }
    if (written < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))
        return false;  // the UART queue is full: drop this frame, the next one follows
    note_error(std::string("UART write failed: ") + (written < 0 ? std::strerror(errno) : "short write"), true);
    close_fd();
    return false;
}

std::string Service::show_firmware_status()
{
    std::lock_guard lock(mutex_);
    if (!settings_.enabled || settings_.protocol < 2)
        return "The halo must be on and set to protocol 2";
    status_requests_ = 3;  // repeated in case one is lost
    return {};
}

void Service::tick()
{
    Settings s;
    Alignment alignment;
    {
        std::lock_guard lock(mutex_);
        s = settings_;
        if (std::chrono::steady_clock::now() < test_until_)
            alignment = alignment_;
    }
    set_layer_wanted(alignment.led_count == 0 && s.enabled && s.mode == "match" && s.scene_lights);
    if (!layer_wanted())
        layer_lit_ = false;
    if (alignment.led_count > 0) {
        sample_wanted_ = false;
        off_frames_left_ = kOffFrames;
        if (alignment.step != TestStep::markers) {
            ensure_open(s.device);
            send_test(alignment, alignment.protocol ? alignment.protocol : s.protocol);
            return;
        }
        std::array<Rgb, kMaxZones> markers{};
        markers.front() = {255, 255, 255};
        if (alignment.led_count > 1) {
            // Put the green anchor near LED 1 even for short strips.
            const auto next = std::max(1, (kMaxZones + alignment.led_count / 2) / alignment.led_count);
            markers[next] = {0, 255, 0};
        }
        if (alignment.first_led >= 0) {
            // LED 0 is physically fixed. Move the blue top-left reference along the
            // strip as its draft position changes, using the same orientation as match mode.
            markers.front() = {255, 0, 0};
            const int corner = (alignment.reverse ? alignment.first_led : alignment.led_count - alignment.first_led) % alignment.led_count;
            const int phase = corner * kMaxZones;
            const int anchor = phase / alignment.led_count;
            const int blend = 255 * (phase % alignment.led_count) / alignment.led_count;
            markers[anchor].b = static_cast<std::uint8_t>(255 - blend);
            markers[(anchor + 1) % kMaxZones].b = static_cast<std::uint8_t>(blend);
        }
        ensure_open(s.device);
        send(40, alignment.led_count, markers);
        return;
    }
    if (!s.enabled) {
        sample_wanted_ = false;
        mixer_.reset();
        if (off_frames_left_ > 0) {
            --off_frames_left_;
            ensure_open(s.device);
            send(0, s.led_count, Zones{});
        }
        else if (fd_ >= 0) {
            close_fd();  // see preopen(): an open UART is not free
            next_open_try_ = {};
            spdlog::info("Halo: released {}", fd_device_);
        }
        return;
    }
    off_frames_left_ = kOffFrames;
    ensure_open(s.device);

    const auto brightness = static_cast<std::uint8_t>((s.brightness * power_gain_.load(std::memory_order_relaxed) + 50) / 100);
    const bool fixed = s.mode == "fixed";
    Light fixed_light;
    StripLayout layout;
    if (fixed) {
        sample_wanted_ = false;
        mixer_.reset();
        Rgb c;
        parse_color(s.color, c.r, c.g, c.b);
        fixed_light = to_light(c);
    }
    else {
        Zones latest;
        Layer layer;
        {
            std::lock_guard lock(zones_mutex_);
            latest = latest_;
            if (s.scene_lights)
                layer = latest_layer_;
        }
        mixer_.step(latest, layer, s.boost);
        layer_lit_ = mixer_.layer_lit();
        layout = s.first_led >= 0 ? layout_from_slot(s.first_led, s.led_count, s.reverse)
                                  : layout_from_rotation(s.rotation, s.reverse, s.start_between_zones);
        sample_wanted_.store(true, std::memory_order_relaxed);  // ask for a fresh sample before the next tick
    }
    const auto light_at = [&](int index, int count) { return fixed ? fixed_light : mixer_.at(layout, index, count); };
    if (s.protocol < 2) {
        Zones colors;
        for (int i = 0; i < kEdgeZones; ++i) colors[i] = to_bytes(light_at(i, kEdgeZones), false);
        send(brightness, s.led_count, colors);
        return;
    }
    if (status_requests_ > 0) {
        --status_requests_;
        std::uint8_t request[kMaxFrameBytes2];
        write_frame(request, encode_status(request));  // before the colours, never in their quiet time
    }
    // One colour per LED, or evenly spaced ones on a strip longer than a frame can carry.
    std::vector<Light> strip(std::min<int>(s.led_count, kMaxColors));
    for (int i = 0; i < static_cast<int>(strip.size()); ++i) strip[i] = light_at(i, static_cast<int>(strip.size()));
    send_lights(brightness, s.led_count, strip);
}

void Service::run()
{
    std::unique_lock lock(mutex_);
    while (!stop_) {
        const bool busy = settings_.enabled || off_frames_left_ > 0 || std::chrono::steady_clock::now() < test_until_;
        lock.unlock();
        tick();
        lock.lock();
        if (stop_)
            break;
        cv_.wait_for(lock, busy ? kTick : kIdle);
    }
    // Tell the firmware to fade out right away, then release the device.
    const Settings s = settings_;
    lock.unlock();
    send(0, s.led_count, Zones{});
    close_fd();
}

}  // namespace Halo
