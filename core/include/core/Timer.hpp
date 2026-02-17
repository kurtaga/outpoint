#pragma once

#include <chrono>
#include <deque>

namespace core
{

// All time measurements are expressed in seconds.
class Timer
{
public:
    Timer();

    // Returns delta time (seconds) since previous tick.
    double tickSeconds();

    // Average FPS over the last windowSec seconds.
    double averageFps(double windowSec = 1.0) const;

    // Delta time returned by the last tick() call (seconds).
    double dtSeconds() const;

private:
    // Use steady_clock because it is monotonic: it never goes backwards
    // due to system time changes (NTP, daylight saving, user adjustments).
    // Resolution may be slightly lower than high_resolution_clock, but is
    // still more than sufficient for frame timing.
    using Clock = std::chrono::steady_clock;

    static constexpr double MAX_DURATION_SEC = 2.5;

    Clock::time_point last_;

    std::deque<double> frameTimesSec_;
    double durationSec_ = 0.0;
};

} // namespace core