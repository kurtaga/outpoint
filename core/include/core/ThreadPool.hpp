#pragma once

#include <atomic>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <queue>
#include <thread>
#include <vector>

namespace core
{

#define OP_CORE_ENABLE_METRICS 1
#if OP_CORE_ENABLE_METRICS
struct ThreadMetrics
{
	bool isWorking = false;
};

struct ThreadPoolMetrics
{
	std::vector<ThreadMetrics> threads;
	size_t pendingJobs = 0; // count
};
#endif

class ThreadPool
{
public:
	// By default, number of threads equals number of logical cores.
	ThreadPool(size_t threadCount = std::thread::hardware_concurrency());

	~ThreadPool();

	void enqueue(std::function<void()> job);

#if OP_CORE_ENABLE_METRICS
	ThreadPoolMetrics metrics();
#endif

private:
	// Live thread state (atomic because workers write
	// while metrics() reads from a different thread).
	// Non-copyable and non-moveable due to std::atomic.
	struct ThreadState
	{
		std::atomic<bool> isWorking = false;
	};

	// Worker threads.
	std::vector<std::thread> threads_;
	// std::vector requires moveable elements for resize/reallocation.
	// Due to that we use unique_ptr.
	std::vector<std::unique_ptr<ThreadState>> threadState_;

	// Queue of jobs (it is shared data in terms of concurrency).
	// NOTE: std::function requires the callable to be copyable.
	// That means a lambda that captures move-only things
	// (like std::promise or std::unique_ptr) cannot be stored here directly.
	// We often work around this by capturing a std::shared_ptr,
	// since shared_ptr is copyable, making the lambda copyable again.
	// TODO: think about C++23 std::move_only_function.
	std::queue<std::function<void()> > jobs_;

	// Mutex to synchronize access to shared data.
	std::mutex queue_mutex_;

	// A condition variable is a synchronization primitive that
	// lets threads wait for something to become true, and lets
	// other threads notify them when it does.
	std::condition_variable jobAvailable_;

	// Flag to indicate whether the thread pool should or not
	bool shouldStop_ = false;
};

} // namespace core
