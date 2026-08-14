#pragma once

#include <array>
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

	// Maximum SH degree evaluated at render time; 0 = off (DC color only).
	// The effective degree per splat is min(this, the asset's own degree), so
	// lowering it trades view-dependent detail for performance.
	std::uint32_t maxSphericalHarmonicsDegree = 3;
};

struct GaussianGpu
{
	glm::vec3 position;
	float _pad0;
	glm::vec3 scale;
	float _pad1;
	glm::quat rotation;
	// The view-independent (packed) color.
	// This is the 0th degree ("DC") spherical-harmonics term.
	// "DC" stands for direct current, term borrowed from signal processing.
	// It just implies the non-varying component of a signal.
	// TODO: understand better:
	// SPZ decoder already reconstructed it to color (0.5 + C0 * dc),
	// so we store and use it as a plain color.
	std::uint32_t packedColor;
	float opacity;
	float _pad2[2];
};
static_assert(sizeof(GaussianGpu) % 16 == 0);

// TODO: potentially make this SoA, instead of AoS.
struct Gaussians
{
	std::vector<GaussianGpu> data;
};

struct SphericalHarmonics
{
	// NOTE: every Gaussian in a certain Gaussian Splat shares
	// the same spherical harmonics degree.
	// It's fixed once at training time, so it's a property of the
	// whole Gaussian Splat rather than the individual gaussian.
	std::uint32_t degree = 0;
	// NOTE: directional coefficients only.
	// 0-degree (non-directional) coefficient is already
	// evaluated in the GaussianGpu::packedColor.
	std::vector<std::uint32_t> packedDirectionalCoefficients;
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

namespace spherical_harmonics
{

// Count of coefficients for a certain degree.
constexpr std::uint32_t coefficient_count(std::uint32_t degree)
{
	return 2u * degree + 1u;
}

// Count of directional (higher than the non-directional 0-degree)
// coefficients up to a degree.
constexpr std::uint32_t cumulative_directional_coefficient_count(
	std::uint32_t degree)
{
	constexpr std::array<std::uint32_t, 4> coefficientCount{
		0u, 3u, 8u, 15u };

	return coefficientCount[degree];
}

} // namespace spherical_harmonics

struct GaussianSplatPlugin
{
	void require(Engine& engine);

	void build(Engine &engine);
};

} // namespace engine