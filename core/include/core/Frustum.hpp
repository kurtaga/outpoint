#pragma once

#include <array>

#include <glm/glm.hpp>

#include "core/AABB.hpp"
#include "core/Plane.hpp"

namespace core
{
	enum class FrustumIntersection
	{
		Outside,
		Intersecting,
		Inside
	};

	class Frustum
	{
	public:
		Frustum() = default;

		// Factory, creates a frustum from a view-projection matrix
		static Frustum fromViewProjection(const glm::mat4& viewProjection);

		FrustumIntersection classify(const AABB& box) const;

		const std::array<Plane, 6>& planes() const { return planes_; }

	private:
		std::array<Plane, 6> planes_;
	};
}