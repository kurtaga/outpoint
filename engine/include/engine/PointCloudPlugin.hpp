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

struct PointCloudPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine