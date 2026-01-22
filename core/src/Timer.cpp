#include "core/Timer.hpp"

#include <chrono>

namespace core
{
    Timer::Timer()
    {
        last_ = std::chrono::high_resolution_clock::now();
    }

    float Timer::tick()
    {
        auto now = std::chrono::high_resolution_clock::now();

        std::chrono::duration<float> delta = now - last_;
        last_ = now;

        float dt = delta.count();

        // store history
        frameTimes_.push_back(dt);
        duration_ += dt;

        // keep the buffer from growing infinitely
        while (duration_ > maxDuration_)
        {
            duration_ -= frameTimes_.front();
            frameTimes_.pop_front();
        }

        return dt;
    }

    float Timer::fps(float duration) const
    {
        float accumulatedTime = 0.0f;
        int frames = 0;

        for (auto it = frameTimes_.rbegin(); it != frameTimes_.rend(); it++)
        {
            accumulatedTime += *it;
            frames++;
            if (accumulatedTime >= duration)
            {
                break;
            }
        }

        if (accumulatedTime == 0.0f)
        {
            return 0.0f;
        }

        return frames / accumulatedTime;
    }

    float Timer::lastDelta() const
    {
        if (frameTimes_.empty())
        {
            return 0.0f;
        }

        return frameTimes_.back();
    }
}