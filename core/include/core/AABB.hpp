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

		void expand(const glm::vec3& point);
		bool contains(const glm::vec3& point) const;

		glm::vec3 center() const;
		glm::vec3 extent() const;

		void print() const;

	};

}