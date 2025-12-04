#pragma once

#include <vector>
#include <cstdint>
#include <filesystem>
#include <variant>

#include <webgpu/webgpu_cpp.h>

namespace renderer
{
	class Device;

	struct ShaderSource
	{
		std::filesystem::path path;
		std::string entry;
	};

	struct BufferEntryDesc
	{
		wgpu::BufferBindingType type;
		bool isDynamic = false;
	};

	struct TextureEntryDesc
	{
		wgpu::TextureSampleType sampleType; // texture format e.g. float, depth, sint, uint
		wgpu::TextureViewDimension viewDimension = wgpu::TextureViewDimension::e2D;
		bool multisampled = false; // MSAA or not
	};

	// Samplers tell how to read textures
	struct SamplerEntryDesc
	{
		wgpu::SamplerBindingType type;
	};

	using EntryDesc = std::variant<BufferEntryDesc, TextureEntryDesc, SamplerEntryDesc>;

	struct BindGroupLayoutEntry
	{
		uint32_t index = 0;
		wgpu::ShaderStage visibility;
		EntryDesc desc;
	};

	struct BindGroupLayout
	{
		uint32_t group = 0;
		std::vector<BindGroupLayoutEntry> entries;
	};

	struct PipelineLayout
	{
		std::vector<BindGroupLayout> bindGroups;
	};

	struct ComputePipelineDesc
	{
		PipelineLayout layout;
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