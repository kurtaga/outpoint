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

	world.emplace<PointCloud>(entity, PointCloud{
		.vertexBuffer = std::move(instanceBuffer),
		.count = static_cast<uint32_t>(points.size()),
		.pointSpacingMeters = pointSpacingMeters,
	});

	world.emplace<Transform>(entity, core::Matrix4d{ worldMatrix });

	if (hiddenOnCreation)
	{
		world.emplace<Hidden>(entity);
	}

	return entity;
}

ecs::Entity create_gaussian_splat(renderer::Device& device, ecs::World& world,
	std::span<const Gaussian> gaussians, const glm::dmat4& worldMatrix,
	ecs::Entity parent, bool hiddenOnCreation)
{
    if (gaussians.empty())
    {
        return ecs::NullEntity;
    }

    const uint32_t count = static_cast<uint32_t>(gaussians.size());

    // Gaussian data buffer (storage, read by vertex shader).
    auto gaussianBuffer = device.createBuffer({
        .size = count * sizeof(Gaussian),
        .usage = renderer::BufferUsage::Storage,
        .label = "GaussianDataBuffer"
        });
    device.writeBuffer(static_cast<renderer::BufferSpan>(gaussianBuffer),
        std::as_bytes(std::span{ gaussians }));

    // Depth buffer (storage, written by preprocess, read by sort).
    // No initial write needed - preprocess compute fills this.
    auto depthBuffer = device.createBuffer({
        .size = count * sizeof(float),
        .usage = renderer::BufferUsage::Storage,
        .label = "GaussianDepthBuffer"
        });

    // Index buffer (storage, initialized to 0,1,2,... then sorted).
    auto indexBuffer = device.createBuffer({
        .size = count * sizeof(uint32_t),
        .usage = renderer::BufferUsage::Storage,
        .label = "GaussianIndexBuffer"
        });

    std::vector<uint32_t> indices(count);
    for (uint32_t i = 0; i < count; i++)
    {
        indices[i] = i;
    }

    device.writeBuffer(static_cast<renderer::BufferSpan>(indexBuffer),
        std::as_bytes(std::span{ indices }));

    auto entity = world.create(parent);

    world.emplace<GaussianSplat>(entity, GaussianSplat{
        .gaussianBuffer = std::move(gaussianBuffer),
        .depthBuffer = std::move(depthBuffer),
        .indexBuffer = std::move(indexBuffer),
        .count = count,
        });

    world.emplace<Transform>(entity, core::Matrix4d{ worldMatrix });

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
