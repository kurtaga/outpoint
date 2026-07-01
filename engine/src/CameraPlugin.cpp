#include "engine/CameraPlugin.hpp"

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

		const glm::mat4 viewToClipMatrix = glm::perspectiveZO(
			projection.verticalFov, pixelsViewport.aspectRatio(),
			projection.nearPlane, projection.farPlane);

		renderRegistry.emplace_or_replace<View>(cameraRender, View{
			.position = position,
			.rotationMatrix = rotationMatrix,
			.viewToClipMatrix = viewToClipMatrix,
			.nearPlane = projection.nearPlane,
			.farPlane = projection.farPlane,
			.viewport = pixelsViewport,
		});
	}
}

} // anonymous namespace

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

	engine.addSystem<Render, Extract>(extract_cameras);
}

} // namespace engine
