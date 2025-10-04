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
	class ThreadPool
	{
	public:
		// By default, number of threads equals number of logical cores
		ThreadPool(size_t threadCount = std::thread::hardware_concurrency())
		{
			for (size_t i = 0; i < threadCount; i++)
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
							try
							{
								task();
							}
							catch (...)
							{
								// TODO: improve error handling - push into an error queue?
								std::cerr << "Error inside ThreadPool thread!" << std::endl;
							}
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

			for (auto& thread : threads_)
			{
				thread.join();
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

		// Queue of tasks (it is shared data in terms of concurrency)
		// NOTE: std::function requires the callable to be copyable.
		// That means a lambda that captures move-only things (like std::promise or std::unique_ptr)
		// cannot be stored here directly. We often work around this by capturing a std::shared_ptr,
		// since shared_ptr is copyable, making the lambda copyable again.
		// TODO: think about C++23 std::move_only_function
		std::queue<std::function<void()> > tasks_; 

		// Mutex to synchronize access to shared data
		std::mutex queue_mutex_;

		// Condition variable to signal changes in the state of
		// the tasks queue
		std::condition_variable cv_;

		// Flag to indicate whether the thread pool should or not
		bool stop_ = false;
	};
}