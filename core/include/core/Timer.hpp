#pragma once

#include <chrono>
#include <deque>

namespace core
{
    // NOTE: all time measurements (dt, duration_, etc.) are expressed in seconds.
    class Timer
    {
    public:
        Timer();

        float tick();

        float fps(float duration = 1.0f) const;

        float lastDelta() const;

    private:
        // Timestamp of last tick.
        std::chrono::high_resolution_clock::time_point last_;

        std::deque<float> frameTimes_; // history of frame times
        float duration_ = 0.0f; // sum of deltas in seconds

        static constexpr float maxDuration_ = 2.5;
    };
}