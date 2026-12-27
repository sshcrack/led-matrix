#pragma once

#include <chrono>
#include <future>
#include <mutex>
#include <stop_token>
#include <string>
#include <unordered_map>

/// Tempo of the current Spotify track, looked up once per track in the
/// background and published as RuntimeInputIds::MusicTempo.
class TempoLookup {
public:
    static TempoLookup& instance();

    /// Non-blocking: publish the known tempo of this track or start a lookup.
    void track_playing(const std::string& track_id, const std::string& isrc);
    void stop();

private:
    static void publish(const std::string& track_id, float bpm);

    std::mutex mtx_;
    std::unordered_map<std::string, float> cache_;  // 0: the service does not know the track
    std::stop_source stop_;
    std::future<void> job_;
    std::chrono::steady_clock::time_point retry_at_{};
};
