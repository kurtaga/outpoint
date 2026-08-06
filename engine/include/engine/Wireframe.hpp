#pragma once

#include <array>

#include <glm/mat4x4.hpp>

#include "math/Obb.hpp"
#include "math/Color.hpp"
#include "engine/LinePlugin.hpp"

namespace engine::wireframe
{

[[nodiscard]] std::array<Line, 12> obb(const math::Obb<double>& obb,
	math::Color color);

[[nodiscard]] std::array<Line, 12> frustum(const glm::dmat4& localToWorld,
	double verticalFov, double aspectRatio, double nearDistance,
	double farDistance, math::Color color);

} // namespace engine::wireframe


