#include "engine/GaussianSplatSortPass.hpp"

#include "renderer/Device.hpp"
#include "renderer/PipelineLayout.hpp"
#include "renderer/RenderGraph.hpp"
#include "core/Utils.hpp"
#include "engine/DrawList.hpp"
#include "engine/Renderer.hpp"

namespace engine
{

GaussianSplatSortPass::GaussianSplatSortPass(renderer::Device& device, const RendererSharedResources& shared)
	: ComputePass(device, shared, "GaussianSplatSortPass")
{
}

void GaussianSplatSortPass::init(const RendererConfig& config)
{
	auto source = renderer::shader::load(
		core::asset("shaders/gaussian_splat/bitonic_sort.wgsl"));
	auto shader = device().createShaderModule({ source, "GaussianSplatSortShader" });

	// Group 0: depths (read) + indices (read-write)
	dataLayout_ = device().createBindGroupLayout({
		.entries = {
			renderer::bgl::storage(0, wgpu::ShaderStage::Compute, 0, true),   // depths, read-only
			renderer::bgl::storage(1, wgpu::ShaderStage::Compute, 0, false),  // indices, read-write
		},
		.label = "GaussianSplatSortDataLayout"
	});

	// Group 1: params uniform
	paramsLayout_ = device().createBindGroupLayout({
		.entries = {
			renderer::bgl::uniform(0, wgpu::ShaderStage::Compute, sizeof(uint32_t) * 4),
		},
		.label = "GaussianSplatSortParamsLayout"
	});

	paramsBuffer_ = device().createBuffer({
		.size = sizeof(uint32_t) * 4,  // n, k, j, dir
		.usage = renderer::BufferUsage::Uniform,
		.label = "GaussianSplatSortParamsBuffer"
	});

	auto pipelineLayout = device().createPipelineLayout({
		.bindGroupLayouts = {
			dataLayout_.handle(),
			paramsLayout_.handle()
		},
		.label = "GaussianSplatSortPipelineLayout"
	});

	renderer::ComputePipeline pipeline = device().createComputePipeline({
		.module = &shader,
		.entryPoint = "cs_main",
		.label = "GaussianSplatSortPipeline"
	}, &pipelineLayout);

	setPipeline(std::move(pipeline));
}

void GaussianSplatSortPass::execute(renderer::ComputePassContext& context)
{
	const auto& frame = context.frame<FrameData>();
	const auto& items = frame.draws.gaussianSplatItems;

	if (items.empty())
	{
		return;
	}

	context.encoder.SetPipeline(pipeline().handle());

	for (const auto& item : items)
	{
		if (!item.depthBuffer || !item.indexBuffer || item.count == 0)
		{
			continue;
		}

		auto dataGroup = device().createBindGroup(dataLayout_, {
			.entries = {
				renderer::bg::buffer(0, *item.depthBuffer),
				renderer::bg::buffer(1, *item.indexBuffer),
			},
			.label = "GaussianSplatSortDataGroup"
		});

		auto paramsGroup = device().createBindGroup(paramsLayout_, {
			.entries = {
				renderer::bg::buffer(0, paramsBuffer_, 0, sizeof(uint32_t) * 4),
			},
			.label = "GaussianSplatSortParamsGroup"
		});

		// Round count up to next power of 2 for bitonic sort.
		uint32_t n = item.count;
		uint32_t nPow2 = 1;
		while (nPow2 < n) nPow2 <<= 1;

		// Bitonic sort: for each k (stage), for each j (substage).
		// dir = 0 means descending (back-to-front for rendering).
		for (uint32_t k = 2; k <= nPow2; k <<= 1)
		{
			for (uint32_t j = k >> 1; j > 0; j >>= 1)
			{
				uint32_t params[4] = { n, k, j, 0 };  // dir=0 for descending
				device().writeBuffer(paramsBuffer_, 0,
					std::as_bytes(std::span{ params }));

				context.encoder.SetBindGroup(0, dataGroup.handle());
				context.encoder.SetBindGroup(1, paramsGroup.handle());

				uint32_t workgroups = (nPow2 + 255) / 256;
				context.encoder.DispatchWorkgroups(workgroups);
			}
		}
	}
}

} // namespace engine
