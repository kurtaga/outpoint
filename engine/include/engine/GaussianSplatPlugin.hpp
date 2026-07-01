#pragma once

#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <entt/entt.hpp>

namespace engine
{

class Engine;

struct GaussianGpu
{
	glm::vec3 position;
	float _pad0;
	glm::vec3 scale;
	float _pad1;
	glm::quat rotation;
	// TODO: support all spherical harmonics.
	// "Dc" stands for direct current, term borrowed from signal processing.
	// It just implies the non-varying component of a signal.
	uint32_t shDc;
	float opacity;
	float _pad2[2];
};
static_assert(sizeof(GaussianGpu) % 16 == 0);

struct ProjectedGaussianGpu
{
	glm::vec2 mean;
	glm::vec2 v1;
	glm::vec2 v2;
	float _pad0[2];
	glm::vec4 color;
};
static_assert(sizeof(ProjectedGaussianGpu) % 16 == 0);

// TODO: make this SoA, not AoS.
struct Gaussians
{
	std::vector<GaussianGpu> data;

	operator std::vector<GaussianGpu>&() { return data; }
};

struct GaussianSplat
{
	static void on_construct(entt::registry& registry,
		entt::entity entity);
};

struct GaussianSplatPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

struct GaussianSplatPluginOld
{
	// Max resident splats across all clouds (the single pooled buffer's cap).
	uint32_t capacity = 1 << 20;

	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine