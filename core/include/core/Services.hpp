#pragma once

#include "core/ThreadPool.hpp"

namespace core
{
    class Services
    {
    public:
        static Services& instance()
        {
            static Services services;
            return services;
        }

        core::ThreadPool& threadPool() { return threadPool_; }
        Dispatcher& dispatcher() { return dispatcher_; }

    private:
        core::ThreadPool threadPool_{ 4 };
        Dispatcher dispatcher_;
    };
}