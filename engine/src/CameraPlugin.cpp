#include "engine/CameraPlugin.hpp"

#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

#include "graphics/Viewport.hpp"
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

	// Synced active cameras (RenderEntity = they've been mirrored to render).
	for (auto [mainEntity, camera, rendersTo, projection, transform, renderEntity] :
		mainRegistry.view<ActiveCamera, Camera, Relation<RendersTo>,
			PerspectiveProjection, GlobalTransform, RenderEntity>().each())
	{
		// The window the camera renders to must be synced too.
		const auto* targetRender =
			mainRegistry.try_get<RenderEntity>(rendersTo.target);
		if (!targetRender)
		{
			continue;
		}

		const entt::entity cameraRender = renderEntity.entity;
		const entt::entity windowRender = targetRender->entity;

		if (!renderRegistry.all_of<Relation<RendersTo>>(cameraRender))
		{
			renderRegistry
				.emplace<Relation<RendersTo>>(cameraRender, windowRender);
		}

		renderRegistry.emplace_or_replace<ExtractedCamera>(cameraRender,
			ExtractedCamera{ .order = camera.order });

		// Need the target window's pixel size for the viewport / aspect.
		const auto* extractedWindow =
			renderRegistry.try_get<ExtractedWindow>(windowRender);
		if (!extractedWindow)
		{
			continue;
		}

		const graphics::Viewport pixelsViewport =
			graphics::Viewport::fromNormalized(
				camera.viewport.x,
				camera.viewport.y,
				camera.viewport.width,
				camera.viewport.height,
				extractedWindow->width,
				extractedWindow->height
				);

		const glm::dvec3 position = glm::dvec3(transform.matrix[3]);
		const glm::mat3 rotationMatrix = glm::mat3(transform.matrix);

		const glm::mat4 viewToClipMatrix =
			projection.toMatrix(pixelsViewport.aspectRatio());

		renderRegistry.emplace_or_replace<View>(cameraRender, View{
			.position = position,
			.viewRotationToWorld = rotationMatrix,
			.viewToClip = viewToClipMatrix,
			.nearPlane = projection.nearPlane,
			.viewport = pixelsViewport,
			.clearColor = camera.clearColor,
		});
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

	OP_ADD_SYSTEM(Render, Extract, extract_cameras);
}

} // namespace engine
