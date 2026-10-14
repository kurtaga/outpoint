#pragma once

#include <cstdint>

#include <glm/glm.hpp>

#include "graphics/Descriptors.hpp"

namespace engine
{

class Engine;

struct PickDepthHit
{
	glm::dvec3 point{ 0.0 };
};

struct PickDepthSettings
{
	// NOTE: radius pixel of 1 means the window is sized 3x3
	// (center pixel, plus one pixel on each side).
	// TODO: think of better convention and naming.
	std::uint32_t radiusPixels = 10u;

	[[nodiscard]] std::uint32_t kernelSize() const
	{
		return 1u + 2u * radiusPixels;
	}
};

struct DepthPickingPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine