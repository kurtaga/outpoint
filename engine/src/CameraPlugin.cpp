#include "engine/CameraPlugin.hpp"

#include <glm/gtc/matrix_transform.hpp>

#include "core/Assert.hpp"
#include "engine/RenderCaches.hpp"
#include "engine/Engine.hpp"
#include "engine/TransformPlugin.hpp"
#include "engine/RenderPlugin.hpp"

namespace engine
{

struct ViewUniforms
{
	renderer::DynamicBuffer<ViewUniform> dynamicBuffer;
};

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
		auto* synced =
			mainRegistry->try_get<SyncedTo<Render>>(mainEntity);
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
	BindGroupLayoutCache& bindGroupLayoutCache,
	entt::view<entt::get_t<View, Relation<RendersTo>>> view)
{
	auto& device = registry.ctx().get<renderer::Device>();
	auto& viewDynamicBuffer =
		registry.ctx().get<ViewUniforms>().dynamicBuffer;

	viewDynamicBuffer.reset();

	for (const auto& [renderEntity, renderView, rendersTo] : view.each())
	{
		// Camera relative rendering.
		// Translation is applied by shifting entities
		// in the opposite diretion of the camera position.
		// That's why we remove translation from the view matrix and
		// only use rotation.
		glm::mat3 inverseRotation =
			glm::transpose(renderView.rotationMatrix);

		glm::mat4 worldToViewMatrix(inverseRotation);
		worldToViewMatrix[3] = glm::vec4(0.0f, 0.0f, 0.0f, 1.0f);

		glm::mat4 worldToClipMatrix =
			renderView.viewToClipMatrix * worldToViewMatrix;

		float width = renderView.viewport.width;
		float height = renderView.viewport.height;

		ViewUniform uniform{
			.worldToViewMatrix = worldToViewMatrix,
			.viewToClipMatrix = renderView.viewToClipMatrix,
			.worldToClipMatrix = worldToClipMatrix,
			.position = glm::vec3(renderView.position),
			.forward = renderView.rotationMatrix[2] * -1.0f,
			.up = renderView.rotationMatrix[1],
			.width = static_cast<uint32_t>(width),
			.height = static_cast<uint32_t>(height),
			.focal = glm::vec2(
				renderView.viewToClipMatrix[0][0] * width * 0.5f,
				renderView.viewToClipMatrix[1][1] * height * 0.5f),
		};

		viewDynamicBuffer.push(uniform);
	}

	if (viewDynamicBuffer.empty())
	{
		return;
	}

	viewDynamicBuffer.flush();

	uint32_t index = 0;
	for (const auto& [renderEntity, renderView, rendersTo] : view.each())
	{
		uint32_t offset = index * viewDynamicBuffer.alignedSize();

		registry.emplace_or_replace<ViewBindGroup>(renderEntity,
			ViewBindGroup{
				.bindGroup = device.createBindGroup(
					bindGroupLayoutCache[VIEW_KEY],
					renderer::BindGroupDesc{
						.entries = std::array<wgpu::BindGroupEntry, 1>{
							renderer::bg::buffer(
								0,
								viewDynamicBuffer.buffer(),
								0,
								viewDynamicBuffer.alignedSize())
						},
						.label = "view_bind_group"
					}),
			});

		registry.emplace_or_replace<Offset<ViewUniform>>(renderEntity,
			Offset<ViewUniform>{ offset });

		index++;
	}
}

} // anonymous namespace


void CameraPlugin::require(Engine& engine)
{
	OP_CHECK(engine.hasPlugin<TransformPlugin>() &&
		"CameraPlugin requires TransformPlugin");
	
	OP_CHECK(engine.hasPlugin<RenderPlugin>() &&
		"CameraPlugin requires RenderPlugin");
}

void CameraPlugin::build(Engine& engine)
{
	engine.addSystem<Render, Extract, &extract_cameras>();
	engine.addSystem<Render, Prepare, &prepare_views>();
}

void CameraPlugin::finish(Engine& engine)
{
	auto& registry = engine.registry<Render>();

	auto& device = registry.ctx().get<renderer::Device>();
	auto& bindGroupLayoutCache = 
		registry.ctx().get<BindGroupLayoutCache>();

	registry.ctx().emplace<ViewUniforms>(ViewUniforms{
		.dynamicBuffer = renderer::DynamicBuffer<ViewUniform>(
			device,
			device.limits().minUniformOffsetAlignmentBytes,
			renderer::BufferUsage::Uniform,
			"view_dynamic_buffer")
	});

	bindGroupLayoutCache.load(VIEW_KEY, device,
		renderer::BindGroupLayoutDesc{
			.entries = std::array<wgpu::BindGroupLayoutEntry, 1>{
				renderer::bgl::uniform(
					0,
					wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment,
					sizeof(ViewUniform),
					true // entry has dynamic offset
				)
			},
			.label = "view_bind_group_layout"
		});
}

} // namespace engine