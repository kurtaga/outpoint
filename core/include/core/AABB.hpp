#pragma once

#include <limits>
#include <iostream>

#include <glm/glm.hpp>

namespace core
{
	struct AABB
	{
	public:
		glm::vec3 min;
		glm::vec3 max;

		AABB();
		AABB(const glm::vec3& min, const glm::vec3& max);

		
		void include(const glm::vec3& point); // grow the box so it includes a point

		bool contains(const glm::vec3& point) const;

		glm::vec3 center() const;

		glm::vec3 size() const; // basically returns a diagonal vector

		void print() const;
	};
}