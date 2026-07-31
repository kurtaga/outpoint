#include "graphics/PipelineCache.hpp"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "core/Hash.hpp"
#include "graphics/Device.hpp"
#include "graphics/ShaderPreprocessor.hpp"

namespace graphics
{

wgpu::ShaderModule ShaderModuleLoader::operator()(const ShaderModuleKey& key,
	Device& device, core::Assets<ShaderLoader>& assets) const
{
	const std::string preprocessed =
		shader::preprocess(key.shader, assets, key.defines);

	return device.createShaderModule(ShaderModuleDescriptor{
		.label = key.shader->uri,
		.code = preprocessed,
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
	RenderPipelineDescriptor descriptor{
		.label = key.label,
		.layout = *key.layout,
		.vertex = {
			.shader = *key.vertex.shader,
			.entryPoint = key.vertex.entryPoint,
			.buffers = key.vertex.buffers,
			.constants = key.vertex.constants,
		},
		.topology = key.topology,
		.cullMode = key.cullMode,
		.frontFace = key.frontFace,
		.depthStencilState = key.depthStencilState,
		.sampleCount = key.sampleCount,
	};

	if (key.fragment)
	{
		descriptor.fragment = FragmentState<wgpu::ShaderModule>{
			.shader = *key.fragment->shader,
			.entryPoint = key.fragment->entryPoint,
			.colorTargets = key.fragment->colorTargets,
			.constants = key.fragment->constants,
		};
	}

	return device.createRenderPipeline(descriptor);
}

wgpu::ComputePipeline ComputePipelineLoader::operator()(
	const ComputePipelineKey& key, Device& device) const
{
	return device.createComputePipeline(ComputePipelineDescriptor{
		.label = key.label,
		.layout = *key.layout,
		.shader = *key.shader,
		.entryPoint = key.entryPoint,
		.constants = key.constants,
	});
}

PipelineCache::PipelineCache(Device& device,
	core::Assets<ShaderLoader>& shaderAssets)
	: device_(device), shaderAssets_(shaderAssets)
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
	return shaderModuleCache_.load(key, device_, shaderAssets_);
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

	VertexState<core::Cached<wgpu::ShaderModule>> vertex{
		.shader = load(keyDescriptor.vertex.shader),
		.entryPoint = keyDescriptor.vertex.entryPoint,
		.buffers = keyDescriptor.vertex.buffers,
		.constants = keyDescriptor.vertex.constants,
	};

	std::optional<FragmentState<core::Cached<wgpu::ShaderModule>>> fragment;
	if (keyDescriptor.fragment)
	{
		fragment = FragmentState<core::Cached<wgpu::ShaderModule>>{
			.shader = load(keyDescriptor.fragment->shader),
			.entryPoint = keyDescriptor.fragment->entryPoint,
			.colorTargets = keyDescriptor.fragment->colorTargets,
			.constants = keyDescriptor.fragment->constants,
		};
	}

	// TODO: this reallocates vectors (when just copying the fields),
	// Think about a different approach,
	// maybe two different structs (not just templated differences).
	const RenderPipelineKey pipelineKey{
		.label = keyDescriptor.label,
		.layout = load(layoutKey),
		.vertex = std::move(vertex),
		.fragment = std::move(fragment),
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

namespace // anonymous
{

void hash_constants(std::uint64_t& seed,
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

} // anonymous namespace

std::uint64_t core::Hasher<graphics::ShaderModuleKey>::operator()(
	const graphics::ShaderModuleKey& key) const
{
	std::uint64_t seed = 0;

	core::hash::field(seed, key.shader.id);

	// XOR so the define set hashes order-independently. Each define is hashed
	// full-width (not std::hash<std::string>, which is size_t) to stay 64-bit.
	for (const std::string& define : key.defines)
	{
		std::uint64_t defineHash = 0;
		core::hash::field(defineHash, std::string_view{ define });
		seed ^= defineHash;
	}

	return seed;
}

std::uint64_t core::Hasher<graphics::BindGroupLayoutDescriptor>::operator()(
	const graphics::BindGroupLayoutDescriptor& descriptor) const
{
	std::uint64_t seed = 0;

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

std::uint64_t core::Hasher<graphics::PipelineLayoutKey>::operator()(
	const graphics::PipelineLayoutKey& key) const
{
	std::uint64_t seed = 0;

	for (const core::Cached<wgpu::BindGroupLayout>& cached : key.cachedLayouts)
	{
		core::hash::field(seed, cached.id);
	}

	return seed;
}

std::uint64_t core::Hasher<graphics::RenderPipelineKey>::operator()(
	const graphics::RenderPipelineKey& key) const
{
	std::uint64_t seed = 0;

	core::hash::field(seed, key.layout.id);

	core::hash::field(seed, key.vertex.shader.id);
	core::hash::field(seed, key.vertex.entryPoint);
	for (const graphics::VertexBufferLayout& buffer : key.vertex.buffers)
	{
		core::hash::field(seed, buffer.stepMode);
		core::hash::field(seed, buffer.arrayStride);
		for (const wgpu::VertexAttribute& attribute : buffer.attributes)
		{
			core::hash::field(seed, attribute.format);
			core::hash::field(seed, attribute.offset);
			core::hash::field(seed, attribute.shaderLocation);
		}
	}
	hash_constants(seed, key.vertex.constants);

	if (key.fragment)
	{
		core::hash::field(seed, key.fragment->shader.id);
		core::hash::field(seed, key.fragment->entryPoint);

		for (const graphics::ColorTargetState& target : key.fragment->colorTargets)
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
		hash_constants(seed, key.fragment->constants);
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

std::uint64_t core::Hasher<graphics::ComputePipelineKey>::operator()(
	const graphics::ComputePipelineKey& key) const
{
	std::uint64_t seed = 0;

	core::hash::field(seed, key.layout.id);
	core::hash::field(seed, key.shader.id);
	core::hash::field(seed, key.entryPoint);

	hash_constants(seed, key.constants);

	return seed;
}