#pragma once

#include <span>

#include "ecs/Entity.hpp"
#include "ecs/World.hpp"
#include "renderer/Device.hpp"
#include "engine/primitives/Point.hpp"
#include "engine/components/Transform.hpp"
#include "engine/components/PointCloud.hpp"
#include "engine/components/Hidden.hpp"

namespace engine
{

// Creates an entity with Transform and PointCloud components.
// Points are stored as instance data for instanced rendering.
// If hidden is true, also adds a Hidden tag (useful for tiles3d visibility sync).
inline ecs::Entity createPointCloud(
    renderer::Device& device,
    ecs::World& world,
    std::span<const Point> points,
    glm::dmat4& transform,
    ecs::Entity parent = ecs::NullEntity,
    bool hidden = false)
{
    if (points.empty())
    {
        return ecs::NullEntity;
    }

    // Store points directly - instancing handles the quad expansion
    auto instanceBuffer = device.createBuffer({
        .size = points.size() * sizeof(Point),
        .usage = renderer::BufferUsage::Vertex,
        .label = "PointCloudInstanceBuffer"
    });
    device.writeBuffer(instanceBuffer, 0, std::as_bytes(std::span{ points }));

    auto entity = world.create(parent);
    world.emplace<Transform>(entity, core::Matrix4{ glm::mat4{ transform } });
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

} // namespace engine
