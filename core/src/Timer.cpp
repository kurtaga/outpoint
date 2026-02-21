#include "core/Timer.hpp"

namespace core
{

Timer::Timer()
    : lastTick_(Clock::now())
{
}

double Timer::tick()
{
    auto now = Clock::now();

    std::chrono::duration<double> delta = now - lastTick_;
    lastTick_ = now;

    double dt = delta.count();

    // Store history.
    frameTimesSec_.push_back(dt);
    durationSec_ += dt;

    // Keep the buffer from growing infinitely.
    while (durationSec_ > MAX_DURATION_SEC)
    {
        durationSec_ -= frameTimesSec_.front();
        frameTimesSec_.pop_front();
    }

    return dt;
}

double Timer::dtSec() const
{
    if (frameTimesSec_.empty())
    {
        return 0.0;
    }

    return frameTimesSec_.back();
}

double Timer::dtMs() const
{
    return dtSec() * 1000.0;
}

double Timer::averageFps(double windowSec) const
{
    double accumulatedTimeSec = 0.0;
    int accumulatedFrameCount = 0;

    for (auto it = frameTimesSec_.rbegin(); it != frameTimesSec_.rend(); it++)
    {
        accumulatedTimeSec += *it;
        accumulatedFrameCount++;

        if (accumulatedTimeSec >= windowSec)
        {
            break;
        }
    }

    if (accumulatedTimeSec == 0.0)
    {
        return 0.0;
    }

    return accumulatedFrameCount / accumulatedTimeSec;
}

} // namespace core