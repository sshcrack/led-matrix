#pragma once

#include <cstdint>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

namespace Presence {

inline constexpr int kMinAwayMinutes = 5;
inline constexpr int kMaxAwayMinutes = 240;
inline constexpr std::size_t kMaxPhones = 10;

struct Phone {
    std::string mac;  ///< lower case, "aa:bb:cc:dd:ee:ff"
    std::string name;
    bool operator==(const Phone&) const = default;
};

/// Persisted in config.json under "presence" (docs/HOME_DETECTION.md).
struct Settings {
    /// Look for the phones and record when they were out of sight. Off by default.
    bool enabled = false;
    /// Turn the panel off while no phone is home. Needs `enabled`.
    bool control = false;
    /// How long every phone must be out of sight before nobody counts as home.
    int away_minutes = 20;
    /// Guests are here: somebody counts as home until this time (seconds since 1970).
    std::int64_t guests_until = 0;
    std::vector<Phone> phones;

    void sanitize();
    bool operator==(const Settings&) const = default;
};

/// Lower case with colons, or empty when it is not the address of a single device.
std::string normalize_mac(const std::string& text);

void to_json(nlohmann::json& j, const Settings& s);
/// Lenient: missing or wrongly typed keys keep their defaults; the result is sanitized.
void from_json(const nlohmann::json& j, Settings& s);

}  // namespace Presence
