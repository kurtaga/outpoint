#include "engine/PointCloudPlugin.hpp"

#include <entt/entt.hpp>

#include "core/Assert.hpp"
#include "renderer/BindGroup.hpp"
#include "engine/Engine.hpp"
#include "engine/Type.hpp"
#include "engine/RenderCaches.hpp"
#include "engine/PipelineFamily.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/BindGroupPlugin.hpp"
#include "engine/ObjectPlugin.hpp"
#include "engine/RenderGraphPlugin.hpp"
#include "engine/CameraPlugin.hpp"
#include "engine/VisibilityPlugin.hpp"

namespace engine
{

struct PointCloudView
{
	const renderer::RenderPipeline* pipeline;
};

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

void extract_point_clouds(entt::registry& render)
{
	for (auto&& [entity, extractedPointCloud] :
		render.view<ExtractedPointCloud>().each())
	{
		render.emplace_or_replace<Object>(entity,
			extractedPointCloud.localToWorldMatrix);
	}
}

void queue_point_clouds(entt::registry& render,
	RenderPipelineCache& pipelines, ShaderModuleCache& shaderModules,
	BindGroupLayoutCache& bindGroupLayouts, PipelineLayoutCache& layouts)
{
	auto& device = render.ctx().get<renderer::Device>();

	for (auto [viewEntity, renderView, rendersTo] :
		render.view<View, Relation<RendersTo>>().each())
	{
		auto* visible = render.try_get<RenderVisibleEntities>(viewEntity);
		if (!visible) continue;

		auto it = visible->entities.find(PointCloudClass);
		if (it == visible->entities.end() || it->second.empty()) continue;

		auto* target = render.try_get<ColorTarget>(rendersTo.target);
		if (!target) continue;

		auto* depth = render.try_get<DepthTarget>(rendersTo.target);
		wgpu::TextureFormat depthFormat = depth
			? depth->texture.format()
			: wgpu::TextureFormat::Undefined;

		PointCloudRenderPipelineFamily::Key key{
			.colorFormat = target->format,
			.depthFormat = depthFormat };

		const renderer::RenderPipeline& pipeline =
			pipeline::get_or_create<PointCloudRenderPipelineFamily>(key, device,
				pipelines, shaderModules, bindGroupLayouts, layouts);

		render.emplace_or_replace<PointCloudView>(viewEntity,
			PointCloudView{ .pipeline = &pipeline });
	}
}

void draw_point_clouds(entt::registry& render)
{
	auto& renderGraph = render.ctx().get<renderer::RenderGraph>();
	auto& device = render.ctx().get<renderer::Device>();

	for (auto [viewEntity, pointCloudView, rendersTo] :
		render.view<PointCloudView, Relation<RendersTo>>().each())
	{
		auto* visible = render.try_get<RenderVisibleEntities>(viewEntity);
		if (!visible) continue;

		auto it = visible->entities.find(PointCloudClass);
		if (it == visible->entities.end() || it->second.empty()) continue;

		auto* graphColor =
			render.try_get<RenderGraphColorTarget>(rendersTo.target);
		if (!graphColor) continue;

		auto colorHandle = graphColor->resource;

		auto* graphDepth =
			render.try_get<RenderGraphDepthTarget>(rendersTo.target);
		auto depthHandle = graphDepth
			? std::optional{ graphDepth->resource }
			: std::nullopt;

		const renderer::RenderPipeline* pipeline = pointCloudView.pipeline;

		renderGraph.addPass("point_cloud",
			[colorHandle, depthHandle](renderer::RenderGraphBuilder& builder)
			{
				builder.write(colorHandle);
				if (depthHandle)
				{
					builder.write(*depthHandle);
				}
			},
			[&render, &device, colorHandle, depthHandle, viewEntity, pipeline]
			(renderer::RenderGraphResources& resources)
			{
				auto& colorTexture =
					resources.get<renderer::RenderGraphTexture>(colorHandle);

				auto encoder = device.createCommandEncoder("point_cloud");

				wgpu::RenderPassColorAttachment color{
					.view = colorTexture.view,
					.loadOp = wgpu::LoadOp::Clear,
					.storeOp = wgpu::StoreOp::Store,
					.clearValue = { 0.05, 0.05, 0.05, 1.0 }
				};

				wgpu::RenderPassDepthStencilAttachment depthAttachment{};
				if (depthHandle)
				{
					auto& depthTexture = resources
						.get<renderer::RenderGraphTexture>(*depthHandle);
					depthAttachment.view = depthTexture.view;
					depthAttachment.depthLoadOp = wgpu::LoadOp::Clear;
					depthAttachment.depthStoreOp = wgpu::StoreOp::Store;
					depthAttachment.depthClearValue = 1.0f;
				}

				wgpu::RenderPassDescriptor passDesc{
					.colorAttachmentCount = 1,
					.colorAttachments = &color,
					.depthStencilAttachment =
						depthHandle ? &depthAttachment : nullptr
				};

				auto pass = encoder.BeginRenderPass(&passDesc);

				pass.SetPipeline(pipeline->handle());

				bind::view(pass, 0, { render, viewEntity });

				auto& visibleEntities =
					render.get<RenderVisibleEntities>(viewEntity).entities;
				auto vit = visibleEntities.find(PointCloudClass);

				for (auto pcEntity : vit->second)
				{
					auto& ex = render.get<ExtractedPointCloud>(pcEntity);

					bind::object(pass, 1, { render, pcEntity });

					pass.SetVertexBuffer(0,
						ex.points.buffer->handle(),
						ex.points.offsetBytes,
						ex.points.sizeBytes);

					pass.Draw(6, ex.count);
				}

				pass.End();

				wgpu::CommandBuffer cmd = encoder.Finish();
				device.submit({ &cmd, 1 });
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
	engine.addSystem<Render, Queue, &queue_point_clouds>();
	engine.addSystem<Render, Draw, &draw_point_clouds>();
}

} // namespace engine