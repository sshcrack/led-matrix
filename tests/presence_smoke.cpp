// Home detection: reading the kernel's network tables, the home/away decision, the
// service with a scripted network, and how it combines with the power switch.
#include <spdlog/spdlog.h>

#include <atomic>
#include <chrono>
#include <filesystem>
#include <iostream>
#include <mutex>
#include <random>
#include <thread>

#include "presence/network.h"
#include "presence/presence_service.h"
#include "presence/tracker.h"
#include "shared/matrix/config/MainConfig.h"

using namespace Presence;
using namespace std::chrono_literals;

namespace {
int failures = 0;
void check(bool ok, const std::string& what)
{
    if (!ok) {
        ++failures;
        std::cerr << "FAIL: " << what << '\n';
    }
}

const std::string kPhone = "a2:00:00:00:00:01";
const std::string kOther = "a2:00:00:00:00:02";

Settings watching(int away_minutes = 20)
{
    Settings settings;
    settings.enabled = settings.control = true;
    settings.away_minutes = away_minutes;
    settings.phones = {{kPhone, "One"}, {kOther, "Two"}};
    return settings;
}

void test_tables()
{
    const auto arp = parse_arp(
        "IP address       HW type     Flags       HW address            Mask     Device\n"
        "192.168.1.20     0x1         0x2         A2:00:00:00:00:01     *        wlan0\n"
        "192.168.1.21     0x1         0x0         a2:00:00:00:00:02     *        wlan0\n"
        "192.168.1.22     0x1         0x0         00:00:00:00:00:00     *        wlan0\n"
        "garbage\n");
    check(arp.size() == 1 && arp[0].mac == kPhone && format_ip(arp[0].ip) == "192.168.1.20" && arp[0].interface == "wlan0",
          "only answered entries count");
    const auto route = parse_default_route(
        "Iface\tDestination\tGateway \tFlags\tRefCnt\tUse\tMetric\tMask\t\tMTU\tWindow\tIRTT\n"
        "eth0\t00000000\t0101A8C0\t0003\t0\t0\t700\t00000000\t0\t0\t0\n"
        "wlan0\t00000000\t0102A8C0\t0003\t0\t0\t600\t00000000\t0\t0\t0\n"
        "wlan0\t0002A8C0\t00000000\t0001\t0\t0\t600\t00FFFFFF\t0\t0\t0\n");
    check(route && route->interface == "wlan0" && format_ip(route->gateway) == "192.168.2.1", "the default route with the lowest metric");
    check(!parse_default_route("header\n"), "no route without a network");
}

void test_settings()
{
    check(normalize_mac("A2-00-00-00-00-01") == kPhone, "dashes and capitals are accepted");
    check(normalize_mac("01:00:5e:00:00:01").empty() && normalize_mac("nonsense").empty() && normalize_mac("a2:00:00:00:00:0g").empty(),
          "group addresses and garbage are refused");
    const auto parsed = nlohmann::json{{"enabled", "yes"},
                                       {"control", true},
                                       {"away_minutes", 1},
                                       {"phones", {{{"mac", kPhone}}, {{"mac", kPhone}, {"name", "Again"}}, {{"mac", 3}}, "x"}}}
                            .get<Settings>();
    check(!parsed.enabled && parsed.control && parsed.away_minutes == kMinAwayMinutes, "wrong types and ranges are repaired");
    check(parsed.phones.size() == 1 && parsed.phones[0].name == "Phone", "each phone once, always with a name");
    check(nlohmann::json(watching()).get<Settings>() == watching(), "settings survive saving");
}

struct Script {
    Tracker tracker;
    Settings settings = watching();
    Tracker::Clock::time_point now{};
    std::int64_t wall = 1'000'000;

    void minutes(int count, const std::set<std::string>& visible, bool network_ok = true)
    {
        for (int i = 0; i < count; ++i) {
            now += 1min;
            wall += 60;
            tracker.feed({network_ok, visible}, settings, now, wall);
        }
    }
};

void test_tracker()
{
    Script s;
    s.minutes(20, {});
    check(!s.tracker.away(), "a restart does not count as absence");
    s.minutes(1, {});
    check(s.tracker.away(), "nobody seen for the whole time is absence");
    s.minutes(1, {kOther});
    check(!s.tracker.away() && s.tracker.absent_for() == 0s, "one phone is enough to be home, at once");
    s.minutes(19, {});
    s.minutes(1, {kPhone});
    s.minutes(19, {});
    check(!s.tracker.away(), "a sleeping phone that answers now and then is home");

    Script outage;
    outage.minutes(1, {kPhone});
    outage.minutes(300, {}, false);
    check(!outage.tracker.away(), "a network outage is not absence");
    outage.minutes(20, {});
    check(!outage.tracker.away(), "the outage itself is not counted afterwards");
    outage.minutes(2, {});
    check(outage.tracker.away(), "absence is counted once the network is back");
    outage.minutes(5, {}, false);
    check(outage.tracker.away(), "an outage while away does not light the panel");

    Script suspended;
    suspended.minutes(1, {kPhone});
    suspended.now += 5h;
    suspended.minutes(1, {});
    check(!suspended.tracker.away(), "a pause nobody watched is not absence");

    Script none;
    none.settings.phones.clear();
    none.minutes(100, {});
    check(!none.tracker.away(), "without phones nobody can be away");
}

void test_history()
{
    Script s;
    s.minutes(2, {kPhone, kOther});
    s.minutes(3, {kOther});
    s.minutes(1, {kPhone, kOther});
    check(s.tracker.history().at(kPhone).gaps.empty(), "short gaps are not listed");
    s.minutes(11, {kOther});
    s.minutes(1, {kPhone, kOther});
    const auto gaps = s.tracker.history().at(kPhone).gaps;
    check(gaps.size() == 1 && gaps[0].to - gaps[0].from == 12 * 60, "a gap spans from the last to the next answer");
    check(s.tracker.history().at(kOther).gaps.empty(), "gaps belong to one phone");
    s.minutes(5, {kOther});
    s.minutes(5, {}, false);
    s.minutes(1, {kPhone, kOther});
    check(s.tracker.history().at(kPhone).gaps.size() == 1, "a gap with an outage in it says nothing");

    Tracker loaded;
    loaded.load_history(s.tracker.save_history());
    check(loaded.history().at(kPhone).gaps.size() == 1 && !loaded.history().at(kPhone).last_seen, "gaps survive a restart");
    loaded.load_history(nlohmann::json{{"bad", 1}, {kOther, {{"gaps", "x"}}}});
    check(!loaded.history().contains("bad"), "a damaged history file is tolerated");

    s.wall += Tracker::kKeep;
    s.minutes(1, {kPhone});
    check(s.tracker.history().at(kPhone).gaps.size() == 1, "the long gap itself is listed");
    s.settings.phones.pop_back();
    s.minutes(1, {kPhone});
    check(!s.tracker.history().contains(kOther), "a removed phone's history is deleted");
}

/// A network whose phones the test switches on and off.
class FakeNetwork : public Network {
public:
    explicit FakeNetwork(std::atomic<bool>& phone, std::atomic<int>& looks) : phone_(phone), looks_(looks) {}
    Round look(const std::vector<Phone>&, bool, const Wait& wait) override
    {
        wait(1ms);
        ++looks_;
        return {true, phone_ ? std::set{kPhone} : std::set<std::string>{}};
    }
    std::vector<Device> scan(const Wait&) override { return {{kOther, "10.0.0.2", "tablet"}}; }
    std::optional<Device> device_at(const std::string& ip) override
    {
        return ip == "10.0.0.1" ? std::optional(Device{kPhone, ip, {}}) : std::nullopt;
    }

private:
    std::atomic<bool>& phone_;
    std::atomic<int>& looks_;
};

template <typename Condition>
bool eventually(Condition condition)
{
    for (int i = 0; i < 500; ++i) {
        if (condition())
            return true;
        std::this_thread::sleep_for(10ms);
    }
    return false;
}

void test_service(const std::filesystem::path& dir)
{
    Config::MainConfig cfg((dir / "config.json").string());
    cfg.set_turned_off(false);
    std::atomic<bool> phone{true};
    std::atomic<int> looks{0};
    std::atomic<int> changes{0};
    const auto history = (dir / "history.json").string();
    Service service(std::make_unique<FakeNetwork>(phone, looks),
                    [&](bool nobody) {
                        cfg.set_nobody_home(nobody);
                        ++changes;
                    },
                    history, {2ms, 2ms});

    auto settings = watching();
    settings.enabled = false;
    service.start(settings);
    std::this_thread::sleep_for(30ms);
    check(looks == 0, "it does not touch the network while it is off");

    service.request_scan();
    check(eventually([&] { return service.status("")["devices"].size() == 1; }), "a scan works while it is off");
    check(service.status("10.0.0.1")["this_device"]["mac"] == kPhone && service.status("::1")["this_device"].is_null(),
          "the asking phone is recognised");

    // Rounds are milliseconds apart here, so set the limit below what sanitize() allows.
    settings.enabled = true;
    settings.away_minutes = 0;
    service.update_settings(settings);
    check(eventually([&] { return looks > 3; }) && !cfg.is_turned_off() && changes == 0, "home: the panel stays on");
    phone = false;
    check(eventually([&] { return cfg.is_turned_off(); }), "away: the panel goes off");
    check(!Config::MainConfig((dir / "config.json").string()).is_turned_off(), "being away is not saved as the power state");
    phone = true;
    check(eventually([&] { return !cfg.is_turned_off(); }), "back home: the panel comes on");

    phone = false;
    check(eventually([&] { return cfg.is_turned_off(); }), "away again");
    cfg.set_scheduled_off(false);
    check(cfg.is_turned_off(), "a schedule does not light an empty home");
    cfg.set_turned_off(false);
    const int seen = looks;
    check(eventually([&] { return looks > seen + 5; }) && !cfg.is_turned_off(), "the power switch wins until somebody returns");
    phone = true;
    check(eventually([&] { return !service.status("")["nobody_home"].get<bool>(); }), "somebody returned");
    phone = false;
    check(eventually([&] { return cfg.is_turned_off(); }), "the next absence counts again");
    cfg.set_turned_off(true);
    phone = true;
    check(eventually([&] { return changes == 6; }) && cfg.is_turned_off(), "a panel switched off by hand stays off");
    cfg.set_turned_off(false);

    phone = false;
    check(eventually([&] { return cfg.is_turned_off(); }), "away before guests");
    settings.guests_until = static_cast<std::int64_t>(std::time(nullptr)) + 3600;
    service.update_settings(settings);
    check(!cfg.is_turned_off(), "guests light the panel at once");
    settings.guests_until = 0;
    service.update_settings(settings);
    check(cfg.is_turned_off(), "after the guests it follows the phones again");
    settings.control = false;
    service.update_settings(settings);
    check(!cfg.is_turned_off(), "recording only never holds the panel off");

    service.stop();
    check(std::filesystem::exists(history), "the history is saved");
}
}  // namespace

int main()
{
    spdlog::set_level(spdlog::level::off);
    const auto dir = std::filesystem::temp_directory_path() / ("led-matrix-presence-" + std::to_string(std::random_device{}()));
    std::filesystem::create_directories(dir);
    test_tables();
    test_settings();
    test_tracker();
    test_history();
    test_service(dir);
    std::filesystem::remove_all(dir);
    if (failures != 0)
        return 1;
    std::cout << "presence smoke passed\n";
    return 0;
}
