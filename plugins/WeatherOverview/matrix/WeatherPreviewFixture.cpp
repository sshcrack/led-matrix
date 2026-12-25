#include "WeatherPreviewFixture.h"

#include <cstdlib>
#include <mutex>
#include <nlohmann/json.hpp>
#include <string>
#include <string_view>

namespace {
std::mutex fixture_mutex;
std::optional<std::string> fixture_response;

nlohmann::json make_response(const nlohmann::json& options)
{
    const auto forecast = options.value("forecast", nlohmann::json::array({3, 0, 71}));
    return {
        {"utc_offset_seconds", 3600},
        {"current",
         {{"time", options.value("time", "2026-11-14T12:00")},
          {"temperature_2m", options.value("temperature", 11.4)},
          {"relative_humidity_2m", options.value("humidity", 72)},
          {"is_day", options.value("is_day", 1)},
          {"weather_code", options.value("code", 61)},
          {"cloud_cover", options.value("clouds", 78)},
          {"wind_speed_10m", options.value("wind", 14.0)},
          {"wind_direction_10m", 250},
          {"snow_depth", 0.0}}},
        {"daily",
         {{"time", {"2026-11-14", "2026-11-15", "2026-11-16", "2026-11-17"}},
          {"weather_code", {61, forecast.at(0), forecast.at(1), forecast.at(2)}},
          {"temperature_2m_max", {12.0, 10.0, 13.0, 2.0}},
          {"temperature_2m_min", {6.0, 5.0, 4.0, -2.0}},
          {"precipitation_probability_max", {80, 40, 5, 65}},
          {"sunrise", {"2026-11-14T07:31", "2026-11-15T07:33", "2026-11-16T07:34", "2026-11-17T07:36"}},
          {"sunset", {"2026-11-14T16:32", "2026-11-15T16:31", "2026-11-16T16:29", "2026-11-17T16:28"}}}},
    };
}

class Provider final : public Previews::DataProvider {
public:
    [[nodiscard]] std::string_view id() const override { return WeatherPreviewFixture::InputId; }

    void begin(const Previews::RunContext& context) override
    {
        const auto options = context.options_for(id());
        if (!WeatherPreviewFixture::enabled() && options.empty())
            return;
        auto response = make_response(options).dump();
        std::lock_guard lock(fixture_mutex);
        fixture_response = std::move(response);
    }

    void update(const Scenes::SceneFrameContext&) override {}

    void end() noexcept override
    {
        std::lock_guard lock(fixture_mutex);
        fixture_response.reset();
    }
};
}  // namespace

namespace WeatherPreviewFixture {
bool enabled()
{
    const char* value = std::getenv("LED_MATRIX_PREVIEW_OFFLINE");
    return value != nullptr && *value != '\0' && std::string_view(value) != "0";
}

std::optional<std::string> api_response()
{
    std::lock_guard lock(fixture_mutex);
    return fixture_response;
}

std::unique_ptr<Previews::DataProvider> make_provider()
{
    return std::make_unique<Provider>();
}
}  // namespace WeatherPreviewFixture
