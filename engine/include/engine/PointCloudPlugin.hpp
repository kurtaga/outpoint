#pragma once

#include <cstdint>
#include <vector>

#include <entt/entt.hpp>
#include <glm/glm.hpp>

namespace engine
{

class Engine;

struct Point
{
	glm::vec3 position;
	uint32_t rgba8;
};

struct Points
{
	std::vector<Point> data;
};

struct PointCloud
{
	static void on_construct(entt::registry& registry,
		entt::entity entity);
};

enum class PointKernelShape : uint8_t
{
	Square, // fastest
	Disk,
	Paraboloid // slowest
};

struct PointKernel
{
	PointKernelShape shape = PointKernelShape::Square;
	float size = 0.05f;
	float falloff = 0.0f; // set to 0.0 for no falloff (e.g. when square shape)
};

enum class SurfaceInterpolationMode : uint8_t
{
	Nearest, // fastest
	Weighted // slowest
};

struct SurfaceInterpolation
{
	SurfaceInterpolationMode mode = SurfaceInterpolationMode::Weighted;
	// Fraction of linear depth within which points blend as one surface.
	// 1% value is from Schütz's 2019 paper
	// https://ar5iv.labs.arxiv.org/html/1908.02681.
	float depthThreshold = 0.01f; // weighted mode only
};

struct PointCloudAppearance
{
	PointKernel kernel{};

	SurfaceInterpolation interpolation{};
};

struct PointCloudPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine