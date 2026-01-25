#include "engine/Query.hpp"

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include "ecs/World.hpp"
#include "engine/components/Transform.hpp"
#include "engine/components/Camera.hpp"
#include "engine/components/PointCloud.hpp"
#include "engine/components/Hidden.hpp"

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

	glm::mat4 viewMatrix = glm::mat4(glm::transpose(out.rotation));
	out.frustum = core::Frustum::fromViewProjection(out.projection * viewMatrix);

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

		// Compute camera-relative position (both are Y-up)
		glm::dvec3 worldPos = transform.position();
		glm::dvec3 cameraRelative = worldPos - viewData.position;

		// Build render matrix: keep rotation, use camera-relative position
		glm::dmat4 renderMatrix = transform.matrix.data;
		renderMatrix[3] = glm::dvec4(cameraRelative, 1.0);

		// Safe to convert to float - values are now camera-relative (small)
		core::Matrix4f worldMatrix{ glm::mat4(renderMatrix) };

		// TODO: Frustum culling against viewData.frustum

		out.pointCloudItems.push_back({
			.vertexBuffer = &pointCloud.vertexBuffer,
			.count = pointCloud.count,
			.worldMatrix = worldMatrix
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

std::vector<View> activeViews(ecs::World& world)
{
	std::vector<View> views;

	std::vector<ecs::Entity> cameras = activeCameras(world);

	views.reserve(cameras.size());
	for (ecs::Entity camera : cameras)
	{
		views.push_back(view(world, camera));
	}

	return views;
}

} // namespace engine::query
