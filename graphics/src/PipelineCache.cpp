#include "graphics/PipelineCache.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "core/Hash.hpp"
#include "graphics/Device.hpp"
#include "graphics/ShaderSourcePreprocessor.hpp"

namespace graphics
{
wgpu::ShaderModule ShaderModuleLoader::operator()(const ShaderModuleKey& key,
	Device& device, const ShaderSources& shaderSources) const
{
	const std::string preprocessed =
		shader_source::preprocess(key.uri, shaderSources, key.defines);

	return device.createShaderModule(ShaderModuleDescriptor{
		.label = key.uri,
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
		.bindGroupLayouts = std::move(bindGroupLayouts),
	});
}

wgpu::RenderPipeline RenderPipelineLoader::operator()(
	const RenderPipelineKey& key, Device& device) const
{
	RenderPipelineDescriptor descriptor{
		.label = key.label,
		.layout = *key.layout,
		.vertex =
			{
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

PipelineCache::PipelineCache(Device& device)
	: device_(device)
{
}

void PipelineCache::setShaderSource(std::string uri, ShaderSource shaderSource)
{
	shaderSources_.byUri.insert_or_assign(
		std::move(uri), std::move(shaderSource));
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

core::Cached<wgpu::ShaderModule> PipelineCache::load(const ShaderModuleKey& key)
{
	return shaderModuleCache_.load(key, device_, shaderSources_);
}

core::Cached<wgpu::RenderPipeline> PipelineCache::load(
	const RenderPipelineKeyDescriptor& keyDescriptor)
{
	PipelineLayoutKey layoutKey;
	layoutKey.cachedLayouts.reserve(keyDescriptor.layout.size());
	for (const BindGroupLayoutDescriptor& bindGroupLayout :
		keyDescriptor.layout)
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

void hash_constants(
	core::HashBuilder& hash, const std::vector<wgpu::ConstantEntry>& constants)
{
	for (const wgpu::ConstantEntry& constant : constants)
	{
		std::string_view name;
		if (constant.key.data != nullptr)
		{
			name = constant.key.length == WGPU_STRLEN
				? std::string_view{constant.key.data}
				: std::string_view{constant.key.data, constant.key.length};
		}

		hash.combine(name);
		hash.combine(constant.value);
	}
}

} // anonymous namespace

namespace core
{

std::uint64_t Hasher<graphics::ShaderModuleKey>::operator()(
	const graphics::ShaderModuleKey& key) const
{
	HashBuilder builder;

	builder.combine(std::string_view{key.uri});

	// We need to sort, so that the define set hashes order-independently.
	std::vector<std::string_view> defines{
		key.defines.begin(),
		key.defines.end(),
	};
	// TODO: this allocates a vector and sorts on every hash,
	// i.e. every cache lookup and could be a bit too costly.
	std::ranges::sort(defines);
	for (std::string_view define : defines)
	{
		builder.combine(define);
	}

	std::uint64_t definesHash = 0;
	for (const std::string& define : key.defines)
	{
		HashBuilder defineHash;
		defineHash.combine(std::string_view{define});
		definesHash ^= defineHash.finalize();
	}
	builder.combine(definesHash);

	return builder.finalize();
}

std::uint64_t Hasher<graphics::BindGroupLayoutDescriptor>::operator()(
	const graphics::BindGroupLayoutDescriptor& descriptor) const
{
	HashBuilder builder;

	for (const wgpu::BindGroupLayoutEntry& entry : descriptor.entries)
	{
		builder.combine(entry.binding);
		builder.combine(entry.visibility);

		builder.combine(entry.buffer.type);
		builder.combine(static_cast<bool>(entry.buffer.hasDynamicOffset));
		builder.combine(entry.buffer.minBindingSize);

		builder.combine(entry.sampler.type);

		builder.combine(entry.texture.sampleType);
		builder.combine(entry.texture.viewDimension);
		builder.combine(static_cast<bool>(entry.texture.multisampled));

		builder.combine(entry.storageTexture.access);
		builder.combine(entry.storageTexture.format);
		builder.combine(entry.storageTexture.viewDimension);
	}

	return builder.finalize();
}

std::uint64_t Hasher<graphics::PipelineLayoutKey>::operator()(
	const graphics::PipelineLayoutKey& key) const
{
	HashBuilder builder;

	for (const Cached<wgpu::BindGroupLayout>& cached : key.cachedLayouts)
	{
		builder.combine(cached.id);
	}

	return builder.finalize();
}

std::uint64_t Hasher<graphics::RenderPipelineKey>::operator()(
	const graphics::RenderPipelineKey& key) const
{
	HashBuilder builder;

	builder.combine(key.layout.id);

	builder.combine(key.vertex.shader.id);
	builder.combine(key.vertex.entryPoint);
	for (const graphics::VertexBufferLayout& buffer : key.vertex.buffers)
	{
		builder.combine(buffer.stepMode);
		builder.combine(buffer.arrayStride);
		for (const wgpu::VertexAttribute& attribute : buffer.attributes)
		{
			builder.combine(attribute.format);
			builder.combine(attribute.offset);
			builder.combine(attribute.shaderLocation);
		}
	}
	hash_constants(builder, key.vertex.constants);

	if (key.fragment)
	{
		builder.combine(key.fragment->shader.id);
		builder.combine(key.fragment->entryPoint);

		for (const graphics::ColorTargetState& target :
			key.fragment->colorTargets)
		{
			builder.combine(target.format);
			builder.combine(target.writeMask);
			if (target.blend)
			{
				builder.combine(target.blend->color.operation);
				builder.combine(target.blend->color.srcFactor);
				builder.combine(target.blend->color.dstFactor);
				builder.combine(target.blend->alpha.operation);
				builder.combine(target.blend->alpha.srcFactor);
				builder.combine(target.blend->alpha.dstFactor);
			}
		}
		hash_constants(builder, key.fragment->constants);
	}

	builder.combine(key.topology);
	builder.combine(key.cullMode);
	builder.combine(key.frontFace);

	if (key.depthStencilState)
	{
		builder.combine(key.depthStencilState->format);
		builder.combine(key.depthStencilState->depthCompare);
		builder.combine(static_cast<WGPUOptionalBool>(
			key.depthStencilState->depthWriteEnabled));
	}

	builder.combine(key.sampleCount);

	return builder.finalize();
}

std::uint64_t Hasher<graphics::ComputePipelineKey>::operator()(
	const graphics::ComputePipelineKey& key) const
{
	HashBuilder builder;

	builder.combine(key.layout.id);
	builder.combine(key.shader.id);
	builder.combine(key.entryPoint);

	hash_constants(builder, key.constants);

	return builder.finalize();
}

} // namespace core
