#include "core/Timer.hpp"

namespace core
{

Timer::Timer()
    : last_(Clock::now())
{
}

double Timer::tickSeconds()
{
    auto now = Clock::now();

    std::chrono::duration<double> delta = now - last_;
    last_ = now;

    double dtSec = delta.count();

    // Store history.
    frameTimesSec_.push_back(dtSec);
    durationSec_ += dtSec;

    // Keep the buffer from growing infinitely.
    while (durationSec_ > MAX_DURATION_SEC)
    {
        durationSec_ -= frameTimesSec_.front();
        frameTimesSec_.pop_front();
    }

    return dtSec;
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

double Timer::dtSeconds() const
{
    if (frameTimesSec_.empty())
    {
        return 0.0;
    }

    return frameTimesSec_.back();
}

} // namespace core