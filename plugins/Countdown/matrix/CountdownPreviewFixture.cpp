#include "CountdownPreviewFixture.h"

#include <atomic>
#include <limits>
#include <nlohmann/json.hpp>

namespace {
constexpr double kOff = std::numeric_limits<double>::infinity();
std::atomic<double> seconds_left{kOff};

class Provider final : public Previews::DataProvider {
public:
    [[nodiscard]] std::string_view id() const override { return CountdownPreviewFixture::InputId; }
    void begin(const Previews::RunContext& context) override
    {
        // By default the last seconds and the first fireworks.
        start_ = context.options_for(id()).value("remaining", 2.8);
        seconds_left = start_;
    }
    void update(const Scenes::SceneFrameContext& frame) override { seconds_left = start_ - frame.elapsed_seconds; }
    void end() noexcept override { seconds_left = kOff; }

private:
    double start_ = 0.0;
};
}  // namespace

std::optional<double> CountdownPreviewFixture::remaining()
{
    const double left = seconds_left;
    return left == kOff ? std::nullopt : std::optional(left);
}

std::unique_ptr<Previews::DataProvider> CountdownPreviewFixture::make_provider()
{
    return std::make_unique<Provider>();
}
