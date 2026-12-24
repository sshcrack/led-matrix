#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "network.h"
#include "tracker.h"

namespace Presence {

/// Looks for the registered phones on its own thread and tells the daemon when the last one
/// left and the first one came back. Idle (no thread wake-ups, no traffic) unless enabled.
class Service {
public:
    struct Timing {
        std::chrono::milliseconds home{60'000};  ///< Between looks while somebody is home
        std::chrono::milliseconds away{5'000};   ///< While waiting for the first one to return
    };

    /// `nobody_home(true|false)` runs on the service's thread, or on the caller's for
    /// update_settings() and stop(). It is only called on changes. `history_file` may be empty.
    Service(std::unique_ptr<Network> network, std::function<void(bool)> nobody_home, std::string history_file, Timing timing);
    Service(std::unique_ptr<Network> network, std::function<void(bool)> nobody_home, std::string history_file);
    ~Service();

    void start(const Settings& settings);
    void stop();
    void update_settings(const Settings& settings);
    /// Lists the devices in the network in the background; see status()["devices"].
    void request_scan();
    /// `client_ip` is the address of the browser asking, to offer "this phone".
    [[nodiscard]] nlohmann::json status(const std::string& client_ip);

private:
    void run();
    bool wait(std::chrono::milliseconds duration);
    /// Tells the daemon if the answer changed. Needs mutex_ held through `lock`.
    void announce(std::unique_lock<std::mutex>& lock);
    void load_history();
    void save_history(const nlohmann::json& history) const;

    std::unique_ptr<Network> network_;
    std::function<void(bool)> nobody_home_;
    const std::string history_file_;
    const Timing timing_;

    std::mutex announce_mutex_;  ///< Keeps announcements in order; taken before mutex_
    std::mutex mutex_;
    std::condition_variable cv_;
    Settings settings_;
    Tracker tracker_;
    bool stop_ = true;
    bool changed_ = false;  ///< Settings changed or a scan was requested: do not sit out the pause
    bool scan_wanted_ = false;
    bool scanning_ = false;
    bool announced_ = false;
    std::optional<bool> network_ok_;
    std::vector<Device> devices_;
    std::thread thread_;
};

}  // namespace Presence
