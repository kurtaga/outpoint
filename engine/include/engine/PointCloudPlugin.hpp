#pragma once

#include <glm/glm.hpp>

#include "renderer/Buffer.hpp"
#include "engine/Engine.hpp"

namespace engine
{

struct Point
{
	glm::vec3 position;
	uint32_t rgba8;
};

struct Points
{
	std::vector<Point> data;
};

struct PointsBuffer
{
	renderer::Buffer points;
	uint32_t count = 0;
};

struct PointCloud
{
	// TODO: point spacing...
	uint32_t notTag = 0;
};

struct ExtractedPointCloud
{
	// TODO: point spacing...
	uint32_t notTag = 0;
};

struct PointCloudPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine
