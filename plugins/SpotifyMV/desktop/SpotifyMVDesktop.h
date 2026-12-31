#pragma once
#include <shared/common/frame_stream.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "SpotifyMVTrackRequests.h"
#include "shared/desktop/VideoStreamEngine.h"
#include "shared/desktop/plugin/main.h"

class SpotifyMVDesktop final : public Plugins::DesktopPlugin {
public:
    SpotifyMVDesktop() = default;
    ~SpotifyMVDesktop() override;

    void render() override;
    void initialize_imgui(ImGuiContext*, ImGuiMemAllocFunc*, ImGuiMemFreeFunc*, void**) override;
    void pre_new_frame() override;
    void post_init() override;
    void load_config(std::optional<const nlohmann::json>) override;
    void save_config(nlohmann::json&) const override;
    std::string get_plugin_name() const override { return PLUGIN_NAME; }

    std::optional<std::unique_ptr<UdpPacket>>
        compute_next_packet(const std::string sceneName) override;
    std::vector<std::unique_ptr<UdpPacket>> compute_next_packets(const std::string& sceneName) override;
    void on_websocket_connected() override { frames_.reset(); }

    void on_websocket_message(const std::string message) override;

private:
    [[nodiscard]] bool is_large_payload_plugin() const override { return true; }

    // Multiple desktop controllers may be connected, but exactly one is
    // elected by the matrix as the SpotifyMV pixel/status producer.
    std::atomic<bool> producer_owner_{true};
    std::atomic<bool> tools_available_{false};
    std::mutex tools_status_mutex_;
    std::string tools_error_msg_;
    std::string last_checked_ytdlp_path_;
    // Steady-clock ns of the last tools report, 0 = never. Written by the
    // WebSocket thread (tools:probe, track:, producer:active) and the UI thread.
    std::atomic<std::int64_t> last_tools_report_ns_{0};
    // Guards track_requests_. Lock order: track_id_mutex_ before engine_mutex_.
    std::mutex track_id_mutex_;
    SpotifyMVTrackRequests track_requests_;

    static constexpr int kWidth  = 128;
    static constexpr int kHeight = 128;
    FrameStream::Sender frames_{0x04};

    // Two engines: current_engine_ actively sends frames to the matrix;
    // pending_engine_ loads the next track in the background.
    std::unique_ptr<Shared::VideoStreamEngine> current_engine_;
    std::unique_ptr<Shared::VideoStreamEngine> pending_engine_;
    std::mutex engine_mutex_;

    std::atomic<bool> search_running_{false};
    std::atomic<bool> search_command_running_{true};
    std::thread search_thread_;

    // Crossfade: steady-clock nanoseconds when the fade started, 0 = no fade.
    // One atomic value, so readers never see an active flag with a stale start.
    std::atomic<std::int64_t> crossfade_started_ns_{0};
    // Outgoing frame during a crossfade, and the freeze frame while the
    // current engine buffers. Guarded by engine_mutex_.
    std::vector<uint8_t> old_last_frame_;
    // Edited from the UI thread, read by the UDP sender thread.
    std::atomic<int> crossfade_duration_ms_{500};

    // Chunk size (seconds of video downloaded/transcoded per chunk). Smaller
    // chunks reduce the chance of a mid-playback stall on slow connections
    // (less to download before the next chunk is needed) at the cost of more
    // frequent yt-dlp/ffmpeg invocations. Configurable from the desktop UI;
    // applies to engines created after the change (not the one currently
    // playing).
    std::atomic<int> chunk_duration_sec_{20};

    // Debug counters
    std::atomic<int> total_tracks_played_{0};
    std::atomic<int> total_errors_{0};
    std::atomic<int> total_swaps_{0};

    bool refresh_tools_status(bool force = false);
    void report_tools_status();
    void on_pending_first_frame(std::uint64_t generation, const std::string& track_id);
    [[nodiscard]] bool request_is_pending(std::uint64_t generation);
    void fail_pending(std::uint64_t generation, const std::string& track_id);
    /// The engine of this request ended for good ("error"/"idle" status).
    /// Runs on that engine's own thread, so it must not stop or destroy it.
    void on_engine_ended(std::uint64_t generation, const std::string& track_id);
    [[nodiscard]] std::optional<std::chrono::milliseconds> crossfade_elapsed() const;
    [[nodiscard]] static std::int64_t steady_now_ns();
    void start_crossfade();
    void end_crossfade() { crossfade_started_ns_.store(0, std::memory_order_release); }

    void cancel_search_and_join();
    void stop_playback(bool report_status);

    void search_and_play(Shared::VideoStreamEngine* engine,
                         const std::string& track_id,
                         const std::string& song,
                         const std::string& artist,
                         const std::string& suffix,
                         bool fallback,
                         long spotify_progress_ms,
                         long spotify_duration_ms,
                         std::uint64_t generation);

    long compute_video_seek(const std::string& url, long spotify_progress_ms,
                            long spotify_duration_ms,
                            const std::atomic<bool>* running = nullptr);
};
