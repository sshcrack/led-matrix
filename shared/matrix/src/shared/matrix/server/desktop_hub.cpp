#include "shared/matrix/server/desktop_hub.h"

#include <algorithm>
#include <chrono>
#include <string>

namespace Server {
namespace {
std::int64_t steady_ms()
{
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

rws::message_t text_frame(const std::string& payload)
{
    rws::message_t message;
    message.set_opcode(rws::opcode_t::text_frame);
    message.set_final_flag(rws::final_frame_flag_t::final_frame);
    message.set_payload(payload);
    return message;
}
}  // namespace

// --- sockets -------------------------------------------------------------

DesktopHub::AddResult DesktopHub::add(const std::uint64_t connection_id, rws::ws_handle_t socket, const Role role)
{
    std::unique_lock lock(sockets_mutex_);
    const auto [_, inserted] = sockets_.emplace(connection_id, std::move(socket));
    if (!inserted)
        return {};
    if (role == Role::SceneWorker) {
        scene_workers_.insert(connection_id);
        return {true, 0};
    }
    return {true, controllers_.fetch_add(1)};
}

DesktopHub::RemoveResult DesktopHub::remove(const std::uint64_t connection_id)
{
    std::unique_lock lock(sockets_mutex_);
    if (sockets_.erase(connection_id) == 0)
        return {};
    if (scene_workers_.erase(connection_id) > 0)
        return {true, Role::SceneWorker, 0};
    const int previous = controllers_.fetch_sub(1);
    if (previous <= 1)
        controllers_.store(0);
    return {true, Role::Controller, previous};
}

void DesktopHub::clear()
{
    {
        std::unique_lock lock(sockets_mutex_);
        sockets_.clear();
        scene_workers_.clear();
        controllers_.store(0);
    }
    clear_producers();
}

rws::ws_handle_t DesktopHub::socket(const std::uint64_t connection_id) const
{
    std::shared_lock lock(sockets_mutex_);
    const auto it = sockets_.find(connection_id);
    return it == sockets_.end() ? rws::ws_handle_t{} : it->second;
}

std::vector<std::uint64_t> DesktopHub::scene_workers() const
{
    std::shared_lock lock(sockets_mutex_);
    return {scene_workers_.begin(), scene_workers_.end()};
}

int DesktopHub::controller_count() const noexcept
{
    return std::max(0, controllers_.load());
}

void DesktopHub::broadcast(const std::string& payload, const bool controllers_only) const
{
    const auto message = text_frame(payload);
    std::shared_lock lock(sockets_mutex_);
    for (const auto& [connection_id, socket] : sockets_) {
        if (controllers_only && scene_workers_.contains(connection_id))
            continue;
        socket->send_message(message);
    }
}

void DesktopHub::send_to(const std::vector<std::uint64_t>& connection_ids, const std::string& payload) const
{
    const auto message = text_frame(payload);
    std::shared_lock lock(sockets_mutex_);
    for (const auto connection_id : connection_ids) {
        const auto it = sockets_.find(connection_id);
        if (it != sockets_.end())
            it->second->send_message(message);
    }
}

void DesktopHub::send_plugin_message(const std::string& plugin, const std::string& payload, const bool producer_only) const
{
    const auto framed = "msg:" + plugin + ":" + payload;
    if (producer_only)
        send_to(producer_targets(), framed);
    else
        broadcast(framed);
}

// --- producer election ---------------------------------------------------

int DesktopHub::fresh_score(const std::uint64_t id, const std::int64_t now_ms) const
{
    const auto it = relevance_.find(id);
    if (it == relevance_.end() || now_ms - it->second.reported_ms > DesktopRelevanceStaleMs)
        return 0;
    return it->second.score;
}

// Most relevant remaining desktop; ties go to the newest connection.
std::uint64_t DesktopHub::best_candidate(const std::uint64_t exclude, const std::int64_t now_ms) const
{
    std::uint64_t best = 0;
    int best_score = -1;
    for (const auto& [id, client] : producers_) {
        if (id == exclude)
            continue;
        const int score = fresh_score(id, now_ms);
        if (score >= best_score) {
            best = id;
            best_score = score;
        }
    }
    return best;
}

DesktopProducerChange DesktopHub::register_producer(const std::uint64_t connection_id, std::string client_id)
{
    std::lock_guard lock(producer_mutex_);
    const auto previous = owner_.load(std::memory_order_relaxed);
    producers_[connection_id] = std::move(client_id);

    auto owner = previous;
    if (previous == 0) {
        owner = connection_id;
    }
    else {
        const auto previous_it = producers_.find(previous);
        const auto current_it = producers_.find(connection_id);
        const bool same_logical_client = previous_it != producers_.end() && current_it != producers_.end() && !current_it->second.empty() &&
                                         previous_it->second == current_it->second;
        if (same_logical_client) {
            // Replace only our own stale transport. Removing the superseded
            // connection from the candidate set prevents it being promoted
            // again if the fresh socket closes before TCP teardown is seen.
            producers_.erase(previous_it);
            relevance_.erase(previous);
            if (challenger_id_ == previous)
                challenger_id_ = 0;
            owner = connection_id;
        }
    }

    owner_.store(owner, std::memory_order_release);
    return {previous, owner, previous != owner};
}

DesktopProducerChange DesktopHub::unregister_producer(const std::uint64_t connection_id, std::int64_t now_ms)
{
    if (now_ms < 0)
        now_ms = steady_ms();
    std::lock_guard lock(producer_mutex_);
    const auto previous = owner_.load(std::memory_order_relaxed);
    producers_.erase(connection_id);
    relevance_.erase(connection_id);
    if (challenger_id_ == connection_id)
        challenger_id_ = 0;
    auto owner = previous;
    if (previous == connection_id) {
        owner = best_candidate(0, now_ms);
        owner_.store(owner, std::memory_order_release);
    }
    return {previous, owner, previous != owner};
}

DesktopProducerChange DesktopHub::report_relevance(const std::uint64_t connection_id, const int score, std::int64_t now_ms)
{
    if (now_ms < 0)
        now_ms = steady_ms();
    std::lock_guard lock(producer_mutex_);
    const auto previous = owner_.load(std::memory_order_relaxed);
    if (!producers_.contains(connection_id))
        return {previous, previous, false};
    // A challenger that went silent counted as 0 meanwhile: its hold restarts.
    if (challenger_id_ == connection_id && fresh_score(connection_id, now_ms) == 0 &&
        now_ms - relevance_[connection_id].reported_ms > DesktopRelevanceStaleMs)
        challenger_id_ = 0;
    relevance_[connection_id] = {score, now_ms};
    if (previous == 0)
        return {previous, previous, false};

    const int owner_score = fresh_score(previous, now_ms);
    const auto candidate = best_candidate(previous, now_ms);
    const bool ahead = candidate != 0 && fresh_score(candidate, now_ms) >= owner_score + DesktopRelevanceMargin;
    if (!ahead) {
        challenger_id_ = 0;
        return {previous, previous, false};
    }
    if (challenger_id_ != candidate) {
        challenger_id_ = candidate;
        challenger_since_ms_ = now_ms;
        return {previous, previous, false};
    }
    if (now_ms - challenger_since_ms_ < DesktopRelevanceHoldMs)
        return {previous, previous, false};

    challenger_id_ = 0;
    owner_.store(candidate, std::memory_order_release);
    return {previous, candidate, true};
}

void DesktopHub::register_worker(const std::uint64_t connection_id, std::string client_id)
{
    std::lock_guard lock(producer_mutex_);
    workers_[connection_id] = std::move(client_id);
}

void DesktopHub::unregister_worker(const std::uint64_t connection_id)
{
    std::lock_guard lock(producer_mutex_);
    workers_.erase(connection_id);
}

void DesktopHub::clear_producers()
{
    std::lock_guard lock(producer_mutex_);
    producers_.clear();
    workers_.clear();
    relevance_.clear();
    challenger_id_ = 0;
    owner_.store(0, std::memory_order_release);
}

std::uint64_t DesktopHub::producer_owner() const noexcept
{
    return owner_.load(std::memory_order_acquire);
}

bool DesktopHub::accepts_producer_message(const std::uint64_t connection_id) const
{
    if (connection_id == 0)
        return false;
    std::lock_guard lock(producer_mutex_);
    const auto owner = owner_.load(std::memory_order_relaxed);
    if (owner == connection_id)
        return true;
    const auto owner_it = producers_.find(owner);
    const auto worker_it = workers_.find(connection_id);
    if (owner_it == producers_.end() || worker_it == workers_.end())
        return false;
    if (!owner_it->second.empty())
        return owner_it->second == worker_it->second;
    // Backward compatibility for one legacy desktop/worker pair that does
    // not yet send client_id. Ambiguous multi-client legacy setups stay
    // fail-closed rather than recreating the producer race.
    return producers_.size() == 1 && workers_.size() == 1 && worker_it->second.empty();
}

std::vector<std::uint64_t> DesktopHub::producer_targets() const
{
    std::lock_guard lock(producer_mutex_);
    std::vector<std::uint64_t> targets;
    const auto owner = owner_.load(std::memory_order_relaxed);
    if (owner == 0)
        return targets;
    targets.push_back(owner);
    const auto owner_it = producers_.find(owner);
    if (owner_it == producers_.end())
        return targets;
    if (owner_it->second.empty()) {
        if (producers_.size() == 1 && workers_.size() == 1 && workers_.begin()->second.empty())
            targets.push_back(workers_.begin()->first);
        return targets;
    }
    for (const auto& [connection_id, client_id] : workers_)
        if (client_id == owner_it->second)
            targets.push_back(connection_id);
    return targets;
}

// --- active scene --------------------------------------------------------

void DesktopHub::set_active_scene(std::string name)
{
    std::lock_guard lock(scene_mutex_);
    active_scene_ = std::move(name);
}

std::string DesktopHub::active_scene() const
{
    std::lock_guard lock(scene_mutex_);
    return active_scene_;
}
}  // namespace Server
