// CanvasCoordinator must drive any Programme in the documented order, hand off
// through transitions, and leave the choice of scenes to the programme.
#include <emulator.h>
#include <led-matrix.h>

#include <atomic>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "matrix_control/MatrixPresenter.h"
#include "matrix_control/canvas.h"

namespace {

class ColorScene final : public Scenes::Scene {
public:
    ColorScene(std::string name, std::uint8_t level) : name_(std::move(name)), level_(level) {}
    bool render(rgb_matrix::FrameCanvas* canvas) override
    {
        canvas->Fill(level_, level_, level_);
        return !give_up;
    }
    void register_properties() override {}
    std::string get_name() const override { return name_; }
    bool give_up = false;

protected:
    tmillis_t get_default_duration() override { return 100; }
    int get_default_weight() override { return 1; }

private:
    std::string name_;
    std::uint8_t level_;
};

std::shared_ptr<ColorScene> make_scene(const std::string& name, std::uint8_t level)
{
    auto scene = std::make_shared<ColorScene>(name, level);
    scene->update_default_properties();
    scene->register_properties();
    scene->load_properties(nlohmann::json::object());
    return scene;
}

/// Records every call. Plays `first`, then hands off to `second`, for `rounds` rounds.
class FakeProgramme final : public Programme {
public:
    std::vector<std::string> calls;
    ScenePtr first, second;
    int rounds = 1;
    bool preselects = false;
    bool ready_now = true;
    bool ask_for_handoff = false;
    Result last_result;

    bool active() override { return rounds > 0; }
    ScenePtr next(const RuntimeInputs::Snapshot&) override { return log("next"), first; }
    bool ready(const ScenePtr&) override
    {
        log("ready");
        if (!ready_now)
            --rounds;
        return ready_now;
    }
    Presentation begin(const ScenePtr& scene, const RuntimeInputs::Snapshot&) override
    {
        log("begin " + scene->get_name());
        return {.duration_ms = ask_for_handoff ? 60000 : 100};
    }
    ScenePtr preselect(const ScenePtr&, const RuntimeInputs::Snapshot&) override { return log("preselect"), preselects ? second : nullptr; }
    std::function<bool()> start(const ScenePtr&) override
    {
        log("start");
        return [this] { return ask_for_handoff; };
    }
    bool finished(const ScenePtr&, const Result& result) override
    {
        log("finished");
        last_result = result;
        return !result.early_exit || ask_for_handoff;
    }
    ScenePtr successor(const ScenePtr&) override { return log("successor"), second; }
    Transition transition(const ScenePtr& from, const ScenePtr& to) override
    {
        log("transition " + from->get_name() + " " + to->get_name());
        return {.duration_ms = 60};
    }
    void round_ended() override
    {
        log("round_ended");
        --rounds;
    }

private:
    void log(std::string call) { calls.push_back(std::move(call)); }
};

int failures = 0;

void expect(const std::vector<std::string>& actual, const std::vector<std::string>& wanted, const char* what)
{
    if (actual == wanted)
        return;
    ++failures;
    std::fprintf(stderr, "FAILED: %s\n  got:", what);
    for (const auto& call : actual) std::fprintf(stderr, " [%s]", call.c_str());
    std::fprintf(stderr, "\n");
}

void check(bool ok, const char* what)
{
    if (!ok) {
        ++failures;
        std::fprintf(stderr, "FAILED: %s\n", what);
    }
}

}  // namespace

int main()
{
    rgb_matrix::RGBMatrix::Options led;
    led.rows = 32;
    led.cols = 32;
    rgb_matrix::EmulatorOptions emulator;
    emulator.headless = true;
    std::unique_ptr<rgb_matrix::EmulatorMatrix> matrix(rgb_matrix::EmulatorMatrix::Create(led, emulator));
    if (!matrix)
        return 1;

    const auto config_path = std::filesystem::temp_directory_path() / ("canvas-coordinator-" + std::to_string(::getpid()) + ".json");
    Config::MainConfig config(config_path.string());
    WallClock clock;
    TransitionManager transitions;
    NoopPresenter presenter(matrix.get());
    std::atomic<bool> restart{false}, shutdown{false};
    std::vector<std::string> shown;
    CanvasCoordinator coordinator(
        matrix.get(), &clock, nullptr, &transitions, &presenter, &config, &restart, &shutdown, RuntimeInputs::snapshot,
        [](const std::shared_ptr<Scenes::Scene>&) {}, [&](const std::string& name) { shown.push_back(name); });

    const auto a = make_scene("a", 80), b = make_scene("b", 160);
    const auto programme = [&](int rounds) {
        FakeProgramme fake;
        fake.first = a;
        fake.second = b;
        fake.rounds = rounds;
        return fake;
    };

    auto plain = programme(2);
    coordinator.run(plain);
    expect(plain.calls,
           {"next", "ready", "begin a", "preselect", "start", "finished", "successor", "transition a b", "round_ended",
            // b came in through the transition, so nothing is asked for it.
            "ready", "begin b", "preselect", "start", "finished", "successor", "transition b b", "round_ended"},
           "scenes follow each other through transitions");
    expect(shown, {"a", "b"}, "each scene is announced once");

    auto preselecting = programme(1);
    preselecting.preselects = true;
    coordinator.run(preselecting);
    expect(preselecting.calls, {"next", "ready", "begin a", "preselect", "start", "finished", "transition a b", "round_ended"},
           "a preselected scene is the successor");

    auto early = programme(1);
    early.ask_for_handoff = true;
    coordinator.run(early);
    expect(early.calls, {"next", "ready", "begin a", "preselect", "start", "finished", "successor", "transition a b", "round_ended"},
           "a requested handoff ends the scene early");
    check(early.last_result.early_exit && !early.last_result.interrupted && !early.last_result.skipped, "a handoff is an early exit");

    a->give_up = true;
    auto failing = programme(1);
    coordinator.run(failing);
    expect(failing.calls, {"next", "ready", "begin a", "preselect", "start", "finished", "round_ended"},
           "a scene that gives up is not handed off");
    a->give_up = false;

    auto waiting = programme(1);
    waiting.ready_now = false;
    coordinator.run(waiting);
    expect(waiting.calls, {"next", "ready"}, "a scene that is not ready does not play");

    restart = true;
    auto stopped = programme(1);
    coordinator.run(stopped);
    expect(stopped.calls, {}, "a pending restart plays nothing");

    std::error_code ignored;
    std::filesystem::remove(config_path, ignored);
    if (failures == 0)
        std::puts("canvas coordinator smoke passed");
    return failures == 0 ? 0 : 1;
}
