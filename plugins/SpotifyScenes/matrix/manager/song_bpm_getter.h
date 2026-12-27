//
// Created by hendrik on 3/9/25.
//

#pragma once
#include <expected>
#include <string>
#include <stop_token>


class SongBpmApi {
public:
    [[nodiscard]] static std::expected<float, std::string> get_bpm(const std::string& song_name, const std::string& artist_name,
                                                                   const std::string& api_key, std::stop_token stop = {});
    /// Tempo of a Spotify track from ReccoBeats (no key needed), looked up by
    /// its id and else by its ISRC (may be empty); 0 when it knows neither, an
    /// error when a request failed.
    [[nodiscard]] static std::expected<float, std::string> get_track_tempo(const std::string& track_id, const std::string& isrc,
                                                                           std::stop_token stop = {});
};
