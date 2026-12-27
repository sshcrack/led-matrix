#include "spotify.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "cpr/cpr.h"
#include "genre_lookup.h"
#include "shared/matrix/config/MainConfig.h"
#include "shared/matrix/execution_mode.h"
#include "shared/matrix/input_ids.h"
#include "shared/matrix/runtime_inputs.h"
#include "shared/matrix/utils/utils.h"
#include "spdlog/spdlog.h"
#include "tempo_lookup.h"

using namespace spdlog;

namespace {
/// Seconds until the next poll: every 10 s, but right after a song is due to
/// end, so its successor is not noticed up to 10 s late.
int next_poll_seconds(SpotifyState& state)
{
    const auto duration = state.get_track().get_duration();
    if (!state.is_playing() || !duration.has_value())
        return 10;
    const long remaining_ms = std::max(0L, *duration - state.get_progress_ms());
    // At least 2 s: Spotify may report the finished song for a moment.
    return static_cast<int>(std::clamp(remaining_ms / 1000 + 1, 2L, 10L));
}

void publish_spotify_runtime_input(std::optional<SpotifyState> state)
{
    if (!state.has_value() || !state->is_playing()) {
        RuntimeInputs::set_available(RuntimeInputIds::SpotifyPlayback, false);
        return;
    }

    auto track = state->get_track();
    RuntimeInputs::Signals signals{
        {"playing", true},
        {"progress_ms", static_cast<std::int64_t>(state->get_progress_ms())}
    };
    if (const auto progress = state->get_progress(); progress.has_value())
        signals.emplace("progress", static_cast<double>(*progress));
    if (const auto duration = track.get_duration(); duration.has_value())
        signals.emplace("duration_ms", static_cast<std::int64_t>(*duration));
    if (const auto id = track.get_id(); id.has_value())
        signals.emplace("track_id", *id);
    if (const auto song = track.get_song_name(); song.has_value())
        signals.emplace("track", *song);
    if (const auto artist = track.get_artist_name(); artist.has_value())
        signals.emplace("artist", *artist);
    if (const auto cover = track.get_cover(); cover.has_value())
        signals.emplace("cover_url", *cover);

    if (const auto id = track.get_id(); id.has_value() && !SceneExecution::is_headless_fixture_host()) {
        GenreLookup::instance().track_playing(*id, track.get_song_name().value_or(""), track.get_artist_name().value_or(""),
                                              track.get_artist_ids());
        TempoLookup::instance().track_playing(*id, track.get_isrc().value_or(""));
    }

    RuntimeInputs::publish(
        RuntimeInputIds::SpotifyPlayback,
        std::move(signals),
        std::chrono::seconds(30));
}
} // namespace

size_t WriteCallback(void *contents, size_t size, size_t nmemb, std::string *out) {
    const size_t totalSize(size * nmemb);
    out->append((char *) contents, totalSize);
    return totalSize;
}

bool Spotify::refresh() {
    debug("Refreshing spotify token...");
    auto spAuth = config->get_spotify();

    if (!spAuth.has_auth()) {
        error("SpotifyScenes does not have auth");
        return false;
    }

    std::string url = "https://accounts.spotify.com/api/token";

    // PKCE logins refresh with the client id alone; only older (secret-based) logins send the secret.
    cpr::Payload payload{
            {"grant_type",    "refresh_token"},
            {"refresh_token", spAuth.refresh_token.value()},
            {"client_id",     get_client_id()}
    };
    if (!spAuth.pkce && !get_client_secret().empty())
        payload.Add({"client_secret", get_client_secret()});
    auto r = cpr::Post(cpr::Url{url}, payload, cpr::Timeout{15000});

    if (r.status_code != 200) {
        if (r.status_code == 400 || r.status_code == 401)
            needs_reconnect = true;
        error("Could not refresh Spotify token (HTTP {})", r.status_code);
        return false;
    }

    debug("Saving to config...");
    return Spotify::save_resp_to_config(r.text);
}

bool Spotify::initialize() {
    GenreLookup::instance().set_spotify_fetch([this](const std::string &url) -> std::optional<json> {
        auto response = authenticated_get(url);
        if (!response.has_value() || !response->has_value())
            return std::nullopt;
        return **response;
    });
    GenreLookup::instance().set_song_bpm_key_source([this] { return song_bpm_api_key(); });
    start_control_thread();
    return true;
}

bool Spotify::save_resp_to_config(const std::string &json_resp) {
    // We don't want to print the access / refresh token to the logs
    //debug("Saving '{}' to config...", json_resp);

    auto parsed = json::parse(json_resp);
    if (!parsed.contains("access_token") || !parsed.contains("expires_in")) return false;
    string access_token;
    unsigned int expires_in_seconds;

    parsed.at("access_token").get_to(access_token);
    parsed.at("expires_in").get_to(expires_in_seconds);

    if (access_token.empty() || expires_in_seconds == 0) return false;
    const auto curr = config->get_spotify();
    string refresh_token = curr.refresh_token.value_or("");

    if (parsed.contains("refresh_token")) {
        parsed.at("refresh_token").get_to(refresh_token);
    }

    if (refresh_token.empty()) return false;
    const tmillis_t expires_in = GetTimeInMillis() + static_cast<tmillis_t>(expires_in_seconds) * 1000;
    auto spotify_struct = curr;
    spotify_struct.access_token = access_token;
    spotify_struct.refresh_token = refresh_token;
    spotify_struct.expires_at = expires_in;

    return config->set_spotify(spotify_struct);
}

Spotify::Spotify(Config::MainConfig& host_config, const bool /*allow_missing_credentials*/) : config(&host_config) {}

bool Spotify::has_auth() const
{
    return config->get_spotify().has_auth();
}

std::string Spotify::song_bpm_api_key() const
{
    const auto plugin_configs = config->get_plugin_configs();
    const auto key = plugin_configs.find("song_bpm_api_key");
    return key == plugin_configs.end() ? std::string() : key->second;
}

std::string Spotify::get_client_id() const {
    const auto saved = config->get_spotify().client_id;
    if (!saved.empty()) return saved;
    const auto value = std::getenv("SPOTIFY_CLIENT_ID");
    return value ? value : "";
}

std::string Spotify::get_client_secret() const {
    const auto saved = config->get_spotify().client_secret;
    if (!saved.empty()) return saved;
    const auto value = std::getenv("SPOTIFY_CLIENT_SECRET");
    return value ? value : "";
}

bool Spotify::store_login(const std::string& response, const bool pkce) {
    std::lock_guard lock(refresh_mtx);
    if (!save_resp_to_config(response)) return false;
    auto data = config->get_spotify();
    data.pkce = pkce;
    if (pkce)
        data.client_secret.clear();  // no longer needed, don't keep it around
    needs_reconnect = false;
    return config->set_spotify(data);
}

bool Spotify::configure(const std::string& id) {
    std::lock_guard lock(refresh_mtx);
    auto data = config->get_spotify();
    const bool changed = id != get_client_id();
    data.client_id = id;
    if (changed) {
        data.access_token.reset();
        data.refresh_token.reset();
        data.expires_at = 0;
    }
    needs_reconnect = false;
    return config->set_spotify(data);
}

Spotify::~Spotify() {
    terminate();
}

std::expected<optional<SpotifyState>, std::pair<string, std::optional<int>>> Spotify::inner_fetch_currently_playing() {
    auto res = Spotify::authenticated_get("https://api.spotify.com/v1/me/player/currently-playing?market=DE");
    if (!res.has_value()) {
        return std::unexpected(res.error());
    }

    if (!res.value().has_value()) {
        return std::nullopt;
    }

    if (!res->value().contains("item")) {
        warn("SpotifyScenes state does not contain item: {}", res->value().dump());
        return std::unexpected(make_pair("Invalid server response: " + res->value().dump(), std::nullopt));
    }

    if (res->value().contains("timestamp"))
        res->value()["timestamp"] = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::system_clock::now().time_since_epoch()).count();

    return SpotifyState(res->value());
}

/**
 * Simple curl get to the given url with spotify bearer authentication
 * @param url The url to get from
 * @return The json response or error with a string message an an optional retry-after
 */
std::expected<optional<json>, std::pair<string, std::optional<int>>>
Spotify::authenticated_get(const std::string &url, bool refresh) {
    auto data = config->get_spotify();
    if (!data.has_auth()) {
        return std::unexpected(std::make_pair("No auth data", std::nullopt));
    }

    if (data.is_expired()) {
        // Two threads may notice expiry together; only one refreshes, the
        // other re-reads the fresh token after taking the lock.
        std::lock_guard refresh_lock(refresh_mtx);
        data = config->get_spotify();
        if (data.is_expired()) {
            if (!this->refresh()) {
                return std::unexpected(std::make_pair("Could not refresh token", std::nullopt));
            }
            data = config->get_spotify();
        }
    }

    // Simple curl get to the given url with spotify bearer authentication
    CURL *curl = curl_easy_init();
    if (curl) {
        std::string readBuffer;


        // Set the URL
        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());

        // Set the Authorization header
        std::string auth_header = "Authorization: Bearer " + data.access_token.value();
        struct curl_slist *headers = nullptr;
        headers = curl_slist_append(headers, auth_header.c_str());
        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 5L);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 15L);
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);

        // Set the write callback
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &readBuffer);

        // Perform the request
        CURLcode res = curl_easy_perform(curl);
        if (res != CURLE_OK) {
            curl_slist_free_all(headers);
            curl_easy_cleanup(curl);
            return std::unexpected(
                    make_pair("curl_easy_perform() failed: " + std::string(curl_easy_strerror(res)), std::nullopt));
        }


        long http_code = 0;
        curl_easy_getinfo (curl, CURLINFO_RESPONSE_CODE, &http_code);

        if (http_code == 429) {
            int retry_after = 0;
            curl_easy_getinfo(curl, CURLINFO_RETRY_AFTER, &retry_after);
            curl_slist_free_all(headers);
            curl_easy_cleanup(curl);

            return std::unexpected(std::make_pair("Rate limited", retry_after));
        }

        // Cleanup
        curl_slist_free_all(headers);
        curl_easy_cleanup(curl);

        if (readBuffer.empty()) {
            return std::nullopt;
        }

        try {
            auto j = json::parse(readBuffer);
            if (http_code != 401 || !refresh)
                return j;

            std::string message;
            j.at("error").at("message").get_to(message);

            if (!message.contains("access") || !message.contains("expired"))
                return j;

            if (!this->refresh()) {
                return std::unexpected(std::make_pair("Could not refresh token", std::nullopt));
            }

            return this->authenticated_get(url, false);
        } catch (std::exception &ex) {
            spdlog::trace("Couldn't parse payload: {}", readBuffer);
            return std::unexpected(std::make_pair(std::string("Could not parse json: ") + ex.what(), std::nullopt));
        }
    }

    return std::unexpected(std::make_pair("Could not initialize curl!?", std::nullopt));
}

void Spotify::busy_wait(int seconds) {
    for (int i = 0; i < seconds; i++) {
        if (this->should_terminate.load())
            return;

        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
}

void Spotify::start_control_thread() {
    if (control_thread.joinable()) return;
    std::thread c_thread{[this] {
        while (!this->should_terminate) {
            if (!is_configured() || !config->get_spotify().has_auth() || needs_reconnect) {
                { std::lock_guard lock(mtx); currently_playing.reset(); }
                publish_spotify_runtime_input(std::nullopt);
                busy_wait(1);
                continue;
            }
            trace("Fetching currently playing...");
            auto data = this->inner_fetch_currently_playing();
            if (!data.has_value()) {
                if (data.error().second.has_value()) {
                    warn("Rate limited. Waiting for {}s", data.error().second.value());
                    busy_wait(data.error().second.value());
                    continue;
                }

                error("Could not get currently playing: {}", data.error().first);
                busy_wait(15);

                continue;
            }


            auto opt_state = data.value();
            std::unique_lock<std::mutex> lock(mtx);
            if (this->currently_playing.has_value()) {
                this->last_playing.emplace(this->currently_playing.value());
            } else {
                this->last_playing.reset();
            }

            if (opt_state.has_value()) {
                SpotifyState state = std::move(opt_state.value());

                auto id_opt = state.get_track().get_id();

                if (id_opt.has_value())
                    spdlog::trace("Currently playing: {}", id_opt.value());

                this->currently_playing.emplace(state);

                this->is_dirty = true;
                lock.unlock();
                auto playing = get_currently_playing();
                const int wait_seconds = playing.has_value() ? next_poll_seconds(*playing) : 10;
                publish_spotify_runtime_input(std::move(playing));
                busy_wait(wait_seconds);
            } else {
                this->currently_playing.reset();

                this->is_dirty = true;
                lock.unlock();
                publish_spotify_runtime_input(std::nullopt);
                busy_wait(15);
            }

        }

    }};


    this->control_thread = std::move(c_thread);
}

void Spotify::terminate() {
    this->should_terminate.store(true);
    if (this->control_thread.joinable())
        this->control_thread.join();
    RuntimeInputs::set_available(RuntimeInputIds::SpotifyPlayback, false);
    GenreLookup::instance().stop();
    TempoLookup::instance().stop();
    GenreLookup::instance().set_spotify_fetch({});
    GenreLookup::instance().set_song_bpm_key_source({});
}

std::optional<SpotifyState> Spotify::get_currently_playing() {
    std::lock_guard lock(mtx);
    return this->currently_playing;
}

void Spotify::set_preview_currently_playing(nlohmann::json state_json) {
    {
        std::lock_guard lock(mtx);
        if (currently_playing.has_value())
            last_playing.emplace(currently_playing.value());
        else
            last_playing.reset();
        currently_playing.emplace(std::move(state_json));
        is_dirty = true;
    }
    publish_spotify_runtime_input(get_currently_playing());
}

void Spotify::clear_preview_currently_playing() {
    {
        std::lock_guard lock(mtx);
        if (currently_playing.has_value())
            last_playing.emplace(currently_playing.value());
        currently_playing.reset();
        is_dirty = true;
    }
    publish_spotify_runtime_input(std::nullopt);
}

/**
 * Checks if the current track has changed from the previous call of this function
 */
bool Spotify::has_changed(bool update_dirty) {
    if (!this->is_dirty)
        return false;

    if (update_dirty)
        this->is_dirty = false;

    std::lock_guard lock(mtx);
    if (this->last_playing.has_value() != this->currently_playing.has_value())
        return true;

    if (!this->last_playing.has_value() || !this->currently_playing.has_value())
        return true;

    return this->last_playing->get_track().get_id() != this->currently_playing->get_track().get_id();
}