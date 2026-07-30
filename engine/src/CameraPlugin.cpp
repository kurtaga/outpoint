#include "engine/CameraPlugin.hpp"

#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/SurfacePlugin.hpp"
#include "engine/TransformPlugin.hpp"

namespace engine
{

namespace // anonymous
{

// Mirror camera entities into the render world.
void sync_camera(entt::registry& mainRegistry, entt::entity entity)
{
	mainRegistry.emplace<SyncToRender>(entity);
}

// TODO: understand projection math better.
glm::mat4 infiniteReverseZPerspective(float verticalFov, float aspectRatio,
	float nearPlane)
{
	const float verticalFocalLengthNdc = 1.0f / std::tan(verticalFov * 0.5f);

	glm::mat4 matrix(0.0f);
	matrix[0][0] = verticalFocalLengthNdc / aspectRatio;
	matrix[1][1] = verticalFocalLengthNdc;
	matrix[2][3] = -1.0f;
	matrix[3][2] = nearPlane;

	return matrix;
}

void extract_cameras(entt::registry& renderRegistry)
{
	entt::registry& mainRegistry = renderRegistry.ctx().get<MainRegistry>();

	renderRegistry.clear<View>();

	for (auto [mainEntity, camera, viewport,
		projection, transform, renderEntity] :
		mainRegistry.view<ActiveCamera, Camera, Viewport,
			PerspectiveProjection, GlobalTransform, RenderEntity>().each())
	{

		renderRegistry.emplace_or_replace<ExtractedCamera>(renderEntity,
			ExtractedCamera{ .order = camera.order });

		const glm::dvec3 position = glm::dvec3(transform.matrix[3]);
		const glm::mat3 rotationMatrix = glm::mat3(transform.matrix);

		if (viewport.width > 0 && viewport.height > 0)
		{
			const float aspectRatio = static_cast<float>(viewport.width) /
				static_cast<float>(viewport.height);

			const glm::mat4 viewToClipMatrix = projection.toMatrix(aspectRatio);

			renderRegistry.emplace_or_replace<View>(renderEntity, View{
				.position = position,
				.viewRotationToWorld = rotationMatrix,
				.viewToClip = viewToClipMatrix,
				.nearPlane = projection.nearPlane,
				.width = viewport.width,
				.height = viewport.height,
				.clearColor = camera.clearColor,
			});
		}
	}
}

} // anonymous namespace

glm::mat4 PerspectiveProjection::toMatrix(float aspectRatio) const
{
	return infiniteReverseZPerspective(verticalFov, aspectRatio, nearPlane);
}

void CameraPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(CameraPlugin, ExtractPlugin);
	OP_REQUIRE_PLUGIN(CameraPlugin, ViewPlugin);
	OP_REQUIRE_PLUGIN(CameraPlugin, TransformPlugin);
}

void CameraPlugin::build(Engine& engine)
{
	engine.registry<Main>().on_construct<Camera>()
		.connect<&sync_camera>();

	OP_ADD_SYSTEM(Render, Extract, extract::copy<Viewport>);
	OP_ADD_SYSTEM(Render, Extract, extract::relation<RendersTo>);
	OP_ADD_SYSTEM(Render, Extract, extract_cameras);

}

} // namespace engine