#pragma once

#include <cstdint>
#include <vector>

#include <entt/entt.hpp>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <webgpu/webgpu_cpp.h>

#include "graphics/Resource.hpp"

namespace engine
{

class Engine;

struct GaussianGpu
{
	glm::vec3 position;
	// The view-independent (packed) color, opacity in its alpha.
	// This is the degree 0 ("DC") spherical harmonics term.
	// "DC" stands for direct current, term borrowed from signal processing.
	// It just implies the non-varying component of a signal.
	// TODO: understand better:
	// SPZ decoder already reconstructed it to color (0.5 + C0 * dc),
	// so we store and use it as a plain color.
	std::uint32_t packedColor;
	glm::vec3 scale;
	float _pad0;
	glm::quat rotation;
};
static_assert(sizeof(GaussianGpu) == 48);

// TODO: potentially make this SoA, instead of AoS.
struct Gaussians
{
	std::vector<GaussianGpu> data;
};

struct GaussiansBuffer
{
	graphics::Resource<wgpu::Buffer> buffer;
	std::uint32_t count = 0;
};

struct SphericalHarmonics
{
	// NOTE: every Gaussian in a certain Gaussian cloud shares
	// the same spherical harmonics degree.
	// It's fixed once at training time, so it's a property of the
	// whole Gaussian cloud rather than the individual gaussian.
	std::uint32_t degree = 0;
	// NOTE: "packedCoefficients" holds only directional coefficients.
	// Non-directional degree 0 is already evaluated into
	// the GaussianGpu "packedColor" field.
	std::vector<std::uint32_t> packedCoefficients;
};

struct SphericalHarmonicsBuffer
{
	graphics::Resource<wgpu::Buffer> buffer;
	std::uint32_t degree = 0;
};

struct GaussianCloud
{
	std::uint32_t count = 0;

	static void on_construct(entt::registry& registry, entt::entity entity);
};

namespace spherical_harmonics
{

// Count of coefficients in a single degree.
constexpr std::uint32_t coefficient_count_in_degree(std::uint32_t degree)
{
	return 2u * degree + 1u;
}

// Count of coefficients of degrees 1 up to a degree (see SphericalHarmonics).
constexpr std::uint32_t coefficient_count(std::uint32_t degree)
{
	return (degree + 1u) * (degree + 1u) - 1u;
}

} // namespace spherical_harmonics

struct GaussianCloudPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine
