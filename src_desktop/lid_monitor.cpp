#include "lid_power.h"
#include "matrix_connection.h"

#ifdef _WIN32
// Winsock must precede windows.h, which declares the types used by commctrl.h.
// clang-format off
#include <winsock2.h>
#include <windows.h>
#include <commctrl.h>
// clang-format on
#include <shared/desktop/glfw.h>
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
#else
#include <filesystem>
#include <fstream>
#endif

#include <shared/desktop/config.h>
#include <spdlog/spdlog.h>

#include <atomic>
#include <thread>

namespace desktop_app::detail {
namespace {
std::jthread worker;

#ifdef _WIN32
std::atomic<Lid> current{Lid::Unknown};
HPOWERNOTIFY registration = nullptr;
// GUID_LIDSWITCH_STATE_CHANGE
constexpr GUID lidGuid{0xba3e0f4d, 0xb817, 0x4094, {0xa2, 0xd1, 0xd5, 0x63, 0x79, 0xe6, 0xa0, 0xf3}};

LRESULT CALLBACK receive_power(HWND window, UINT message, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR)
{
    if (message == WM_POWERBROADCAST && w == PBT_POWERSETTINGCHANGE && l) {
        const auto* event = reinterpret_cast<const POWERBROADCAST_SETTING*>(l);
        if (IsEqualGUID(event->PowerSetting, lidGuid) && event->DataLength == sizeof(DWORD))
            current.store(event->Data[0] ? Lid::Open : Lid::Closed);
    }
    return DefSubclassProc(window, message, w, l);
}

Lid read_lid()
{
    return current.load();
}
#else
Lid read_lid()
{
    std::error_code ec;
    std::filesystem::directory_iterator it("/proc/acpi/button/lid", ec);
    for (; !ec && it != std::filesystem::directory_iterator{}; it.increment(ec)) {
        std::ifstream input(it->path() / "state");
        std::string label, value;
        if (input >> label >> value && label == "state:")
            return parse_lid(value);
    }
    return Lid::Unknown;
}
#endif
}  // namespace

void start_power_control(bool turnOnAtStart)
{
#ifdef _WIN32
    HWND window = glfwGetWin32Window(getMainGLFWWindow());
    if (SetWindowSubclass(window, receive_power, 1, 0))
        registration = RegisterPowerSettingNotification(window, &lidGuid, DEVICE_NOTIFY_WINDOW_HANDLE);
    if (!registration)
        spdlog::warn("Could not register for lid changes");
#endif
    worker = std::jthread([turnOnAtStart](std::stop_token stop) {
        using namespace std::chrono_literals;
        using Clock = std::chrono::steady_clock;
        auto& config = Config::ConfigManager::instance()->getGeneralConfig();
        LidPower power;
        bool startup = turnOnAtStart;
        std::optional<bool> pending;
        auto retry = Clock::time_point{};
        std::string host;
        uint16_t port = 0;
        auto expires = Clock::time_point{};
        while (!stop.stop_requested()) {
            const bool enabled = config.isFollowLaptopLid();
            const auto lid = enabled ? read_lid() : Lid::Unknown;
            const auto action = power.observe(lid, enabled);
            if (action || startup) {
                host = config.getHostnameCopy();
                port = config.getPort();
                pending = action.value_or(true);
                retry = {};
                expires = Clock::now() + 2min;
            }
            else if (!enabled || Clock::now() >= expires || (pending && (host != config.getHostnameCopy() || port != config.getPort()))) {
                pending.reset();
            }
            if (pending && Clock::now() >= retry) {
                // Serialize commands. Retry only lid events while Wi-Fi returns after resume.
                if (change_matrix_status(host, port, *pending) || (!action && startup))
                    pending.reset();
                retry = Clock::now() + 3s;
            }
            startup = false;
            std::this_thread::sleep_for(lid == Lid::Unknown ? 500ms : 100ms);
        }
    });
}

void stop_power_control()
{
#ifdef _WIN32
    if (registration)
        UnregisterPowerSettingNotification(registration);
    RemoveWindowSubclass(glfwGetWin32Window(getMainGLFWWindow()), receive_power, 1);
#endif
    worker = {};
}
}  // namespace desktop_app::detail
