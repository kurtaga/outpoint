#include "engine/GaussianSplatPreprocessPass.hpp"

#include "renderer/Device.hpp"
#include "renderer/PipelineLayout.hpp"
#include "renderer/RenderGraph.hpp"
#include "core/Utils.hpp"
#include "engine/DrawList.hpp"
#include "engine/Renderer.hpp"

namespace engine
{

GaussianSplatPreprocessPass::GaussianSplatPreprocessPass(renderer::Device& device, const RendererSharedResources& shared)
	: ComputePass(device, shared, "GaussianSplatPreprocessPass")
{
}

void GaussianSplatPreprocessPass::init(const RendererConfig& config)
{
	auto source = renderer::shader::load(
		core::asset("shaders/gaussian_splat/preprocess.wgsl"));
	auto shader = device().createShaderModule({ source, "GaussianSplatPreprocessShader" });

	// Group 1: gaussians + transform (read-only)
	dataLayout_ = device().createBindGroupLayout({
		.entries = {
			renderer::bgl::storage(0, wgpu::ShaderStage::Compute, 0, true),  // gaussians
			renderer::bgl::storage(1, wgpu::ShaderStage::Compute, 0, true),  // transform
		},
		.label = "GaussianSplatPreprocessDataLayout"
	});

	// Group 2: depths (read-write output)
	depthLayout_ = device().createBindGroupLayout({
		.entries = {
			renderer::bgl::storage(0, wgpu::ShaderStage::Compute, 0, false),  // depths
		},
		.label = "GaussianSplatPreprocessDepthLayout"
	});

	auto pipelineLayout = device().createPipelineLayout({
		.bindGroupLayouts = {
			shared().perViewBindGroupLayout.handle(),
			dataLayout_.handle(),
			depthLayout_.handle()
		},
		.label = "GaussianSplatPreprocessPipelineLayout"
	});

	renderer::ComputePipeline pipeline = device().createComputePipeline({
		.module = &shader,
		.entryPoint = "cs_main",
		.label = "GaussianSplatPreprocessPipeline"
	}, &pipelineLayout);

	setPipeline(std::move(pipeline));
}

void GaussianSplatPreprocessPass::execute(renderer::ComputePassContext& context)
{
	const auto& frame = context.frame<FrameData>();
	const auto& items = frame.draws.gaussianSplatItems;

	if (items.empty())
	{
		return;
	}

	context.encoder.SetPipeline(pipeline().handle());
	context.encoder.SetBindGroup(0, shared().perViewBindGroup.handle());

	for (const auto& item : items)
	{
		if (!item.gaussianBuffer || !item.depthBuffer || item.count == 0)
		{
			continue;
		}

		// Create transform buffer for this item.
		auto transformBuffer = device().createBuffer({
			.size = sizeof(glm::mat4),
			.usage = renderer::BufferUsage::Storage,
			.label = "GaussianSplatPreprocessTransformBuffer"
		});
		device().writeBuffer(transformBuffer, 0,
			std::as_bytes(std::span{ &item.worldMatrix.data, 1 }));

		// Group 1: gaussians + transform
		auto dataGroup = device().createBindGroup(dataLayout_, {
			.entries = {
				renderer::bg::buffer(0, *item.gaussianBuffer),
				renderer::bg::buffer(1, transformBuffer),
			},
			.label = "GaussianSplatPreprocessDataGroup"
		});
		context.encoder.SetBindGroup(1, dataGroup.handle());

		// Group 2: depths (output)
		auto depthGroup = device().createBindGroup(depthLayout_, {
			.entries = {
				renderer::bg::buffer(0, *item.depthBuffer),
			},
			.label = "GaussianSplatPreprocessDepthGroup"
		});
		context.encoder.SetBindGroup(2, depthGroup.handle());

		uint32_t workgroups = (item.count + 255) / 256;
		context.encoder.DispatchWorkgroups(workgroups);
	}
}

} // namespace engine
