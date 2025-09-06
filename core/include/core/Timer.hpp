#pragma once

#include <chrono>

namespace core
{
    class Timer
    {
    public:
        Timer();

        float elapsed();

    private:
        std::chrono::high_resolution_clock::time_point last_;
    };
}