#pragma once

#include <string>
#include <cstdint>
#include <filesystem>

#include <webgpu/webgpu_cpp.h>

namespace renderer
{
	class Device;

	struct ShaderDesc
	{
		std::filesystem::path path;
		std::string entry;
	};

	struct BindGroupBindingDesc
	{
		uint32_t index;
		wgpu::ShaderStage visibility;
		wgpu::BufferBindingType type;
		bool dynamic;
	};

	struct BindGroupLayoutDesc
	{
		std::vector<BindGroupBindingDesc> bindings;
	};

	struct PipelineDesc
	{
		std::vector<BindGroupLayoutDesc> bindGroupLayouts;
	};

	// TODO: pipeline cache
	class Pipeline
	{
	public:
		virtual ~Pipeline() = default;

		virtual void build(Device& device) = 0;

		virtual wgpu::BindGroupLayout bindGroupLayout(uint32_t index) const = 0;
	};
}