#pragma once

#include <cstdint>
#include <vector>

#include <entt/entt.hpp>
#include <glm/glm.hpp>
#include <webgpu/webgpu_cpp.h>

#include "graphics/Resource.hpp"

namespace engine
{

class Engine;

struct PointGpu
{
	glm::vec3 position;
	std::uint32_t packedColor;
};

// TODO: remove Points and Gaussians component.
// Geometry should be centralized somewhere with ids (assets or cache).
// For example, we might spawn 10 point clouds with the same points.
// Right now that means creating 10 same vectors holding all that points.
struct Points
{
	std::vector<PointGpu> data;
};

struct PointsBuffer
{
	graphics::Resource<wgpu::Buffer> buffer;
	std::uint32_t count = 0;
};

// TODO: think what to do with this.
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
