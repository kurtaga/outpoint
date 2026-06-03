#include "engine/CameraPlugin.hpp"

#include <glm/gtc/matrix_transform.hpp>

#include "core/Assert.hpp"
#include "renderer/SingleBuffer.hpp"
#include "engine/RenderCaches.hpp"
#include "engine/Engine.hpp"
#include "engine/TransformPlugin.hpp"
#include "engine/BindGroupPlugin.hpp"

namespace engine
{

namespace // anonymous
{

void extract_cameras(entt::registry& renderRegistry,
	entt::registry*& mainRegistry)
{
	const auto& view = mainRegistry->view<ActiveCamera, Camera,
		Relation<RendersTo>, PerspectiveProjection, GlobalTransform>();
	for (const auto& [mainEntity, camera, rendersTo,
		projection, globalTransform] : view.each())
	{
		auto* synced = mainRegistry->try_get<SyncedTo<Render>>(mainEntity);
		if (!synced)
		{
			continue;
		}

		auto* rendersToSynced = mainRegistry->
			try_get<SyncedTo<Render>>(rendersTo.target);
		if (!rendersToSynced)
		{
			continue;
		}

		renderRegistry.remove<Relation<RendersTo>>(synced->entity);
		renderRegistry.emplace<Relation<RendersTo>>(synced->entity,
			rendersToSynced->entity);

		renderRegistry.emplace_or_replace<ExtractedCamera>(synced->entity,
			ExtractedCamera{ .order = camera.order });

		auto* extractedWindow =
			renderRegistry.try_get<ExtractedWindow>(rendersToSynced->entity);
		if (!extractedWindow)
		{
			continue;
		}
		uint32_t surfaceWidth = extractedWindow->width;
		uint32_t surfaceHeight = extractedWindow->height;

		math::Rect& viewport = camera.viewport;
		renderer::Viewport pixelsViewport = renderer::Viewport::
			fromNormalized(viewport.x, viewport.y, viewport.width,
				viewport.height, surfaceWidth, surfaceHeight);

		glm::dvec3 position = glm::dvec3(globalTransform.matrix[3]);

		glm::mat3 rotationMatrix = glm::mat3(globalTransform.matrix);

		glm::mat4 viewToClipMatrix = glm::perspectiveZO(
			projection.verticalFov, pixelsViewport.aspectRatio(),
			projection.nearPlane, projection.farPlane);

		renderRegistry.emplace_or_replace<View>(synced->entity,
			View{
				.position = position,
				.rotationMatrix = rotationMatrix,
				.viewToClipMatrix = viewToClipMatrix,
				.viewport = pixelsViewport
			});
	}
}

void prepare_views(entt::registry& registry,
	entt::view<entt::get_t<View, Relation<RendersTo>>> view)
{
	auto& device = registry.ctx().get<renderer::Device>();

	for (const auto& [renderEntity, renderView, rendersTo] : view.each())
	{
		// TODO: camera-relative rendering for large-world precision.

		glm::mat3 inverseRotation =
			glm::transpose(renderView.rotationMatrix);

		glm::vec3 viewPosition = glm::vec3(renderView.position);

		glm::mat4 worldToViewMatrix(inverseRotation);
		worldToViewMatrix[3] = glm::vec4(-inverseRotation * viewPosition, 1.0f);

		glm::mat4 worldToClipMatrix =
			renderView.viewToClipMatrix * worldToViewMatrix;

		ViewUniform uniform{
			.worldToViewMatrix = worldToViewMatrix,
			.viewToClipMatrix = renderView.viewToClipMatrix,
			.worldToClipMatrix = worldToClipMatrix,
			.position = glm::vec3(renderView.position),
			.forward = renderView.rotationMatrix[2] * -1.0f,
			.up = renderView.rotationMatrix[1],
			.width = static_cast<uint32_t>(renderView.viewport.width),
			.height = static_cast<uint32_t>(renderView.viewport.height),
		};

		if (!registry.all_of<renderer::SingleBuffer<ViewUniform>>(renderEntity))
		{
			auto& buffer = registry.emplace<renderer::SingleBuffer<ViewUniform>>
				(renderEntity, device, renderer::BufferUsage::Uniform);

			registry.emplace<BindGroup<PerView>>(renderEntity,
				renderer::bg::buffer(0, buffer.buffer(), 0,
					sizeof(ViewUniform)));
		}

		auto& buffer =
			registry.get<renderer::SingleBuffer<ViewUniform>>(renderEntity);
		buffer.set(uniform);
		buffer.flush();
	}
}

} // anonymous namespace

namespace bind
{

void view(wgpu::RenderPassEncoder& pass, uint32_t group, entt::handle view)
{
	OP_ASSERT(view.valid() && "Invalid entt::handle");

	pass.SetBindGroup(
		group,
		view.get<BindGroup<PerView>>().instance.handle(),
		0,
		nullptr
		);
}

} // namespace bind

void CameraPlugin::require(Engine& engine)
{
	OP_CHECK(engine.hasPlugin<TransformPlugin>() &&
		"CameraPlugin requires TransformPlugin");

	OP_CHECK(engine.hasPlugin<RenderPlugin>() &&
		"CameraPlugin requires RenderPlugin");
}

void CameraPlugin::build(Engine& engine)
{
	engine.addPlugin(BindGroupPlugin<PerView>{});

	engine.addSystem<Render, Extract, &extract_cameras>();
	engine.addSystem<Render, Prepare, &prepare_views>();
}

} // namespace engine