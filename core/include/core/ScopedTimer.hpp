#pragma once

#include <chrono>
#include <string_view>

namespace core
{

class ScopedTimer
{
public:
	explicit ScopedTimer(std::string_view label);

	~ScopedTimer();

	// Non-copyable.
	ScopedTimer(const ScopedTimer&) = delete;
	ScopedTimer& operator=(const ScopedTimer&) = delete;

	// Non-moveable.
	// Explicit destructor implicitly deletes move ctor/assignment.

private:
	using Clock = std::chrono::steady_clock;

	std::string_view label_;
	Clock::time_point start_;
};

} // namespace core
