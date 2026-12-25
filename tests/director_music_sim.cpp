// Offline Automatic Director simulation against recorded music analysis.
//
// Loads the real plugin catalog (like preview_gen), replays an .audr file
// produced by tests/audio_analysis_dump through AudioState / Runtime Inputs and
// drives the daemon's own AutomaticProgramme in the order CanvasCoordinator
// uses, on simulated time. Prints the resulting timeline so director behaviour
// can be judged against real songs.
//
//   director_music_sim <song.audr> [--desktop] [--seed N] [--genre "Electro,Dance"]
//   director_music_sim --ambient <minutes> [--desktop] [--seed N]      (no music)
//
// `--moment night,cloudy,winter,christmas` fixes the time, weather, season and occasion outside.
// `--loop N` plays the song N times. Every run ends with how often scenes repeated.
#include <spdlog/spdlog.h>

#include <array>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <random>
#include <sstream>
#include <utility>

#include "matrix_control/Programme.h"
#include "shared/common/audio_protocol.h"
#include "shared/matrix/audio_state.h"
#include "shared/matrix/config/MainConfig.h"
#include "shared/matrix/input_ids.h"
#include "shared/matrix/music_style.h"
#include "shared/matrix/plugin_loader/loader.h"
#include "shared/matrix/runtime_inputs.h"
#include "shared/matrix/utils/consts.h"
#include "shared/matrix/utils/shared.h"

namespace fs = std::filesystem;

static std::vector<AudioProtocol::Frame> load_audr(const std::string& path, int& fps)
{
    std::vector<AudioProtocol::Frame> frames;
    std::ifstream in(path, std::ios::binary);
    char magic[4]{};
    uint32_t f = 0, count = 0;
    in.read(magic, 4);
    in.read(reinterpret_cast<char*>(&f), 4);
    in.read(reinterpret_cast<char*>(&count), 4);
    if (!in || std::memcmp(magic, "AUDR", 4) != 0)
        return frames;
    fps = static_cast<int>(f);
    std::vector<uint8_t> bytes;
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t len = 0;
        if (!in.read(reinterpret_cast<char*>(&len), 4) || len > 64 * 1024)
            break;
        bytes.resize(len);
        if (!in.read(reinterpret_cast<char*>(bytes.data()), len))
            break;
        AudioProtocol::Frame frame;
        if (AudioProtocol::decode(bytes, frame))
            frames.push_back(std::move(frame));
    }
    return frames;
}

namespace {
class SimulatedTime final : public TimeSource {
public:
    std::int64_t now_ms() override { return ms; }
    std::int64_t ms = 0;
};
}  // namespace

int main(int argc, char** argv)
{
    if (argc < 2) {
        std::cerr << "usage: director_music_sim song.audr|--ambient minutes [--desktop] [--seed N] [--loop N] [--moment t,w,s,o] [--genre "
                     "\"a,b\"] [--title T --artist A]\n";
        return 2;
    }
    spdlog::set_level(spdlog::level::warn);
    bool desktop = false, spotify = false;
    uint64_t seed = 7;
    int loops = 1;
    const bool ambient = std::string(argv[1]) == "--ambient";
    std::array<std::string, 4> moment;
    std::string genre, title = "Simulated", artist = "Simulated";
    for (int i = 2; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--desktop")
            desktop = true;
        else if (a == "--spotify")
            spotify = true;
        else if (a == "--seed" && i + 1 < argc)
            seed = std::stoull(argv[++i]);
        else if (a == "--loop" && i + 1 < argc)
            loops = std::max(1, std::atoi(argv[++i]));
        else if (a == "--moment" && i + 1 < argc) {
            std::stringstream parts(argv[++i]);
            for (auto& part : moment) std::getline(parts, part, ',');
        }
        else if (a == "--genre" && i + 1 < argc)
            genre = argv[++i];
        else if (a == "--title" && i + 1 < argc)
            title = argv[++i];
        else if (a == "--artist" && i + 1 < argc)
            artist = argv[++i];
    }

    int fps = 30;
    std::vector<AudioProtocol::Frame> frames;
    if (ambient) {
        fps = 5;
        frames.resize(static_cast<size_t>((argc > 2 ? std::max(1, std::atoi(argv[2])) : 60) * 60 * fps));
    }
    else {
        const auto song = load_audr(argv[1], fps);
        for (int i = 0; i < loops; ++i) frames.insert(frames.end(), song.begin(), song.end());
        for (size_t i = 0; i < frames.size(); ++i) frames[i].sequence = static_cast<uint32_t>(i + 1);
    }
    if (frames.empty()) {
        std::cerr << "could not read " << argv[1] << '\n';
        return 1;
    }

    const fs::path cfg_path = fs::temp_directory_path() / ("director_sim-" + std::to_string(std::random_device{}()) + ".json");
    auto* config = new Config::MainConfig(cfg_path.string());
    const auto pl = Plugins::PluginManager::instance();
    pl->initialize();
    pl->attach_host_config(config);
    pl->attach_matrix_size(128, 128);

    config->set_automatic_director_seed(seed);
    SimulatedTime time;
    auto programme = std::make_unique<AutomaticProgramme>(config, &time, RuntimeInputs::snapshot, AutomaticDirector::OffloadRule{});
    programme->ensure_catalog();
    constexpr int TickMs = 200;
    const int framesPerTick = std::max(1, fps * TickMs / 1000);
    const auto t0 = std::chrono::steady_clock::now();
    size_t fed = 0;
    auto publish = [&](size_t index) {
        // Feed every analysis frame on the audio timeline (as the UDP stream would).
        index = std::min(index, frames.size() - 1);
        for (; !ambient && fed <= index; ++fed)
            AudioState::update(frames[fed], t0 + std::chrono::microseconds(static_cast<int64_t>(fed * 1e6 / fps)));
        if (desktop)
            RuntimeInputs::set_available(RuntimeInputIds::Desktop, true, {{"connected", true}});
        if (!moment[0].empty())
            RuntimeInputs::publish(RuntimeInputIds::Environment,
                                   {{"time_override", moment[0]},
                                    {"weather_override", moment[1].empty() ? "auto" : moment[1]},
                                    {"season_override", moment[2].empty() ? "auto" : moment[2]},
                                    {"occasions", moment[3].empty() ? "none" : moment[3]}},
                                   std::chrono::hours(1));
        if (!genre.empty())
            RuntimeInputs::publish(RuntimeInputIds::MusicGenre,
                                   {{"track_id", std::string("sim")}, {"genres", genre}, {"source", std::string("sim")}},
                                   std::chrono::seconds(30));
        if (spotify)
            RuntimeInputs::publish(RuntimeInputIds::SpotifyPlayback,
                               {{"playing", true}, {"track_id", std::string("sim")}, {"track", title}, {"artist", artist},
                                {"progress_ms", static_cast<double>(index) * 1000.0 / fps},
                                {"duration_ms", static_cast<double>(frames.size()) * 1000.0 / fps}},
                               std::chrono::seconds(30));
    };

    size_t frame = 0;
    publish(0);
    std::map<std::string, double> screen_time;
    std::vector<std::string> order;
    int presentations = 0;
    programme->begin_run();
    std::shared_ptr<Scenes::Scene> successor;
    while (frame < frames.size()) {
        publish(frame);
        const auto inputs = RuntimeInputs::snapshot();
        const auto scene = successor ? std::exchange(successor, nullptr) : programme->next(inputs);
        if (!scene)
            break;
        const auto ranked = programme->last_decision().ranked;
        const auto [planned, grace] = programme->begin(scene, inputs);
        const auto handoff_requested = programme->start(scene);
        const double start = static_cast<double>(frame) / fps;
        std::string reason = "end of track";
        tmillis_t elapsed = 0;
        Programme::Result result;
        while (frame < frames.size()) {
            frame += static_cast<size_t>(framesPerTick);
            elapsed += TickMs;
            time.ms += TickMs;
            publish(frame);
            if (handoff_requested()) {
                reason = programme->switch_reason();
                result.early_exit = true;
                break;
            }
            if (elapsed >= planned + grace) {
                reason = "hard deadline";
                break;
            }
        }
        if (programme->finished(scene, result))
            successor = programme->successor(scene);
        programme->round_ended();
        const double end = std::min(static_cast<double>(frame), static_cast<double>(frames.size())) / fps;
        const auto key = AutomaticDirector::look_key(*scene);
        screen_time[key] += end - start;
        order.push_back(scene->get_name());
        ++presentations;
        const auto style = MusicStyle::describe(RuntimeInputs::snapshot());
        std::printf("%6.1fs %-34s planned %4.1fs shown %5.1fs  [%s %.0f%% %s] -> %s\n", start, key.c_str(), planned / 1000.0,
                    end - start, std::string(MusicStyle::name(style.dominant)).c_str(),
                    style.weights[static_cast<size_t>(style.dominant)] * 100.0f, style.source.c_str(), reason.c_str());
        if (std::getenv("SIM_TOP")) {
            for (size_t i = 0; i < std::min<size_t>(5, ranked.size()); ++i)
                std::printf("          #%zu %-36s %.2f\n", i + 1, AutomaticDirector::look_key(*ranked[i].scene).c_str(), ranked[i].score);
        }
    }
    std::printf("\n%d presentations over %.0fs (mean %.1fs)\n", presentations, frames.size() / static_cast<double>(fps),
                frames.size() / static_cast<double>(fps) / std::max(1, presentations));
    std::vector<std::pair<double, std::string>> sorted;
    for (const auto& [k, v] : screen_time) sorted.emplace_back(v, k);
    std::sort(sorted.rbegin(), sorted.rend());
    for (const auto& [v, k] : sorted) std::printf("  %5.1fs  %s\n", v, k.c_str());

    // Repetition: how many different scenes, how often the most frequent one came
    // back, and how many other scenes ran between two showings of the same one.
    std::map<std::string, std::vector<size_t>> shown;
    for (size_t i = 0; i < order.size(); ++i) shown[order[i]].push_back(i);
    size_t most = 0, closest = order.size();
    std::string favourite;
    for (const auto& [name, at] : shown) {
        if (at.size() > most) {
            most = at.size();
            favourite = name;
        }
        for (size_t i = 1; i < at.size(); ++i) closest = std::min(closest, at[i] - at[i - 1] - 1);
    }
    std::printf("\nvariety: %zu scenes in %zu presentations, most shown %s x%zu, closest repeat after %zu others\n", shown.size(),
                order.size(), favourite.c_str(), most, closest);

    programme.reset();
    pl->delete_references();
    pl->destroy_plugins();
    std::error_code ignored;
    fs::remove(cfg_path, ignored);
    std::_Exit(0);
}
