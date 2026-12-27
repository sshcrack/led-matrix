//
// Created by hendrik on 3/9/25.
//

#include "song_bpm_getter.h"

#include <chrono>
#include <cmath>
#include <expected>

#include "cpr/cpr.h"
#include "cpr/util.h"
#include "nlohmann/json.hpp"
#include "spdlog/spdlog.h"

using cpr::util::urlEncode;

std::expected<float, std::string> SongBpmApi::get_bpm(const std::string& song_name, const std::string& artist_name,
                                                      const std::string& api_key, std::stop_token stop)
{
    if (stop.stop_requested()) return std::unexpected("BPM request cancelled");
    if (api_key.empty()) {
        return std::unexpected("No API key found for SongBPM API (must be defined in pluginConfigs.song_bpm_api_key)");
    }

    const auto str_url = "https://api.getsong.co/search/?type=both&limit=1&lookup=song:" + std::string(urlEncode(song_name)) +
                         "%20artist:" + std::string(urlEncode(artist_name)) + "&api_key=" + api_key;
    auto url = cpr::Url{str_url};

    auto response = cpr::Get(url,
        cpr::ConnectTimeout{std::chrono::seconds(5)},
        cpr::Timeout{std::chrono::seconds(20)},
        cpr::LowSpeed{1024, std::chrono::seconds(10)},
        cpr::ProgressCallback{[stop](auto, auto, auto, auto, intptr_t) { return !stop.stop_requested(); }});
    if (response.status_code != 200) {
        // Returning default BPM
        return std::unexpected("Could not fetch song BPM: " + response.text);
    }

    try {
        const nlohmann::json j = nlohmann::json::parse(response.text);
        if (!j.contains("search") || !j["search"].is_array())
            return std::unexpected("Couldn't find song (most probably):" + response.text);

        const std::vector<nlohmann::json>& search = j["search"];
        if (search.empty() || !search[0].contains("tempo") || !(search[0]["tempo"].is_string()))
            return std::unexpected("Invalid JSON returned: " + j.dump());

        std::string s = search[0]["tempo"].template get<std::string>();
        spdlog::trace("Got BPM {}", s);

        const float bpm = std::stof(s);
        if (!std::isfinite(bpm) || bpm <= 0.0f)
            return std::unexpected("Song BPM must be finite and positive");
        return bpm;
    } catch (const std::exception &e) {
        return std::unexpected("Could not parse song BPM response: " + std::string(e.what()));
    }
}

namespace {
/// `id` is a Spotify track id or an ISRC.
std::expected<float, std::string> reccobeats_tempo(const std::string& id, const std::stop_token& stop)
{
    if (stop.stop_requested())
        return std::unexpected("Tempo request cancelled");

    const auto response = cpr::Get(cpr::Url{"https://api.reccobeats.com/v1/audio-features?ids=" + std::string(urlEncode(id))},
                                   cpr::Header{{"User-Agent", "led-matrix (https://github.com/sshcrack/led-matrix)"}},
                                   cpr::ConnectTimeout{std::chrono::seconds(5)}, cpr::Timeout{std::chrono::seconds(10)},
                                   cpr::ProgressCallback{[stop](auto, auto, auto, auto, intptr_t) { return !stop.stop_requested(); }});
    if (response.status_code != 200)
        return std::unexpected("Could not fetch the track tempo: HTTP " + std::to_string(response.status_code));

    try {
        const auto content = nlohmann::json::parse(response.text).at("content");
        if (content.empty())
            return 0.0f;
        const float bpm = content.at(0).at("tempo").get<float>();
        return std::isfinite(bpm) && bpm > 0.0f ? bpm : 0.0f;
    }
    catch (const std::exception& e) {
        return std::unexpected("Could not parse the track tempo: " + std::string(e.what()));
    }
}
}  // namespace

std::expected<float, std::string> SongBpmApi::get_track_tempo(const std::string& track_id, const std::string& isrc, std::stop_token stop)
{
    auto bpm = reccobeats_tempo(track_id, stop);
    // Many releases of a song are unknown by id but known by recording.
    if (bpm && *bpm <= 0.0f && !isrc.empty())
        bpm = reccobeats_tempo(isrc, stop);
    return bpm;
}
