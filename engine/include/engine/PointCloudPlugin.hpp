#pragma once

#include <cstdint>
#include <vector>
#include <optional>

#include <entt/entt.hpp>
#include <glm/glm.hpp>

namespace engine
{

class Engine;

enum class PointKernelShape : std::uint8_t
{
	Square,
	Disk,
	// TODO: research about supporting paraboloids.
};

struct PointKernel
{
	PointKernelShape shape = PointKernelShape::Square;
	float size = 0.05f; // square's half-side or disk's radius
	float distanceSizeGrowth = 0.001f;
};

// TODO: possibly standardize currently inconsistent naming
// "interpolation" and "interpolated".
struct SurfaceInterpolation
{
	// Fraction of linear depth within which points blend as one surface.
	// 1% value is from Schütz's 2019 paper:
	// https://ar5iv.labs.arxiv.org/html/1908.02681.
	float depthThreshold = 0.02f;
	// TODO: research and better set this falloff default.
	float falloff = 10.0f;
};

struct PointCloudSettings
{
	PointKernel kernel{};

	std::optional<SurfaceInterpolation> interpolation = std::nullopt;
};

struct PointGpu
{
	glm::vec3 position;
	std::uint32_t packedColor;
};

// TODO: remove this and Gaussians component.
// Geometry should be centralized somewhere with ids (assets or cache).
// For example, we might spawn 10 point clouds with the same points.
// Right now that means creating 10 same vectors holding all that points.
struct Points
{
	std::vector<PointGpu> data;
};

struct VisiblePointCount
{
	std::uint32_t value = 0;

	operator std::uint32_t() const { return value; }
};

struct PointCloud
{
	std::uint32_t count = 0;

	static void on_construct(entt::registry& registry, entt::entity entity);
};

struct PointCloudPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine