#pragma once

#include <entt/entt.hpp>
#include <webgpu/webgpu_cpp.h>

#include "core/Hash.hpp"

namespace engine
{

struct RenderPipelineVariant
{
	entt::id_type shaderKey;
	entt::id_type layoutKey;
	wgpu::TextureFormat colorFormat;
	wgpu::TextureFormat depthFormat = wgpu::TextureFormat::Undefined;
	uint32_t sampleCount = 1;
};

struct ComputePipelineVariant
{
	entt::id_type shaderKey;
	entt::id_type layoutKey;
};

namespace pipeline
{

inline entt::id_type key(const RenderPipelineVariant& variant)
{
	std::size_t hash = 0;

	core::hash::field(hash, variant.shaderKey);
	core::hash::field(hash, variant.layoutKey);
	core::hash::field(hash, variant.colorFormat);
	core::hash::field(hash, variant.depthFormat);
	core::hash::field(hash, variant.sampleCount);

	return core::hash::fold_64_to_32(hash);
}

inline entt::id_type key(const ComputePipelineVariant& variant)
{
	std::size_t hash = 0;

	core::hash::field(hash, variant.shaderKey);
	core::hash::field(hash, variant.layoutKey);

	return core::hash::fold_64_to_32(hash);
}

} // namespace pipeline

} // namespace engine