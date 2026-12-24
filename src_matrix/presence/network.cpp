#include "network.h"

#include <arpa/inet.h>
#include <netdb.h>
#include <spdlog/spdlog.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <fstream>
#include <limits>
#include <sstream>

namespace Presence {
namespace {
using namespace std::chrono_literals;

/// The kernel trusts an old entry for 5 s after we send, then asks three times, a second apart.
constexpr auto kRecheckTime = 10s;
/// An address without an entry is asked for at once.
constexpr auto kLookupTime = 2500ms;
/// Looking for a phone whose address changed asks all 254 addresses, so do it rarely.
constexpr auto kSweepEvery = 5min;
/// The discard port: the datagram itself is never meant to be answered.
constexpr std::uint16_t kPort = 9;

std::string read_file(const char* path)
{
    std::ifstream in(path);
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

std::optional<std::uint32_t> parse_ip(const std::string& text)
{
    in_addr address{};
    if (inet_pton(AF_INET, text.c_str(), &address) != 1)
        return std::nullopt;
    return ntohl(address.s_addr);
}

/// The name the router's DNS has for an address, or empty.
std::string name_of(std::uint32_t ip)
{
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(ip);
    char host[NI_MAXHOST] = {};
    if (getnameinfo(reinterpret_cast<const sockaddr*>(&address), sizeof(address), host, sizeof(host), nullptr, 0, NI_NAMEREQD) != 0)
        return {};
    const std::string name = host;
    return name.substr(0, name.find('.'));
}
}  // namespace

std::string format_ip(std::uint32_t ip)
{
    const in_addr address{htonl(ip)};
    char text[INET_ADDRSTRLEN] = {};
    inet_ntop(AF_INET, &address, text, sizeof(text));
    return text;
}

std::vector<Neighbor> parse_arp(const std::string& text)
{
    std::vector<Neighbor> out;
    std::istringstream lines(text);
    std::string line;
    std::getline(lines, line);  // header
    while (std::getline(lines, line)) {
        std::istringstream columns(line);
        std::string ip, type, flags, mac, mask, interface;
        if (!(columns >> ip >> type >> flags >> mac >> mask >> interface))
            continue;
        const auto address = parse_ip(ip);
        mac = normalize_mac(mac);
        // ATF_COM: somebody answered.
        if (address && !mac.empty() && (std::strtoul(flags.c_str(), nullptr, 16) & 0x2) != 0)
            out.push_back({*address, mac, interface});
    }
    return out;
}

std::optional<Route> parse_default_route(const std::string& text)
{
    std::optional<Route> best;
    int best_metric = std::numeric_limits<int>::max();
    std::istringstream lines(text);
    std::string line;
    std::getline(lines, line);  // header
    while (std::getline(lines, line)) {
        std::istringstream columns(line);
        std::string interface, destination, gateway, flags, references, use, metric, mask;
        if (!(columns >> interface >> destination >> gateway >> flags >> references >> use >> metric >> mask))
            continue;
        const auto address = ntohl(static_cast<std::uint32_t>(std::strtoul(gateway.c_str(), nullptr, 16)));
        const int value = std::atoi(metric.c_str());
        if (destination != "00000000" || mask != "00000000" || address == 0 || value >= best_metric)
            continue;
        best = Route{interface, address};
        best_metric = value;
    }
    return best;
}

ArpNetwork::ArpNetwork() : socket_(::socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0))
{
    if (socket_ < 0)
        spdlog::warn("Home detection cannot open a socket: {}", std::strerror(errno));
}

ArpNetwork::~ArpNetwork()
{
    if (socket_ >= 0)
        ::close(socket_);
}

void ArpNetwork::poke(std::uint32_t ip) const
{
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(kPort);
    address.sin_addr.s_addr = htonl(ip);
    const char nothing = 0;
    // Failures (no route, an earlier "port unreachable") show up as a missing entry.
    (void)::sendto(socket_, &nothing, sizeof(nothing), MSG_DONTWAIT | MSG_NOSIGNAL, reinterpret_cast<const sockaddr*>(&address),
                   sizeof(address));
}

bool ArpNetwork::poke_all(std::uint32_t gateway, const Wait& wait) const
{
    for (std::uint32_t host = 1; host < 255; ++host) {
        poke((gateway & 0xffffff00U) | host);
        if (host % 16 == 0 && !wait(60ms))
            return false;
    }
    return true;
}

Round ArpNetwork::look(const std::vector<Phone>& phones, bool away, const Wait& wait)
{
    Round round;
    const auto route = parse_default_route(read_file("/proc/net/route"));
    if (!route)
        return round;

    std::set<std::uint32_t> asked{route->gateway};
    const auto known = parse_arp(read_file("/proc/net/arp"));
    bool all_known = true;
    for (const auto& phone : phones) {
        bool has_address = addresses_.contains(phone.mac);
        if (has_address)
            asked.insert(addresses_[phone.mac]);
        for (const auto& entry : known)
            if (entry.mac == phone.mac) {
                asked.insert(entry.ip);
                has_address = true;
            }
        all_known &= has_address;
    }
    const auto now = std::chrono::steady_clock::now();
    if ((away || !all_known) && (!last_sweep_ || now - *last_sweep_ >= kSweepEvery)) {
        last_sweep_ = now;
        if (!poke_all(route->gateway, wait))
            return round;
        for (std::uint32_t host = 1; host < 255; ++host) asked.insert((route->gateway & 0xffffff00U) | host);
    }
    for (const auto ip : asked) poke(ip);
    // While nobody is home the phones have no entry, so an answer shows up at once.
    if (!wait(away ? std::chrono::milliseconds(kLookupTime) : std::chrono::milliseconds(kRecheckTime)))
        return round;

    for (const auto& entry : parse_arp(read_file("/proc/net/arp"))) {
        if (!asked.contains(entry.ip))
            continue;  // may be left over from hours ago
        round.network_ok |= entry.ip == route->gateway;
        round.visible.insert(entry.mac);
        if (std::ranges::any_of(phones, [&](const Phone& phone) { return phone.mac == entry.mac; }))
            addresses_[entry.mac] = entry.ip;
    }
    return round;
}

std::vector<Device> ArpNetwork::scan(const Wait& wait)
{
    const auto route = parse_default_route(read_file("/proc/net/route"));
    if (!route || !poke_all(route->gateway, wait) || !wait(kLookupTime))
        return {};
    std::vector<Device> devices;
    // The router may not know the names; do not wait for more than a few of its timeouts.
    const auto names_until = std::chrono::steady_clock::now() + 8s;
    for (const auto& entry : parse_arp(read_file("/proc/net/arp"))) {
        if (entry.interface != route->interface || entry.ip == route->gateway)
            continue;
        const bool ask = std::chrono::steady_clock::now() < names_until && wait(0ms);
        devices.push_back({entry.mac, format_ip(entry.ip), ask ? name_of(entry.ip) : std::string{}});
    }
    return devices;
}

std::optional<Device> ArpNetwork::device_at(const std::string& ip)
{
    const auto address = parse_ip(ip.starts_with("::ffff:") ? ip.substr(7) : ip);
    if (!address)
        return std::nullopt;
    for (const auto& entry : parse_arp(read_file("/proc/net/arp")))
        if (entry.ip == *address)
            return Device{entry.mac, format_ip(entry.ip), {}};
    return std::nullopt;
}

}  // namespace Presence
