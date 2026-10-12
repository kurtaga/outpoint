#include "core/Time.hpp"

#include "core/Assert.hpp"

namespace core
{

Time::Time()
    : firstTick_(Clock::now()), lastTick_(firstTick_)
{
}

double Time::tick()
{
    const auto now = Clock::now();

    const std::chrono::duration<double> delta = now - lastTick_;
    lastTick_ = now;

    const double dt = delta.count();

    // Store history.
    frameTimesSec_.push_back(dt);
    durationSec_ += dt;

    // Keep the buffer from growing infinitely.
    while (durationSec_ > HISTORY_SEC)
    {
        durationSec_ -= frameTimesSec_.front();
        frameTimesSec_.pop_front();
    }

    return dt;
}

double Time::deltaSec() const
{
    if (frameTimesSec_.empty())
    {
        return 0.0;
    }

    return frameTimesSec_.back();
}

double Time::deltaMs() const
{
    return deltaSec() * 1000.0;
}

double Time::elapsedSec() const
{
	const std::chrono::duration<double> elapsed = lastTick_ - firstTick_;
	return elapsed.count();
}

double Time::elapsedMs() const
{
	return elapsedSec() * 1000.0;
}

double Time::averageFps(double historySec) const
{
    double accumulatedTimeSec = 0.0;
    int accumulatedFrameCount = 0;

	OP_CHECK(historySec <= HISTORY_SEC &&
		"Requested FPS history exceeds tracked history");

    for (auto it = frameTimesSec_.rbegin(); it != frameTimesSec_.rend(); ++it)
    {
        accumulatedTimeSec += *it;
        accumulatedFrameCount++;

        if (accumulatedTimeSec >= historySec)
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