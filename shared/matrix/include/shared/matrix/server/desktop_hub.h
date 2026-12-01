#pragma once

#include <atomic>
#include <cstdint>
#include <map>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <unordered_set>
#include <vector>

#include "shared/matrix/export.h"
#include "shared/matrix/server/common.h"

namespace Server {
struct DesktopProducerChange {
    std::uint64_t previous_owner = 0;
    std::uint64_t owner = 0;
    bool changed = false;
};

/// A desktop reports how relevant it is as producer (0..100, see
/// DesktopControlProtocol::desktop_relevance). A standby desktop that stays
/// clearly more relevant than the owner for DesktopRelevanceHoldMs takes
/// over; reports older than DesktopRelevanceStaleMs count as 0.
inline constexpr std::int64_t DesktopRelevanceHoldMs = 10000;
inline constexpr std::int64_t DesktopRelevanceStaleMs = 10000;
inline constexpr int DesktopRelevanceMargin = 20;

/// The daemon's desktop connections: the `/desktopWebsocket` sockets
/// (desktop controllers and their scene workers), the producer election
/// between controllers, and the name of the scene the matrix shows (sent
/// to a desktop when it connects).
///
/// The Daemon owns one and hands it to the routes, the hardware loop and
/// (through PluginManager::attach_desktop_hub()) the plugins. It must
/// outlive the HTTP server and be detached from the plugins before it is
/// destroyed. Hosts without desktop sockets (scene worker, preview
/// generator) attach none.
///
/// Locks: sockets_mutex_ guards the socket maps, producer_mutex_ the
/// election state, scene_mutex_ the scene name. No method holds two of
/// them at once, and none calls back into plugins.
class SHARED_MATRIX_API DesktopHub {
public:
    enum class Role { Controller, SceneWorker };

    struct AddResult {
        bool inserted = false;
        /// Controllers connected before this one (only for Role::Controller).
        int previous_controllers = 0;
    };

    struct RemoveResult {
        bool removed = false;
        Role role = Role::Controller;
        /// Controllers connected before this one left (only for Role::Controller).
        int previous_controllers = 0;
    };

    DesktopHub() = default;
    DesktopHub(const DesktopHub&) = delete;
    DesktopHub& operator=(const DesktopHub&) = delete;

    // --- sockets -------------------------------------------------------
    AddResult add(std::uint64_t connection_id, rws::ws_handle_t socket, Role role);
    RemoveResult remove(std::uint64_t connection_id);
    /// Drops every socket and the election state (server shutdown).
    void clear();

    [[nodiscard]] rws::ws_handle_t socket(std::uint64_t connection_id) const;
    [[nodiscard]] std::vector<std::uint64_t> scene_workers() const;
    /// Connected desktop controllers (scene workers not counted).
    [[nodiscard]] int controller_count() const noexcept;
    [[nodiscard]] bool has_controller() const noexcept { return controller_count() > 0; }

    /// Sends a text frame to every socket; controllers_only skips scene workers.
    void broadcast(const std::string& payload, bool controllers_only = false) const;
    void send_to(const std::vector<std::uint64_t>& connection_ids, const std::string& payload) const;
    /// "msg:<plugin>:<payload>" to every socket, or only to the producer
    /// owner and its scene workers when producer_only is set.
    void send_plugin_message(const std::string& plugin, const std::string& payload, bool producer_only) const;

    // --- producer election ---------------------------------------------
    // Desktop controllers may be connected concurrently, but some plugins
    // represent one physical producer stream (SpotifyMV is the first). The
    // producer owner stays sticky while healthy. A reconnect carrying the
    // same logical client id may supersede its own stale server-side socket
    // without displacing an unrelated healthy desktop. `now_ms` is a
    // monotonic clock (default: steady_clock) so tests can drive time.
    DesktopProducerChange register_producer(std::uint64_t connection_id, std::string client_id = {});
    DesktopProducerChange unregister_producer(std::uint64_t connection_id, std::int64_t now_ms = -1);
    DesktopProducerChange report_relevance(std::uint64_t connection_id, int score, std::int64_t now_ms = -1);
    void register_worker(std::uint64_t connection_id, std::string client_id);
    void unregister_worker(std::uint64_t connection_id);
    void clear_producers();
    [[nodiscard]] std::uint64_t producer_owner() const noexcept;
    [[nodiscard]] bool accepts_producer_message(std::uint64_t connection_id) const;
    [[nodiscard]] std::vector<std::uint64_t> producer_targets() const;

    // --- active scene ----------------------------------------------------
    void set_active_scene(std::string name);
    [[nodiscard]] std::string active_scene() const;

private:
    struct Relevance {
        int score = 0;
        std::int64_t reported_ms = 0;
    };

    int fresh_score(std::uint64_t id, std::int64_t now_ms) const;
    std::uint64_t best_candidate(std::uint64_t exclude, std::int64_t now_ms) const;

    mutable std::shared_mutex sockets_mutex_;
    std::map<std::uint64_t, rws::ws_handle_t> sockets_;
    std::unordered_set<std::uint64_t> scene_workers_;
    std::atomic<int> controllers_{0};

    mutable std::mutex producer_mutex_;
    std::map<std::uint64_t, std::string> producers_;
    std::map<std::uint64_t, std::string> workers_;
    std::map<std::uint64_t, Relevance> relevance_;
    std::atomic<std::uint64_t> owner_{0};
    // The standby desktop currently ahead of the owner, and since when.
    std::uint64_t challenger_id_ = 0;
    std::int64_t challenger_since_ms_ = 0;

    mutable std::mutex scene_mutex_;
    std::string active_scene_;
};
}  // namespace Server
