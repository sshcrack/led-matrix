#include "shared/matrix/presence/settings.h"

#include <algorithm>
#include <cctype>

namespace Presence {

std::string normalize_mac(const std::string& text)
{
    if (text.size() != 17)
        return {};
    std::string mac;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const auto c = static_cast<unsigned char>(text[i]);
        if (i % 3 == 2) {
            if (c != ':' && c != '-')
                return {};
            mac += ':';
        }
        else if (std::isxdigit(c)) {
            mac += static_cast<char>(std::tolower(c));
        }
        else {
            return {};
        }
    }
    // Unresolved entries are all zeros; an odd first byte is a group address.
    const int first = std::stoi(mac.substr(0, 2), nullptr, 16);
    if (mac == "00:00:00:00:00:00" || (first & 1) != 0)
        return {};
    return mac;
}

void Settings::sanitize()
{
    away_minutes = std::clamp(away_minutes, kMinAwayMinutes, kMaxAwayMinutes);
    guests_until = std::max<std::int64_t>(guests_until, 0);
    std::vector<Phone> valid;
    for (auto& phone : phones) {
        phone.mac = normalize_mac(phone.mac);
        const bool known = std::ranges::any_of(valid, [&](const Phone& other) { return other.mac == phone.mac; });
        if (phone.mac.empty() || known || valid.size() == kMaxPhones)
            continue;
        if (phone.name.empty())
            phone.name = "Phone";
        valid.push_back(std::move(phone));
    }
    phones = std::move(valid);
}

void to_json(nlohmann::json& j, const Settings& s)
{
    j = nlohmann::json{{"enabled", s.enabled},
                       {"control", s.control},
                       {"away_minutes", s.away_minutes},
                       {"guests_until", s.guests_until},
                       {"phones", nlohmann::json::array()}};
    for (const auto& phone : s.phones)
        j["phones"].push_back({{"mac", phone.mac}, {"name", phone.name}});
}

void from_json(const nlohmann::json& j, Settings& s)
{
    s = Settings{};
    if (!j.is_object())
        return;
    if (j.contains("enabled") && j["enabled"].is_boolean())
        s.enabled = j["enabled"];
    if (j.contains("control") && j["control"].is_boolean())
        s.control = j["control"];
    if (j.contains("away_minutes") && j["away_minutes"].is_number_integer())
        s.away_minutes = static_cast<int>(std::clamp<std::int64_t>(j["away_minutes"].get<std::int64_t>(), 0, kMaxAwayMinutes));
    if (j.contains("guests_until") && j["guests_until"].is_number_integer())
        s.guests_until = j["guests_until"];
    if (j.contains("phones") && j["phones"].is_array())
        for (const auto& phone : j["phones"])
            if (phone.is_object() && phone.contains("mac") && phone["mac"].is_string())
                s.phones.push_back(
                    {phone["mac"], phone.contains("name") && phone["name"].is_string() ? phone["name"].get<std::string>() : std::string{}});
    s.sanitize();
}

}  // namespace Presence
