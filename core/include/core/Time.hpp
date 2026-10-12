#pragma once

#include <chrono>
#include <deque>

namespace core
{

class Time
{
public:
    Time();

    // Also returns delta time since previous tick (in seconds).
    double tick();

    // Delta time returned by the last tick call.
    double deltaSec() const;
    double deltaMs() const;

	// TODO: research and implement wrapped timing, for long-term precision?
	// Elapsed time since construction.
	double elapsedSec() const;
	double elapsedMs() const;

    // Average FPS over the last historySec seconds.
    double averageFps(double historySec = 1.0) const;

private:
    // Use steady_clock because it is monotonic:, meaning
    // it never goes backwards due to system time changes (NTP,
    // daylight saving, user adjustments). Resolution may be slightly
    // lower than high_resolution_clock, but is still more than sufficient
    // for frame timing.
    using Clock = std::chrono::steady_clock;

    static constexpr double HISTORY_SEC = 2.5;

	Clock::time_point firstTick_;
    Clock::time_point lastTick_;

    // We use deque since we need to append new frame times to the back
    // and also remove old frame times from the front.
    std::deque<double> frameTimesSec_;
    double durationSec_ = 0.0;
};

} // namespace core