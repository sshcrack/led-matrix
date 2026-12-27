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
    /// Tempo of a Spotify track from ReccoBeats (no key needed); 0 when it does
    /// not know the track, an error when the request failed.
    [[nodiscard]] static std::expected<float, std::string> get_track_tempo(const std::string& track_id, std::stop_token stop = {});
};
