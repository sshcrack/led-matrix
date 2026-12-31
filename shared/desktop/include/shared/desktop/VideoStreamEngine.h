#pragma once
#include "shared/desktop/macro.h"
#include <atomic>
#include <chrono>
#include <csignal>
#ifdef _WIN32
#include <cstdint>
using pid_t = int;
#endif
#include <filesystem>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace Shared {

class SHARED_DESKTOP_API VideoStreamEngine {
public:
    enum class State { Idle, Downloading, Playing, Error };

    explicit VideoStreamEngine(std::filesystem::path cache_root,
                               int width = 128, int height = 128,
                               double fps = 30.0);
    ~VideoStreamEngine();

    VideoStreamEngine(const VideoStreamEngine&) = delete;
    VideoStreamEngine& operator=(const VideoStreamEngine&) = delete;

    std::string check_tools();

    void start(const std::string& url, const std::string& cache_key = "", long seek_ms = 0);
    void stop();

    // Continuous network decode avoids repeated extraction/downloads for long videos.
    // Configure before start(); chunked playback remains the default for SpotifyMV.
    void set_continuous_streaming(bool enabled) { continuous_streaming_ = enabled; }

    void set_chunk_duration_sec(int sec) { chunk_duration_sec_ = sec; }
    // Duration of the initial fast-start clip (default 4s). Keep short so first
    // frame appears quickly; the normal chunk 0 is downloaded in parallel.
    void set_fast_chunk_duration_sec(int sec) { fast_chunk_duration_sec_ = sec; }

    std::vector<uint8_t> get_current_frame();

    bool tick();

    State get_state() const { return state_.load(); }
    std::string get_last_error() const { std::lock_guard<std::mutex> lk(error_mutex_); return last_error_; }
    std::string get_current_url() const
    {
        std::lock_guard<std::mutex> lk(url_mutex_);
        return current_url_;
    }

    // The callbacks run on the engine's worker threads, so they are set and
    // cleared through these methods (status_cb_mutex_); assigning the
    // std::function from another thread while a worker copies it is a data race.
    //
    // Status ("downloading", "playing", "error", "idle"). "error" and "idle"
    // are final: no more frames follow until start(). A callback already
    // being invoked may still be running when a setter returns; stop() joins it.
    void set_on_status_change(std::function<void(const std::string&)> callback);

    // Fired exactly once when the first frame is written to current_frame_,
    // whether via fast-start or chunk playback. The frame is already in
    // current_frame_ when this fires (frame_mutex_ is NOT held).
    // stop() suppresses it while workers join, then restores it so callers
    // can register before start() without a race.
    void set_on_first_frame_ready(std::function<void()> callback);

    /// Drops both callbacks, e.g. before the object they capture goes away.
    void clear_callbacks();

private:
    // Guarded by status_cb_mutex_.
    std::function<void(const std::string&)> on_status_change;
    std::function<void()> on_first_frame_ready;

    std::filesystem::path cache_root_;
    int width_, height_;
    double fps_;
    // Written by start(), read by get_current_url() on the UI thread; worker
    // threads only read it, and are joined before start() writes again.
    mutable std::mutex url_mutex_;
    std::string current_url_;
    std::string cache_key_;

    std::atomic<State> state_{State::Idle};
    mutable std::mutex error_mutex_;
    std::mutex status_cb_mutex_;
    std::string last_error_;

    static constexpr int MAX_FIRST_CHUNK_CACHE = 10;
    bool continuous_streaming_ = false;
    int chunk_duration_sec_ = 300;
    int fast_chunk_duration_sec_ = 4;

    std::atomic<bool> running_{false};
    std::atomic<pid_t> ffmpeg_pid_ = -1;
    std::atomic<long> seek_ms_{0};
    std::thread processing_thread_;
    std::mutex prefetch_mutex_;  // guards prefetch_thread_ across stop() and processing_thread_
    std::thread prefetch_thread_;

    std::vector<uint8_t> current_frame_;
    std::mutex frame_mutex_;
    std::chrono::steady_clock::time_point last_frame_time_;

    std::atomic<bool> first_frame_fired_{false};

    // Command construction helpers
    std::string build_ytdlp_command(const std::filesystem::path& output_path, int start_sec, int end_sec) const;
    std::string build_ffmpeg_command(const std::filesystem::path& input_path, const std::filesystem::path& output_path) const;
    std::string build_ffmpeg_pipe_command(const std::filesystem::path& input_path) const;

    // A failure only records last_error_. Whether it is fatal is up to the
    // playback thread: a failed prefetch usually means the video ended.
    bool download_and_process_chunk(int chunk_index, int start_sec_override = -1);
    // The chunk playback starts from: retried, because YouTube intermittently
    // refuses one of the two simultaneous start-up downloads.
    bool download_initial_chunk(int chunk_index, int start_sec);
    // Download a short clip and stream its frames directly via ffmpeg pipe,
    // so playback starts immediately without waiting for a full chunk to be encoded.
    bool play_fast_chunk(int start_sec, int duration_sec);
    void play_continuous_stream(long seek_ms);
    bool play_decoded_pipe(const std::string& command);
    std::filesystem::path chunk_mp4_path(int chunk_index) const;
    std::filesystem::path chunk_bin_path(int chunk_index) const;
    std::filesystem::path fast_chunk_mp4_path() const;
    std::string effective_cache_key() const;
    void cleanup_chunk(int chunk_index);
    void cleanup_non_first_chunks();
    void evict_oldest_first_chunks();
    void set_last_error(const std::string& msg);
    void notify_status(const std::string& s);
};

} // namespace Shared
