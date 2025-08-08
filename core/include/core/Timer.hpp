#pragma once

#include <chrono>

namespace core
{
    class Timer
    {
    public:
        Timer()
        {
            init();
        }

        ~Timer() = default;

        void init() {
            lastTime_ = std::chrono::high_resolution_clock::now();
        }

        float elapsed() {
            auto now = std::chrono::high_resolution_clock::now();
            std::chrono::duration<float> dt = now - lastTime_;
            lastTime_ = now;
            return dt.count();
        }

    private:
        std::chrono::high_resolution_clock::time_point lastTime_;
    };
}