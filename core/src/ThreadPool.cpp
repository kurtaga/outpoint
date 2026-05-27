#include "core/ThreadPool.hpp"

#include "core/Log.hpp"

namespace core
{

ThreadPool::ThreadPool(size_t threadCount)
{
	for (size_t i = 0; i < threadCount; i++)
	{
		threadState_.push_back(std::make_unique<ThreadState>());
	}

	for (size_t i = 0; i < threadCount; i++)
	{
		// Make each worker thread in the pool run the lambda below.
		// Each worker thread loops forever (while (true)).
		threads_.emplace_back(
			[this, i]()
			{
				ThreadState& state = *threadState_[i];

				while (true)
				{
					std::function<void()> job;

					{
						// Locking the queue, this worker is the next
						// one to take the job.
						std::unique_lock<std::mutex> lock{ queueMutex_ };

						// Waiting until there is a job to execute
						// or the pool is stopped.
						jobAvailable_.wait(lock,
							[this]()
							{
								return !jobs_.empty() || shouldStop_;
							}
						);

						// Exit the thread in case the pool is
						// stopped and there are no jobs.
						if (shouldStop_ && jobs_.empty())
						{
							return;
						}

						// Get the next job from the queue.
						job = std::move(jobs_.front());
						jobs_.pop();
					} // lock is released automatically here (RAII)

					// Execute the job.

#if OP_CORE_ENABLE_METRICS
					state.isWorking = true;
#endif
					// Engine code never throws, but jobs may run third-party
					// code that does. Catch here to keep the thread alive.
					try
					{
						job();
					}
					// "..." in the catch clause is called ellipsis catch.
					// Ellipsis overload has the lowest possible priority in overload resolution.
					catch (...)
					{
						OP_LOG_ERROR("Unhandled exception in ThreadPool job");
					}
#if OP_CORE_ENABLE_METRICS
					state.isWorking = false;
#endif
				}

			}
		);
	}
}

ThreadPool::~ThreadPool()
{
	// Set the stop flag under lock so no worker can miss it.
	// Lock is released before notify so woken threads can acquire it.
	{
		std::unique_lock<std::mutex> lock(queueMutex_);
		shouldStop_ = true;
	}

	// Wake all sleeping workers.
	// They re-acquire the mutex one by one, see shouldStop_ is true and
	// return from their lambda (ending the thread).
	jobAvailable_.notify_all();

	// join() waits for the thread to be dead.
	// The thread no longer exists (OS-level thread stopped running)
	// after join() returns.
	for (auto& thread : threads_)
	{
		thread.join();
	}
}

void ThreadPool::enqueue(std::function<void()> job)
{
	{
		std::unique_lock<std::mutex> lock(queueMutex_);
		jobs_.push(std::move(job));
	}

	jobAvailable_.notify_one(); // wake up one worker
}

#if OP_CORE_ENABLE_METRICS
ThreadPoolMetrics ThreadPool::metrics()
{
	std::scoped_lock lock(queueMutex_);

	std::vector<ThreadMetrics> threads(threadState_.size());
	for (size_t i = 0; i < threadState_.size(); i++)
	{
		threads[i].isWorking = threadState_[i]->isWorking.load();
	}

	return ThreadPoolMetrics{ std::move(threads), jobs_.size() };
}
#endif

} // namespace core
