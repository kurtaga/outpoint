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