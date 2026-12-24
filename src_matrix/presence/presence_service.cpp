#include "presence_service.h"

#include <spdlog/spdlog.h>

#include <ctime>
#include <filesystem>
#include <fstream>
#include <utility>

namespace Presence {
namespace {
std::int64_t wall_now()
{
    return static_cast<std::int64_t>(std::time(nullptr));
}

nlohmann::json device_json(const Device& device)
{
    return {{"mac", device.mac}, {"ip", device.ip}, {"name", device.name}};
}
}  // namespace

Service::Service(std::unique_ptr<Network> network, std::function<void(bool)> nobody_home, std::string history_file, Timing timing)
    : network_(std::move(network)), nobody_home_(std::move(nobody_home)), history_file_(std::move(history_file)), timing_(timing)
{
}

Service::Service(std::unique_ptr<Network> network, std::function<void(bool)> nobody_home, std::string history_file)
    : Service(std::move(network), std::move(nobody_home), std::move(history_file), Timing{})
{
}

Service::~Service()
{
    stop();
}

void Service::start(const Settings& settings)
{
    std::lock_guard lock(mutex_);
    if (!stop_)
        return;
    stop_ = false;
    settings_ = settings;
    load_history();
    thread_ = std::thread([this] { run(); });
}

void Service::stop()
{
    {
        std::lock_guard lock(mutex_);
        stop_ = true;
    }
    cv_.notify_all();
    if (thread_.joinable())
        thread_.join();
}

void Service::update_settings(const Settings& settings)
{
    std::lock_guard order(announce_mutex_);
    std::unique_lock lock(mutex_);
    // Absence measured for other phones, or while nobody asked, does not carry over.
    if (settings.phones != settings_.phones || settings.enabled != settings_.enabled)
        tracker_.restart();
    settings_ = settings;
    changed_ = true;
    cv_.notify_all();
    announce(lock);
}

void Service::request_scan()
{
    std::lock_guard lock(mutex_);
    scan_wanted_ = changed_ = scanning_ = true;
    cv_.notify_all();
}

bool Service::wait(std::chrono::milliseconds duration)
{
    std::unique_lock lock(mutex_);
    return !cv_.wait_for(lock, duration, [this] { return stop_; });
}

void Service::announce(std::unique_lock<std::mutex>& lock)
{
    const bool guests = settings_.guests_until > wall_now();
    const bool nobody = settings_.enabled && settings_.control && !guests && tracker_.away();
    if (nobody == announced_)
        return;
    announced_ = nobody;
    lock.unlock();
    spdlog::info(nobody ? "Nobody is home: turning the panel off" : "Somebody is home: the panel may be on again");
    if (nobody_home_)
        nobody_home_(nobody);
    lock.lock();
}

void Service::run()
{
    const Wait wait_for = [this](std::chrono::milliseconds duration) { return wait(duration); };
    std::unique_lock lock(mutex_);
    while (!stop_) {
        if (std::exchange(scan_wanted_, false)) {
            lock.unlock();
            auto devices = network_->scan(wait_for);
            lock.lock();
            devices_ = std::move(devices);
            scanning_ = scan_wanted_;
        }
        if (!settings_.enabled || settings_.phones.empty()) {
            network_ok_.reset();
            cv_.wait(lock, [this] { return stop_ || changed_; });
            changed_ = false;
            continue;
        }

        const Settings looked_for = settings_;
        const bool away = tracker_.away();
        lock.unlock();
        const Round round = network_->look(looked_for.phones, away, wait_for);
        // Held while announcing so that a settings change cannot overtake this result.
        std::unique_lock order(announce_mutex_);
        lock.lock();
        if (stop_)
            break;
        // The answer is for phones that are no longer the ones asked about.
        if (settings_.phones == looked_for.phones && settings_.enabled) {
            tracker_.feed(round, settings_, Tracker::Clock::now(), wall_now());
            network_ok_ = round.network_ok;
            announce(lock);
            if (tracker_.take_history_changed()) {
                const auto history = tracker_.save_history();
                lock.unlock();
                save_history(history);
                lock.lock();
            }
        }
        order.unlock();
        cv_.wait_for(lock, tracker_.away() ? timing_.away : timing_.home, [this] { return stop_ || changed_; });
        changed_ = false;
    }
}

nlohmann::json Service::status(const std::string& client_ip)
{
    const auto client = network_->device_at(client_ip);
    std::lock_guard lock(mutex_);
    const auto now = wall_now();
    auto phones = nlohmann::json::array();
    for (const auto& phone : settings_.phones) {
        nlohmann::json entry{{"mac", phone.mac}, {"name", phone.name}, {"visible", false}, {"last_seen", nullptr}, {"since", nullptr}};
        entry["gaps"] = nlohmann::json::array();
        if (const auto found = tracker_.history().find(phone.mac); found != tracker_.history().end()) {
            const auto& history = found->second;
            entry["visible"] = history.visible;
            entry["since"] = history.since;
            if (history.last_seen)
                entry["last_seen"] = *history.last_seen;
            for (const auto& gap : history.gaps) entry["gaps"].push_back({{"from", gap.from}, {"to", gap.to}});
        }
        phones.push_back(std::move(entry));
    }
    auto devices = nlohmann::json::array();
    for (const auto& device : devices_) devices.push_back(device_json(device));
    return {{"enabled", settings_.enabled},
            {"control", settings_.control},
            {"away_minutes", settings_.away_minutes},
            {"guests_until", settings_.guests_until > now ? nlohmann::json(settings_.guests_until) : nlohmann::json(nullptr)},
            {"phones", std::move(phones)},
            {"nobody_home", tracker_.away()},
            {"absent_seconds", tracker_.absent_for().count()},
            {"network_ok", network_ok_ ? nlohmann::json(*network_ok_) : nlohmann::json(nullptr)},
            {"scanning", scanning_},
            {"devices", std::move(devices)},
            {"this_device", client ? device_json(*client) : nlohmann::json(nullptr)}};
}

void Service::load_history()
{
    if (history_file_.empty())
        return;
    std::ifstream in(history_file_);
    if (in)
        tracker_.load_history(nlohmann::json::parse(in, nullptr, false));
}

void Service::save_history(const nlohmann::json& history) const
{
    if (history_file_.empty())
        return;
    const std::string temporary = history_file_ + ".tmp";
    {
        std::ofstream out(temporary, std::ios::trunc);
        out << history.dump();
        if (!out.flush()) {
            spdlog::warn("Could not save the home detection history");
            return;
        }
    }
    std::error_code error;
    std::filesystem::rename(temporary, history_file_, error);
    if (error)
        spdlog::warn("Could not save the home detection history: {}", error.message());
}

}  // namespace Presence
