#include "daemon.h"

#include <Magick++.h>

#include "shared/matrix/music_layer.h"
#ifdef ENABLE_EMULATOR
#include <CLI/CLI.hpp>
#endif

#include "halo/halo_service.h"
#include "hardware/panel_options.h"
#include "matrix-factory.h"
#include "matrix_control/SceneLabRuntime.h"
#include "matrix_control/hardware.h"
#include "matrix_control/refresh_monitor.h"
#include "server/live_frame_ws.h"
#include "server/request_guard.h"
#include "server/server.h"
#include "server_port.h"
#include "shared/matrix/config/MainConfig.h"
#include "shared/matrix/diagnostics.h"
#include "presence/presence_service.h"
#include "server/desktop_ws.h"
#include "shared/matrix/environment/service.h"
#include "shared/matrix/interrupt.h"
#include "shared/matrix/plugin/lifecycle.h"
#include "shared/matrix/plugin_loader/loader.h"
#include "shared/matrix/post_processor.h"
#include "shared/matrix/transition_manager.h"
#include "shared/matrix/update/UpdateManager.h"
#include "shared/matrix/utils/consts.h"
#include "shared/matrix/utils/shared.h"
#include "spdlog/cfg/env.h"
#include "spdlog/spdlog.h"
#include "udp_server.h"

#ifdef __linux__
#include <pthread.h>
#include <sched.h>
#include <unistd.h>
#endif
#include <filesystem>
#include <fstream>
#include <sstream>

#ifndef LED_MATRIX_DATA_DIR
#define LED_MATRIX_DATA_DIR "."
#endif

using namespace spdlog;
using namespace std;
using json = nlohmann::json;
using Plugins::PluginManager;

namespace {
// rpi-rgb-led-matrix pins its SCHED_FIFO refresh thread to this core.
constexpr int refresh_cpu = 3;

bool cpu_list_contains(const string& list, int cpu)
{
    stringstream stream(list);
    string range;
    while (getline(stream, range, ',')) {
        try {
            const auto dash = range.find('-');
            const int first = stoi(range.substr(0, dash));
            const int last = dash == string::npos ? first : stoi(range.substr(dash + 1));
            if (cpu >= first && cpu <= last)
                return true;
        }
        catch (...) {
        }
    }
    return false;
}

    /// Visible flicker on the Pi is almost always the refresh thread losing its
    /// core, not blank frames. The library already pins the refresh thread to
    /// CPU 3; keeping every daemon thread created afterwards (render, HTTP, UDP,
    /// plugin workers, GraphicsMagick) off that core removes our own contention.
    /// The kernel can still schedule other work there unless isolcpus=3 is set.
    void protect_refresh_core()
    {
        json state = json::object();
#ifdef __linux__
        const long cpus = sysconf(_SC_NPROCESSORS_ONLN);
        state["cpus"] = cpus;
        if (cpus > refresh_cpu) {
            cpu_set_t set;
            CPU_ZERO(&set);
            for (int cpu = 0; cpu < cpus; ++cpu)
                if (cpu != refresh_cpu)
                    CPU_SET(cpu, &set);
            const bool pinned = pthread_setaffinity_np(pthread_self(), sizeof(set), &set) == 0;
            state["daemon_threads_off_refresh_cpu"] = pinned;
            if (pinned)
                info("Daemon threads pinned away from CPU {}, which is reserved for the LED refresh thread", refresh_cpu);
            else
                warn("Could not pin daemon threads away from the LED refresh CPU {}", refresh_cpu);
        }

        string isolated;
        if (ifstream file("/sys/devices/system/cpu/isolated"); file)
            getline(file, isolated);
        const bool refresh_cpu_isolated = cpu_list_contains(isolated, refresh_cpu);
        state["refresh_cpu_isolated"] = refresh_cpu_isolated;
        if (!refresh_cpu_isolated && cpus > refresh_cpu)
            warn("CPU {} is not isolated. Add 'isolcpus={}' to /boot/firmware/cmdline.txt to stop other "
                 "processes from disturbing the LED refresh (visible as flicker)", refresh_cpu, refresh_cpu);

        // Hardware interrupts ignore isolcpus. Where the interrupt controller can
        // route them (GIC on a Pi 4/5), irqaffinity= keeps them off the refresh
        // CPU. The Pi 3's BCM2836 controller cannot: it moves the GPU interrupts
        // to the next core after every interrupt and rejects smp_affinity
        // writes, so there they keep landing on the refresh CPU.
        string default_affinity;
        if (ifstream file("/proc/irq/default_smp_affinity"); file)
            getline(file, default_affinity);
        bool irqs_reach_refresh_cpu = false;
        try {
            irqs_reach_refresh_cpu = !default_affinity.empty() && (stoul(default_affinity, nullptr, 16) >> refresh_cpu & 1);
        }
        catch (...) {
        }
        bool rotating_controller = false;
        if (ifstream file("/proc/interrupts"); file)
            for (string line; getline(file, line);)
                if (line.find("ARMCTRL-level") != string::npos) {
                    rotating_controller = true;
                    break;
                }
        state["irqs_reach_refresh_cpu"] = irqs_reach_refresh_cpu;
        state["irq_affinity_supported"] = !rotating_controller;
        if (irqs_reach_refresh_cpu && rotating_controller)
            info(
                "Hardware interrupts also run on CPU {}; this interrupt controller (BCM2836) cannot keep them off it. "
                "Turn on steady brightness if uploads dim the panel",
                refresh_cpu);
        else if (irqs_reach_refresh_cpu && cpus > refresh_cpu)
            warn(
                "Hardware interrupts can run on the LED refresh CPU {}. Add 'irqaffinity=0-{}' to "
                "/boot/firmware/cmdline.txt to keep them off it",
                refresh_cpu, refresh_cpu - 1);

        const bool onboard_sound = filesystem::exists("/sys/module/snd_bcm2835");
        state["onboard_sound_loaded"] = onboard_sound;
        if (onboard_sound)
            warn("The on-board sound module snd_bcm2835 is loaded. It shares hardware with the LED matrix "
                 "timing; blacklist it (dtparam=audio=off) to avoid flicker");
#endif
        Diagnostics::RuntimeDiagnostics::instance().set_hardware_state(std::move(state));
    }
    }  // namespace

// ---------------------------------------------------------------------------
// Emulator-only helpers
// ---------------------------------------------------------------------------
#ifdef ENABLE_EMULATOR

void Daemon::parse_emulator_options(int argc, char* argv[])
{
    std::vector<std::string> raw_props;

    {
        CLI::App cli{"LED Matrix emulator"};
        cli.allow_extras(true);

        cli.add_option("--scene", pinned_scene_name_,
            "Pin the emulator to a single scene by name (skips normal playlist).");
        cli.add_option("--prop", raw_props,
            "Override a scene property: --prop speed=1.5  (repeatable; values are JSON-parsed).");

        try {
            cli.parse(argc, argv);
        } catch (const CLI::ParseError &e) {
            throw runtime_error(cli.exit(e) == 0
                ? "CLI parse requested exit"
                : "CLI parse error");
        }
    }

    prop_overrides_ = json::object();
    for (const auto &kv : raw_props) {
        const auto eq = kv.find('=');
        if (eq == string::npos) {
            warn("[--prop] Ignoring '{}': expected 'key=value' format", kv);
            continue;
        }
        const string key   = kv.substr(0, eq);
        const string value = kv.substr(eq + 1);
        try {
            prop_overrides_[key] = json::parse(value);
        } catch (const json::parse_error &) {
            prop_overrides_[key] = value;
        }
    }
}

std::shared_ptr<Scenes::Scene>
Daemon::build_pinned_scene()
{
    const int w = matrix_->width();
    const int h = matrix_->height();
    for (const auto &wrapper : PluginManager::instance()->get_scenes()) {
        if (wrapper->get_name() != pinned_scene_name_)
            continue;
        auto scene = wrapper->create();
        scene->update_default_properties();
        scene->register_properties();

        json props = json::object();
        for (const auto &p : scene->get_properties())
            p->dump_to_json(props);
        for (auto it = prop_overrides_.begin(); it != prop_overrides_.end(); ++it)
            props[it.key()] = it.value();

        scene->load_properties(props);
        scene->initialize(w, h);
        info("[emulator] Pinned to scene '{}'", pinned_scene_name_);
        return scene;
    }

    error("[emulator] Scene '{}' not found. Available scenes:", pinned_scene_name_);
    for (const auto &wrapper : PluginManager::instance()->get_scenes())
        error("  - {}", wrapper->get_name());
    return nullptr;
}

#endif // ENABLE_EMULATOR

// ---------------------------------------------------------------------------
// Constructor — full initialisation
// ---------------------------------------------------------------------------
Daemon::Daemon(int argc, char* argv[])
{
    try {
    // -------------------------------------------------------------------
    // 1. Magick
    // -------------------------------------------------------------------
    Magick::InitializeMagick(*argv);
    constexpr size_t magick_memory_limit = 256ULL * 1024 * 1024;
    constexpr size_t magick_map_limit = 512ULL * 1024 * 1024;
    SetMagickResourceLimit(Magick::MemoryResource, magick_memory_limit);
    SetMagickResourceLimit(Magick::MapResource, magick_map_limit);
    cfg::load_env_levels();

    // -------------------------------------------------------------------
    // 2. Emulator-only CLI parsing (consumes --scene / --prop ahead
    //    of rgb-matrix flags so CLI11 eats its own first).
    // -------------------------------------------------------------------
#ifdef ENABLE_EMULATOR
    parse_emulator_options(argc, argv);
#endif

    // -------------------------------------------------------------------
    // 3. Detect --debugger flag
    // -------------------------------------------------------------------
    for (int i = 0; i < argc; i++) {
        if (strcmp(argv[i], "--debugger") == 0)
            is_debugging_ = true;
    }

    // -------------------------------------------------------------------
    // 4. Parse rgb-matrix flags and create the hardware
    // -------------------------------------------------------------------
    rgb_matrix::MatrixFactory::Options options;
    options.runtime_options.drop_priv_user = getenv("SUDO_UID");
    options.runtime_options.drop_priv_group = getenv("SUDO_GID");

    if (!rgb_matrix::MatrixFactory::ParseOptionsFromFlags(&argc, &argv, &options)) {
        rgb_matrix::MatrixFactory::PrintMatrixFactoryFlags(stderr);
        throw runtime_error("Failed to parse matrix options");
    }

    PanelHardware::set_running(PanelHardware::from_library(options.led_options, options.runtime_options));

    // The halo UART must be opened while we are still root: CreateMatrix drops
    // privileges and the process then lacks the dialout group.
    Halo::Service::instance().preopen(string(LED_MATRIX_DATA_DIR) + "/config.json");

    // Port 80 is opened after the drop, once the routes exist.
    port_ = ServerPort::from_env();
    ServerPort::before_privilege_drop(port_);
    matrix_.reset(rgb_matrix::MatrixFactory::CreateMatrix(options));
    ServerPort::after_privilege_drop();
    if (!matrix_)
        throw runtime_error("Failed to create matrix");
    if (!options.use_emulator)
        protect_refresh_core();
    // Created after protect_refresh_core(), so its thread stays off the refresh CPU.
    refresh_monitor_ = make_unique<RefreshMonitor::Monitor>(matrix_.get(), refresh_cpu, options.led_options.limit_refresh_rate_hz);

    // -------------------------------------------------------------------
    // 5. Ensure root data directory exists
    // -------------------------------------------------------------------
    if (!filesystem::exists(Constants::root_dir))
        filesystem::create_directory(Constants::root_dir);

    // -------------------------------------------------------------------
    // 6. Global service objects
    // -------------------------------------------------------------------
    post_processor_ = make_unique<PostProcessor>();
    info("Post-processor initialized");

    transition_manager_ = make_unique<TransitionManager>();
    info("Transition manager initialized");

    // -------------------------------------------------------------------
    // 7. Plugin loader
    // -------------------------------------------------------------------
    debug("Loading plugins...");
    PluginManager::instance()->initialize();

    // -------------------------------------------------------------------
    // 8. Configuration
    // -------------------------------------------------------------------
    debug("Loading config...");
    // Recover: a config damaged by a power cut must not keep the panel dark.
    config_ = make_unique<Config::MainConfig>(string(LED_MATRIX_DATA_DIR) + "/config.json", Config::MainConfig::LoadMode::Recover);
    // config_ is destroyed with the Daemon, after shutdown() unloads plugins.
    PluginManager::instance()->attach_host_config(config_.get());
    // desktop_hub_ lives as long as the Daemon; shutdown() detaches it.
    PluginManager::instance()->attach_desktop_hub(&desktop_hub_);
    PluginManager::instance()->attach_matrix_size(matrix_->width(), matrix_->height());
    refresh_monitor_->attach_config(config_.get());

    // -------------------------------------------------------------------
    // 9. Update manager
    // -------------------------------------------------------------------
    debug("Initializing UpdateManager...");
    update_manager_ = make_shared<Update::UpdateManager>(config_.get(), [] { Shutdown::request(); });
    update_manager_->start();
    info("UpdateManager initialized and started");
    update_manager_->check_and_handle_update_completion();

    // -------------------------------------------------------------------
    // 9b. Real-world environment (location, weather, overrides) for scenes
    // -------------------------------------------------------------------
    Environment::Service::instance().start(config_->get_environment(), [cfg = config_.get()](const Environment::Settings &s) {
        // Merge only the detected location: the user may have changed other
        // settings since the worker took its copy.
        if (s.detected_latitude && s.detected_longitude)
            cfg->set_environment_detected(*s.detected_latitude, *s.detected_longitude, s.detected_label);
    });

    // Global music layer switch, mirrored to scenes (and the desktop worker).
    MusicLayer::publish_global(config_->get_music_layer());

    // -------------------------------------------------------------------
    // 9c. Rear halo light (Pro Micro over UART); idle unless enabled
    // -------------------------------------------------------------------
    Halo::Service::instance().set_power_gain(0);
    Halo::Service::instance().start(config_->get_halo());

    // -------------------------------------------------------------------
    // 9d. Home detection: the panel goes off while nobody is home; idle unless enabled
    // -------------------------------------------------------------------
    presence_ = make_unique<Presence::Service>(
        make_unique<Presence::ArpNetwork>(),
        [this](bool nobody_home) {
            if (!config_->set_nobody_home(nobody_home))
                return;
            Server::broadcast_matrix_enabled(desktop_hub_, !config_->is_turned_off());
            PlaybackControl::restart("presence");
        },
        string(LED_MATRIX_DATA_DIR) + "/presence_history.json");
    presence_->start(config_->get_presence());

    // -------------------------------------------------------------------
    // 10. Plugin before-server init + register effects / transitions
    // -------------------------------------------------------------------
    for (const auto &item : PluginManager::instance()->get_plugins()) {
        if (const auto failure = Plugins::run_lifecycle_stage(item, Plugins::LifecycleStage::BeforeServerInit)) {
            error(failure->describe());
            throw runtime_error(failure->describe());
        }

        auto effects = item->create_effects();
        for (auto& effect : effects) post_processor_->register_effect(move(effect));

        auto transitions = item->create_transitions();
        for (auto& transition : transitions) transition_manager_->register_transition(move(transition));
    }

    info("Loaded {} Scenes and {} Image Types",
         PluginManager::instance()->get_scenes().size(),
         PluginManager::instance()->get_image_providers().size());

    // -------------------------------------------------------------------
    // 11. Emulator pinned scene
    // -------------------------------------------------------------------
#ifdef ENABLE_EMULATOR
    if (!pinned_scene_name_.empty()) {
        pinned_scene_ = build_pinned_scene();
        if (!pinned_scene_)
            throw runtime_error(
                fmt::format("[emulator] Scene '{}' not found", pinned_scene_name_));
    }
#endif

    // -------------------------------------------------------------------
    // 12. HTTP server + control thread
    // -------------------------------------------------------------------
    string host = "0.0.0.0";
    http_server_ =
        make_unique<server_t>(restinio::own_io_context(), [this, host](auto& settings) {
            auto router = Server::server_handler({post_processor_.get(), transition_manager_.get(), config_.get(), update_manager_,
                                                  &desktop_hub_, presence_.get(), matrix_->width(), matrix_->height()});
            if (is_debugging_)
                router->http_post("/exit_debug", [](auto req, auto) {
                    PlaybackControl::restart("debug_exit");
                    Shutdown::request();
                    return req->create_response().set_body("Sent interrupt.").done();
                });

            settings.port(port_);
            settings.address(host);
            std::shared_ptr<Server::router_t> shared_router = std::move(router);
            settings.request_handler(
                [shared_router, policy = Server::RequestGuard::policy_from_env()](auto req)
                {
                    if (auto rejected = Server::RequestGuard::reject_if_needed(policy, req))
                        return *rejected;
                    return (*shared_router)(std::move(req));
                });
            settings.write_http_response_timelimit(30s);
            settings.cleanup_func([this] {
                desktop_hub_.clear();
                Server::clear_live_frame_connections();
            });
        });

    control_thread_ = thread([this, host]
    {
        info("Listening on http://{}:{}/", host, port_);
        restinio::run(restinio::on_thread_pool(
            1,
            restinio::skip_break_signal_handling(),
            *http_server_));
    });

    // -------------------------------------------------------------------
    // 13. Plugin after-server init
    // -------------------------------------------------------------------
    // The HTTP server is already listening here (some hooks, e.g. Spotify's
    // first-run OAuth flow, block on a request to it). Plugins must therefore
    // create every object their routes touch in before_server_init().
    try {
        Plugins::run_lifecycle_stage_or_throw(
            PluginManager::instance()->get_plugins(), Plugins::LifecycleStage::AfterServerInit);
    } catch (const std::exception &e) {
        error(e.what());
        throw;
    }

    // -------------------------------------------------------------------
    // 14. UDP pixel receiver
    // -------------------------------------------------------------------
    debug("Starting UDP server on port {}", port_);
    udp_server_ = make_unique<UdpServer>(port_);
    } catch (...) {
        // Constructors do not invoke ~Daemon() when they throw. Tear down any
        // plugin threads, HTTP/UDP workers and globals established so far.
        shutdown(false);
        throw;
    }
}

// ---------------------------------------------------------------------------
// Destructor — teardown in safe order
// ---------------------------------------------------------------------------
void Daemon::shutdown(bool persist_config) noexcept
{
    if (shutdown_started_)
        return;
    shutdown_started_ = true;

    try {
        if (http_server_)
            initiate_shutdown(*http_server_);
    } catch (const std::exception &e) {
        error("HTTP shutdown failed: {}", e.what());
    } catch (...) {
        error("HTTP shutdown failed with unknown exception");
    }

    // UdpServer owns a worker thread; resetting it joins that worker first.
    refresh_monitor_.reset();
    try { udp_server_.reset(); }
    catch (...) { error("UDP shutdown failed"); }

    // Its callback uses the config and the desktop hub.
    try {
        presence_.reset();
    }
    catch (...) {
        error("Stopping home detection failed");
    }

    // Its persist callback writes the config; stop it while config_ lives.
    try { Environment::Service::instance().stop(); }
    catch (...) { error("Stopping environment service failed"); }

    try {
        Halo::Service::instance().stop();
    }
    catch (...) {
        error("Stopping halo service failed");
    }

    auto *pl = PluginManager::instance();
    try {
        for (const auto &failure : Plugins::run_lifecycle_stage_all(pl->get_plugins(), Plugins::LifecycleStage::PreExit))
            error(failure.describe());
    } catch (...) {
        error("Plugin pre_exit failed with unknown exception");
    }

    if (persist_config && config_) {
        try {
            config_->flush();
        }
        catch (const std::exception &e) { error("Saving config during shutdown failed: {}", e.what()); }
        catch (...) { error("Saving config during shutdown failed"); }
    }

    if (control_thread_.joinable()) {
        try { control_thread_.join(); }
        catch (...) { error("Joining HTTP control thread failed"); }
    }

    // Routers contain callbacks/lambdas supplied by plugins. Destroy the HTTP
    // server and those closures before unloading any plugin DSO.
    http_server_.reset();

    if (update_manager_) {
        try { update_manager_->stop(); }
        catch (...) { error("Stopping update manager failed"); }
        update_manager_.reset();
    }

#ifdef ENABLE_EMULATOR
    // A pinned scene is a plugin object too; release it before dlclose.
    pinned_scene_.reset();
#endif
    SceneLabRuntime::instance().stop();

    if (config_) {
        try { config_->release_scene_references(); }
        catch (...) { error("Releasing configured scene references failed"); }
    }

    // Post-processing and transition managers may own polymorphic objects
    // implemented inside plugin DSOs. Destroy those objects while the code is
    // still loaded.
    post_processor_.reset();
    transition_manager_.reset();

    // The HTTP server is gone, so no socket is left; plugins stop seeing the
    // hub before they are destroyed (desktop_hub_ itself dies with the Daemon).
    pl->attach_desktop_hub(nullptr);

    // External wrappers and configured scene instances must disappear before
    // their plugin DSOs are unloaded.
    try { pl->delete_references(); }
    catch (...) { error("Releasing scene wrapper references failed"); }
    try { pl->destroy_plugins(); }
    catch (...) {
        error("Destroying plugins failed");
    }
}

Daemon::~Daemon()
{
    shutdown(true);
}

// ---------------------------------------------------------------------------
// run — blocking hardware mainloop
// ---------------------------------------------------------------------------
int Daemon::run()
{
#ifdef ENABLE_EMULATOR
    return start_hardware_mainloop(matrix_.get(), post_processor_.get(), transition_manager_.get(), config_.get(), &desktop_hub_,
                                   pinned_scene_);
#else
    return start_hardware_mainloop(matrix_.get(), post_processor_.get(), transition_manager_.get(), config_.get(), &desktop_hub_);
#endif
}
