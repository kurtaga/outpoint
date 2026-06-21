#include "core/ScopedTimer.hpp"

#include "core/Log.hpp"

namespace core
{

ScopedTimer::ScopedTimer(std::string_view label)
	: label_(label)
	, start_(Clock::now())
{
}

ScopedTimer::~ScopedTimer()
{
	auto elapsed = Clock::now() - start_;
	auto ms =
		std::chrono::duration<double, std::micro>(elapsed).count();

	OP_LOG_DEBUG("{}: {:.7f} ms", label_, ms);
}

} // namespace core
