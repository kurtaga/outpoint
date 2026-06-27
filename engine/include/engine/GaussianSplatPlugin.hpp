#pragma once

#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

namespace engine
{

class Engine;

// GPU-ready (uploaded straight to a storage buffer), so the layout must match
// the WGSL Gaussian struct: vec3 aligns to 16, hence the padding.
struct Gaussian
{
	glm::vec3 position;
	float _pad0;
	glm::vec3 scale;
	float _pad1;
	glm::quat rotation;
	// "dc" stands for direct current, term borrowed from signal processing.
	// It just implies the non-varying component of a signal.
	uint32_t sh_dc;
	float opacity;
	// Index into ObjectPlugin's objects[] — assigned by the engine at upload, so
	// the pooled splat can fetch its cloud's transform in one draw.
	uint32_t objectIndex;
	float _pad2;
};
static_assert(sizeof(Gaussian) % 16 == 0);

// TODO: make this SoA, not AoS.
struct Gaussians
{
	std::vector<Gaussian> data;
};

struct GaussianSplat
{

};

struct GaussianSplatPlugin
{
	// Max resident splats across all clouds (the single pooled buffer's size).
	uint32_t capacity = 1 << 20;

	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine