#pragma once

#include <condition_variable>
#include <functional>
#include <iostream>
#include <mutex>
#include <queue>
#include <thread>
#include <vector>

namespace core
{

	class Dispatcher
	{
	public:
		// Push a job into the dispatcher (thread-safe)
		void dispatch(std::function<void()> job)
		{
			std::unique_lock<std::mutex> lock(mutex_);
			jobs_.push(std::move(job));
		}

		// Run all pending jobs (call this from the main thread each frame)
		void drain()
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

	class ThreadPool
	{
	public:
		// By default, number of threads equals number of logical cores
		ThreadPool(size_t numThreads = std::thread::hardware_concurrency())
		{
			for (size_t i = 0; i < numThreads; i++)
			{
				// Make each worker thread in the pool run the lambda below.
				// Each worker thread loops forever (while (true))
				threads_.emplace_back(
					[this]()
					{
						while (true)
						{
							std::function<void()> task;

							{
								// Locking the queue, this worker is the next one to take the task
								std::unique_lock<std::mutex> lock{ queue_mutex_ };

								// Waiting until there is a task to execute or the pool is stopped
								cv_.wait(lock,
									[this]()
									{
										return !tasks_.empty() || stop_;
									}
								);

								// Exit the thread in case the pool is stopped and there are no tasks
								if (stop_ && tasks_.empty())
								{
									return;
								}

								// Get the next task from the queue
								task = std::move(tasks_.front());
								tasks_.pop();
							} // lock is released automatically here, when it goes out of scope

							// Execute the task
							task();
						}

					}
				);
			}
		}

		~ThreadPool()
		{
			{
				std::unique_lock<std::mutex> lock(queue_mutex_);
				stop_ = true;
			}
			
			cv_.notify_all();

			for (auto& t : threads_)
			{
				t.join();
			}
		}

		void enqueue(std::function<void()> job)
		{
			{
				std::unique_lock<std::mutex> lock(queue_mutex_);
				tasks_.push(std::move(job));
			}

			cv_.notify_one(); // wake one worker
		}
	private:
		// Vector to store worker threads
		std::vector<std::thread> threads_;

		// Queue of tasks
		std::queue<std::function<void()> > tasks_; // shared data

		// Mutex to synchronize access to shared data
		std::mutex queue_mutex_;

		// Condition variable to signal changes in the state of
		// the tasks queue
		std::condition_variable cv_;

		// Flag to indicate whether the thread pool should or not
		bool stop_ = false;
	};
}