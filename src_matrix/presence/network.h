#pragma once

#include <chrono>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "tracker.h"

namespace Presence {

/// IPv4 addresses are in host byte order.
struct Neighbor {
    std::uint32_t ip = 0;
    std::string mac;
    std::string interface;
};

struct Route {
    std::string interface;
    std::uint32_t gateway = 0;
};

/// The answered entries of /proc/net/arp.
std::vector<Neighbor> parse_arp(const std::string& text);
/// The default route with the lowest metric from /proc/net/route.
std::optional<Route> parse_default_route(const std::string& text);
std::string format_ip(std::uint32_t ip);

struct Device {
    std::string mac;
    std::string ip;
    std::string name;  ///< From the router's DNS, often empty
};

/// Sleeps; false when the service is stopping.
using Wait = std::function<bool(std::chrono::milliseconds)>;

/// How the service looks at the network. Replaced in tests.
class Network {
public:
    virtual ~Network() = default;
    /// Which phones answer right now. `away`: nobody was home, so look faster and wider.
    virtual Round look(const std::vector<Phone>& phones, bool away, const Wait& wait) = 0;
    /// All devices in the local network, for picking a phone.
    virtual std::vector<Device> scan(const Wait& wait) = 0;
    /// The device behind an address of the local network.
    virtual std::optional<Device> device_at(const std::string& ip) = 0;
};

/// Asks the kernel instead of the phones: one tiny UDP datagram to an address makes it ask
/// "who has this address?" (ARP), which a sleeping phone's Wi-Fi chip still answers, and
/// /proc/net/arp then shows whether somebody did. Needs no root and starts no processes.
class ArpNetwork : public Network {
public:
    ArpNetwork();
    ~ArpNetwork() override;
    ArpNetwork(const ArpNetwork&) = delete;
    ArpNetwork& operator=(const ArpNetwork&) = delete;

    Round look(const std::vector<Phone>& phones, bool away, const Wait& wait) override;
    std::vector<Device> scan(const Wait& wait) override;
    std::optional<Device> device_at(const std::string& ip) override;

private:
    void poke(std::uint32_t ip) const;
    /// Every address of the router's /24, spread over about a second.
    bool poke_all(std::uint32_t gateway, const Wait& wait) const;

    int socket_ = -1;
    /// Last address of each phone; the kernel's entry of a missing phone loses the MAC.
    std::map<std::string, std::uint32_t> addresses_;
    std::optional<std::chrono::steady_clock::time_point> last_sweep_;
};

}  // namespace Presence
