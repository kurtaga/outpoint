#pragma once

#include <glm/glm.hpp>

namespace math
{

struct Ray
{
	glm::dvec3 origin{ 0.0 };
	glm::dvec3 direction{ 0.0, 0.0, -1.0 };

	[[nodiscard]] glm::dvec3 pointAt(double t) const
	{
		return origin + direction * t;
	}

	// Move the ray into another space.
	[[nodiscard]] Ray transform(const glm::dmat4& matrix) const
	{
		return Ray{
			// The origin is a point, so it gets the full transform.
			glm::dvec3{ matrix * glm::dvec4(origin, 1.0) }, // affine transform
			// The direction is a displacement, so it should not be translated.
			glm::dvec3{ matrix * glm::dvec4(direction, 0.0) }, // linear transform
		};
	}
};

} // namespace math
