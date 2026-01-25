#pragma once

#include <span>

#include "ecs/Entity.hpp"
#include "ecs/World.hpp"
#include "renderer/Device.hpp"
#include "engine/primitives/Point.hpp"
#include "engine/components/Transform.hpp"
#include "engine/components/PointCloud.hpp"
#include "engine/components/Hidden.hpp"

namespace engine::factory
{

// Creates an entity with Transform and PointCloud components.
// transform: ECEF transform (double precision for camera-relative rendering)
// If hidden is true, also adds a Hidden tag (useful for tiles3d visibility sync).
inline ecs::Entity createPointCloud(
	renderer::Device& device,
	ecs::World& world,
	std::span<const Point> points,
	const glm::dmat4& transform,
	ecs::Entity parent = ecs::NullEntity,
	bool hidden = false)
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

	// Transform: ECEF position (double precision)
	world.emplace<Transform>(entity, core::Matrix4d{ transform });

	world.emplace<PointCloud>(entity, PointCloud{
		.vertexBuffer = std::move(instanceBuffer),
		.count = static_cast<uint32_t>(points.size()),
	});

	if (hidden)
	{
		world.emplace<Hidden>(entity);
	}

	return entity;
}

} // namespace engine::factory
