#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <webgpu/webgpu_cpp.h>

namespace graphics
{

struct BindGroupDescriptor
{
	std::string_view label;
	wgpu::BindGroupLayout layout;
	std::span<const wgpu::BindGroupEntry> entries;
};

struct BindGroupLayoutDescriptor
{
	std::string_view label;
	std::vector<wgpu::BindGroupLayoutEntry> entries;
};

namespace layout_entry
{

[[nodiscard]] constexpr wgpu::BindGroupLayoutEntry storage(uint32_t binding,
	wgpu::ShaderStage visibility, bool isReadOnly = false)
{
	return wgpu::BindGroupLayoutEntry{
		.binding = binding,
		.visibility = visibility,
		.buffer = wgpu::BufferBindingLayout{
			.type = isReadOnly
				? wgpu::BufferBindingType::ReadOnlyStorage
				: wgpu::BufferBindingType::Storage,
		},
	};
}

[[nodiscard]] constexpr wgpu::BindGroupLayoutEntry uniform(uint32_t binding,
	wgpu::ShaderStage visibility, uint64_t minBindingSize = 0,
	bool hasDynamicOffset = false)
{
	return wgpu::BindGroupLayoutEntry{
		.binding = binding,
		.visibility = visibility,
		.buffer = wgpu::BufferBindingLayout{
			.type = wgpu::BufferBindingType::Uniform,
			.hasDynamicOffset = hasDynamicOffset,
			.minBindingSize = minBindingSize,
		},
	};
}

} // namespace layout_entry

namespace entry
{

[[nodiscard]] inline wgpu::BindGroupEntry buffer(uint32_t binding,
	const wgpu::Buffer& buffer, uint64_t size = wgpu::kWholeSize,
	uint64_t offset = 0)
{
	return wgpu::BindGroupEntry{
		.binding = binding,
		.buffer = buffer,
		.offset = offset,
		.size = size,
	};
}

} // namespace entry

struct ShaderModuleDescriptor
{
	std::string_view label;
	std::string code;
};

struct PipelineLayoutDescriptor
{
	std::string_view label;
	std::vector<wgpu::BindGroupLayout> bindGroupLayouts;
};

} // namespace graphics