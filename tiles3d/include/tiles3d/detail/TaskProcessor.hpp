#pragma once

#include <CesiumAsync/ITaskProcessor.h>

#include "core/ThreadPool.hpp"

namespace tiles3d
{

class TaskProcessor final : public CesiumAsync::ITaskProcessor
{
public:
    explicit TaskProcessor(core::ThreadPool& pool)
        : pool_(pool)
    {
    }

    void startTask(std::function<void()> f) override
    {
        pool_.enqueue(std::move(f));
    }

private:
    core::ThreadPool& pool_;
};

} // namespace tiles3d
