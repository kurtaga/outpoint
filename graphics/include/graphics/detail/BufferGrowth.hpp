#pragma once

#include <concepts>

namespace graphics
{

template<std::unsigned_integral CountType>
[[nodiscard]] constexpr CountType grown_capacity(CountType capacity)
{
	return capacity + capacity / 2;
}

} // namespace graphics
