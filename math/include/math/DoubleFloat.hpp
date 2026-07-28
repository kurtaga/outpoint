#pragma once

#include <glm/glm.hpp>

namespace math
{

// A glm::vec of doubles, each double encoded by two floats.
template<glm::length_t Length>
struct DoubleFloat
{
	glm::vec<Length, float> high{ 0.0f };
	glm::vec<Length, float> low{ 0.0f };

	DoubleFloat() = default;

	explicit DoubleFloat(const glm::vec<Length, double>& value)
			: high{ glm::vec<Length, float>(value) }
	, low{ glm::vec<Length, float>(value - glm::vec<Length, double>(high)) }
	{
	}

	[[nodiscard]] glm::vec<Length, double> value() const
	{
		return glm::vec<Length, double>(high) + glm::vec<Length, double>(low);
	}
};

} // namespace math