#include "engine/PointCloudPlugin.hpp"

#include <span>
#include <vector>

#include <entt/entt.hpp>

#include "core/Assert.hpp"
#include "renderer/BindGroup.hpp"
#include "engine/Engine.hpp"
#include "engine/Type.hpp"
#include "engine/RenderCaches.hpp"
#include "engine/PipelineFamily.hpp"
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

struct PointCloudRenderPipelineFamily
{
	struct Key
	{
		wgpu::TextureFormat colorFormat;
		wgpu::TextureFormat depthFormat;
	};

	static entt::id_type hash(Key key)
	{
		std::size_t seed = 0;
		core::hash::field(seed, key.colorFormat);
		core::hash::field(seed, key.depthFormat);

		return core::hash::fold_64_to_32(seed);
	}

	static RenderPipelineVariant specialize(Key key)
	{
		RenderPipelineVariant variant{
			.vertexShaderPath = "assets/shaders/point_cloud/render.wgsl",
			.vertexBufferLayouts = {
				renderer::VertexBufferLayout{
					.stride = sizeof(Point),
					.stepMode = wgpu::VertexStepMode::Instance,
					.attributes = {
						{
							0,
							wgpu::VertexFormat::Float32x3,
							offsetof(Point, position)
						},
						{
							1,
							wgpu::VertexFormat::Uint32,
							offsetof(Point, rgba8)
						},
					}
				}
			},
			.fragmentShaderPath = "assets/shaders/point_cloud/render.wgsl",
			.colorTargetStates = { { .format = key.colorFormat } },
			.bindGroupLayoutIds = {
				type::id<PerView>(),
				type::id<PerObject>(),
			},
			.label = "point_cloud"
		};

		if (key.depthFormat != wgpu::TextureFormat::Undefined)
		{
			variant.depthStencilState = renderer::DepthStencilState{
				.format = key.depthFormat,
				.depthWriteEnabled = true,
				.depthCompare = wgpu::CompareFunction::Less,
			};
		}

		return variant;
	}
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

void prepare_point_clouds(entt::registry& renderRegistry)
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

void draw_point_clouds(entt::registry& render)
{
	auto& graph = render.ctx().get<renderer::RenderGraph>();

	for (auto [viewEntity, visible, rendersTo] :
		render.view<RenderVisibleEntities, Relation<RendersTo>>().each())
	{
		auto it = visible.entities.find(type::id<PointCloud>());
		if (it == visible.entities.end() || it->second.empty()) continue;

		const std::vector<entt::entity>* clouds = &it->second;
		entt::entity target = rendersTo.target;

		graph.addPass<renderer::RenderTargets>("point_cloud",
			[&render, target](renderer::RenderGraphBuilder& b, renderer::RenderTargets& t)
			{
				t.color = render.get<RenderGraphColorTarget>(target).resource;
				t.depth = render.get<RenderGraphDepthTarget>(target).resource;

				b.write(t.color);
				b.write(t.depth);
			},
			[&render, viewEntity, clouds]
			(const renderer::RenderTargets& t, renderer::RenderGraphContext& ctx)
			{
				auto& pipeline = pipeline::get_or_create<PointCloudRenderPipelineFamily>(
					render, { .colorFormat = ctx.resources().format(t.color),
					          .depthFormat = ctx.resources().format(t.depth) });

				auto pass = ctx.beginRenderPass(
					{ { t.color, { 0.05, 0.05, 0.05, 1.0 } } },
					renderer::DepthAttachment{ t.depth, 1.0f });

				pass.SetPipeline(pipeline.handle());
				bind::view(pass, 0, { render, viewEntity });

				for (entt::entity cloud : *clouds)
				{
					auto* gpu = render.try_get<PointsBuffer>(cloud);
					if (!gpu) continue;

					bind::object(pass, 1, { render, cloud });
					pass.SetVertexBuffer(0, gpu->points.handle(), 0,
						gpu->count * sizeof(Point));
					pass.Draw(6, gpu->count);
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
	engine.addSystem<Render, Prepare, &prepare_point_clouds>();
	engine.addSystem<Render, Draw, &draw_point_clouds>();
}

} // namespace engine