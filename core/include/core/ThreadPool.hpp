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
	struct ThreadSnapshot
	{
		bool isWorking = false;
	};

	struct ThreadPoolSnapshot
	{
		std::vector<ThreadSnapshot> threads;
		size_t pendingJobs = 0; // count
	};

	class ThreadPool
	{
	public:
		// By default, number of threads equals number of logical cores
		ThreadPool(size_t threadCount = std::thread::hardware_concurrency())
		{
			threadSnaps_.resize(threadCount);

			for (size_t i = 0; i < threadCount; i++)
			{
				// Make each worker thread in the pool run the lambda below.
				// Each worker thread loops forever (while (true))
				threads_.emplace_back(
					[this, i]()
					{
						ThreadSnapshot& snap = threadSnaps_[i];

						while (true)
						{
							std::function<void()> job;

							{
								// Locking the queue, this worker is the next one to take the job
								std::unique_lock<std::mutex> lock{ queue_mutex_ };

								// Waiting until there is a job to execute or the pool is stopped
								cv_.wait(lock,
									[this]()
									{
										return !jobs_.empty() || stop_;
									}
								);

								// Exit the thread in case the pool is stopped and there are no jobs
								if (stop_ && jobs_.empty())
								{
									return;
								}

								// Get the next job from the queue
								job = std::move(jobs_.front());
								jobs_.pop();
							} // lock is released automatically here, when it goes out of scope


							// Execute the job
							snap.isWorking = true;

							try
							{
								job();
							}
							catch (...)
							{
								// Thread keeps running even on exception
								
								// TODO: improve error handling - push into an error queue?
								std::cerr << "Error inside ThreadPool thread!" << std::endl;
							}

							snap.isWorking = false;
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
				jobs_.push(std::move(job));
			}

			cv_.notify_one(); // wake one worker
		}

		ThreadPoolSnapshot snapshot()
		{
			// TODO: figure out why UB and if it is really true
			// We must lock, because jobs_ is a shared state.
			// Reading mutable containers (vector) while they 
			// are being modified is UB.
			std::scoped_lock lock(queue_mutex_);

			return ThreadPoolSnapshot{ threadSnaps_, jobs_.size() };
		}

	private:
		// Vector to store worker threads
		std::vector<std::thread> threads_;

		// Snapshots of each thread for metrics
		std::vector<ThreadSnapshot> threadSnaps_;

		// Queue of jobs (it is shared data in terms of concurrency)
		// NOTE: std::function requires the callable to be copyable.
		// That means a lambda that captures move-only things (like std::promise or std::unique_ptr)
		// cannot be stored here directly. We often work around this by capturing a std::shared_ptr,
		// since shared_ptr is copyable, making the lambda copyable again.
		// TODO: think about C++23 std::move_only_function
		std::queue<std::function<void()> > jobs_; 

		// Mutex to synchronize access to shared data
		std::mutex queue_mutex_;

		// Condition variable to signal changes in the state of
		// the jobs queue
		std::condition_variable cv_;

		// Flag to indicate whether the thread pool should or not
		bool stop_ = false;
	};
}