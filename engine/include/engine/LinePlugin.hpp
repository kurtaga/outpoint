#pragma once

#include <span>
#include <vector>

#include <glm/vec3.hpp>

#include "math/Color.hpp"

namespace engine
{

class Engine;

struct Line
{
	glm::dvec3 start;
	glm::dvec3 end;
	math::Color color = math::Color::fromRgba(255, 255, 255, 55);
	float width = 1.0f;
};

struct Lines
{
	std::vector<Line> data;

	void add(std::span<const Line> lines)
	{
		data.insert(data.end(), lines.begin(), lines.end());
	}
};

struct LineSettings
{
	// Scales every line's alpha, so the whole overlay can fade without
	// touching the colors the callers asked for.
	float opacity = 1.0f; // TODO: probably remove due to depth testing.
	// bool isEnabled = true; // TODO: probably add this to all settings.
};

struct LinePlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine