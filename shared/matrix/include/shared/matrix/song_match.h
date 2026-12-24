#pragma once

// Song scenes: scenes made for one specific song (plugins/SongScenes,
// docs/SONG_SCENES.md). A song scene carries the tag "song-scene" plus the
// tags that say which recording it belongs to:
//
//   song:<spotify track id>            exact recording (one tag per id)
//   song-title:<artist key>|<title key> any recording with that artist and
//                                       title (remasters, compilations)
//
// Automatic Mode only plays a song scene while Spotify plays a matching
// track, and the scene's own clock follows Spotify only then. Both use
// matches() below, so the rule lives in one place.

#include <algorithm>
#include <cctype>
#include <string>
#include <string_view>
#include <vector>

namespace SongMatch {

inline constexpr std::string_view SceneTag = "song-scene";
inline constexpr std::string_view TrackTagPrefix = "song:";
inline constexpr std::string_view TitleTagPrefix = "song-title:";

namespace Detail {

/// Visit lowercase ASCII letters and digits, with single spaces between words.
/// Bytes outside ASCII are preserved. A false result stops the scan.
template <typename Visit>
bool visit_normalized(std::string_view text, Visit visit)
{
    bool started = false;
    bool space = false;
    for (const char raw : text) {
        const auto c = static_cast<unsigned char>(raw);
        if (c >= 0x80 || std::isalnum(c)) {
            if (space && started && !visit(' '))
                return false;
            space = false;
            started = true;
            if (!visit(c >= 0x80 ? raw : static_cast<char>(std::tolower(c))))
                return false;
        }
        else if (raw != '\'') {
            space = true;
        }
    }
    return true;
}

inline bool normalized_equals(std::string_view text, std::string_view key)
{
    const bool prefix_matches = visit_normalized(text, [&](char c) {
        if (key.empty() || key.front() != c)
            return false;
        key.remove_prefix(1);
        return true;
    });
    return prefix_matches && key.empty();
}

inline std::string_view title_without_release(std::string_view title)
{
    if (const auto dash = title.find(" - "); dash != std::string_view::npos && dash > 0)
        title = title.substr(0, dash);
    if (const auto paren = title.find(" ("); paren != std::string_view::npos && paren > 0)
        title = title.substr(0, paren);
    return title;
}

}  // namespace Detail

inline std::string normalize(std::string_view text)
{
    std::string out;
    out.reserve(text.size());
    Detail::visit_normalized(text, [&](char c) {
        out.push_back(c);
        return true;
    });
    return out;
}

/// Title without release decorations: "Song 2 - 2012 Remaster" -> "song 2",
/// "Nobody To Love - Radio Edit" -> "nobody to love", "Foo (Live)" -> "foo".
inline std::string title_key(std::string_view title)
{
    return normalize(Detail::title_without_release(title));
}

inline std::string title_tag(std::string_view artist, std::string_view title)
{
    return std::string(TitleTagPrefix) + normalize(artist) + "|" + title_key(title);
}

inline std::string track_tag(std::string_view track_id)
{
    return std::string(TrackTagPrefix) + std::string(track_id);
}

inline bool is_song_scene(const std::vector<std::string>& tags)
{
    return std::find(tags.begin(), tags.end(), SceneTag) != tags.end();
}

/// True when the tags claim the playing track. `artist` is Spotify's first
/// artist name, `title` the track name; either may be empty.
inline bool matches(const std::vector<std::string>& tags, std::string_view track_id, std::string_view artist, std::string_view title)
{
    for (std::string_view tag : tags) {
        if (!track_id.empty() && tag.starts_with(TrackTagPrefix) && tag.substr(TrackTagPrefix.size()) == track_id)
            return true;
        if (artist.empty() || title.empty() || !tag.starts_with(TitleTagPrefix))
            continue;
        tag.remove_prefix(TitleTagPrefix.size());
        const auto split = tag.find('|');
        if (split != std::string_view::npos && Detail::normalized_equals(artist, tag.substr(0, split)) &&
            Detail::normalized_equals(Detail::title_without_release(title), tag.substr(split + 1)))
            return true;
    }
    return false;
}

}  // namespace SongMatch
