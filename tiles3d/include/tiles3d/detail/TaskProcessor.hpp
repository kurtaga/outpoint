#pragma once

#include <functional>
#include <utility>

#include <CesiumAsync/ITaskProcessor.h>

#include "core/ThreadPool.hpp"

namespace tiles3d
{

class TaskProcessor final : public CesiumAsync::ITaskProcessor
{
public:
	explicit TaskProcessor(core::ThreadPool& threadPool)
		: threadPool_(threadPool)
	{
	}

	void startTask(std::function<void()> task) override
	{
		threadPool_.enqueue(core::ThreadPoolTask{
			.label = "Load 3D Tile",
			.fn = std::move(task),
		});
	}

private:
	core::ThreadPool& threadPool_;
};

} // namespace tiles3d
