#pragma once

#include <array>

#include <glm/glm.hpp>

#include "core/Aabb.hpp"
#include "core/Plane.hpp"

namespace core
{

// Result of querying if the frustum intersects with a bbox
enum class FrustumTest
{
	Outside,
	Partial,
	Inside
};

class Frustum
{
public:
	Frustum() = default;

	// Factory, creates a frustum from a view-projection matrix.
	static Frustum fromViewProjection(const glm::mat4& viewProjection);

	FrustumTest test(const Aabb& bbox) const;

	const std::array<Plane, 6>& planes() const { return planes_; }

private:
	std::array<Plane, 6> planes_;
};

} // namespace core