#include "shared/desktop/SelfUpdate.h"
#include "shared/desktop/config.h"
#include "shared/desktop/plugin_loader/loader.h"
#include <spdlog/spdlog.h>
#include <shared/common/utils/utils.h>
#include "shared/desktop/utils.h"
#include <iostream>
#include <fstream>
#include <mutex>

// General class special member functions
Config::General::General(const General &other)
{
    std::shared_lock<std::shared_mutex> lock(other.mutex_);
    hostname = other.hostname;
    autostart = other.autostart;
    port = other.port;
    fpsLimit = other.fpsLimit;
    udpFpsLimit = other.udpFpsLimit;
    turnMatrixOffOnExit = other.turnMatrixOffOnExit;
    turnMatrixOnOnStart = other.turnMatrixOnOnStart;
    followLaptopLid = other.followLaptopLid;
    ytdlpPath = other.ytdlpPath;
    apiToken = other.apiToken;
}

Config::General &Config::General::operator=(const General &other)
{
    if (this != &other)
    {
        std::unique_lock<std::shared_mutex> lock1(mutex_, std::defer_lock);
        std::shared_lock<std::shared_mutex> lock2(other.mutex_, std::defer_lock);
        std::lock(lock1, lock2);

        hostname = other.hostname;
        autostart = other.autostart;
        port = other.port;
        fpsLimit = other.fpsLimit;
        udpFpsLimit = other.udpFpsLimit;
        turnMatrixOffOnExit = other.turnMatrixOffOnExit;
        turnMatrixOnOnStart = other.turnMatrixOnOnStart;
        followLaptopLid = other.followLaptopLid;
        ytdlpPath = other.ytdlpPath;
        apiToken = other.apiToken;
    apiToken = other.apiToken;
    }
    return *this;
}

Config::General::General(General &&other) noexcept
{
    std::unique_lock<std::shared_mutex> lock(other.mutex_);
    hostname = std::move(other.hostname);
    autostart = other.autostart;
    port = other.port;
    fpsLimit = other.fpsLimit;
    udpFpsLimit = other.udpFpsLimit;
    turnMatrixOffOnExit = other.turnMatrixOffOnExit;
    turnMatrixOnOnStart = other.turnMatrixOnOnStart;
    followLaptopLid = other.followLaptopLid;
    ytdlpPath = std::move(other.ytdlpPath);
    apiToken = std::move(other.apiToken);
}

Config::General &Config::General::operator=(General &&other) noexcept
{
    if (this != &other)
    {
        std::unique_lock<std::shared_mutex> lock1(mutex_, std::defer_lock);
        std::unique_lock<std::shared_mutex> lock2(other.mutex_, std::defer_lock);
        std::lock(lock1, lock2);

        hostname = std::move(other.hostname);
        autostart = other.autostart;
        port = other.port;
        fpsLimit = other.fpsLimit;
        udpFpsLimit = other.udpFpsLimit;
        turnMatrixOffOnExit = other.turnMatrixOffOnExit;
        turnMatrixOnOnStart = other.turnMatrixOnOnStart;
        followLaptopLid = other.followLaptopLid;
        ytdlpPath = std::move(other.ytdlpPath);
        apiToken = std::move(other.apiToken);
    apiToken = std::move(other.apiToken);
    }
    return *this;
}

bool Config::General::isAutostartEnabled() const
{
    std::shared_lock<std::shared_mutex> lock(mutex_);
    return autostart;
}

void Config::General::setAutostartEnabled(bool enabled)
{
    // A per-user install starts through current/, which survives updates.
    const auto exe = SelfUpdate::is_managed_install() ? SelfUpdate::current_exec_path() : get_exec_file();
    auto res = enabled ? Autostart::enable(exe.string(), APP_NAME) : Autostart::disable(APP_NAME);

    if (!res)
    {
        spdlog::error("Failed to set autostart: {}", res.error());
    }
    else
    {
        std::unique_lock lock(mutex_);
        autostart = enabled;
        spdlog::info("Autostart set to {}", enabled);
    }
}

uint16_t Config::General::getPort() const
{
    std::shared_lock lock(mutex_);
    return port;
}
void Config::General::setPort(uint16_t newPort)
{
    std::unique_lock lock(mutex_);
    port = newPort;

    spdlog::info("Port set to {}", port);
}

std::string Config::General::getHostname() const
{
    std::shared_lock lock(mutex_);
    return hostname;
}

std::string Config::General::getHostnameCopy() const
{
    std::shared_lock lock(mutex_);
    return hostname;
}

void Config::General::setHostname(const std::string& newHostname)
{
    std::unique_lock lock(mutex_);
    hostname = newHostname;
}

int Config::General::getFpsLimit() const
{
    std::shared_lock lock(mutex_);
    return fpsLimit;
}

void Config::General::setFpsLimit(int newFpsLimit)
{
    std::unique_lock lock(mutex_);
    fpsLimit = newFpsLimit;
}

int Config::General::getUdpFpsLimit() const
{
    std::shared_lock lock(mutex_);
    return udpFpsLimit;
}

void Config::General::setUdpFpsLimit(int newUdpFpsLimit)
{
    std::unique_lock lock(mutex_);
    udpFpsLimit = newUdpFpsLimit;
}

bool Config::General::isTurnMatrixOffOnExit() const
{
    std::shared_lock lock(mutex_);
    return turnMatrixOffOnExit;
}

void Config::General::setTurnMatrixOffOnExit(bool value)
{
    std::unique_lock lock(mutex_);
    turnMatrixOffOnExit = value;
}

bool Config::General::isFollowLaptopLid() const
{
    std::shared_lock lock(mutex_);
    return followLaptopLid;
}

void Config::General::setFollowLaptopLid(bool value)
{
    std::unique_lock lock(mutex_);
    followLaptopLid = value;
}

bool Config::General::isTurnMatrixOnOnStart() const
{
    std::shared_lock lock(mutex_);
    return turnMatrixOnOnStart;
}

void Config::General::setTurnMatrixOnOnStart(bool value)
{
    std::unique_lock lock(mutex_);
    turnMatrixOnOnStart = value;
}

std::string Config::General::getYtDlpPath() const
{
    std::shared_lock lock(mutex_);
    return ytdlpPath;
}

void Config::General::setYtDlpPath(const std::string &path)
{
    std::unique_lock lock(mutex_);
    ytdlpPath = path;
}

std::string Config::General::getApiToken() const
{
    std::shared_lock lock(mutex_);
    return apiToken;
}

void Config::General::setApiToken(const std::string &token)
{
    {
        std::unique_lock lock(mutex_);
        apiToken = token;
    }
    exportApiTokenToEnvironment(token);
}

void Config::exportApiTokenToEnvironment(const std::string &token)
{
#ifdef _WIN32
    _putenv_s("LED_MATRIX_API_TOKEN", token.c_str());
#else
    if (token.empty())
        unsetenv("LED_MATRIX_API_TOKEN");
    else
        setenv("LED_MATRIX_API_TOKEN", token.c_str(), 1);
#endif
}

std::string Config::matrixAuthorizationHeader()
{
    const auto token = ConfigManager::instance()->getGeneralConfig().getApiToken();
    return token.empty() ? std::string{} : "Bearer " + token;
}

void Config::from_json(const json &j, General &p)
{
    std::unique_lock lock(p.mutex_);
    if (j.contains("hostname"))
        j.at("hostname").get_to(p.hostname);

    if (j.contains("port"))
        j.at("port").get_to(p.port);
    if (j.contains("fpsLimit"))
        j.at("fpsLimit").get_to(p.fpsLimit);

    if (j.contains("udpFpsLimit"))
        j.at("udpFpsLimit").get_to(p.udpFpsLimit);

    if (j.contains("turnMatrixOffOnExit"))
        j.at("turnMatrixOffOnExit").get_to(p.turnMatrixOffOnExit);
    else
        p.turnMatrixOffOnExit = true; // Default value if not specified

    p.followLaptopLid = j.value("followLaptopLid", true);
    if (j.contains("turnMatrixOnOnStart"))
        j.at("turnMatrixOnOnStart").get_to(p.turnMatrixOnOnStart);
    else
        p.turnMatrixOnOnStart = true; // Default value if not specified

    if (j.contains("ytdlpPath"))
        j.at("ytdlpPath").get_to(p.ytdlpPath);
    else
        p.ytdlpPath.clear(); // Empty = discover from PATH.

    if (j.contains("apiToken"))
        j.at("apiToken").get_to(p.apiToken);
    else
        p.apiToken.clear();
    Config::exportApiTokenToEnvironment(p.apiToken);
}

void Config::to_json(json &j, const General &p)
{
    std::shared_lock lock(p.mutex_);
    j = {{"hostname", p.hostname},
         {"port", p.port},
         {"fpsLimit", p.fpsLimit},
         {"udpFpsLimit", p.udpFpsLimit},
         {"turnMatrixOffOnExit", p.turnMatrixOffOnExit},
         {"turnMatrixOnOnStart", p.turnMatrixOnOnStart},
         {"followLaptopLid", p.followLaptopLid},
         {"ytdlpPath", p.ytdlpPath},
         {"apiToken", p.apiToken}};
}

Config::ConfigManager::ConfigManager(const std::filesystem::path &filePath)
{
    configFilePath = filePath;
    std::ifstream configFile(filePath);
    if (configFile.is_open())
    {
        try
        {
            nlohmann::json configJson = json::parse(configFile);
            spdlog::info("Configuration loaded from {}", filePath.string());
            generalConfig = configJson.value("general", json::object());

            if (configJson.contains("pluginSettings"))
            {
                pluginSettings = configJson.value("pluginSettings", json::object());
                spdlog::info("Plugin settings loaded from configuration file.");
            }
        }
        catch (const std::exception &e)
        {
            spdlog::error("Failed to parse configuration file: {}", e.what());
        }

        configFile.close();
    }
    else
    {
        spdlog::warn("Configuration file at {} not found, using default settings.", filePath.string());
    }
}

Config::ConfigManager::~ConfigManager()
{
    saveConfig();
}

void Config::ConfigManager::saveConfig()
{
    json configJson;
    json pluginSettingsCopy;

    // Create a copy of the data under lock
    {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        to_json(configJson["general"], generalConfig);
        pluginSettingsCopy = pluginSettings;

        // Update plugin settings from plugins
        for (auto plugin : Plugins::PluginManager::instance()->get_plugins())
        {
            json j;
            plugin.second->save_config(j);
            pluginSettingsCopy[plugin.first] = j;
        }
    }

    configJson["pluginSettings"] = pluginSettingsCopy;

    std::ofstream configFile(configFilePath);
    if (!configFile.is_open())
    {
        spdlog::error("Failed to open configuration file for writing: {}", configFilePath.string());
        return;
    }

    configFile << configJson.dump(4); // Pretty print with 4 spaces
    spdlog::info("Configuration saved to {}", configFilePath.string());
    configFile.close();

    // Update the internal plugin settings with the new data
    {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        pluginSettings = std::move(pluginSettingsCopy);
    }
}

Config::ConfigManager *Config::ConfigManager::instance()
{
    static std::once_flag onceFlag;
    static Config::ConfigManager *_instance = nullptr;

    std::call_once(onceFlag, []()
                   {
        fs::path dataDir = get_data_dir();
        _instance = new Config::ConfigManager(dataDir / "config.json"); });

    return _instance;
}
