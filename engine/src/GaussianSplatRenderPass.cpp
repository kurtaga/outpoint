#include "engine/GaussianSplatRenderPass.hpp"

#include "renderer/Device.hpp"
#include "renderer/PipelineLayout.hpp"
#include "renderer/RenderGraph.hpp"
#include "core/Utils.hpp"
#include "engine/DrawList.hpp"
#include "engine/Renderer.hpp"

namespace engine
{

GaussianSplatRenderPass::GaussianSplatRenderPass(renderer::Device& device, const RendererSharedResources& shared)
	: RenderPass(device, shared, "GaussianSplatRenderPass")
	, perDrawBuffer_(device, {
		.usage = renderer::BufferUsage::Uniform,
		.label = "GaussianSplatPerDrawBuffer"
	  })
	, perDrawBindGroup_(device, {
		.entries = {
			renderer::bgl::uniform(0, wgpu::ShaderStage::Vertex,
				sizeof(PerGaussianSplat), true)  // hasDynamicOffset = true
		},
		.label = "GaussianSplatPerDrawLayout"
	  })
{
}

void GaussianSplatRenderPass::init(const RendererConfig& config)
{
	auto source = renderer::shader::load(
		core::asset("shaders/gaussian_splat/render.wgsl"));
	auto shader = device().createShaderModule({ source, "GaussianSplatShader" });

	// Group 1: gaussians (storage) + indices (storage)
	dataLayout_ = device().createBindGroupLayout({
		.entries = {
			renderer::bgl::storage(0, wgpu::ShaderStage::Vertex, 0, true),  // gaussians, read-only
			renderer::bgl::storage(1, wgpu::ShaderStage::Vertex, 0, true),  // indices, read-only
		},
		.label = "GaussianSplatDataLayout"
	});

	auto pipelineLayout = device().createPipelineLayout({
		.bindGroupLayouts = {
			shared().perViewBindGroupLayout.handle(), // Group 0: PerViewData
			dataLayout_.handle(),                     // Group 1: data
			perDrawBindGroup_.layout().handle()       // Group 2: transform
		},
		.label = "GaussianSplatPipelineLayout"
	});

	renderer::RenderPipeline pipeline = device().createRenderPipeline({
		.vertex = {
			.module = &shader,
			.entryPoint = "vs_main",
			.buffers = {}  // No vertex buffers - uses storage + vertex_index
		},
		.fragment = renderer::FragmentState{
			.module = &shader,
			.entryPoint = "fs_main",
			.targets = {{
				config.colorFormat,
				renderer::BlendState{
					.color = {
						.operation = wgpu::BlendOperation::Add,
						.srcFactor = wgpu::BlendFactor::SrcAlpha,
						.dstFactor = wgpu::BlendFactor::OneMinusSrcAlpha,
					},
					.alpha = {
						.operation = wgpu::BlendOperation::Add,
						.srcFactor = wgpu::BlendFactor::One,
						.dstFactor = wgpu::BlendFactor::OneMinusSrcAlpha,
					}
				}
			}}
		},
		.depthStencil = renderer::DepthStencilState{
			.format = config.depthFormat,
			.depthWriteEnabled = false,  // Splats don't write depth (alpha blended)
			.depthCompare = wgpu::CompareFunction::Less
		},
		.label = "GaussianSplatPipeline"
	}, &pipelineLayout);

	setPipeline(std::move(pipeline));
}

void GaussianSplatRenderPass::execute(renderer::RenderPassContext& context)
{
	const auto& frame = context.frame<FrameData>();
	const auto& items = frame.draws.gaussianSplatItems;

	if (items.empty())
	{
		return;
	}

	// Resize buffer if needed, rebuild bind group.
	bool reallocated = perDrawBuffer_.reserve(items.size());
	if (reallocated || !perDrawBindGroup_.group())
	{
		perDrawBindGroup_.build({
			.entries = {
				renderer::bg::buffer(0, perDrawBuffer_.buffer(), 0,
					sizeof(PerGaussianSplat))
			},
			.label = "GaussianSplatPerDrawGroup"
		});
	}

	// Upload per-draw uniforms.
	for (size_t i = 0; i < items.size(); ++i)
	{
		perDrawBuffer_.write(i, {
			.worldMatrix = items[i].worldMatrix.data,
		});
	}

	// Record draws.
	context.encoder.SetPipeline(pipeline().handle());
	context.encoder.SetBindGroup(0, shared().perViewBindGroup.handle());

	for (size_t i = 0; i < items.size(); ++i)
	{
		const auto& item = items[i];
		if (!item.gaussianBuffer || !item.indexBuffer || item.count == 0)
		{
			continue;
		}

		// Group 1: data (gaussians + indices)
		auto dataGroup = device().createBindGroup(dataLayout_, {
			.entries = {
				renderer::bg::buffer(0, *item.gaussianBuffer),
				renderer::bg::buffer(1, *item.indexBuffer),
			},
			.label = "GaussianSplatDataGroup"
		});
		context.encoder.SetBindGroup(1, dataGroup.handle());

		// Group 2: transform (uniform with dynamic offset)
		uint32_t offset = perDrawBuffer_.offset(i);
		perDrawBindGroup_.bind(context.encoder, 2, std::span{ &offset, 1 });

		context.encoder.Draw(6, item.count);
	}
}

} // namespace engine
