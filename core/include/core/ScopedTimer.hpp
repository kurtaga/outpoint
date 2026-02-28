#pragma once

#include <chrono>
#include <string_view>

#include "core/Log.hpp"

namespace core
{

class ScopedTimer
{
public:
	explicit ScopedTimer(std::string_view label)
		: label_(label), start_(Clock::now())
	{
	}

	~ScopedTimer()
	{
		auto elapsed = Clock::now() - start_;
		auto ms =
			std::chrono::duration<double, std::micro>(elapsed).count();

		OP_LOG_DEBUG("{}: {:.7f} ms", label_, ms);
	}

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
