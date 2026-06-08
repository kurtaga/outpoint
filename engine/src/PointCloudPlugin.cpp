#include "engine/PointCloudPlugin.hpp"

#include <span>
#include <vector>

#include <entt/entt.hpp>

#include "core/Assert.hpp"
#include "renderer/BindGroup.hpp"
#include "engine/Engine.hpp"
#include "engine/Type.hpp"
#include "engine/RenderCaches.hpp"
#include "engine/BindGroupPlugin.hpp"
#include "engine/PipelineVariant.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/ObjectPlugin.hpp"
#include "engine/RenderGraphPlugin.hpp"
#include "engine/CameraPlugin.hpp"
#include "engine/TransformPlugin.hpp"
#include "engine/VisibilityPlugin.hpp"

namespace engine
{

namespace // anonymous
{

struct PointCloudPassResources
{
	renderer::RenderGraphResource color;
	renderer::RenderGraphResource depth;
};

// No need for "static" keyword as anonymous namespace
// already gives it internal linkage.
const RenderPipelineVariant POINT_CLOUD_VARIANT{
	.vertexShaderPath = "assets/shaders/point_cloud/render.wgsl",
	.vertexBufferLayouts = {
		renderer::VertexBufferLayout{
			.stride = sizeof(Point),
			.stepMode = wgpu::VertexStepMode::Instance,
			.attributes = {
				{ 0, wgpu::VertexFormat::Float32x3, offsetof(Point, position) },
				{ 1, wgpu::VertexFormat::Uint32, offsetof(Point, rgba8) },
			}
		}
	},
	.fragmentShaderPath = "assets/shaders/point_cloud/render.wgsl",
	.bindGroupLayoutIds = {
		type::id<PerView>(),
		type::id<PerObject>()
	},
	.depthStencilState = renderer::DepthStencilState{
		.format = wgpu::TextureFormat::Depth32Float,
		.depthWriteEnabled = true,
		.depthCompare = wgpu::CompareFunction::Less,
	},
	.label = "point_cloud"
};

void extract_point_clouds(entt::registry& renderRegistry,
	entt::registry*& mainRegistry)
{
	for (auto&& [mainEntity, pointCloud, transform, synced] :
		mainRegistry->view<PointCloud, GlobalTransform,
			SyncedTo<Render>>().each())
	{
		renderRegistry.emplace_or_replace<Object>(synced, transform.matrix);

		renderRegistry.emplace_or_replace<ExtractedPointCloud>(synced);
	}

	for (auto&& [mainEntity, points, synced] :
		mainRegistry->view<Points, SyncedTo<Render>>().each())
	{
		// Just move the component from main to render world.
		renderRegistry.emplace<Points>(synced, std::move(points.data));
		mainRegistry->remove<Points>(mainEntity);
	}
}

void prepare_point_cloud_buffers(entt::registry& renderRegistry)
{
	auto& device = renderRegistry.ctx().get<renderer::Device>();

	for (auto&& [renderEntity, points] : renderRegistry.view<Points>().each())
	{
		renderer::Buffer buffer = device.createBuffer(renderer::BufferDesc{
			.size = points.data.size() * sizeof(Point),
			.usage = renderer::BufferUsage::Vertex
			});

		device.writeBuffer(buffer, 0, std::as_bytes(std::span{ points.data }));

		renderRegistry.emplace<PointsBuffer>(
			renderEntity,
			std::move(buffer),
			static_cast<uint32_t>(points.data.size())
			);

		// TODO: (removing components while iterating) research if its safe.
		renderRegistry.remove<Points>(renderEntity);
	}
}

void draw_point_clouds(entt::registry& registry)
{
	auto& graph = registry.ctx().get<renderer::RenderGraph>();

	for (auto [viewEntity, visible, rendersTo] :
		registry.view<RenderVisibleEntities, Relation<RendersTo>>().each())
	{
		graph.addPass("point_cloud",
			[&](renderer::RenderGraphBuilder& builder)
			{
				auto& resources = registry
					.emplace_or_replace<PointCloudPassResources>(viewEntity);

				resources.color = builder.write(
					registry.get<RenderGraphIntermediateTarget>(rendersTo).resource);

				resources.depth = builder.create(renderer::RenderGraphTexture{
					.desc = {
						.width = registry.get<FinalTarget>(rendersTo).width,
						.height = registry.get<FinalTarget>(rendersTo).height,
						.format = wgpu::TextureFormat::Depth32Float,
						.usage = renderer::TextureUsage::DepthStencil
					}});

				resources.depth = builder.write(resources.depth);
			},
			[&, viewEntity](renderer::RenderGraphContext& context)
			{
				auto& resources = registry.get<PointCloudPassResources>(viewEntity);

				auto pass = context.beginRenderPass({ resources.color },
					resources.depth);

				variant::set(pass, POINT_CLOUD_VARIANT, registry);

				bind::group<PerView>(pass, 0, { registry, viewEntity });

				for (entt::entity cloud :
					registry.get<RenderVisibleEntities>(viewEntity)
						.entities[type::id<PointCloud>()])
				{
					if (auto* buffer = registry.try_get<PointsBuffer>(cloud))
					{
						pass.SetVertexBuffer(0, buffer->points.handle(), 0,
							buffer->count * sizeof(Point));

						bind::group<PerObject>(pass, 1, { registry, cloud });

						pass.Draw(6, buffer->count);
					}
				}

				pass.End();
			});
	}
}

} // anonymous namespace

void PointCloudPlugin::require(Engine& engine)
{
	OP_CHECK(engine.hasPlugin<RenderGraphPlugin>() &&
		"PointCloudPlugin requires RenderGraphPlugin");

	OP_CHECK(engine.hasPlugin<VisibilityPlugin>() &&
		"PointCloudPlugin requires VisibilityPlugin");

	OP_CHECK(engine.hasPlugin<ObjectPlugin>() &&
		"PointCloudPlugin requires ObjectPlugin");
}

void PointCloudPlugin::build(Engine& engine)
{
	engine.addSystem<Render, Extract, &extract_point_clouds>();
	engine.addSystem<Render, Prepare, &prepare_point_cloud_buffers>();
	engine.addSystem<Render, Draw, &draw_point_clouds>();
}

} // namespace engine