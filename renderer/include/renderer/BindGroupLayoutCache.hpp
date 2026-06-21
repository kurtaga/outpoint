#pragma once

#include <string>
#include <vector>

#include <webgpu/webgpu_cpp.h>

#include "renderer/Device.hpp"

namespace renderer
{

struct BindGroupLayoutDescriptor
{
	std::string label;
	std::vector<wgpu::BindGroupLayoutEntry> entries;
};

class BindGroupLayoutCache
{
public:
	[[nodiscard]] wgpu::BindGroupLayout get(Device& device,
		const BindGroupLayoutDescriptor& desc)
	{
		// TODO: actually cache (even though Wgpu deduplicates internally).
		return device.createBindGroupLayout(desc.entries, desc.label);
	}
};

} // namespace renderer
