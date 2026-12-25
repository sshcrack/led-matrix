#include "WeatherParser.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <optional>

#include "WeatherPreviewFixture.h"
#include "cpr/cpr.h"
#include "nlohmann/json.hpp"
#include "spdlog/spdlog.h"

namespace {
using namespace std::chrono;

std::string api_url(const std::string& lat, const std::string& lon)
{
    return "https://api.open-meteo.com/v1/forecast?latitude=" + lat + "&longitude=" + lon +
           "&current=temperature_2m,relative_humidity_2m,is_day,weather_code,cloud_cover,wind_speed_10m,wind_direction_10m,snow_depth"
           "&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max,sunrise,sunset"
           "&timezone=auto";
}

std::optional<year_month_day> parse_date(const std::string& iso)
{
    int y = 0;
    unsigned m = 0, d = 0;
    if (std::sscanf(iso.c_str(), "%d-%u-%u", &y, &m, &d) != 3)
        return std::nullopt;
    const year_month_day date{year{y}, month{m}, day{d}};
    return date.ok() ? std::optional(date) : std::nullopt;
}

std::string day_name(const std::string& iso)
{
    static constexpr std::array<const char*, 7> names{"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
    const auto date = parse_date(iso);
    return date ? names[weekday{sys_days{*date}}.c_encoding()] : "";
}

// "2026-05-15T05:30" -> "05:30"
std::string clock_part(const std::string& iso)
{
    const auto t = iso.find('T');
    return t == std::string::npos ? "" : iso.substr(t + 1, 5);
}

std::optional<system_clock::time_point> parse_local_time(const std::string& iso, int utc_offset_seconds)
{
    const auto date = parse_date(iso);
    int h = 0, min = 0;
    if (!date || std::sscanf(clock_part(iso).c_str(), "%d:%d", &h, &min) != 2)
        return std::nullopt;
    return sys_days{*date} + hours{h} + minutes{min} - seconds{utc_offset_seconds};
}

// Open-Meteo sends null for values a model does not have.
template <typename T>
T value_or(const nlohmann::json& object, const char* key, T fallback)
{
    const auto it = object.find(key);
    return it != object.end() && it->is_number() ? it->get<T>() : fallback;
}
template <typename T>
T entry_or(const nlohmann::json& daily, const char* key, size_t index, T fallback)
{
    const auto it = daily.find(key);
    return it != daily.end() && it->is_array() && index < it->size() && !(*it)[index].is_null() ? (*it)[index].get<T>() : fallback;
}
}  // namespace

std::string WeatherParser::describe(int code, bool is_day)
{
    switch (code) {
        case 0:
            return is_day ? "Sunny" : "Clear";
        case 1:
            return is_day ? "Mostly sunny" : "Mostly clear";
        case 2:
            return "Partly cloudy";
        case 3:
            return "Cloudy";
        case 45:
            return "Fog";
        case 48:
            return "Icy fog";
        case 51:
            return "Light drizzle";
        case 53:
            return "Drizzle";
        case 55:
            return "Heavy drizzle";
        case 56:
        case 57:
            return "Icy drizzle";
        case 61:
            return "Light rain";
        case 63:
            return "Rain";
        case 65:
            return "Heavy rain";
        case 66:
        case 67:
            return "Freezing rain";
        case 71:
            return "Light snow";
        case 73:
            return "Snow";
        case 75:
            return "Heavy snow";
        case 77:
            return "Snow grains";
        case 80:
            return "Light showers";
        case 81:
            return "Showers";
        case 82:
            return "Heavy showers";
        case 85:
        case 86:
            return "Snow showers";
        case 95:
            return "Thunder";
        case 96:
        case 99:
            return "Hail";
        default:
            return "Weather";
    }
}

std::expected<std::string, std::string> WeatherParser::fetch_api(const std::string& lat, const std::string& lon)
{
    if (auto fixture = WeatherPreviewFixture::api_response())
        return *std::move(fixture);

    const cpr::Response r = cpr::Get(cpr::Url{api_url(lat, lon)}, cpr::Timeout{5000L});
    if (r.status_code != 200) {
        const std::string detail = !r.error.message.empty() ? r.error.message : r.text;
        return std::unexpected("Could not fetch weather API (HTTP " + std::to_string(r.status_code) + "): " + detail);
    }
    return r.text;
}

std::expected<WeatherData, std::string> WeatherParser::parse_weather_data(const std::string& str_data)
{
    try {
        const auto json = nlohmann::json::parse(str_data);
        if (!json.contains("current") || !json.at("current").is_object() || !json.contains("daily") || !json.at("daily").is_object())
            return std::unexpected("Missing required fields in weather data");
        const auto& now = json.at("current");
        const auto& daily = json.at("daily");
        if (!now.contains("weather_code") || !now.contains("temperature_2m"))
            return std::unexpected("Missing required fields in current weather data");

        WeatherData data;
        data.weather_code = now.at("weather_code").get<int>();
        data.temperature = now.at("temperature_2m").get<float>();
        data.is_day = value_or(now, "is_day", 1) != 0;
        data.description = describe(data.weather_code, data.is_day);
        data.humidity = std::clamp(value_or(now, "relative_humidity_2m", 0.0f) / 100.0f, 0.0f, 1.0f);
        data.wind_speed = value_or(now, "wind_speed_10m", 0.0f);
        data.wind_direction = value_or(now, "wind_direction_10m", 270.0f);
        data.cloud_cover = std::clamp(value_or(now, "cloud_cover", 0.0f) / 100.0f, 0.0f, 1.0f);
        data.snow_depth = std::max(0.0f, value_or(now, "snow_depth", 0.0f));
        data.utc_offset_seconds = value_or(json, "utc_offset_seconds", 0);
        data.observed_at = parse_local_time(now.contains("time") && now.at("time").is_string() ? now.at("time").get<std::string>() : "",
                                            data.utc_offset_seconds)
                               .value_or(system_clock::now());

        const auto rounded = [&](const char* key, size_t i) { return static_cast<int>(std::lround(entry_or(daily, key, i, 0.0f))); };
        data.today_min = rounded("temperature_2m_min", 0);
        data.today_max = rounded("temperature_2m_max", 0);
        data.sunrise = clock_part(entry_or(daily, "sunrise", 0, std::string{}));
        data.sunset = clock_part(entry_or(daily, "sunset", 0, std::string{}));

        // Day 0 is today: the picture shows it already.
        const size_t days = daily.contains("time") && daily.at("time").is_array() ? daily.at("time").size() : 0;
        for (size_t i = 1; i < std::min<size_t>(days, 4); ++i)
            data.forecast.push_back({day_name(entry_or(daily, "time", i, std::string{})), entry_or(daily, "weather_code", i, 0),
                                     rounded("temperature_2m_min", i), rounded("temperature_2m_max", i),
                                     entry_or(daily, "precipitation_probability_max", i, 0.0f) / 100.0f});
        return data;
    }
    catch (const std::exception& ex) {
        return std::unexpected("Could not parse json: " + std::string(ex.what()));
    }
}

std::expected<WeatherData, std::string> WeatherParser::fetch(const std::string& lat, const std::string& lon)
{
    // Not and_then(): the Pi toolchain's library predates it.
    const auto body = fetch_api(lat, lon);
    if (!body)
        return std::unexpected(body.error());
    return parse_weather_data(*body);
}
