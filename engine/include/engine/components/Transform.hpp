#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "core/Matrix.hpp"

namespace engine
{

// World-space transform in double precision.
// Used for absolute positions (e.g., ECEF coordinates) that exceed float precision.
struct Transform
{
	core::Matrix4d matrix;

	Transform() = default;

	explicit Transform(const core::Matrix4d& m)
		: matrix(m)
	{
	}

	explicit Transform(const glm::dmat4& m)
		: matrix(m)
	{
	}

	[[nodiscard]] glm::dvec3 position() const
	{
		return glm::dvec3(matrix.data[3]);
	}

	[[nodiscard]] glm::dquat rotation() const
	{
		return glm::quat_cast(glm::dmat3(matrix.data));
	}

	[[nodiscard]] glm::dmat3 rotationMatrix() const
	{
		return glm::dmat3(matrix.data);
	}

	[[nodiscard]] glm::dvec3 forward() const
	{
		return -glm::normalize(glm::dvec3(matrix.data[2]));
	}

	[[nodiscard]] glm::dvec3 right() const
	{
		return glm::normalize(glm::dvec3(matrix.data[0]));
	}

	[[nodiscard]] glm::dvec3 up() const
	{
		return glm::normalize(glm::dvec3(matrix.data[1]));
	}
};

} // namespace engine
