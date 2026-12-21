#pragma once

#include <cstdint>

namespace engine
{

class Engine;

struct GaussianSplattingParameters
{
	float splatScale = 1.0f;
	// Rasterized quad size in standard deviations.
	float splatCutoffSigmas = 3.0f;

	std::uint32_t maxSphericalHarmonicsDegree = 3;
};

struct GaussianSplattingPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine
