#pragma once

#include <random>

#include "core/Assert.hpp"
#include "renderer/DynamicBuffer.hpp"
#include "renderer/BindGroup.hpp"
#include "renderer/ShaderModule.hpp"
#include "engine/Engine.hpp"
#include "engine/PipelineCacheKey.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/RenderGraphPlugin.hpp"
#include "engine/CameraPlugin.hpp"

namespace engine
{

struct ExtractedPointCloud
{
	renderer::BufferSpan points;
	uint32_t count;
	float pointSpacingMeters = 1.0f;
	glm::mat4 localToWorldMatrix{ 1.0f };
};

struct PointVertex
{
	glm::vec3 position;
	uint32_t rgba8;
};

struct PerPointCloud
{
	glm::mat4 localToWorldMatrix{ 1.0f };
	float pointSpacingMeters = 1.0f;
	float _pad0[3] = { 0.0f };
};
static_assert(sizeof(PerPointCloud) % 16 == 0);

struct PointCloudUniforms
{
	renderer::DynamicBuffer<PerPointCloud> dynamicBuffer;
	renderer::BindGroupLayout bindGroupLayout;
	renderer::BindGroup bindGroup;
};

namespace // anonymous
{

using namespace entt::literals;

void create_point_cloud_resources(entt::registry& render)
{
	auto& device = render.ctx().get<renderer::Device>();
	auto& viewUniforms = render.ctx().get<RenderViewUniforms>();
	auto& shaders = render.ctx().get<ShaderCache>();
	auto& layouts = render.ctx().get<PipelineLayoutCache>();

	// Load shader (resolves #include directives).
	auto source = renderer::shader::load(
			"D:/projects/outpoint/assets/"
			"shaders/point_cloud/render.wgsl");
	shaders.load("point_cloud"_hs, device,
		renderer::ShaderModuleDesc{
			.source = source, 
			.label = "point_cloud"
		});

	// Context resource.
	auto& pointCloudUniforms =
		render.ctx().emplace<PointCloudUniforms>(
			PointCloudUniforms{
				.dynamicBuffer = renderer::DynamicBuffer<PerPointCloud>{
					device,
					device.limits().minUniformOffsetAlignmentBytes,
					renderer::BufferUsage::Uniform,
					"PointCloudDynamicBuffer"
				},
				.bindGroupLayout = device.createBindGroupLayout(
					renderer::BindGroupLayoutDesc{
						.entries = std::array<wgpu::BindGroupLayoutEntry, 1>{
							renderer::bgl::uniform(0,
							wgpu::ShaderStage::Vertex,
							sizeof(PerPointCloud),
							true)
						},
						.label = "PerPointCloudBindGroupLayout"
					}) 
			});

	std::array<wgpu::BindGroupLayout, 2> bindGroupLayouts = {
		viewUniforms.bindGroupLayout.handle(),
		pointCloudUniforms.bindGroupLayout.handle()
	};

	layouts.load("point_cloud"_hs, device,
		renderer::PipelineLayoutDesc{
			.bindGroupLayouts = bindGroupLayouts,
			.label = "point_cloud"
		});
}

void extract_point_clouds(entt::registry& render)
{
	// Hardcoded demo: 10K random points around origin.-
	static bool generated = false;
	static std::vector<PointVertex> demoPoints;
	static renderer::Buffer demoBuffer;

	if (!generated)
	{
		std::mt19937 rng(42);
		std::uniform_real_distribution<float> posDist(-5.0f, 5.0f);
		std::uniform_int_distribution<uint32_t> colDist(0, 0xFFFFFFFF);

		demoPoints.resize(50000);
		for (auto& p : demoPoints)
		{
			p.position = { posDist(rng), posDist(rng), posDist(rng) };
			p.rgba8 = colDist(rng) | 0xFF000000;
		}

		auto& device = render.ctx().get<renderer::Device>();
		demoBuffer = device.createBuffer(renderer::BufferDesc{
			.size = demoPoints.size() * sizeof(PointVertex),
			.usage = renderer::BufferUsage::Vertex,
			.label = "DemoPointCloudVertexBuffer"
		});
		device.writeBuffer(demoBuffer, 0, std::as_bytes(
			std::span{ demoPoints }));

		generated = true;
	}

	auto entity = render.create();
	render.emplace<Temporary>(entity);
	render.emplace<ExtractedPointCloud>(entity,
		ExtractedPointCloud{
			.points = renderer::BufferSpan{
				.buffer = &demoBuffer,
				.offsetBytes = 0,
				.sizeBytes = demoPoints.size() * sizeof(PointVertex)
			},
			.count = static_cast<uint32_t>(demoPoints.size()),
			.pointSpacingMeters = 0.1f,
			.localToWorldMatrix{ 1.0f }
		});
}

void prepare_point_clouds(entt::registry& render)
{
	auto& device = render.ctx().get<renderer::Device>();
	auto& uniforms = render.ctx().get<PointCloudUniforms>();
	auto& shaders = render.ctx().get<ShaderCache>();
	auto& layouts = render.ctx().get<PipelineLayoutCache>();
	auto& pipelines = render.ctx().get<RenderPipelineCache>();

	// Per-frame: push uniforms for each point cloud.
	uniforms.dynamicBuffer.reset();

	auto view = render.view<ExtractedPointCloud>();

	for (auto [entity, exPointCloud] : view.each())
	{
		PerPointCloud per{
			.localToWorldMatrix = exPointCloud.localToWorldMatrix,
			.pointSpacingMeters = exPointCloud.pointSpacingMeters
		};

		uniforms.dynamicBuffer.push(per);
	}

	if (uniforms.dynamicBuffer.empty())
	{
		return;
	}

	uniforms.dynamicBuffer.flush();

	uniforms.bindGroup = device.createBindGroup(
		uniforms.bindGroupLayout,
		renderer::BindGroupDesc{
			.entries = std::array<wgpu::BindGroupEntry, 1>{
				renderer::bg::buffer(0,
					uniforms.dynamicBuffer.buffer(),
					0, uniforms.dynamicBuffer.alignedSize())
			},
			.label = "PointCloudBindGroup"
		});

	// Lazily create pipeline per surface format.
	for (auto [entity, target] :
		render.view<RenderTarget>().each())
	{
		auto pipelineKey = pipeline::key(RenderPipelineVariant{
			.shaderKey = "point_cloud"_hs,
			.layoutKey = "point_cloud"_hs,
			.format = target.colorFormat });

		if (pipelines.contains(pipelineKey))
		{
			continue;
		}

		auto& shader = *shaders["point_cloud"_hs];
		auto& layout = *layouts["point_cloud"_hs];

		renderer::VertexAttribute attrs[] = {
			{ 0, wgpu::VertexFormat::Float32x3, 0 },
			{ 1, wgpu::VertexFormat::Uint32, 12 },
		};

		renderer::VertexBufferLayout vertexLayout{
			.stride = sizeof(PointVertex),
			.stepMode = wgpu::VertexStepMode::Instance,
			.attributes = attrs
		};

		renderer::ColorTargetState colorTarget{
			.format = target.colorFormat };

		pipelines.load(pipelineKey, device,
			renderer::RenderPipelineDesc{
				.vertex = {
					.module = &shader,
					.entryPoint = "vs_main",
					.buffers = { &vertexLayout, 1 }
				},
				.fragment = renderer::FragmentState{
					.module = &shader,
					.entryPoint = "fs_main",
					.targets = { &colorTarget, 1 }
				},
				.label = "point_cloud"
			}, layout);
	}
}

void queue_point_clouds(entt::registry& render)
{
	auto& renderGraph = render.ctx().get<renderer::RenderGraph>();
	auto& device = render.ctx().get<renderer::Device>();
	auto& pipelines = render.ctx().get<RenderPipelineCache>();
	auto& viewUniforms = render.ctx().get<RenderViewUniforms>();
	auto& pcUniforms = render.ctx().get<PointCloudUniforms>();

	if (viewUniforms.dynamicBuffer.empty() ||
		pcUniforms.dynamicBuffer.empty())
	{
		return;
	}

	auto views = render.view<RenderView, Relation<RendersTo>>();

	uint32_t viewIndex = 0;
	for (auto [viewEntity, renderView, rendersTo] : views.each())
	{
		auto* graphTarget =
			render.try_get<RenderGraphTarget>(rendersTo.target);
		if (!graphTarget) continue;

		auto* target =
			render.try_get<RenderTarget>(rendersTo.target);
		if (!target) continue;

		auto colorHandle = graphTarget->texture;

		auto pipelineKey = pipeline::key(RenderPipelineVariant{
			.shaderKey = "point_cloud"_hs,
			.layoutKey = "point_cloud"_hs,
			.format = target->colorFormat });

		if (!pipelines.contains(pipelineKey)) continue;

		uint32_t currentViewIndex = viewIndex;

		renderGraph.addPass("point_cloud",
			[colorHandle](renderer::RenderGraphBuilder& builder)
			{
				builder.write(colorHandle);
			},
			[&render, &device, &pipelines, &viewUniforms, &pcUniforms,
				colorHandle, pipelineKey, currentViewIndex]
			(renderer::RenderGraphResources& resources)
			{
				auto& colorTexture =
					resources.get<renderer::RenderGraphTexture>(colorHandle);

				auto pointClouds = render.view<ExtractedPointCloud>();

				auto encoder = device.createCommandEncoder("point_cloud");

				wgpu::RenderPassColorAttachment color{
					.view = colorTexture.view,
					.loadOp = wgpu::LoadOp::Clear,
					.storeOp = wgpu::StoreOp::Store,
					.clearValue = { 0.05, 0.05, 0.05, 1.0 }
				};

				wgpu::RenderPassDescriptor passDesc{
					.colorAttachmentCount = 1,
					.colorAttachments = &color
				};

				auto pass = encoder.BeginRenderPass(&passDesc);
				pass.SetPipeline(pipelines[pipelineKey]->handle());

				uint32_t viewOffset = currentViewIndex *
					static_cast<uint32_t>(
						viewUniforms.dynamicBuffer.alignedSize());
				pass.SetBindGroup(0, viewUniforms.bindGroup.handle(),
					1, &viewOffset);

				uint32_t pcIndex = 0;
				for (auto [pcEntity, ex] : pointClouds.each())
				{
					uint32_t pcOffset = pcIndex *
						static_cast<uint32_t>(
							pcUniforms.dynamicBuffer.alignedSize());

					pass.SetBindGroup(1, pcUniforms.bindGroup.handle(),
						1, &pcOffset);

					pass.SetVertexBuffer(0,
						ex.points.buffer->handle(),
						ex.points.offsetBytes,
						ex.points.sizeBytes);

					pass.Draw(6, ex.count);

					pcIndex++;
				}

				pass.End();

				wgpu::CommandBuffer cmd = encoder.Finish();
				device.submit({ &cmd, 1 });
			});

		viewIndex++;
	}
}

} // namespace anonymous

struct PointCloudPlugin
{
	void require(Engine& engine)
	{
		OP_CHECK(engine.hasPlugin<RenderPlugin>() &&
			"PointCloudPlugin requires RenderPlugin");

		OP_CHECK(engine.hasPlugin<RenderGraphPlugin>() &&
			"PointCloudPlugin requires RenderGraphPlugin");

		OP_CHECK(engine.hasPlugin<CameraPlugin>() &&
			"PointCloudPlugin requires CameraPlugin");
	}

	void build(Engine& engine)
	{
		engine.addSystem<Render, Startup, &create_point_cloud_resources>();
		engine.addSystem<Render, Extract, &extract_point_clouds>();
		engine.addSystem<Render, Prepare, &prepare_point_clouds>();
		engine.addSystem<Render, Queue, &queue_point_clouds>();
	}
};

} // namespace engine