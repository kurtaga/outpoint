#pragma once

#include <concepts>
#include <limits>
#include <optional>
#include <ranges>

#include <glm/glm.hpp>

namespace math
{

// Axis aligned bounding box.
template<std::floating_point FloatingPointType>
struct Aabb
{
	using GlmVec3 = glm::vec<3, FloatingPointType>;

	GlmVec3 center{ FloatingPointType{ 0 } };
	GlmVec3 halfExtents{ FloatingPointType{ 1 }  };

	[[nodiscard]] static std::optional<Aabb> fromMinMax(const GlmVec3& min,
		const GlmVec3& max)
	{
		if (!glm::all(glm::lessThanEqual(min, max)))
		{
			return std::nullopt;
		}

		return Aabb{
			.center = (min + max) * FloatingPointType{ 0.5 },
			.halfExtents = (max - min) * FloatingPointType{ 0.5 },
		};
	}

	// TODO: understand ranges (and range projections) and views better.
	template<std::ranges::input_range RangeType>
	  requires std::convertible_to<std::ranges::range_value_t<RangeType>,
		GlmVec3>
	[[nodiscard]] static std::optional<Aabb> fromPoints(const RangeType& points)
	{
		auto currentPoint = std::ranges::begin(points);
		const auto lastPoint = std::ranges::end(points);
		if (currentPoint == lastPoint)
		{
			return std::nullopt;
		}

		GlmVec3 min = *currentPoint;
		GlmVec3 max = min;
		for (; currentPoint != lastPoint; ++currentPoint)
		{
			// Bind once, so that range projection maps an element once.
			const GlmVec3 point = *currentPoint;

			min = glm::min(min, point);
			max = glm::max(max, point);
		}

		return fromMinMax(min, max);
	}

	[[nodiscard]] GlmVec3 min() const { return center - halfExtents; }

	[[nodiscard]] GlmVec3 max() const { return center + halfExtents; }

	[[nodiscard]] bool containsPoint(const GlmVec3& point) const
	{
		return glm::all(
			glm::lessThanEqual(glm::abs(point - center), halfExtents));
	}

	[[nodiscard]] FloatingPointType circumradius() const
	{
		return glm::length(halfExtents);
	}

	[[nodiscard]] FloatingPointType inradius() const
	{
		return glm::min(halfExtents.x,
			glm::min(halfExtents.y, halfExtents.z));
	}
};

} // namespace math