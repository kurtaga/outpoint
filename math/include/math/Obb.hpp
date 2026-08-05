#pragma once

#include <array>
#include <concepts>
#include <cstddef>

#include <glm/glm.hpp>

#include "math/Aabb.hpp"

namespace math
{

// Oriented bounding box.
template<std::floating_point FloatingPointType>
struct Obb
{
	using GlmVec3 = glm::vec<3, FloatingPointType>;
	using GlmMat3 = glm::mat<3, 3, FloatingPointType>;

	GlmVec3 center{ FloatingPointType{ 0 } };
	// TODO: enforce the half axes matrix is actually orthogonal.
	GlmMat3 halfAxesBasis{ FloatingPointType{ 1 } };

	// Templated on the source precision, so a float AABB measured from vertex
	// data can widen straight into a double box without a conversion step.
	template<std::floating_point SourceType>
	[[nodiscard]] static Obb fromAabb(const Aabb<SourceType>& aabb)
	{
		constexpr FloatingPointType ZERO{ 0 };

		const GlmVec3 halfExtents{ aabb.halfExtents };

		return Obb{
			.center = GlmVec3{ aabb.center },
			.halfAxesBasis = GlmMat3{
				GlmVec3{ halfExtents.x, ZERO, ZERO },
				GlmVec3{ ZERO, halfExtents.y, ZERO },
				GlmVec3{ ZERO, ZERO, halfExtents.z },
			},
		};
	}

	[[nodiscard]] Obb transform(
		const glm::mat<4, 4, FloatingPointType>& matrix) const
	{
		return Obb{
			.center = GlmVec3{matrix * glm::vec<4, FloatingPointType>(center,
				FloatingPointType{ 1 })},
			.halfAxesBasis = GlmMat3{ matrix } * halfAxesBasis,
		};
	}
	[[nodiscard]] FloatingPointType circumradius() const
	{
		return glm::length(halfAxesBasis[0] + halfAxesBasis[1] +
			halfAxesBasis[2]);
	}

	[[nodiscard]] FloatingPointType inradius() const
	{
		return glm::min(
			glm::length(halfAxesBasis[0]),
			glm::min(glm::length(halfAxesBasis[1]),
			glm::length(halfAxesBasis[2])));
	}
};

} // namespace math