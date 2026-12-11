#pragma once

#include <cstdint>

namespace engine
{

class Engine;

struct GaussianSplattingParameters
{
	float splatScale = 1.0f;

	std::uint32_t maxSphericalHarmonicsDegree = 3;

	// Quad size in standard deviations.
	float cutoff = 3.0f;
};

struct GaussianSplattingPlugin
{
	void require(Engine& engine);

	void build(Engine &engine);
};

} // namespace engine