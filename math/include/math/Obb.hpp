#pragma once

#include <array>
#include <concepts>
#include <cstddef>
#include <limits>
#include <optional>
#include <utility>

#include <glm/glm.hpp>

#include "math/Aabb.hpp"
#include "math/Ray.hpp"

namespace math
{

// Oriented bounding box.
template<std::floating_point FloatingPointType>
struct Obb
{
	using GlmVec3 = glm::vec<3, FloatingPointType>;
	using GlmMat3 = glm::mat<3, 3, FloatingPointType>;

	GlmVec3 center{FloatingPointType{0}};
	// TODO: enforce the half axes matrix is actually orthogonal.
	GlmMat3 halfAxesBasis{FloatingPointType{1}};

	// Templated on the source precision, so a float AABB measured from vertex
	// data can widen straight into a double box without a conversion step.
	template<std::floating_point SourceType>
	[[nodiscard]] static Obb fromAabb(const Aabb<SourceType>& aabb)
	{
		constexpr FloatingPointType ZERO{0};

		const GlmVec3 halfExtents{aabb.halfExtents};

		return Obb{
			.center = GlmVec3{aabb.center},
			.halfAxesBasis =
				GlmMat3{
					GlmVec3{halfExtents.x, ZERO, ZERO},
					GlmVec3{ZERO, halfExtents.y, ZERO},
					GlmVec3{ZERO, ZERO, halfExtents.z},
				},
		};
	}

	[[nodiscard]] Obb transform(
		const glm::mat<4, 4, FloatingPointType>& matrix) const
	{
		return Obb{
			.center =
				GlmVec3{
					matrix *
						glm::vec<4, FloatingPointType>(
							center, FloatingPointType{1}),
				},
			.halfAxesBasis = GlmMat3{matrix} * halfAxesBasis,
		};
	}
	[[nodiscard]] FloatingPointType circumradius() const
	{
		return glm::length(
			halfAxesBasis[0] + halfAxesBasis[1] + halfAxesBasis[2]);
	}

	[[nodiscard]] FloatingPointType inradius() const
	{
		return glm::min(glm::length(halfAxesBasis[0]),
			glm::min(
				glm::length(halfAxesBasis[1]), glm::length(halfAxesBasis[2])));
	}

	// TODO: this is the slab method, write it completely yourself again.
	// Read more: https://en.wikipedia.org/wiki/Slab_method.
	[[nodiscard]] std::optional<double> intersect(const Ray& ray) const
	{
		// halfAxesBasis maps the unit cube onto the box,
		// so its inverse maps the box onto the unit cube,
		// where the box is axis aligned (AABB).
		const glm::dmat3 toUnitCube = glm::inverse(glm::dmat3{halfAxesBasis});
		const glm::dvec3 origin =
			toUnitCube * (ray.origin - glm::dvec3{center});
		const glm::dvec3 direction = toUnitCube * ray.direction;

		// After converting back to axis aligned (AABB) we
		// can do the slab method.
		double tNear = -std::numeric_limits<double>::infinity();
		double tFar = std::numeric_limits<double>::infinity();

		for (int axis = 0; axis < 3; ++axis)
		{
			if (direction[axis] == 0.0)
			{
				// Parallel to this pair of planes, so a miss unless the ray
				// already lies between them.
				if (origin[axis] < -1.0 || origin[axis] > 1.0)
				{
					return std::nullopt;
				}

				continue;
			}

			const double inverseDirection = 1.0 / direction[axis];
			double enter = (-1.0 - origin[axis]) * inverseDirection;
			double exit = (1.0 - origin[axis]) * inverseDirection;
			if (enter > exit)
			{
				std::swap(enter, exit);
			}

			tNear = glm::max(tNear, enter);
			tFar = glm::min(tFar, exit);

			if (tNear > tFar)
			{
				return std::nullopt; // the slabs do not overlap
			}
		}

		if (tFar < 0.0)
		{
			return std::nullopt; // the box is entirely behind the ray
		}

		// Starting inside the box means there is no entry, so report the exit.
		return tNear >= 0.0 ? tNear : tFar;
	}
};

} // namespace math
