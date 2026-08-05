#pragma once

#include <cstdint>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <entt/entt.hpp>

namespace engine
{

class Engine;

struct GaussianSplatSettings
{
	float splatScale = 1.0f;
};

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
	std::uint32_t packedShDc;
	float opacity;
	float _pad2[2];
};
static_assert(sizeof(GaussianGpu) % 16 == 0);

// TODO: potentially make this SoA, instead of AoS.
struct Gaussians
{
	std::vector<GaussianGpu> data;
};

struct VisibleGaussianCount
{
	std::uint32_t value = 0;

	operator std::uint32_t() const { return value; }
};

struct GaussianSplat
{
	std::uint32_t count = 0;

	static void on_construct(entt::registry& registry, entt::entity entity);
};

struct GaussianSplatPlugin
{
	void require(Engine& engine);

	void build(Engine &engine);
};

} // namespace engine