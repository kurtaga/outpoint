#include "graphics/PipelineCache.hpp"

#include <cstdint>
#include <utility>
#include <vector>

#include "core/Hash.hpp"
#include "graphics/Device.hpp"

namespace graphics
{

wgpu::ShaderModule ShaderModuleLoader::operator()(
	const ShaderModuleKey& key, Device& device) const
{
	return device.createShaderModule(ShaderModuleDescriptor{
		.label = key.label,
		.code = key.code,
	});
}

wgpu::BindGroupLayout BindGroupLayoutLoader::operator()(
	const BindGroupLayoutDescriptor& descriptor, Device& device) const
{
	return device.createBindGroupLayout(descriptor);
}

wgpu::PipelineLayout PipelineLayoutLoader::operator()(
	const PipelineLayoutKey& key, Device& device) const
{
	std::vector<wgpu::BindGroupLayout> bindGroupLayouts;
	bindGroupLayouts.reserve(key.cachedLayouts.size());
	for (const core::Cached<wgpu::BindGroupLayout>& cached : key.cachedLayouts)
	{
		bindGroupLayouts.push_back(*cached);
	}

	return device.createPipelineLayout(PipelineLayoutDescriptor{
		.bindGroupLayouts = std::move(bindGroupLayouts) });
}

wgpu::RenderPipeline RenderPipelineLoader::operator()(
	const RenderPipelineKey& key, Device& device) const
{
	const bool hasVertexBuffer = !key.vertexAttributes.empty();

	const wgpu::VertexBufferLayout vertexBuffer{
		.stepMode = key.vertexStepMode,
		.arrayStride = key.vertexBufferStride,
		.attributeCount = key.vertexAttributes.size(),
		.attributes = key.vertexAttributes.data(),
	};

	
	std::vector<wgpu::ColorTargetState> colorTargets;
	colorTargets.reserve(key.colorTargetStates.size());
	for (const ColorTargetState& target : key.colorTargetStates)
	{
		colorTargets.push_back(wgpu::ColorTargetState{
			.format = target.format,
			.blend = target.blend ? &target.blend.value() : nullptr,
			.writeMask = target.writeMask,
		});
	}

	const wgpu::FragmentState fragment{
		.module = *key.fragmentShader,
		.entryPoint = key.fragmentEntryPoint,
		.constantCount = key.fragmentConstants.size(),
		.constants = key.fragmentConstants.data(),
		.targetCount = colorTargets.size(),
		.targets = colorTargets.data(),
	};

	const wgpu::RenderPipelineDescriptor wgpuDescriptor{
		.label = key.label,
		.layout = *key.layout,
		.vertex = {
			.module = *key.vertexShader,
			.entryPoint = key.vertexEntryPoint,
			.constantCount = key.vertexConstants.size(),
			.constants = key.vertexConstants.data(),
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

	return device.createRenderPipeline(wgpuDescriptor);
}

wgpu::ComputePipeline ComputePipelineLoader::operator()(
	const ComputePipelineKey& key, Device& device) const
{
	return device.createComputePipeline(wgpu::ComputePipelineDescriptor{
		.label = key.label,
		.layout = *key.layout,
		.compute = {
			.module = *key.shader,
			.entryPoint = key.entryPoint,
			.constantCount = key.constants.size(),
			.constants = key.constants.data(),
		},
	});
}

PipelineCache::PipelineCache(Device& device)
	: device_(device)
{
}

const core::Cached<wgpu::BindGroupLayout>& PipelineCache::load(
	const BindGroupLayoutDescriptor& descriptor)
{
	return bindGroupLayoutCache_.load(descriptor, device_);
}

core::Cached<wgpu::PipelineLayout> PipelineCache::load(
	const PipelineLayoutKey& key)
{
	return pipelineLayoutCache_.load(key, device_);
}

core::Cached<wgpu::ShaderModule> PipelineCache::load(
	const ShaderModuleKey& key)
{
	return shaderModuleCache_.load(key, device_);
}

core::Cached<wgpu::RenderPipeline> PipelineCache::load(
	const RenderPipelineKeyDescriptor& keyDescriptor)
{
	PipelineLayoutKey layoutKey;
	layoutKey.cachedLayouts.reserve(keyDescriptor.layout.size());
	for (const BindGroupLayoutDescriptor& bindGroupLayout : keyDescriptor.layout)
	{
		layoutKey.cachedLayouts.push_back(load(bindGroupLayout));
	}

	// TODO: this reallocates vectors (when just copying the fields),
	// Think about a different approach,
	// maybe two different structs (not just templated differences).
	const RenderPipelineKey pipelineKey{
		.label = keyDescriptor.label,
		.layout = load(layoutKey),
		.vertexShader = load(keyDescriptor.vertexShader),
		.vertexEntryPoint = keyDescriptor.vertexEntryPoint,
		.vertexStepMode = keyDescriptor.vertexStepMode,
		.vertexBufferStride = keyDescriptor.vertexBufferStride,
		.vertexAttributes = keyDescriptor.vertexAttributes,
		.vertexConstants = keyDescriptor.vertexConstants,
		.fragmentShader = load(keyDescriptor.fragmentShader),
		.fragmentEntryPoint = keyDescriptor.fragmentEntryPoint,
		.colorTargetStates = keyDescriptor.colorTargetStates,
		.fragmentConstants = keyDescriptor.fragmentConstants,
		.topology = keyDescriptor.topology,
		.cullMode = keyDescriptor.cullMode,
		.frontFace = keyDescriptor.frontFace,
		.depthStencilState = keyDescriptor.depthStencilState,
		.sampleCount = keyDescriptor.sampleCount,
	};

	return renderPipelineCache_.load(pipelineKey, device_);
}

core::Cached<wgpu::ComputePipeline> PipelineCache::load(
	const ComputePipelineKeyDescriptor& keyDescriptor)
{
	PipelineLayoutKey layoutKey;
	layoutKey.cachedLayouts.reserve(keyDescriptor.layout.size());
	for (const BindGroupLayoutDescriptor& bindGroupLayout :
		keyDescriptor.layout)
	{
		layoutKey.cachedLayouts.push_back(load(bindGroupLayout));
	}

	const ComputePipelineKey pipelineKey{
		.label = keyDescriptor.label,
		.layout = load(layoutKey),
		.shader = load(keyDescriptor.shader),
		.entryPoint = keyDescriptor.entryPoint,
		.constants = keyDescriptor.constants,
	};

	return computePipelineCache_.load(pipelineKey, device_);
}

} // namespace graphics

namespace
{

void hash_constants(std::size_t& seed,
	const std::vector<wgpu::ConstantEntry>& constants)
{
	for (const wgpu::ConstantEntry& constant : constants)
	{
		std::string_view name;
		if (constant.key.data != nullptr)
		{
			name = constant.key.length == WGPU_STRLEN
				? std::string_view{ constant.key.data }
				: std::string_view{ constant.key.data, constant.key.length };
		}

		core::hash::field(seed, name);
		core::hash::field(seed, constant.value);
	}
}

} // namespace

std::size_t std::hash<graphics::ShaderModuleKey>::operator()(
	const graphics::ShaderModuleKey& key) const
{
	// The code is hashed once upstream (at asset load) into key.hash.
	return key.hash;
}

std::size_t std::hash<graphics::BindGroupLayoutDescriptor>::operator()(
	const graphics::BindGroupLayoutDescriptor& descriptor) const
{
	std::size_t seed = 0;

	for (const wgpu::BindGroupLayoutEntry& entry : descriptor.entries)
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

	for (const core::Cached<wgpu::BindGroupLayout>& cached : key.cachedLayouts)
	{
		core::hash::field(seed, cached.id);
	}

	return seed;
}

std::size_t std::hash<graphics::RenderPipelineKey>::operator()(
	const graphics::RenderPipelineKey& key) const
{
	std::size_t seed = 0;

	core::hash::field(seed, key.layout.id);

	core::hash::field(seed, key.vertexShader.id);
	core::hash::field(seed, key.vertexEntryPoint);
	core::hash::field(seed, key.vertexStepMode);
	core::hash::field(seed, key.vertexBufferStride);
	for (const wgpu::VertexAttribute& attribute : key.vertexAttributes)
	{
		core::hash::field(seed, attribute.format);
		core::hash::field(seed, attribute.offset);
		core::hash::field(seed, attribute.shaderLocation);
	}
	hash_constants(seed, key.vertexConstants);

	core::hash::field(seed, key.fragmentShader.id);
	core::hash::field(seed, key.fragmentEntryPoint);

	for (const graphics::ColorTargetState& target : key.colorTargetStates)
	{
		core::hash::field(seed, target.format);
		core::hash::field(seed, target.writeMask);
		if (target.blend)
		{
			core::hash::field(seed, target.blend->color.operation);
			core::hash::field(seed, target.blend->color.srcFactor);
			core::hash::field(seed, target.blend->color.dstFactor);
			core::hash::field(seed, target.blend->alpha.operation);
			core::hash::field(seed, target.blend->alpha.srcFactor);
			core::hash::field(seed, target.blend->alpha.dstFactor);
		}
	}
	hash_constants(seed, key.fragmentConstants);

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

std::size_t std::hash<graphics::ComputePipelineKey>::operator()(
	const graphics::ComputePipelineKey& key) const
{
	std::size_t seed = 0;

	core::hash::field(seed, key.layout.id);
	core::hash::field(seed, key.shader.id);
	core::hash::field(seed, key.entryPoint);

	hash_constants(seed, key.constants);

	return seed;
}
