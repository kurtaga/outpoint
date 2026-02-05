#include "engine/Queries.hpp"

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include "ecs/World.hpp"
#include "engine/Components.hpp"

namespace engine::query
{

View view(ecs::World& world, ecs::Entity cameraEntity)
{
	const auto& transform = world.get<Transform>(cameraEntity);
	const auto& camera = world.get<Camera>(cameraEntity);

	View out;

	out.position = transform.position();

	out.rotation = glm::mat3(transform.rotationMatrix());

	float aspect = camera.viewport.aspectRatio();
	out.projection = glm::perspectiveRH_ZO(camera.verticalFov, aspect,
		camera.near, camera.far);

	out.viewport = camera.viewport;

	out.near = camera.near;
	out.far = camera.far;

	glm::mat4 viewMatrix = glm::mat4(glm::transpose(out.rotation));
	out.frustum = core::Frustum::fromViewProjection(out.projection * viewMatrix);

	return out;
}

core::Matrix4f to_view_relative(const Transform& transform, const View& view)
{
	glm::dmat4 copy = transform.matrix.data;

	glm::dvec3 relativeTranslation = transform.position() - view.position;

	copy[3] = glm::dvec4(relativeTranslation, 1.0);

	return core::Matrix4f{ glm::mat4(copy) };
}

DrawList draw_list(ecs::World& world, const View& view)
{
	DrawList out;

	auto pointClouds = world.view<Transform, PointCloud>(entt::exclude<Hidden>);
	for (auto entity : pointClouds)
	{
		auto& transform = pointClouds.get<Transform>(entity);
		auto& pointCloud = pointClouds.get<PointCloud>(entity);

		if (!pointCloud.vertexBuffer || pointCloud.count == 0)
		{
			continue;
		}

		// TODO: Frustum culling against view.frustum.

		out.pointCloudItems.push_back({
			.vertexBuffer = &pointCloud.vertexBuffer,
			.count = pointCloud.count,
			.pointSpacingMeters = pointCloud.pointSpacingMeters,
			.worldMatrix = to_view_relative(transform, view)
		});
	}

	auto splats = world.view<Transform, GaussianSplat>(entt::exclude<Hidden>);
	for (auto entity : splats)
	{
		auto& transform = splats.get<Transform>(entity);
		auto& splat = splats.get<GaussianSplat>(entity);

		if (splat.count == 0)
		{
			continue;
		}

		out.gaussianSplatItems.push_back({
			.gaussianBuffer = &splat.gaussianBuffer,
			.depthBuffer = &splat.depthBuffer,
			.indexBuffer = &splat.indexBuffer,
			.count = splat.count,
			.worldMatrix = to_view_relative(transform, view)
		});
	}

	return out;
}

std::vector<ecs::Entity> active_cameras(ecs::World& world)
{
	std::vector<ecs::Entity> out;

	world.entities<Transform, Camera, ActiveCamera>(out);

	return out;
}

std::vector<View> active_views(ecs::World& world)
{
	std::vector<View> views;

	std::vector<ecs::Entity> cameras = active_cameras(world);

	views.reserve(cameras.size());
	for (ecs::Entity camera : cameras)
	{
		views.push_back(view(world, camera));
	}

	return views;
}

} // namespace engine::query
