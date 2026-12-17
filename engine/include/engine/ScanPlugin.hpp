#pragma once

#include <array>
#include <cstdint>

#include <webgpu/webgpu_cpp.h>

#include "engine/Type.hpp"
#include "graphics/PipelineCache.hpp"
#include "graphics/CommandEncoder.hpp"
#include "graphics/UninitBuffer.hpp"

namespace engine
{

class Engine;

struct ScanBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = type::label<ScanBindGroup>(),
		.entries = {
			graphics::layout_entry::storage(0, wgpu::ShaderStage::Compute),
			graphics::layout_entry::storage(1, wgpu::ShaderStage::Compute),
		},
	};

	std::array<wgpu::BindGroup, 2> levels;
};

struct ScanResources
{
	graphics::UninitBuffer<std::uint32_t> items{
		graphics::UninitBufferDescriptor{ .label = "scan_items" } };
	graphics::UninitBuffer<std::uint32_t> workgroupAggregates{
		graphics::UninitBufferDescriptor{
			.label = "scan_workgroup_aggregates",
		}
	};
	// Aggregate of all items (the final sum of everything).
	graphics::UninitBuffer<std::uint32_t> aggregate{
		graphics::UninitBufferDescriptor{ .label = "scan_aggregate" } };

	ScanBindGroup bindGroup;
};

namespace scan
{

bool prepare(graphics::Device& device,
	graphics::PipelineCache& pipelineCache, ScanResources& resources,
	std::uint32_t capacity);

void exclusive_prefix_sum(graphics::ComputePass& pass,
	graphics::PipelineCache& pipelineCache, const ScanResources& resources);

// TODO: do more scan algorithms (inclusive sum, max, min, ...).
// Probably use shader preprocessor definitions or overrides in WGSL for this.

} // namespace scan

struct ScanPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine
