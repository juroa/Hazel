#pragma once

#include <chrono>
#include <optional>
#include <utility>

namespace scene_runtime {

// Each window owns its sample. Suspension forgets elapsed time, not fractional ticks.
class FrameClock {
    using Clock = std::chrono::steady_clock;
    std::optional<Clock::time_point> previous_;

public:
    void suspend() { previous_.reset(); }
    double elapsed(Clock::time_point now = Clock::now())
    {
        const auto last = std::exchange(previous_, now);
        return last ? std::chrono::duration<double>(now - *last).count() : 0;
    }
};

} // namespace scene_runtime
