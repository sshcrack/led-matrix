#pragma once

#include <implot.h>
#include <shared/desktop/MediaSessionMonitor.h>
#include <shared/desktop/plugin/main.h>

#include <chrono>
#include <deque>
#include <memory>
#include <mutex>
#include <nlohmann/json.hpp>
#include <shared_mutex>
#include <string>
#include <vector>

#include "AudioProcessor.h"
#include "DesktopRelevance.h"
#include "MusicAnalyzer.h"
#include "config.h"
#include "frequency_analyzer/FrequencyAnalyzer.h"
#include "frequency_analyzer/factory.h"
#include "record.h"

class AudioVisualizerDesktop final : public Plugins::DesktopPlugin {
public:
    AudioVisualizerDesktop();
    ~AudioVisualizerDesktop() override;

    void render() override;
    void load_config(std::optional<const nlohmann::json> config) override;
    void save_config(nlohmann::json &config) const override { config = cfg; }
    void before_exit() override;
    void post_init() override;
    std::optional<std::unique_ptr<UdpPacket>> compute_next_packet(std::string sceneName) override;
    int desktop_relevance(const std::string &sceneName) override;
    std::string get_plugin_name() const override { return PLUGIN_NAME; }
    void on_websocket_message(const std::string message) override;
    void initialize_imgui(ImGuiContext *im_gui_context, ImGuiMemAllocFunc *alloc_fn,
                          ImGuiMemFreeFunc *free_fn, void **user_data) override;

private:
    friend struct AudioVisualizerDesktopTestAccess;

    ImPlotContext *implotContext = nullptr;
    AudioVisualizerConfig cfg;
    std::unique_ptr<AudioProcessor> audioProcessor;
    std::unique_ptr<MusicAnalyzer> musicAnalyzer;
    std::unique_ptr<AudioRecorder::Recorder> recorder;

    std::vector<float> latestBands;
    AudioProtocol::Frame latestAnalysis;
    bool hasLatestAnalysis = false;

    struct DiagnosticSample {
        float time = 0.0f;
        float loudness = 0.0f;
        float kick = 0.0f;
        float snare = 0.0f;
        float hihat = 0.0f;
        float onset = 0.0f;
        float bpm = 0.0f;
        float beatConfidence = 0.0f;
        float tempoStability = 0.0f;
        float stereoWidth = 0.0f;
        float stereoBalance = 0.0f;
    };
    std::deque<DiagnosticSample> diagnosticHistory;
    static constexpr size_t MaxDiagnosticHistory = 600;

    mutable std::shared_mutex lastErrorMutex;
    std::string lastError;
    std::mutex stateMutex;
    /// Tempo of the playing song as sent by the matrix. Needs stateMutex.
    float tempoHint = 0.0f;
    std::chrono::steady_clock::time_point tempoHintAt{};
    /// Switch device / start capture as configured. False when capture is unavailable. Needs stateMutex.
    bool ensure_recording_locked();
    void note_level_locked(const AudioRecorder::CapturedAudioFrame &captured);
    DesktopRelevanceTracker relevance;
    std::chrono::steady_clock::time_point lastLevelAt{};
    MediaSessionMonitor mediaSessions;
    std::string currentDeviceName;

protected:
    void addConnectionSettings();
    void addAnalysisSettings();
    void addAudioSettings();
    void addDeviceSettings();
    void addMusicAnalysisSettings();
    void addVisualizer();
};
