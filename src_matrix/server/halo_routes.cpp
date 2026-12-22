#include "halo_routes.h"

#include <spdlog/spdlog.h>

#include <nlohmann/json.hpp>

#include "halo/halo_service.h"
#include "shared/matrix/server/server_utils.h"
#include "shared/matrix/utils/shared.h"

using json = nlohmann::json;

namespace {
/// Applies a partial update; returns an error text (empty on success).
std::string apply_halo_patch(const json& patch, Halo::Settings& settings)
{
    json merged = settings;
    for (const auto& [key, value] : patch.items()) {
        if (key != "enabled" && key != "mode" && key != "brightness" && key != "color" && key != "led_count" && key != "device" &&
            key != "rotation" && key != "reverse" && key != "start_between_zones" && key != "sample_columns" && key != "sample_depth" &&
            key != "first_led" && key != "boost" && key != "protocol" && key != "scene_lights")
            return "Unknown halo setting: " + key;
        merged[key] = value;
    }
    // from_json is lenient (wrong types fall back to defaults), so check the
    // types of what the client sent first.
    const auto type_ok = [&](const char* key, bool (json::*is)() const noexcept) { return !patch.contains(key) || (patch.at(key).*is)(); };
    if (!type_ok("enabled", &json::is_boolean) || !type_ok("reverse", &json::is_boolean) ||
        !type_ok("scene_lights", &json::is_boolean) ||
        !type_ok("start_between_zones", &json::is_boolean) || !type_ok("mode", &json::is_string) || !type_ok("color", &json::is_string) ||
        !type_ok("device", &json::is_string) || !type_ok("brightness", &json::is_number_integer) ||
        !type_ok("led_count", &json::is_number_integer) || !type_ok("rotation", &json::is_number_integer) ||
        !type_ok("sample_columns", &json::is_number_integer) || !type_ok("sample_depth", &json::is_number_integer) ||
        !type_ok("first_led", &json::is_number_integer) || !type_ok("boost", &json::is_number_integer) ||
        !type_ok("protocol", &json::is_number_integer))
        return "Invalid type for a halo setting";
    Halo::Settings next = merged.get<Halo::Settings>();
    // Sanitizing would silently clamp; validate the raw values instead.
    Halo::Settings raw;
    raw.enabled = merged["enabled"];
    raw.mode = merged["mode"];
    raw.brightness = merged["brightness"];
    raw.boost = merged["boost"];
    raw.protocol = merged["protocol"];
    raw.color = merged["color"];
    raw.led_count = merged["led_count"];
    raw.device = merged["device"];
    raw.rotation = merged["rotation"];
    raw.reverse = merged["reverse"];
    raw.start_between_zones = merged["start_between_zones"];
    raw.first_led = merged["first_led"];
    if (patch.contains("led_count") && !patch.contains("first_led") && raw.led_count > 0 && raw.first_led >= raw.led_count) {
        raw.first_led = raw.led_count - 1;
        next.first_led = raw.first_led;
    }
    raw.sample_columns = merged["sample_columns"];
    raw.sample_depth = merged["sample_depth"];
    if (const auto problem = raw.validate(); !problem.empty())
        return problem;
    settings = std::move(next);
    return {};
}
}  // namespace

std::unique_ptr<Server::router_t> Server::add_halo_routes(std::unique_ptr<router_t> router, Config::MainConfig* cfg)
{
    router->http_get("/halo", [](const auto& req, auto) { return reply_with_json(req, Halo::Service::instance().status()); });

    router->http_post("/halo/test", [](const auto& req, auto) {
        const json request = json::parse(req->body(), nullptr, false);
        if (!request.is_object() || !request.contains("led_count") || !request["led_count"].is_number_integer() ||
            request["led_count"] < 0 || request["led_count"] > Halo::kMaxLeds)
            return reply_with_error(req, "Test LED count must be 1..200, or 0 to stop the test");
        Halo::Service::Alignment alignment{.led_count = request["led_count"].get<int>()};
        if (const auto first = request.find("first_led"); first != request.end()) {
            if (!first->is_number_integer() || *first < 0 || *first >= alignment.led_count)
                return reply_with_error(req, "First LED position must be within the test LED count");
            alignment.first_led = first->get<int>();
        }
        if (const auto reverse = request.find("reverse"); reverse != request.end()) {
            if (!reverse->is_boolean())
                return reply_with_error(req, "Test direction must be a boolean");
            alignment.reverse = reverse->get<bool>();
        }
        if (const auto step = request.find("step"); step != request.end()) {
            // Unknown names would convert to the first entry.
            alignment.step = step->get<Halo::TestStep>();
            if (json(alignment.step) != *step)
                return reply_with_error(req, "Unknown test step");
        }
        if (const auto protocol = request.find("protocol"); protocol != request.end()) {
            if (*protocol != 1 && *protocol != 2)
                return reply_with_error(req, "Test protocol must be 1 or 2");
            alignment.protocol = protocol->get<int>();
        }
        auto& service = Halo::Service::instance();
        service.test_alignment(alignment);
        return reply_with_json(req, service.status());
    });

    // Shows the firmware version and link errors on the strip for 10 s.
    router->http_post("/halo/firmware_status", [](const auto& req, auto) {
        auto& service = Halo::Service::instance();
        if (const auto problem = service.show_firmware_status(); !problem.empty())
            return reply_with_error(req, problem);
        return reply_with_json(req, service.status());
    });

    // Partial update: only the given keys change.
    router->http_post("/halo", [cfg](const auto& req, auto) {
        json patch;
        try {
            patch = json::parse(req->body());
        }
        catch (const std::exception& ex) {
            spdlog::warn("Invalid halo payload: {}", ex.what());
            return reply_with_error(req, "Invalid json payload");
        }
        if (!patch.is_object())
            return reply_with_error(req, "Expected a JSON object");

        Halo::Settings settings = cfg->get_halo();
        if (const auto problem = apply_halo_patch(patch, settings); !problem.empty())
            return reply_with_error(req, problem);

        const bool saved = cfg->set_halo(settings);
        Halo::Service::instance().update_settings(cfg->get_halo());
        if (!saved)
            return reply_with_error(req, "Could not save the halo settings", restinio::status_internal_server_error());
        return reply_with_json(req, Halo::Service::instance().status());
    });
    return router;
}
