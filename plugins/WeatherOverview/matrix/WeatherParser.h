#pragma once

#include <chrono>
#include <expected>
#include <string>
#include <vector>

struct ForecastDay {
    std::string day_name;
    int weather_code = 0;
    int temperature_min = 0;
    int temperature_max = 0;
    float precipitation_chance = 0.0f;  // 0..1
};

struct WeatherData {
    std::string description{"No data"};
    int weather_code = 0;
    bool is_day = true;
    float temperature = 0.0f;  // Celsius
    float humidity = 0.0f;     // 0..1
    float wind_speed = 0.0f;   // km/h
    float wind_direction = 270.0f;
    float cloud_cover = 0.0f;  // 0..1
    float snow_depth = 0.0f;   // m
    int today_min = 0, today_max = 0;
    std::string sunrise, sunset;  // "HH:MM", empty when unknown
    int utc_offset_seconds = 0;
    /// When the report was taken, on the location's clock turned into UTC.
    std::chrono::system_clock::time_point observed_at{};
    std::vector<ForecastDay> forecast;  // the next three days
};

namespace WeatherParser {
/// Blocks for up to five seconds: never call it on the render thread.
[[nodiscard]] std::expected<std::string, std::string> fetch_api(const std::string& lat, const std::string& lon);
[[nodiscard]] std::expected<WeatherData, std::string> parse_weather_data(const std::string& str_data);
[[nodiscard]] std::expected<WeatherData, std::string> fetch(const std::string& lat, const std::string& lon);
/// Short name for a WMO weather code; fits next to the picture.
[[nodiscard]] std::string describe(int code, bool is_day);
}  // namespace WeatherParser
