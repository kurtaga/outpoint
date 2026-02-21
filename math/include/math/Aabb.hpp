#pragma once

#include <array>
#include <limits>
#include <iostream>

#include <glm/glm.hpp>

namespace math
{

struct Aabb
{
	glm::vec3 min;
	glm::vec3 max;

	Aabb();
	Aabb(const glm::vec3& min, const glm::vec3& max);

	void invalidate();

	void transform(const glm::mat4& matrix);
		
	// Grows the bounding box so it includes a point.
	void includePoint(const glm::vec3& point);

	bool containsPoint(const glm::vec3& point) const;

	glm::vec3 center() const;

	std::array<glm::vec3, 8> corners() const;

	// Pretty much returns a diagonal vector.
	glm::vec3 size() const;

	void print() const;
};

} // namespace math