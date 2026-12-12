#include "other_routes.h"

#include <shared/common/remote_render_protocol.h>
#include <spdlog/spdlog.h>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <random>

#include "matrix_control/LiveFrameSnapshot.h"
#include "matrix_control/SceneLabRuntime.h"
#include "nlohmann/json.hpp"
#include "server.h"
#include "shared/common/utils/utils.h"
#include "shared/matrix/audio_state.h"
#include "shared/matrix/diagnostics.h"
#include "shared/matrix/interrupt.h"
#include "shared/matrix/music_layer.h"
#include "shared/matrix/plugin_loader/loader.h"
#include "shared/matrix/post.h"
#include "shared/matrix/remote_render.h"
#include "shared/matrix/runtime_inputs.h"
#include "shared/matrix/server/MimeTypes.h"
#include "shared/matrix/server/common.h"
#include "shared/matrix/server/desktop_hub.h"
#include "shared/matrix/server/server_utils.h"
#include "shared/matrix/utils/canvas_image.h"
#include "shared/matrix/utils/consts.h"
#include "shared/matrix/utils/image_fetch.h"
#include "shared/matrix/utils/shared.h"

using json = nlohmann::json;

namespace {
// True when `candidate` is `base` itself or lives underneath it, compared
// component-wise so sibling directories with a shared name prefix (e.g.
// ".../web" vs ".../web-secrets") are not treated as contained.
bool is_within(const std::filesystem::path &candidate, const std::filesystem::path &base)
{
    auto candidate_it = candidate.begin();
    auto base_it = base.begin();
    for (; base_it != base.end(); ++base_it, ++candidate_it) {
        if (candidate_it == candidate.end() || *candidate_it != *base_it)
            return false;
    }
    return true;
}

#ifndef LED_MATRIX_SHARE_DIR
#define LED_MATRIX_SHARE_DIR "."
#endif

// Directory holding a plugin's runtime web UI bundle (ui.json, ui.js, ui.css):
// the plugin's own folder first (<plugin dir>/web, so a plugin can be dropped in
// with its UI), then the bundle shipped with the web app
// (<share>/web/plugin-ui/<Name>). Empty path when the plugin ships none.
std::filesystem::path plugin_ui_dir(const Plugins::BasicPlugin &plugin)
{
    const auto name = plugin.get_plugin_name();
    std::vector<std::filesystem::path> candidates;
    if (const auto location = plugin.get_plugin_location(); !location.empty())
        candidates.push_back(std::filesystem::path(location).parent_path() / "web");
    candidates.push_back(get_share_dir("led-matrix", LED_MATRIX_SHARE_DIR) / "web" / "plugin-ui" / name);
    std::error_code ec;
    for (const auto &dir : candidates)
        if (std::filesystem::is_regular_file(dir / "ui.json", ec) && std::filesystem::is_regular_file(dir / "ui.js", ec))
            return dir;
    return {};
}
} // namespace

std::unique_ptr<Server::router_t> Server::add_other_routes(std::unique_ptr<router_t> router, const Dependencies& deps)
{
    Config::MainConfig* cfg = deps.config;
    DesktopHub* hub = deps.desktop_hub;
    const int matrix_width = deps.matrix_width;
    const int matrix_height = deps.matrix_height;
    // Root redirect
    router->http_get("/", [](auto req, auto)
                     {
        auto response = req->create_response(restinio::status_see_other())
            .append_header(restinio::http_field::location, "/web/");
        Server::add_cors_headers(response);
        return response.done(); });

    // Serve the app root. The path is relative to web_dir, so it must be
    // relative: an absolute "/web/" would replace the base directory and
    // resolve to "/web/" at the filesystem root.
    router->http_get("/web", [](auto req, auto)
                     { return handle_web_request(req, ""); });

    // Static file serving
    router->http_get("/web/:path(.*)", [](auto req, auto params)
                     {
                         const auto requested_path = params["path"];
                         return handle_web_request(req, requested_path); });

    router->http_get("/uploads/:filename", [](auto req, auto params)
                     {
        const auto filename = std::string(params["filename"]);
        const std::filesystem::path file_path = Constants::upload_dir / filename;
        if (!std::filesystem::exists(file_path)) {
            return reply_with_error(req, "File not found", restinio::status_not_found());
        }

        // Prevent directory traversal
        if (filename.find("..") != std::string::npos || filename.find("/") != std::string::npos) {
            return reply_with_error(req, "Invalid path", restinio::status_forbidden());
        }
        std::error_code can_ec;
        const auto canonical = std::filesystem::canonical(file_path, can_ec);
        std::error_code upload_ec;
        const auto canonical_upload = std::filesystem::canonical(Constants::upload_dir, upload_ec);
        if (can_ec || upload_ec) {
            return reply_with_error(req, "Invalid path", restinio::status_forbidden());
        }
        if (!is_within(canonical, canonical_upload)) {
            return reply_with_error(req, "Invalid path", restinio::status_forbidden());
        }

        const string ext = file_path.extension();
        const string content_type = MimeTypes::getType("file" + ext);
        auto response = req->create_response(restinio::status_ok())
            .append_header_date_field()
            .append_header(restinio::http_field::content_type, content_type);
        Server::add_cors_headers(response);
        return response.set_body(restinio::sendfile(file_path)).done(); });


    // Installed plugins plus the web-UI extension API version this daemon
    // understands, and for plugins that ship a runtime UI bundle where to get it
    // (react-web/src/core/pluginRegistry.ts loads it from /plugin_ui/<Name>/<file>).
    router->http_get("/plugin_ui", [](auto req, auto)
                     {
        json plugins = json::array();
        json web_ui = json::object();
        for (auto *plugin : Plugins::PluginManager::instance()->get_plugins())
        {
            const auto name = plugin->get_plugin_name();
            plugins.push_back(name);
            const auto dir = plugin_ui_dir(*plugin);
            if (dir.empty())
                continue;
            json entry = {{"js", "ui.js"}, {"api_version", 1}};
            std::error_code ec;
            if (std::filesystem::is_regular_file(dir / "ui.css", ec))
                entry["css"] = "ui.css";
            try
            {
                std::ifstream meta(dir / "ui.json");
                const auto parsed = json::parse(meta);
                if (parsed.contains("api_version") && parsed["api_version"].is_number_integer())
                    entry["api_version"] = parsed["api_version"];
            }
            catch (const std::exception &e)
            {
                spdlog::warn("Plugin '{}' has an unreadable ui.json: {}", name, e.what());
                continue;
            }
            web_ui[name] = entry;
        }
        return reply_with_json(req, json{{"ui_api_version", 1}, {"plugins", plugins}, {"web_ui", web_ui}}); });

    // Runtime UI bundle files. Only the two fixed file names of a loaded plugin
    // are served, so the request can never address an arbitrary path.
    router->http_get("/plugin_ui/:name/:file", [](auto req, auto params)
                     {
        const std::string name{params["name"]};
        const std::string file{params["file"]};
        if (file != "ui.js" && file != "ui.css")
            return reply_with_error(req, "Not found", restinio::status_not_found());
        for (auto *plugin : Plugins::PluginManager::instance()->get_plugins())
        {
            if (plugin->get_plugin_name() != name)
                continue;
            const auto dir = plugin_ui_dir(*plugin);
            std::error_code ec;
            if (dir.empty() || !std::filesystem::is_regular_file(dir / file, ec))
                break;
            auto response = req->create_response(restinio::status_ok())
                                .append_header_date_field()
                                .append_header(restinio::http_field::content_type,
                                               file == "ui.js" ? "text/javascript" : "text/css")
                                .append_header(restinio::http_field::cache_control, "no-cache");
            Server::add_cors_headers(response);
            return response.set_body(restinio::sendfile(dir / file)).done();
        }
        return reply_with_error(req, "Not found", restinio::status_not_found()); });

    router->http_get("/diagnostics", [cfg, hub](auto req, auto) {
        auto result = Diagnostics::RuntimeDiagnostics::instance().snapshot();
        result["desktop_connections"] = hub->controller_count();
        const auto runtime_inputs = RuntimeInputs::snapshot();
        result["runtime_inputs"] = RuntimeInputs::to_json(runtime_inputs);
        result["operation_mode"] = cfg->get_operation_mode();
        result["director_mode"] = cfg->get_automatic_director_mode();
        result["automatic_mode"] = cfg->is_automatic_mode();
        result["configured_director_seed"] = std::to_string(cfg->get_automatic_director_seed());
        result["playback"] = PlaybackControl::diagnostics_json();
        result["scene_lab"] = SceneLabRuntime::instance().status_json(runtime_inputs);
        const auto live = LiveFrame::SnapshotStore::instance().stats();
        result["live_frame"] = {{"requests", live.requests}, {"served_generation", live.served_generation}, {"captures", live.captures}};
        const auto remote = RemoteRender::status();
        result["remote_render"] = {
            {"requested", remote.requested},
            {"frame_fresh", remote.frame_fresh},
            {"session", remote.session},
            {"last_sequence", remote.last_sequence},
            {"frame_age_ms", remote.frame_age_ms},
            {"scene", remote.scene},
            {"worker_available", remote.worker_available},
            {"worker_compatible", remote.worker_compatible},
            {"worker_protocol", remote.worker_protocol},
            {"local_protocol", RemoteRenderProtocol::Version},
            {"worker_scene_count", remote.worker_scene_count},
            {"worker_compatible_scene_count", remote.worker_compatible_scene_count}
        };

        const auto audio = AudioState::snapshot();
        result["audio"] = {
            {"available", audio.available},
            {"fresh", audio.fresh()},
            {"age_seconds", audio.age_seconds},
            {"sequence", audio.sequence},
            {"timestamp_ms", audio.timestamp_ms},
            {"bpm", audio.feature(AudioProtocol::Feature::Bpm)},
            {"beat_phase", audio.feature(AudioProtocol::Feature::BeatPhase)},
            {"beat_confidence", audio.feature(AudioProtocol::Feature::BeatConfidence)},
            {"beat_strength", audio.feature(AudioProtocol::Feature::BeatStrength)},
            {"tempo_stability", audio.feature(AudioProtocol::Feature::TempoStability)},
            {"loudness", audio.feature(AudioProtocol::Feature::Loudness)},
            {"rms", audio.feature(AudioProtocol::Feature::Rms)},
            {"kick", audio.feature(AudioProtocol::Feature::Kick)},
            {"snare", audio.feature(AudioProtocol::Feature::Snare)},
            {"hihat", audio.feature(AudioProtocol::Feature::Hihat)},
            {"onset", audio.feature(AudioProtocol::Feature::OnsetStrength)},
            {"stereo_width", audio.feature(AudioProtocol::Feature::StereoWidth)},
            {"stereo_balance", audio.feature(AudioProtocol::Feature::StereoBalance)},
            {"spectral_centroid", audio.feature(AudioProtocol::Feature::SpectralCentroid)},
            {"energy_trend", audio.feature(AudioProtocol::Feature::EnergyTrend)},
            {"drop", audio.feature(AudioProtocol::Feature::Drop)},
            {"section_change", audio.feature(AudioProtocol::Feature::SectionChange)},
            {"bands", {
                {"sub_bass", audio.feature(AudioProtocol::Feature::SubBass)},
                {"bass", audio.feature(AudioProtocol::Feature::Bass)},
                {"low_mid", audio.feature(AudioProtocol::Feature::LowMid)},
                {"mid", audio.feature(AudioProtocol::Feature::Mid)},
                {"high_mid", audio.feature(AudioProtocol::Feature::HighMid)},
                {"treble", audio.feature(AudioProtocol::Feature::Treble)},
                {"air", audio.feature(AudioProtocol::Feature::Air)}
            }}
        };

        auto *plugin_manager = Plugins::PluginManager::instance();
        result["registry"] = plugin_manager->get_validation_report().to_json();
        result["plugins"] = json::array();
        for (const auto *plugin : plugin_manager->get_plugins()) {
            result["plugins"].push_back({
                {"name", plugin->get_plugin_name()},
                {"location", plugin->get_plugin_location()}
            });
        }

        return reply_with_json(req, result);
    });

    router->http_get("/runtime_inputs", [](auto req, auto)
                     { return reply_with_json(req, RuntimeInputs::to_json(RuntimeInputs::snapshot())); });

    router->http_post("/automatic_director/seed", [cfg](auto req, auto) {
        try {
            std::uint64_t seed = 0;
            bool seed_supplied = false;
            if (!req->body().empty()) {
                const auto body = json::parse(req->body());
                if (body.contains("seed")) {
                    seed_supplied = true;
                    if (body["seed"].is_string()) {
                        const auto text = body["seed"].template get<std::string>();
                        if (text.empty() || !std::all_of(text.begin(), text.end(), [](unsigned char c) { return std::isdigit(c); }))
                            return reply_with_error(req, "seed must contain decimal digits only");
                        try {
                            std::size_t parsed = 0;
                            seed = std::stoull(text, &parsed, 10);
                            if (parsed != text.size())
                                return reply_with_error(req, "seed contains non-digits");
                        }
                        catch (const std::out_of_range&) {
                            return reply_with_error(req, "seed exceeds the 64-bit unsigned integer range");
                        }
                        catch (const std::invalid_argument&) {
                            return reply_with_error(req, "seed must contain decimal digits only");
                        }
                    }
                    else if (body["seed"].is_number_unsigned()) {
                        seed = body["seed"].template get<std::uint64_t>();
                    }
                    else if (body["seed"].is_number_integer()) {
                        const auto signed_seed = body["seed"].template get<std::int64_t>();
                        if (signed_seed <= 0)
                            return reply_with_error(req, "seed must be greater than zero");
                        seed = static_cast<std::uint64_t>(signed_seed);
                    }
                    else {
                        return reply_with_error(req, "seed must be an unsigned integer or decimal string");
                    }
                    if (seed == 0)
                        return reply_with_error(req, "seed must be greater than zero");
                }
            }
            if (!seed_supplied) {
                std::random_device random;
                seed = (static_cast<std::uint64_t>(random()) << 32U) ^ static_cast<std::uint64_t>(random());
                if (seed == 0)
                    seed = 1;
            }
            if (!cfg->set_automatic_director_seed(seed))
                return reply_with_error(req, "Could not persist Automatic Director seed", restinio::status_internal_server_error());
            return reply_with_json(req, {{"success", true}, {"seed", std::to_string(seed)}});
        }
        catch (const std::exception& e) {
            return reply_with_error(req, e.what());
        }
    });

    router->http_get("/automatic_director/mode",
                     [cfg](auto req, auto) { return reply_with_json(req, {{"mode", cfg->get_automatic_director_mode()}}); });

    router->http_post("/automatic_director/mode", [cfg](auto req, auto) {
        try {
            const auto body = json::parse(req->body());
            if (!body.is_object() || !body.contains("mode") || !body["mode"].is_string())
                return reply_with_error(req, "Expected {\"mode\": \"mixed|environment|party|chill|cozy|focus|cinema|sleep\"}");
            if (!cfg->set_automatic_director_mode(body["mode"].template get<std::string>()))
                return reply_with_error(req, "Could not persist the Automatic Mode style", restinio::status_internal_server_error());
            return reply_with_json(req, {{"mode", cfg->get_automatic_director_mode()}});
        }
        catch (const std::exception& e) {
            return reply_with_error(req, e.what());
        }
    });

    // Steady brightness: the refresh monitor follows this setting within a
    // second and reports its state in /diagnostics -> refresh.steady_brightness.
    router->http_get("/steady_brightness",
                     [cfg](auto req, auto) { return reply_with_json(req, {{"enabled", cfg->get_steady_brightness()}}); });

    router->http_post("/steady_brightness", [cfg](auto req, auto) {
        const auto body = json::parse(req->body(), nullptr, false);
        if (!body.is_object() || !body.contains("enabled") || !body["enabled"].is_boolean())
            return reply_with_error(req, "Expected {\"enabled\": true|false}");
        if (!cfg->set_steady_brightness(body["enabled"].template get<bool>()))
            return reply_with_error(req, "Could not persist the steady brightness setting", restinio::status_internal_server_error());
        return reply_with_json(req, {{"enabled", cfg->get_steady_brightness()}});
    });

    // Music layer: spectrum bars behind scenery while music plays. Scenes read
    // the switch through the "music.layer" Runtime Input (MusicLayer::live()).
    router->http_get("/music_layer", [cfg](auto req, auto) { return reply_with_json(req, {{"enabled", cfg->get_music_layer()}}); });

    router->http_post("/music_layer", [cfg](auto req, auto) {
        const auto enabled = request_param(req, "enabled");
        if (!enabled || (*enabled != "true" && *enabled != "false"))
            return reply_with_error(req, "enabled must be true or false");
        if (!cfg->set_music_layer(*enabled == "true"))
            return reply_with_error(req, "Could not persist the music layer setting", restinio::status_internal_server_error());
        MusicLayer::publish_global(cfg->get_music_layer());
        return reply_with_json(req, {{"enabled", cfg->get_music_layer()}});
    });

    router->http_get("/automatic_director/preferences",
                     [cfg](auto req, auto) { return reply_with_json(req, json(cfg->get_automatic_preferences())); });

    router->http_post("/automatic_director/preferences", [cfg](auto req, auto) {
        try {
            const auto body = json::parse(req->body());
            const auto look = body.value("look", std::string{});
            const auto preference = body.value("preference", std::string{});
            if (!cfg->set_automatic_preference(look, preference))
                return reply_with_error(req, "Could not persist Automatic Mode preference", restinio::status_internal_server_error());
            return reply_with_json(req, json(cfg->get_automatic_preferences()));
        }
        catch (const std::exception& e) {
            return reply_with_error(req, e.what());
        }
    });

    router->http_get("/list", [](auto req, auto)
                     {
        json file_list = json::array();

        auto iterator = std::filesystem::directory_iterator(Constants::post_dir);
        for (const auto &entry: iterator) {
            string file_name = entry.path().filename().string();
            if (!file_name.ends_with(".p.gif"))
                continue;

            replace(file_name, ".p.gif", ".gif");
            file_list.push_back(file_name);
        }

        return reply_with_json(req, file_list); });

    router->http_get("/image", [matrix_width, matrix_height](auto req, auto) {
        const auto qp = restinio::parse_query(req->header().query());
        if (!qp.has("url")) {
            return reply_with_error(req, "No url given");
        }

        const string remote_url{qp["url"]};
        if (!utils::is_http_url(remote_url) && !utils::resolve_local_file_url(remote_url)) {
            return reply_with_error(req, "Only http(s) URLs or files in the upload directory are supported");
        }

        auto post = std::make_unique<Post>(remote_url, true, true);
        // process_images keeps its own content-addressed cache of the scaled frames.
        auto frames = post->process_images(matrix_width, matrix_height, true);
        if (!frames.has_value() || frames->empty()) {
            return reply_with_error(req, "Could not get file", restinio::status_internal_server_error());
        }

        Magick::Blob blob;
        string content_type;
        try {
            if (frames->size() > 1) {
                for (auto &frame : *frames) frame.magick("GIF");
                Magick::writeImages(frames->begin(), frames->end(), &blob);
                content_type = "image/gif";
            }
            else {
                auto frame = frames->front();
                frame.magick("PNG");
                frame.write(&blob);
                content_type = "image/png";
            }
        }
        catch (const std::exception& e) {
            spdlog::error("Could not encode preview for {}: {}", remote_url, e.what());
            return reply_with_error(req, "Could not encode image", restinio::status_internal_server_error());
        }

        auto response = req->create_response(restinio::status_ok())
                .append_header_date_field()
                .append_header(restinio::http_field::content_type, content_type);
        Server::add_cors_headers(response);
        return response.set_body(string(static_cast<const char*>(blob.data()), blob.length())).done();
    });

    return router;
}

restinio::request_handling_status_t Server::handle_web_request(const restinio::request_handle_t &req, const restinio::string_view_t requested_path)
{
#ifndef LED_MATRIX_SHARE_DIR
#define LED_MATRIX_SHARE_DIR "."
#endif
    const std::filesystem::path web_dir = get_share_dir("led-matrix", LED_MATRIX_SHARE_DIR) / "web";

    // A missing/unreadable web_dir used to surface as a 403 "Invalid path",
    // which looks like a client problem but is really a broken install
    // (e.g. a package built with SKIP_WEB_BUILD=ON). Report it distinctly.
    std::error_code web_ec;
    const auto canonical_web = std::filesystem::canonical(web_dir, web_ec);
    if (web_ec) {
        spdlog::error("Web UI directory {} is unavailable: {}", web_dir.string(), web_ec.message());
        return reply_with_error(
            req,
            "Web UI not installed at " + web_dir.string(),
            restinio::status_internal_server_error());
    }

    std::filesystem::path file_path = web_dir / requested_path;
    if (!std::filesystem::exists(file_path)) {
        // Only client-side routes (no file extension) fall back to the SPA shell. A missing
        // file, typically a hashed chunk of the previous build requested by a tab opened before
        // an update, must 404: answering it with index.html makes the module import fail on a
        // MIME error the app cannot tell apart from a real bug.
        if (std::filesystem::path(std::string(requested_path)).has_extension())
            return reply_with_error(req, "File not found", restinio::status_not_found());
        file_path = web_dir / "index.html";
    }

    // Ensure the requested path is within the web directory
    std::error_code ec;
    const auto canonical_file = std::filesystem::canonical(file_path, ec);

    // Compare path components, not raw strings: "/…/web-evil" would pass a
    // plain string prefix test against "/…/web".
    if (ec || !is_within(canonical_file, canonical_web))
    {
        return reply_with_error(req, "Invalid path", restinio::status_forbidden());
    }

    // Serve index file if directory
    if (std::filesystem::is_directory(file_path))
        file_path = file_path / "index.html";

    if (!std::filesystem::exists(file_path))
    {
        return reply_with_error(req, "File not found", restinio::status_not_found());
    }

    const string content_type = MimeTypes::getType(file_path.string());

    spdlog::trace("Serving {}", file_path.c_str());
    auto response = req->create_response(restinio::status_ok())
                        .append_header_date_field()
                        .append_header(restinio::http_field::content_type, content_type);

    // Only Vite's content-hashed output under assets/ may be cached for good: its names change
    // with its content. Everything else keeps its name across builds (index.html, sw.js,
    // registerSW.js, the manifest, icons) and must be revalidated, or the browser keeps an old
    // shell or service worker that points at the previous build after an update.
    const auto relative = canonical_file.lexically_relative(canonical_web);
    if (!relative.empty() && *relative.begin() == "assets")
        response.append_header(restinio::http_field::cache_control, "public, max-age=31536000, immutable");
    else
        response.append_header(restinio::http_field::cache_control, "no-cache");

    Server::add_cors_headers(response);
    return response.set_body(restinio::sendfile(file_path)).done();
}