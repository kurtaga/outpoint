#include "core/Timer.hpp"

#include <chrono>

namespace core
{
    Timer::Timer()
    {
        last_ = std::chrono::high_resolution_clock::now();
    }

    float Timer::elapsed() {
        auto now = std::chrono::high_resolution_clock::now();

        std::chrono::duration<float> delta = now - last_;
        last_ = now;

        return delta.count();
    }
}