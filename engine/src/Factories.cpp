#include "engine/Factories.hpp"

#include "ecs/World.hpp"
#include "renderer/Device.hpp"
#include "engine/Primitives.hpp"
#include "engine/Components.hpp"

namespace engine::factory
{

ecs::Entity create_point_cloud(renderer::Device& device, ecs::World& world,
	std::span<const Point> points, const glm::dmat4& worldMatrix,
	float pointSpacingMeters, ecs::Entity parent, bool hiddenOnCreation)
{
	if (points.empty())
	{
		return ecs::NullEntity;
	}

	auto instanceBuffer = device.createBuffer({
		.size = points.size() * sizeof(Point),
		.usage = renderer::BufferUsage::Vertex,
		.label = "PointCloudInstanceBuffer"
	});
	device.writeBuffer(static_cast<renderer::BufferSpan>(instanceBuffer),
		std::as_bytes(std::span{ points }));

	auto entity = world.create(parent);

	world.emplace<Transform>(entity, core::Matrix4d{ worldMatrix });

	world.emplace<PointCloud>(entity, PointCloud{
		.vertexBuffer = std::move(instanceBuffer),
		.count = static_cast<uint32_t>(points.size()),
		.pointSpacingMeters = pointSpacingMeters,
	});

	if (hiddenOnCreation)
	{
		world.emplace<Hidden>(entity);
	}

	return entity;
}

void show(ecs::World& world, ecs::Entity entity)
{
	if (world.has<Hidden>(entity))
	{
		world.remove<Hidden>(entity);
	}
}

void hide(ecs::World& world, ecs::Entity entity)
{
	if (!world.has<Hidden>(entity))
	{
		world.emplace<Hidden>(entity);
	}
}

} // namespace engine::factory
