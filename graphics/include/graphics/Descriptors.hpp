#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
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
	std::span<wgpu::BindGroupEntry> entries;
};

struct BindGroupLayoutDescriptor
{
	std::string_view label;
	std::vector<wgpu::BindGroupLayoutEntry> entries;
};

struct ShaderSourceDescriptor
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

template<>
struct std::hash<graphics::ShaderSourceDescriptor>
{
	std::size_t operator()(
		const graphics::ShaderSourceDescriptor& source) const;
};

template<>
struct std::hash<graphics::BindGroupLayoutDescriptor>
{
	std::size_t operator()(
		const graphics::BindGroupLayoutDescriptor& desc) const;
};