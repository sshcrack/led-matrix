#include "tempo_lookup.h"

#include <spdlog/spdlog.h>

#include "shared/matrix/input_ids.h"
#include "shared/matrix/runtime_inputs.h"
#include "song_bpm_getter.h"

TempoLookup& TempoLookup::instance()
{
    static TempoLookup lookup;
    return lookup;
}

void TempoLookup::publish(const std::string& track_id, const float bpm)
{
    if (bpm > 0.0f)
        RuntimeInputs::publish(RuntimeInputIds::MusicTempo, {{"track_id", track_id}, {"bpm", static_cast<double>(bpm)}},
                               std::chrono::seconds(45));
}

void TempoLookup::track_playing(const std::string& track_id, const std::string& isrc)
{
    if (track_id.empty())
        return;
    std::lock_guard lock(mtx_);
    if (const auto it = cache_.find(track_id); it != cache_.end()) {
        publish(track_id, it->second);  // refresh the TTL while the track plays
        return;
    }
    // One request at a time; a finished job no longer needs the lock.
    if ((job_.valid() && job_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) ||
        std::chrono::steady_clock::now() < retry_at_)
        return;
    job_ = std::async(std::launch::async, [this, track_id, isrc, stop = stop_.get_token()] {
        const auto bpm = SongBpmApi::get_track_tempo(track_id, isrc, stop);
        std::lock_guard result_lock(mtx_);
        if (!bpm) {
            spdlog::debug("Couldn't look up the tempo: {}", bpm.error());
            retry_at_ = std::chrono::steady_clock::now() + std::chrono::minutes(2);
            return;
        }
        if (cache_.size() >= 2000)
            cache_.clear();
        cache_[track_id] = *bpm;
        publish(track_id, *bpm);
    });
}

void TempoLookup::stop()
{
    std::future<void> job;
    {
        std::lock_guard lock(mtx_);
        stop_.request_stop();
        stop_ = std::stop_source{};
        job = std::move(job_);
    }
    if (job.valid())
        job.wait();
    RuntimeInputs::set_available(RuntimeInputIds::MusicTempo, false);
}
