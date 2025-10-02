#pragma once

#include <functional>
#include <mutex>
#include <queue>

namespace core
{
	class ThreadQueue
	{
	public:
		// Push a job into the dispatcher (thread-safe)
		void enqueue(std::function<void()> job)
		{
			std::unique_lock<std::mutex> lock(mutex_);
			jobs_.push(std::move(job));
		}

		// Run all pending jobs (call this from the main thread each frame)
		void process()
		{
			std::queue<std::function<void()>> local;
			{
				std::unique_lock<std::mutex> lock(mutex_);
				std::swap(local, jobs_); // minimize time holding the lock
			}

			while (!local.empty())
			{
				local.front()(); // execute job
				local.pop();
			}
		}

		// Check if there are any pending jobs
		bool hasPending() const
		{
			std::unique_lock<std::mutex> lock(mutex_);
			return !jobs_.empty();
		}

	private:
		mutable std::mutex mutex_;
		std::queue<std::function<void()>> jobs_;
	};
}