#pragma once

#include <cstdint>
#include <vector>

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
};

struct PointCloudPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine