#include "renderer/PipelineCache.hpp"

#include <string_view>
#include <vector>

namespace renderer
{

wgpu::BindGroupLayout PipelineCache::getOrCreateBindGroupLayout(
	const BindGroupLayoutDescriptor& desc)
{
	return bindGroupLayoutCache_.get(device_, desc);
}

wgpu::RenderPipeline PipelineCache::getOrCreateRenderPipeline(
	const RenderPipelineDescriptor& desc)
{
	if (auto it = renderPipelines_.find(desc.hash());
		it != renderPipelines_.end())
	{
		return it->second;
	}

	// Resolve bind group layouts, then the pipeline layout.
	std::vector<wgpu::BindGroupLayout> layouts;
	layouts.reserve(desc.pipelineLayout.size());
	for (const BindGroupLayoutDescriptor& bgl : desc.pipelineLayout)
	{
		layouts.push_back(getOrCreateBindGroupLayout(bgl));
	}

	wgpu::PipelineLayout pipelineLayout =
		pipelineLayoutCache_.get(device_, layouts, desc.label);

	// Shader modules (compiled + cached by content hash).
	wgpu::ShaderModule vertexModule =
		shaderModuleCache_.get(device_, desc.vertexShaderSource);
	wgpu::ShaderModule fragmentModule =
		shaderModuleCache_.get(device_, desc.fragmentShaderSource);

	const bool hasVertexBuffer = !desc.vertexAttributes.empty();

	// Vertex buffer layout (only used when there are attributes).
	const wgpu::VertexBufferLayout vertexBuffer{
		.stepMode = desc.vertexStepMode,
		.arrayStride = desc.vertexBufferStride,
		.attributeCount = desc.vertexAttributes.size(),
		.attributes = desc.vertexAttributes.data(),
	};

	// Fragment state (lives until CreateRenderPipeline returns).
	const wgpu::FragmentState fragment{
		.module = fragmentModule,
		.entryPoint = std::string_view(desc.fragmentEntryPoint),
		.targetCount = desc.colorTargetStates.size(),
		.targets = desc.colorTargetStates.data(),
	};

	const wgpu::RenderPipelineDescriptor wgpuDesc{
		.label = std::string_view(desc.label),
		.layout = pipelineLayout,
		.vertex = {
			.module = vertexModule,
			.entryPoint = std::string_view(desc.vertexEntryPoint),
			.bufferCount = hasVertexBuffer ? 1u : 0u,
			.buffers = hasVertexBuffer ? &vertexBuffer : nullptr,
		},
		.primitive = {
			.topology = desc.topology,
			.frontFace = desc.frontFace,
			.cullMode = desc.cullMode,
		},
		.depthStencil =
			desc.depthStencilState ? &desc.depthStencilState.value() : nullptr,
		.multisample = {
			.count = desc.sampleCount,
		},
		.fragment = &fragment,
	};

	wgpu::RenderPipeline pipeline = device_.createRenderPipeline(wgpuDesc);

	return renderPipelines_.emplace(desc.hash(), pipeline).first->second;
}

} // namespace renderer
