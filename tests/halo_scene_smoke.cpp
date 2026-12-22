// Scene halo layers through the real render path: SceneRenderer / TransitionEngine -> FrameSink ->
// Halo::Service -> UART (a pty). Runs in real time, because the halo has its own 15 Hz thread.
#include <emulator.h>
#include <fcntl.h>
#include <led-matrix.h>
#include <pty.h>
#include <shared/common/timesource/TimeSource.h>
#include <shared/matrix/Scene.h>
#include <shared/matrix/diagnostics.h>
#include <shared/matrix/transition_manager.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "halo/halo_service.h"
#include "matrix_control/DesktopHandoff.h"
#include "matrix_control/FrameSink.h"
#include "matrix_control/MatrixPresenter.h"
#include "matrix_control/SceneRenderer.h"
#include "matrix_control/TransitionEngine.h"
#include "shared/matrix/halo/layer.h"

namespace {
using namespace std::chrono_literals;
int failures = 0;

void check(bool ok, const std::string& what)
{
    if (!ok) {
        std::cerr << "FAILED: " << what << " (LED 0: " << Halo::Service::instance().status()["last_frame"]["colors"].at(0) << ")\n";
        ++failures;
    }
}

/// A black picture that lights the wall in one colour (or not at all).
class WallScene final : public Scenes::Scene {
public:
    WallScene(std::string name, Halo::Rgb color, float level) : name_(std::move(name)), color_(color), level_(level) {}
    bool render(rgb_matrix::FrameCanvas* canvas) override
    {
        canvas->Clear();
        return true;
    }
    void paint_halo(Halo::Layer& layer) const override
    {
        ++painted;
        layer.glow(color_, level_);
    }
    void register_properties() override {}
    std::string get_name() const override { return name_; }
    mutable std::atomic<int> painted{0};

protected:
    tmillis_t get_default_duration() override { return 60000; }
    int get_default_weight() override { return 1; }

private:
    std::string name_;
    Halo::Rgb color_;
    float level_;
};

class Blend final : public TransitionEffect {
public:
    std::string get_name() const override { return "blend"; }
    void apply(std::uint8_t* dst, const std::uint8_t* from, const std::uint8_t*, float, int width, int height) override
    {
        std::copy_n(from, width * height * 3, dst);
    }
};

/// A desktop worker that renders every requested scene and, if it is new enough, sends green halo light.
class FakeWorker final : public DesktopLink {
public:
    bool available = false;
    bool sends_halo = false;
    bool worker_available(std::string_view) override { return available; }
    std::optional<std::uint32_t> request_scene(const Scenes::Scene&, int, int, int, const nlohmann::json& transition) override
    {
        if (session_ == 0 || !transition.empty())
            ++session_;
        return session_;
    }
    void publish_runtime_state(std::uint32_t) override {}
    bool copy_latest(std::uint32_t, rgb_matrix::FrameCanvas* canvas, int, int, double) override
    {
        canvas->Clear();
        return true;
    }
    std::optional<double> latest_frame_age_ms(std::uint32_t) override { return 0.0; }
    std::uint32_t latest_sequence(std::uint32_t) override { return ++sequence_; }
    std::uint32_t copy_latest_sequence(std::uint32_t session, rgb_matrix::FrameCanvas* canvas, int w, int h, double age) override
    {
        copy_latest(session, canvas, w, h, age);
        return sequence_;
    }
    RemoteRender::Status status() override { return {}; }
    void stop() override { session_ = 0; }
    bool copy_halo_layer(std::uint32_t, Halo::Layer& layer) override
    {
        if (sends_halo)
            layer.glow({0, 255, 0}, 0.5f);
        return sends_halo;
    }

private:
    std::uint32_t session_ = 0, sequence_ = 1;
};

std::shared_ptr<WallScene> make_scene(const std::string& name, Halo::Rgb color, float level)
{
    auto scene = std::make_shared<WallScene>(name, color, level);
    scene->update_default_properties();
    scene->register_properties();
    scene->load_properties(nlohmann::json::object());
    scene->initialize(32, 32);
    return scene;
}

/// The strip's first LED in the last frame sent.
std::array<int, 3> led()
{
    const auto colors = Halo::Service::instance().status()["last_frame"]["colors"];
    if (colors.empty())
        return {};
    const int v = std::stoi(colors[0].get<std::string>().substr(1), nullptr, 16);
    return {v >> 16, (v >> 8) & 255, v & 255};
}
}  // namespace

int main()
{
    int master = -1, slave = -1;
    char device[64] = {};
    if (openpty(&master, &slave, device, nullptr, nullptr) != 0) {
        std::cerr << "no pty\n";
        return 1;
    }
    fcntl(master, F_SETFL, O_NONBLOCK);
    std::atomic<bool> done{false};
    std::jthread drain([&] {
        std::array<char, 4096> buffer;
        while (!done) {
            while (read(master, buffer.data(), buffer.size()) > 0) {
            }
            std::this_thread::sleep_for(5ms);
        }
    });

    rgb_matrix::RGBMatrix::Options led_options;
    led_options.rows = 32;
    led_options.cols = 32;
    rgb_matrix::EmulatorOptions emulator;
    emulator.headless = true;
    std::unique_ptr<rgb_matrix::EmulatorMatrix> matrix(rgb_matrix::EmulatorMatrix::Create(led_options, emulator));
    auto *first = matrix->CreateFrameCanvas(), *second = matrix->CreateFrameCanvas(), *canvas = matrix->CreateFrameCanvas();
    WallClock clock;
    TransitionManager transitions;
    transitions.register_transition(std::make_unique<Blend>());
    std::atomic<bool> exit_flag{false}, interrupt_flag{false};
    NoopPresenter presenter(matrix.get());
    FrameSink sink(matrix.get(), &clock, nullptr, &presenter);
    FakeWorker worker;
    DesktopHandoff handoff(worker);
    SceneRenderer renderer(matrix.get(), &clock, &sink, &exit_flag, &interrupt_flag, &handoff);
    TransitionEngine engine(&clock, &transitions, &sink, &exit_flag, &interrupt_flag, &handoff);

    auto& service = Halo::Service::instance();
    Halo::Settings settings;
    settings.device = device;
    settings.brightness = 100;
    settings.protocol = 2;
    settings.first_led = 0;
    service.start(settings);

    const auto play = [&](const std::shared_ptr<WallScene>& scene, int ms) {
        (void)renderer.render_scene_phase(scene, canvas, clock.now_ms() + ms, {}, {}, nullptr);
    };
    const auto red = make_scene("red", {255, 0, 0}, 0.5f), blue = make_scene("blue", {0, 0, 255}, 0.5f), dark = make_scene("dark", {}, 0);

    // Off: the render path never asks a scene for its light.
    play(red, 300);
    check(red->painted == 0, "a disabled halo never paints a layer");

    settings.enabled = true;
    settings.scene_lights = false;
    service.update_settings(settings);
    play(red, 500);
    check(red->painted == 0 && led() == std::array<int, 3>{}, "the off switch keeps plain edge colours");

    settings.scene_lights = true;
    service.update_settings(settings);
    play(red, 900);
    check(led()[0] > 110 && led()[0] < 140 && led()[1] == 0 && led()[2] == 0, "the scene lights the wall");
    check(red->painted >= 8 && red->painted <= 16, "the layer is painted once per halo tick, not per frame");
    check(service.status()["scene_lights_active"] == true, "status reports an active layer");

    // Cross-fade: both lights share the wall half way, only the new one is left at the end.
    bool mixed = false;
    std::atomic<bool> watching{true};
    std::jthread watch([&] {
        while (watching) {
            const auto c = led();
            mixed = mixed || (c[0] > 20 && c[2] > 20);
            std::this_thread::sleep_for(10ms);
        }
    });
    (void)engine.render_transition_phase(red, blue, first, second, canvas, 32, 32, 900, "blend", 0, {});
    watching = false;
    watch.join();
    check(mixed, "both layers show during the transition");
    play(blue, 700);
    check(led()[0] == 0 && led()[2] > 110, "only the incoming scene's layer is left");

    // A hard cut to a scene without light: gone within a second.
    play(dark, 900);
    check(led() == std::array<int, 3>{} && service.status()["scene_lights_active"] == false, "a layer does not outlive its scene");

    // Night warmth reaches the scene's own light too.
    const auto white = make_scene("white", {255, 255, 255}, 0.5f);
    sink.set_brightness_provider([] { return ConfigData::BrightnessSchedule::Output{100, 100, false}; });
    play(white, 1900);
    check(led()[0] > 110 && led()[2] < led()[1] && led()[1] < led()[0], "warmth tints the layer");
    sink.set_brightness_provider([] { return ConfigData::BrightnessSchedule::Output{100, 0, false}; });
    play(white, 1200);  // the schedule is polled once a second
    check(led()[0] == led()[2], "no warmth, no tint");

    // Standby ends black.
    sink.fade_out();
    std::this_thread::sleep_for(900ms);
    check(led() == std::array<int, 3>{} && service.status()["last_frame"]["brightness"] == 0, "standby ends dark");
    service.set_power_gain(255);

    // The desktop renders the scene: its layer is shown, the local one (standing still) is not.
    // A reduced-quality scene is offloaded at once.
    const auto offloaded = make_scene("offloaded", {255, 0, 0}, 0.5f);
    offloaded->force_render_quality_scale(0.5f);
    worker.available = worker.sends_halo = true;
    play(offloaded, 900);
    check(led()[0] == 0 && led()[1] > 110 && offloaded->painted == 0,
          "a desktop-rendered scene uses the worker's layer, painted " + std::to_string(offloaded->painted));
    const int blue_painted = blue->painted;
    (void)engine.render_transition_phase(offloaded, blue, first, second, canvas, 32, 32, 600, "blend", 0, {});
    check(blue->painted == blue_painted && led()[1] > 110 && led()[2] == 0, "a desktop transition keeps showing the worker's layers");

    // An older worker sends no layer: plain edge colours, not the frozen local state.
    worker.sends_halo = false;
    play(offloaded, 900);
    check(led() == std::array<int, 3>{} && offloaded->painted == 0,
          "an older worker falls back to the edge colours, painted " + std::to_string(offloaded->painted));

    // Fixed colour and the setup test win over a layer.
    worker.available = false;
    settings.mode = "fixed";
    settings.color = "#ffffff";
    service.update_settings(settings);
    std::this_thread::sleep_for(200ms);
    const int painted = red->painted;
    play(red, 400);
    check(red->painted == painted && led() == std::array<int, 3>{255, 255, 255}, "fixed colour wins");
    settings.mode = "match";
    service.update_settings(settings);
    play(red, 400);
    service.test_alignment({.led_count = 40, .step = Halo::TestStep::direction, .protocol = 2});
    std::this_thread::sleep_for(200ms);
    const int before_test = red->painted;
    play(red, 400);
    check(red->painted == before_test && led()[0] == led()[1], "the setup test wins");
    service.test_alignment({});

    service.stop();
    done = true;
    drain.join();
    close(master);
    close(slave);
    if (failures)
        return 1;
    std::cout << "halo scene smoke passed\n";
    return 0;
}
