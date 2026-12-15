#pragma once

#include <array>

#include <webgpu/webgpu_cpp.h>

#include "engine/Type.hpp"
#include "graphics/PipelineCache.hpp"
#include "graphics/CommandEncoder.hpp"

namespace engine
{

class Engine;

struct RadixBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = type::label<RadixBindGroup>(),
		.entries = {
			graphics::layout_entry::storage(0, wgpu::ShaderStage::Compute,
				 /*isReadOnly=*/true),
			graphics::layout_entry::storage(1, wgpu::ShaderStage::Compute,
				 /*isReadOnly=*/true),
			graphics::layout_entry::storage(2, wgpu::ShaderStage::Compute),
			graphics::layout_entry::storage(3, wgpu::ShaderStage::Compute),
			graphics::layout_entry::storage(4, wgpu::ShaderStage::Compute),
		},
	};

	// 2 bind groups, for ping ponging.
	std::array<wgpu::BindGroup, 2> bindGroups;
};

struct RadixResources
{
	// Input.
	wgpu::Buffer keys; // by what values are we sorting
	// Will become output.
	wgpu::Buffer values; // what we are sorting

	// Scratch buffers (for ping-ponging).
	wgpu::Buffer scratchKeys;
	wgpu::Buffer scratchValues;

	RadixBindGroup bindGroup;

	std::uint64_t count = 0;
};

namespace radix
{

RadixResources prepare(const graphics::Device& device,
	graphics::PipelineCache& pipelineCache, const wgpu::Buffer& keys,
	std::uint64_t count);

void sort(graphics::CommandEncoder& encoder,
	graphics::PipelineCache& pipelineCache, const RadixResources& resources);

} // namespace radix

struct RadixSortPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine