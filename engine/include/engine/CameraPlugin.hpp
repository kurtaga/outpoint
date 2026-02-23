#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "core/Assert.hpp"
#include "math/Rect.hpp"
#include "renderer/Viewport.hpp"
#include "renderer/DynamicBuffer.hpp"
#include "renderer/BindGroup.hpp"
#include "engine/Relation.hpp"
#include "engine/Engine.hpp"
#include "engine/TransformPlugin.hpp"
#include "engine/RenderPlugin.hpp"

namespace engine
{

struct Camera
{
	// Integer to allow negative values for ordering.
	int32_t order = 0;

	// Normalized viewport.
	math::Rect viewport{ 0.0f, 0.0f, 1.0f, 1.0f };
};

struct ActiveCamera
{
};

// Relation tag.
struct RendersTo
{
};

template<>
struct RelationTraits<RendersTo> : RelationTraitsBase<RendersTo>
{
	static constexpr bool multi_source = true;
};

struct PerspectiveProjection
{
	float verticalFov = glm::radians(60.0f);

	float nearPlane = 0.1f;
	float farPlane = 1000.0f;
};

struct ExtractedCamera
{
	int32_t order = 0;
};

struct RenderView
{
	glm::dvec3 position{ 0.0 };

	glm::mat3 rotationMatrix{ 1.0f }; // not a space-to-space transform
	glm::mat4 viewToClipMatrix{ 1.0f }; // projection matrix

	renderer::Viewport viewport;
};

// GPU uniform data for a view (std140 layout).
struct PerRenderView
{
	glm::mat4 worldToViewMatrix{ 1.0f }; // view matrix
	glm::mat4 viewToClipMatrix{ 1.0f }; // projection matrix
	glm::mat4 worldToClipMatrix{ 1.0f }; // view projection matrix
	glm::mat4 viewToWorldMatrix{ 1.0f }; // inverse view matrix
	glm::mat4 clipToViewMatrix{ 1.0f }; // inverse projection matrix
	glm::mat4 clipToWorldMatrix{ 1.0f }; // inverse view projection matrix

	glm::vec3 position{ 0.0f };
	float _pad0 = 0.0f;
	glm::vec3 forward{ 0.0f, 0.0f, -1.0f };
	float _pad1 = 0.0f;
	glm::vec3 up{ 0.0f, 1.0f, 0.0f };
	float _pad2 = 0.0f;

	float nearPlane = 0.1f;
	float farPlane = 10000.0f;
	float _pad3[2] = { 0.0f };

	uint32_t width = 1;
	uint32_t height = 1;
	float _pad4[2] = { 0.0f };

	// Focal length in pixels.
	glm::vec2 focal{ 0.0f };
	float _pad5[2] = { 0.0f };
};
static_assert(sizeof(PerRenderView) % 16 == 0);

struct RenderViewUniforms
{
	renderer::DynamicBuffer<PerRenderView> dynamicBuffer;
	renderer::BindGroupLayout bindGroupLayout;
	renderer::BindGroup bindGroup;
};

namespace // anonymous
{

void create_render_view_uniforms(World& render)
{
	auto& device = render.registry().ctx().get<renderer::Device>();

	render.registry().ctx().emplace<RenderViewUniforms>(
		RenderViewUniforms{
			.dynamicBuffer = renderer::DynamicBuffer<PerRenderView>{
				device,
				device.limits().minUniformOffsetAlignmentBytes,
				renderer::BufferUsage::Uniform,
				"RenderViewDynamicBuffer"
			},
			.bindGroupLayout = device.createBindGroupLayout(
				renderer::BindGroupLayoutDesc{
					.entries = std::array<wgpu::BindGroupLayoutEntry, 1>{
						renderer::bgl::uniform(0,
							wgpu::ShaderStage::Vertex |
							wgpu::ShaderStage::Fragment,
							sizeof(PerRenderView),
							true)
					},
					.label = "RenderViewBindGroupLayout"
				})
		});
}


void extract_cameras(World& main, World& render)
{
	const auto& view = main.registry().view<ActiveCamera, Camera,
		Relation<RendersTo>, PerspectiveProjection, GlobalTransform>();

	for (const auto& [mainEntity, camera, rendersTo,
		projection, globalTransform] : view.each())
	{
		auto* synced =
			main.registry().try_get<RenderEntity>(mainEntity);
		if (!synced)
		{
			continue; // not synced
		}

		auto* targetSynced = main.registry()
			.try_get<RenderEntity>(rendersTo.target);
		if (!targetSynced)
		{
			continue; // render target not synced
		}

		render.registry().remove<Relation<RendersTo>>(synced->entity);
		render.registry().emplace<Relation<RendersTo>>(synced->entity,
			targetSynced->entity);

		render.registry().
			emplace_or_replace<ExtractedCamera>(synced->entity,
			ExtractedCamera{ .order = camera.order });

		auto* exWindow = render.registry().
			try_get<ExtractedWindow>(targetSynced->entity);
		if (!exWindow)
		{
			continue; // window not ready yet
		}
		uint32_t surfaceWidth = exWindow->width;
		uint32_t surfaceHeight = exWindow->height;

		math::Rect& viewport = camera.viewport; // alias
		renderer::Viewport pixelsViewport = renderer::Viewport::
			fromNormalized(viewport.x, viewport.y, viewport.width,
				viewport.height, surfaceWidth, surfaceHeight);

		glm::dvec3 position = glm::dvec3(globalTransform.matrix[3]);

		glm::mat3 rotationMatrix = glm::mat3(globalTransform.matrix);

		glm::mat4 viewToClipMatrix = glm::perspectiveZO(
			projection.verticalFov, pixelsViewport.aspectRatio(),
			projection.nearPlane, projection.farPlane);

		render.registry().
			emplace_or_replace<RenderView>(synced->entity,
				RenderView{
					.position = position,
					.rotationMatrix = rotationMatrix,
					.viewToClipMatrix = viewToClipMatrix,
					.viewport = pixelsViewport
				});
	}
}

void prepare_render_views(World& render)
{
	auto& device = render.registry().ctx().get<renderer::Device>();

	auto& uniforms = render.registry().ctx().get<RenderViewUniforms>();

	uniforms.dynamicBuffer.reset();

	const auto& view = render.registry().view<RenderView>();

	for (const auto& [renderEntity, renderView] : view.each())
	{
		glm::mat3 invRot = glm::transpose(renderView.rotationMatrix);
		glm::vec3 invPos = -invRot * glm::vec3(renderView.position);

		glm::mat4 worldToViewMatrix(invRot);
		worldToViewMatrix[3] = glm::vec4(invPos, 1.0f);

		glm::mat4 worldToClipMatrix =
			renderView.viewToClipMatrix * worldToViewMatrix;

		PerRenderView per{
			.worldToViewMatrix = worldToViewMatrix,
			.viewToClipMatrix = renderView.viewToClipMatrix,
			.worldToClipMatrix = worldToClipMatrix,
			.position = glm::vec3(renderView.position),
			.forward = renderView.rotationMatrix[2] * -1.0f,
			.up = renderView.rotationMatrix[1],
			.width = static_cast<uint32_t>(renderView.viewport.width),
			.height = static_cast<uint32_t>(renderView.viewport.height),
		};

		uniforms.dynamicBuffer.push(per);
	}

	if (uniforms.dynamicBuffer.empty())
	{
		return;
	}

	uniforms.dynamicBuffer.flush();

	uniforms.bindGroup = device.createBindGroup(uniforms.bindGroupLayout,
		renderer::BindGroupDesc{
			.entries = std::array<wgpu::BindGroupEntry, 1>{
				renderer::bg::buffer(0, uniforms.dynamicBuffer.buffer(),
					0, uniforms.dynamicBuffer.alignedSize())
			},
			.label = "RenderViewBindGroup"
		});
}

} // anonymous namespace

struct CameraPlugin
{
	void require(Engine& engine)
	{
		OP_CHECK(engine.hasPlugin<TransformPlugin>() &&
			"CameraPlugin requires TransformPlugin");
	
		OP_CHECK(engine.hasPlugin<RenderPlugin>() &&
			"CameraPlugin requires RenderPlugin");
	}

	void build(Engine& engine)
	{
		engine.scheduler().addSystem<Stage::Startup>([&engine]()
			{
				create_render_view_uniforms(engine.render());
			});

		engine.scheduler().addSystem<Stage::Extract>([&engine]()
			{
				extract_cameras(engine.main(), engine.render());
			});

		engine.scheduler().addSystem<Stage::Prepare>([&engine]()
			{
				prepare_render_views(engine.render());
			});
	}
};

} // namespace engine