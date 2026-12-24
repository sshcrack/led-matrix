#pragma once

#include <chrono>
#include <cstdint>
#include <deque>
#include <map>
#include <nlohmann/json.hpp>
#include <optional>
#include <set>
#include <string>
#include <utility>

#include "shared/matrix/presence/settings.h"

namespace Presence {

/// What one look at the network found.
struct Round {
    /// The router answered. Without it, a missing phone says nothing.
    bool network_ok = false;
    /// MAC addresses of the devices that answered.
    std::set<std::string> visible;
};

/// Decides from the rounds whether somebody is home. Somebody counts as home until every
/// phone was missing for `away_minutes` of rounds in which the network worked, so a restart
/// or a network outage never counts as absence. No clocks and no I/O of its own.
class Tracker {
public:
    using Clock = std::chrono::steady_clock;

    /// `wall` is seconds since 1970, for the history.
    void feed(const Round& round, const Settings& settings, Clock::time_point now, std::int64_t wall);
    /// Forgets the absence so far, e.g. after the phones changed.
    void restart();

    [[nodiscard]] bool away() const { return away_; }
    [[nodiscard]] std::chrono::seconds absent_for() const { return std::chrono::duration_cast<std::chrono::seconds>(absent_); }

    /// A time a phone was out of sight, in seconds since 1970.
    struct Gap {
        std::int64_t from = 0;
        std::int64_t to = 0;
    };
    struct History {
        std::int64_t since = 0;                  ///< First round for this phone
        std::optional<std::int64_t> last_seen;
        std::optional<std::int64_t> gap_from;    ///< last_seen, unless the network failed since
        bool visible = false;
        std::deque<Gap> gaps;                    ///< Oldest first, only gaps of kShortestGap or longer
    };
    static constexpr std::int64_t kShortestGap = 5 * 60;
    static constexpr std::int64_t kKeep = 7 * 24 * 3600;
    static constexpr std::size_t kMaxGaps = 200;

    [[nodiscard]] const std::map<std::string, History>& history() const { return history_; }
    /// True once after a gap was added or a phone was dropped, i.e. when saving is worthwhile.
    [[nodiscard]] bool take_history_changed() { return std::exchange(history_changed_, false); }

    [[nodiscard]] nlohmann::json save_history() const;
    void load_history(const nlohmann::json& saved);

private:
    void record(const Round& round, const Settings& settings, std::int64_t wall);

    bool away_ = false;
    Clock::duration absent_{};
    std::optional<Clock::time_point> last_round_;
    std::map<std::string, History> history_;
    bool history_changed_ = false;
};

}  // namespace Presence
