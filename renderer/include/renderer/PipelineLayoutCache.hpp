#pragma once

#include <span>
#include <string_view>
#include <unordered_map>

#include <webgpu/webgpu_cpp.h>

#include "renderer/Device.hpp"
#include "renderer/BindGroupLayoutCache.hpp"

namespace renderer
{

class PipelineLayoutCache
{
public:
	// Keyed on the combined hash of the bind group layout descriptors, so
	// distinct pipelines sharing the same layout set reuse one pipeline layout.
	// The resolved layouts are passed too, since that is what actually builds it.
	[[nodiscard]] wgpu::PipelineLayout get(Device& device,
		std::span<const wgpu::BindGroupLayout> layouts,
		std::string_view label = {})
	{
		// TODO: cache, keyed on the combined hash of `descriptors`.
		return device.createPipelineLayout(layouts, label);
	}

private:
	std::unordered_map<size_t, wgpu::PipelineLayout> cache_;
};

} // namespace renderer
