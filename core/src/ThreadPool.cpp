#include "core/ThreadPool.hpp"

#include <string>

#include "core/Log.hpp"

#include <tracy/Tracy.hpp>

namespace core
{

ThreadPool::ThreadPool(std::size_t threadCount)
{
	for (std::size_t i = 0; i < threadCount; i++)
	{
		// Make each worker thread in the pool run the lambda below.
		// Each worker thread loops forever (while (true)).
		threads_.emplace_back(
			[this, i]()
			{
// FIXME: (issue #7) once this issue is resolved, remove the #ifdef
// https://github.com/microsoft/vcpkg/issues/36725.
#if defined(OP_ENABLE_TRACY)
				tracy::SetThreadName(
					("Thread pool thread " + std::to_string(i)).c_str());
#endif // OP_ENABLE_TRACY

				while (true)
				{
					ThreadPoolTask task;

					{
						// Locking the queue, this worker is the next
						// one to take the task.
						std::unique_lock<std::mutex> lock{ queueMutex_ };

						// Waiting until there is a task to execute
						// or the pool is stopped.
						taskAvailable_.wait(lock,
							[this]()
							{
								return !tasks_.empty() || shouldStop_;
							}
						);

						// Exit the thread in case the pool is
						// stopped and there are no tasks.
						if (shouldStop_ && tasks_.empty())
						{
							return;
						}

						// Get the next task from the queue.
						task = std::move(tasks_.front());
						tasks_.pop();
					} // lock is released automatically here (RAII)

					// Execute the task.
					// Engine code never throws, but tasks may run third-party
					// code that does. Catch here to keep the thread alive.
					try
					{
						ZoneScoped;
						ZoneName(task.label.data(), task.label.size());
						task.fn();
					}
					// "..." in the catch clause is called ellipsis catch.
					// Ellipsis overload has the lowest possible priority in overload resolution.
					catch (...)
					{
						OP_LOG_ERROR("Unhandled exception in ThreadPool task");
					}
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
	taskAvailable_.notify_all();

	// join() waits for the thread to be dead.
	// The thread no longer exists (OS-level thread stopped running)
	// after join() returns.
	for (auto& thread : threads_)
	{
		thread.join();
	}
}

void ThreadPool::enqueue(ThreadPoolTask task)
{
	{
		std::unique_lock<std::mutex> lock(queueMutex_);
		tasks_.push(std::move(task));
	}

	taskAvailable_.notify_one(); // wake up one worker
}

} // namespace core
