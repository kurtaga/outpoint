#pragma once

#include <vector>
#include <cstdint>
#include <filesystem>

#include <webgpu/webgpu_cpp.h>

namespace renderer
{
	class Device;

	struct ShaderSource
	{
		std::filesystem::path path;
		std::string entry;
	};

	struct BindGroupLayoutEntry
	{
		uint32_t index = 0;
		wgpu::ShaderStage visibility;
		wgpu::BufferBindingType type;
		bool isDynamic = false;
	};

	struct BindGroupLayout
	{
		uint32_t group = 0;
		std::vector<BindGroupLayoutEntry> bindGroupLayoutEntries;
	};

	struct Layout
	{
		std::vector<BindGroupLayout> bindGroupLayouts;
	};

	struct ComputePipelineDesc
	{
		Layout layout;
		ShaderSource shader;
	};

	class ComputePipeline
	{
	public:
		ComputePipeline(const ComputePipelineDesc& desc, Device& device);

		// No copies
		ComputePipeline(const ComputePipeline&) = delete;
		ComputePipeline& operator=(const ComputePipeline&) = delete;

		// Allow moves
		ComputePipeline(ComputePipeline&&) = default;
		ComputePipeline& operator=(ComputePipeline&&) = default;

		// Build
		void build(Device& device);

		// Accessors
		wgpu::BindGroupLayout bindGroupLayout(uint32_t index) const;

		// Getters
		const ComputePipelineDesc& desc() const { return desc_; }
		const wgpu::ComputePipeline& handle() const { return pipeline_; }
		const wgpu::PipelineLayout& layout() const { return layout_; }

	private:
		ComputePipelineDesc desc_;

		wgpu::ComputePipeline pipeline_;
		
		wgpu::PipelineLayout layout_;
		std::vector<wgpu::BindGroupLayout> bindGroupLayouts_;
	};
}