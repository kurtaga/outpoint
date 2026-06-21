#include "graphics/PipelineCache.hpp"

#include <cstdint>
#include <string_view>
#include <vector>

#include "core/Hash.hpp"
#include "graphics/Device.hpp"

std::size_t std::hash<graphics::ShaderSourceDescriptor>::operator()(
	const graphics::ShaderSourceDescriptor& source) const
{
	std::size_t seed = 0;

	core::hash::field(seed, std::string_view{ source.code });

	return seed;
}

std::size_t std::hash<graphics::BindGroupLayoutDescriptor>::operator()(
	const graphics::BindGroupLayoutDescriptor& desc) const
{
	std::size_t seed = 0;

	for (const wgpu::BindGroupLayoutEntry& entry : desc.entries)
	{
		core::hash::field(seed, entry.binding);
		core::hash::field(seed, entry.visibility);

		core::hash::field(seed, entry.buffer.type);
		core::hash::field(seed, entry.buffer.hasDynamicOffset);
		core::hash::field(seed, entry.buffer.minBindingSize);

		core::hash::field(seed, entry.sampler.type);

		core::hash::field(seed, entry.texture.sampleType);
		core::hash::field(seed, entry.texture.viewDimension);
		core::hash::field(seed, entry.texture.multisampled);

		core::hash::field(seed, entry.storageTexture.access);
		core::hash::field(seed, entry.storageTexture.format);
		core::hash::field(seed, entry.storageTexture.viewDimension);
	}

	return seed;
}

std::size_t std::hash<graphics::PipelineLayoutKey>::operator()(
	const graphics::PipelineLayoutKey& key) const
{
	std::size_t seed = 0;

	for (const graphics::CachedBindGroupLayoutId id : key.bindGroupLayouts)
	{
		core::hash::field(seed, id);
	}

	return seed;
}

std::size_t std::hash<graphics::RenderPipelineKey>::operator()(
	const graphics::RenderPipelineKey& key) const
{
	std::size_t seed = 0;

	for (const graphics::BindGroupLayoutDescriptor& bgl : key.bindGroupLayouts)
	{
		core::hash::field(seed,
			std::hash<graphics::BindGroupLayoutDescriptor>{}(bgl));
	}

	core::hash::field(seed,
		std::hash<graphics::ShaderSourceDescriptor>{}(key.vertexShaderSource));
	core::hash::field(seed, key.vertexEntryPoint);
	core::hash::field(seed, key.vertexStepMode);
	core::hash::field(seed, key.vertexBufferStride);
	for (const wgpu::VertexAttribute& attribute : key.vertexAttributes)
	{
		core::hash::field(seed, attribute.format);
		core::hash::field(seed, attribute.offset);
		core::hash::field(seed, attribute.shaderLocation);
	}

	core::hash::field(seed,
		std::hash<graphics::ShaderSourceDescriptor>{}(key.fragmentShaderSource));
	core::hash::field(seed, key.fragmentEntryPoint);
	for (const wgpu::ColorTargetState& target : key.colorTargetStates)
	{
		core::hash::field(seed, target.format);
		core::hash::field(seed, target.writeMask);
	}

	core::hash::field(seed, key.topology);
	core::hash::field(seed, key.cullMode);
	core::hash::field(seed, key.frontFace);

	if (key.depthStencilState)
	{
		core::hash::field(seed, key.depthStencilState->format);
		core::hash::field(seed, key.depthStencilState->depthCompare);
		core::hash::field(seed, static_cast<WGPUOptionalBool>(
			key.depthStencilState->depthWriteEnabled));
	}

	core::hash::field(seed, key.sampleCount);

	return seed;
}

namespace graphics
{

wgpu::ShaderModule ShaderModuleLoader::operator()(
	const ShaderSourceDescriptor& source, Device& device) const
{
	return device.createShaderModule(source);
}

wgpu::BindGroupLayout BindGroupLayoutLoader::operator()(
	const BindGroupLayoutDescriptor& desc, Device& device) const
{
	return device.createBindGroupLayout(desc);
}

wgpu::PipelineLayout PipelineLayoutLoader::operator()(
	const PipelineLayoutKey&, Device& device,
	const PipelineLayoutDescriptor& descriptor) const
{
	return device.createPipelineLayout(descriptor);
}

wgpu::RenderPipeline RenderPipelineLoader::operator()(
	const RenderPipelineKey& key, Device& device,
	const wgpu::PipelineLayout& pipelineLayout,
	const wgpu::ShaderModule& vertexModule,
	const wgpu::ShaderModule& fragmentModule) const
{
	const bool hasVertexBuffer = !key.vertexAttributes.empty();

	const wgpu::VertexBufferLayout vertexBuffer{
		.stepMode = key.vertexStepMode,
		.arrayStride = key.vertexBufferStride,
		.attributeCount = key.vertexAttributes.size(),
		.attributes = key.vertexAttributes.data(),
	};

	const wgpu::FragmentState fragment{
		.module = fragmentModule,
		.entryPoint = key.fragmentEntryPoint,
		.targetCount = key.colorTargetStates.size(),
		.targets = key.colorTargetStates.data(),
	};

	const wgpu::RenderPipelineDescriptor wgpuDesc{
		.label = key.label,
		.layout = pipelineLayout,
		.vertex = {
			.module = vertexModule,
			.entryPoint = key.vertexEntryPoint,
			.bufferCount = hasVertexBuffer ? 1u : 0u,
			.buffers = hasVertexBuffer ? &vertexBuffer : nullptr,
		},
		.primitive = {
			.topology = key.topology,
			.frontFace = key.frontFace,
			.cullMode = key.cullMode,
		},
		.depthStencil =
			key.depthStencilState ? &key.depthStencilState.value() : nullptr,
		.multisample = {
			.count = key.sampleCount,
		},
		.fragment = &fragment,
	};

	return device.createRenderPipeline(wgpuDesc);
}

CachedBindGroupLayoutId PipelineCache::load(const BindGroupLayoutDescriptor& desc)
{
	return bindGroupLayouts_.load(desc, device_);
}

const wgpu::BindGroupLayout& PipelineCache::operator[](
	CachedBindGroupLayoutId id) const
{
	return bindGroupLayouts_[id];
}

CachedRenderPipelineId PipelineCache::load(const RenderPipelineKey& key)
{
	// Resolve the bind group layouts to cache ids (the pipeline layout's
	// identity) and to the wgpu handles its descriptor is built from.
	std::vector<CachedBindGroupLayoutId> layoutIds;
	std::vector<wgpu::BindGroupLayout> layouts;
	layoutIds.reserve(key.bindGroupLayouts.size());
	layouts.reserve(key.bindGroupLayouts.size());
	for (const BindGroupLayoutDescriptor& bgl : key.bindGroupLayouts)
	{
		const CachedBindGroupLayoutId id = bindGroupLayouts_.load(bgl, device_);
		layoutIds.push_back(id);
		layouts.push_back(bindGroupLayouts_[id]);
	}

	const wgpu::PipelineLayout& pipelineLayout =
		pipelineLayouts_[pipelineLayouts_.load(
			PipelineLayoutKey{ .bindGroupLayouts = std::move(layoutIds) },
			device_,
			PipelineLayoutDescriptor{
				.label = key.label,
				.bindGroupLayouts = std::move(layouts),
			})];

	// Resolve the shader modules.
	const wgpu::ShaderModule& vertexModule =
		shaderModules_[shaderModules_.load(
			key.vertexShaderSource, device_)];
	const wgpu::ShaderModule& fragmentModule =
		shaderModules_[shaderModules_.load(
			key.fragmentShaderSource, device_)];

	// Build the pipeline from the resolved values.
	return renderPipelines_.load(key, device_, pipelineLayout,
		vertexModule, fragmentModule);
}

const wgpu::RenderPipeline& PipelineCache::operator[](
	CachedRenderPipelineId id) const
{
	return renderPipelines_[id];
}

} // namespace graphics