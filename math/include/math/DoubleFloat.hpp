#pragma once

#include <glm/glm.hpp>

namespace math
{

// A glm::vec of doubles, each double encoded by two floats.
template<glm::length_t L>
struct DoubleFloat
{
	glm::vec<L, float> high{ 0.0f };
	glm::vec<L, float> low{ 0.0f };

	DoubleFloat() = default;

	explicit DoubleFloat(const glm::vec<L, double>& value)
			: high{ glm::vec<L, float>(value) }
	, low{ glm::vec<L, float>(value - glm::vec<L, double>(high)) }
	{
	}

	[[nodiscard]] glm::vec<L, double> value() const
	{
		return glm::vec<L, double>(high) + glm::vec<L, double>(low);
	}
};

} // namespace math