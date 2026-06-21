#pragma once

#include <cstdint>
#include <vector>

#include <glm/glm.hpp>

namespace engine
{

class Engine;

// A single point: position and packed RGBA8 color.
struct Point
{
	glm::vec3 position;
	uint32_t rgba8;
};

// CPU-side point data. Uploaded to a GPU vertex buffer on extract, then dropped.
struct Points
{
	std::vector<Point> data;
};

// Marks an entity as a point cloud. On construction the plugin gives it an
// Object (per-object transform) and a VisibilityClass, so a point cloud entity
// only needs PointCloud + Points + Transform.
struct PointCloud
{
};

struct PointCloudPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine
