#pragma once

#include <array>
#include <span>
#include <vector>

#include <glm/vec3.hpp>
#include <glm/mat4x4.hpp>

#include "math/Obb.hpp"
#include "math/Color.hpp"

namespace engine
{

class Engine;

struct Line
{
	glm::dvec3 start;
	glm::dvec3 end;
	math::Color color;
};

struct Lines
{
	std::vector<Line> data;

	void add(std::span<const Line> lines)
	{
		data.insert(data.end(), lines.begin(), lines.end());
	}
};

struct LinesSettings
{
	// bools isEnabled = true; // TODO: probably add this to all settings.
	float lineWidthPixels = 2.0f;
};

namespace wireframe
{

[[nodiscard]] std::array<Line, 12> obb(const math::Obb<double>& obb,
	math::Color color);

// A perspective frustum, in world space.
// Takes the geometry rather than a projection matrix,
// since the projection is infinite reverse-Z: there is no far
// plane to unproject, so farDistance says how far to draw.
[[nodiscard]] std::array<Line, 12> frustum(const glm::dmat4& localToWorld,
	double verticalFov, double aspectRatio, double nearDistance,
	double farDistance, math::Color color);

} // namespace wireframe

struct LinesPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine