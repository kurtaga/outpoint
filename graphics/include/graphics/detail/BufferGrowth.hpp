#pragma once

#include <concepts>

namespace graphics
{

template<std::unsigned_integral Count>
[[nodiscard]] constexpr Count grown_capacity(Count capacity)
{
	return capacity + capacity / 2;
}

} // namespace graphics
