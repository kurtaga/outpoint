#pragma once

#include "engine/Engine.hpp"

namespace engine
{

// High quality splatting implementation of surface splatting.
struct SurfaceSplattingParameters
{
	float minSize = 0.5f; // disk's smallest radius
	float distanceSizeGrowthFactor = 0.002f;

	// Fraction of linear depth within which points blend as one surface.
	// 1% value is from Schuetz's 2019 paper:
	// https://ar5iv.labs.arxiv.org/html/1908.02681.
	float depthThreshold = 0.01f;
	// TODO: research and better set this falloff default.
	float falloff = 10.0f;
};

struct SurfaceSplattingPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine
