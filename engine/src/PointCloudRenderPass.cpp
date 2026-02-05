#include "engine/PointCloudRenderPass.hpp"

#include "renderer/Device.hpp"
#include "engine/PerView.hpp"
#include "renderer/RenderGraph.hpp"
#include "core/Utils.hpp"
#include "engine/DrawList.hpp"
#include "engine/Renderer.hpp"

namespace engine
{

PointCloudRenderPass::PointCloudRenderPass(renderer::Device& device, const RendererSharedResources& shared)
	: RenderPass(device, shared, "PointCloudRenderPass")
{
}

void PointCloudRenderPass::init(const RendererConfig& config)
{
	// Create shader.
	auto source = renderer::shader::load(
		core::asset("shaders/point_cloud/render.wgsl"));
	auto shader = device().createShaderModule({ source, "PointCloudShader" });

	// Create bind group layouts.
	perDrawLayout_ = device().createBindGroupLayout({
		.entries = {
			renderer::bgl::uniform(0, wgpu::ShaderStage::Vertex,
				sizeof(PerPointCloud), true)
		},
		.label = "PerPointCloudLayout"
	});

	// Create pipeline layout.
	auto pipelineLayout = device().createPipelineLayout({
		.bindGroupLayouts = {
			shared().perViewBindGroupLayout.handle(),
			perDrawLayout_.handle()
		},
		.label = "PointCloudPipelineLayout"
	});

	// Create pipeline.
	renderer::RenderPipeline pipeline = device().createRenderPipeline({
		.vertex = {
			.module = &shader,
			.entryPoint = "vs_main",
			.buffers = {
				{
					.stride = sizeof(float) * 3 + sizeof(uint32_t),
					.stepMode = wgpu::VertexStepMode::Instance,
					.attributes = {
						{ 0, wgpu::VertexFormat::Float32x3, 0 },
						{ 1, wgpu::VertexFormat::Uint32, sizeof(float) * 3 }
					}
				}
			}
		},
		.fragment = renderer::FragmentState{
			.module = &shader,
			.entryPoint = "fs_main",
			.targets = {{ config.colorFormat }}
		},
		.depthStencil = renderer::DepthStencilState{
			.format = config.depthFormat,
			.depthWriteEnabled = true,
			.depthCompare = wgpu::CompareFunction::Less
		},
		.label = "PointCloudPipeline"
	}, &pipelineLayout);

	setPipeline(std::move(pipeline));

	// Create per-draw (per-point-cloud) buffer.
	perDrawBuffer_ = DynamicBuffer<PerPointCloud>(device(), {
		.usage = renderer::BufferUsage::Uniform,
		.label = "PointCloudPerDrawBuffer"
		});
}

void PointCloudRenderPass::execute(renderer::RenderPassContext& context)
{
	const auto& frame = context.frame<FrameData>();
	const auto& items = frame.draws.pointCloudItems;

	if (items.empty())
	{
		return;
	}

	// Resize buffer if needed, rebuild bind group.
	bool reallocated = perDrawBuffer_.reserve(items.size());
	if (reallocated || !perDrawGroup_)
	{
		perDrawGroup_ = device().createBindGroup(perDrawLayout_, {
			.entries = {
				renderer::bg::buffer(0, perDrawBuffer_.buffer(), 0, sizeof(PerPointCloud))
			},
			.label = "PointCloudPerDrawGroup"
		});
	}

	// Upload per-draw uniforms.
	for (size_t i = 0; i < items.size(); ++i)
	{
		perDrawBuffer_.write(i, {
			.worldMatrix = items[i].worldMatrix.data,
			.pointSpacingMeters = items[i].pointSpacingMeters,
		});
	}

	// Record draws.
	context.encoder.SetPipeline(pipeline().handle());
	context.encoder.SetBindGroup(0, shared().perViewBindGroup.handle());

	for (size_t i = 0; i < items.size(); ++i)
	{
		const auto& item = items[i];
		if (!item.vertexBuffer || item.count == 0)
		{
			continue;
		}

		uint32_t offset = perDrawBuffer_.offset(i);
		context.encoder.SetBindGroup(1, perDrawGroup_.handle(), 1, &offset);

		context.encoder.SetVertexBuffer(0, item.vertexBuffer->handle());
		context.encoder.Draw(6, item.count);
	}
}

} // namespace engine
