#include "engine/Extract.hpp"

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "ecs/World.hpp"
#include "engine/components/Transform.hpp"
#include "engine/components/Camera.hpp"
#include "engine/components/PointCloud.hpp"
#include "engine/components/Hidden.hpp"

namespace engine::extract
{

View view(ecs::World& world, ecs::Entity cameraEntity)
{
	const auto& transform = world.get<Transform>(cameraEntity);
	const auto& camera = world.get<Camera>(cameraEntity);

	View out;

	out.position = transform.position();
	out.viewport = camera.viewport;

	out.view = glm::inverse(transform.matrix.data);

	float aspect = camera.viewport.aspectRatio();
	out.projection = glm::perspectiveRH_ZO(camera.verticalFov, aspect,
		camera.near, camera.far);

	out.viewProjection = out.projection * out.view;

	out.frustum = core::Frustum::fromViewProjection(out.viewProjection);

	return out;
}

DrawList drawList(ecs::World& world, const View& viewData)
{
	DrawList out;

	auto view = world.view<Transform, PointCloud>();
	for (auto entity : view)
	{
		// Skip hidden entities (e.g., tiles3d visibility sync)
		if (world.has<Hidden>(entity))
		{
			continue;
		}

		auto& transform = view.get<Transform>(entity);
		auto& pointCloud = view.get<PointCloud>(entity);

		if (!pointCloud.vertexBuffer || pointCloud.count == 0)
		{
			continue;
		}

		// TODO: Frustum culling against viewData.frustum

		out.pointCloudItems.push_back({
			.vertexBuffer = &pointCloud.vertexBuffer,
			.count = pointCloud.count,
			.worldMatrix{transform.matrix}
		});
	}

	return out;
}

std::vector<ecs::Entity> activeCameras(ecs::World& world)
{
	std::vector<ecs::Entity> out;

	world.entities<Transform, Camera, ActiveCamera>(out);

	return out;
}

} // namespace engine::extract
