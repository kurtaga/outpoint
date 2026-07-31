#pragma once

#include <condition_variable>
#include <functional>
#include <mutex>
#include <queue>
#include <string>
#include <thread>
#include <vector>

namespace core
{

struct ThreadPoolTask
{
	// TODO: think if string is really worth it (ergonomics),
	// compared to non-owning std::string_view.
	std::string label = "unlabeled";

	// NOTE: std::function requires the callable to be copyable.
	// That means a lambda that captures move-only things
	// (like std::promise or std::unique_ptr) cannot be stored here directly.
	// We often work around this by capturing a std::shared_ptr,
	// since shared_ptr is copyable, making the lambda copyable again.
	// TODO: think about C++23 std::move_only_function.
	std::function<void()> fn;
};

class ThreadPool
{
public:
	// By default, number of threads equals number of logical cores.
	ThreadPool(std::size_t threadCount = std::thread::hardware_concurrency());

	~ThreadPool();

	void enqueue(ThreadPoolTask task);

private:
	// Worker threads.
	std::vector<std::thread> threads_;

	// Queue of tasks (it is shared data in terms of concurrency).
	std::queue<ThreadPoolTask> tasks_;

	// Mutex to synchronize access to shared data.
	std::mutex queueMutex_;

	// A condition variable is a synchronization primitive that
	// lets threads wait for something to become true, and lets
	// other threads notify them when it does.
	std::condition_variable taskAvailable_;

	// Flag to indicate whether the thread pool should or not
	bool shouldStop_ = false;
};

} // namespace core
