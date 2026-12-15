#pragma once

#include <cstdint>
#include <vector>

#include <webgpu/webgpu_cpp.h>
#include <entt/entt.hpp>

#include "graphics/Descriptors.hpp"
#include "graphics/UninitBuffer.hpp"
#include "graphics/ValueBuffer.hpp"
#include "engine/Type.hpp"

// Forward declarations.
namespace graphics
{

class CommandEncoder;
class PipelineCache;

} // namespace graphics

namespace engine
{

struct RadixSortCountsGpu
{
	std::uint32_t workgroupCount = 0;
	std::uint32_t elementCount = 0;
};

// TODO: think about making a macro for this repetitive bind group structs.
struct RadixSortScanBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = type::label<RadixSortScanBindGroup>(),
		.entries = {
			graphics::layout_entry::storage(0, wgpu::ShaderStage::Compute),
			graphics::layout_entry::storage(1, wgpu::ShaderStage::Compute),
			graphics::layout_entry::uniform(2, wgpu::ShaderStage::Compute,
				sizeof(RadixSortCountsGpu)),
		}
	};

	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
};

struct RadixSortHistogramBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = type::label<RadixSortHistogramBindGroup>(),
		.entries = {
			graphics::layout_entry::storage(0, wgpu::ShaderStage::Compute,
				/*isReadOnly=*/true),
			graphics::layout_entry::storage(1, wgpu::ShaderStage::Compute),
			graphics::layout_entry::uniform(2, wgpu::ShaderStage::Compute,
				sizeof(RadixSortCountsGpu)),
			graphics::layout_entry::storage(3, wgpu::ShaderStage::Compute,
				/*isReadOnly=*/true),
		}
	};

	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
};

struct RadixSortScatterBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = type::label<RadixSortScatterBindGroup>(),
		.entries = {
			graphics::layout_entry::storage(0, wgpu::ShaderStage::Compute,
				/*isReadOnly=*/true),
			graphics::layout_entry::storage(1, wgpu::ShaderStage::Compute),
			graphics::layout_entry::storage(2, wgpu::ShaderStage::Compute,
				/*isReadOnly=*/true),
			graphics::layout_entry::storage(3, wgpu::ShaderStage::Compute,
				/*isReadOnly=*/true),
			graphics::layout_entry::storage(4, wgpu::ShaderStage::Compute),
			graphics::layout_entry::uniform(5, wgpu::ShaderStage::Compute,
				sizeof(RadixSortCountsGpu)),
			graphics::layout_entry::storage(6, wgpu::ShaderStage::Compute,
				/*isReadOnly=*/true),
		}
	};

	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
};

struct RadixSortScanLevel
{
	graphics::UninitBuffer<std::uint32_t> blockSums{
		graphics::UninitBufferDescriptor{
			.label = "radix_scan_block_sums",
			.usage = wgpu::BufferUsage::Storage |
				wgpu::BufferUsage::CopySrc,
		}
	};
	graphics::ValueBuffer<RadixSortCountsGpu> counts{
		graphics::ValueBufferDescriptor{
			.label = "radix_scan_counts",
		}
	};
	RadixSortScanBindGroup bindGroup;

	std::uint32_t elementCount = 0;
	std::uint32_t workgroupCount = 0;
};

struct RadixSortResources
{
	graphics::UninitBuffer<std::uint32_t> keys{
		graphics::UninitBufferDescriptor{
			.label = "radix_sort_keys",
			// Copy usages let a test upload keys from the CPU and read them
			// back (examples/sorting_test); splats write keys on the GPU.
			.usage = wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopyDst |
				wgpu::BufferUsage::CopySrc,
		}
	};
	graphics::UninitBuffer<std::uint32_t> values{
		graphics::UninitBufferDescriptor{
			.label = "radix_sort_values",
			.usage = wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopySrc,
		}
	};
	graphics::UninitBuffer<std::uint32_t> tmpKeys{
		graphics::UninitBufferDescriptor{
			.label = "radix_sort_tmp_keys",
		}
	};
	graphics::UninitBuffer<std::uint32_t> tmpValues{
		graphics::UninitBufferDescriptor{
			.label = "radix_sort_tmp_values",
		}
	};
	graphics::UninitBuffer<std::uint32_t> blockSums{
		graphics::UninitBufferDescriptor{
			.label = "radix_sort_block_sums",
			.usage = wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopySrc,
		}
	};
	graphics::ValueBuffer<RadixSortCountsGpu> counts{
		graphics::ValueBufferDescriptor{
			.label = "radix_sort_counts",
		}
	};
	graphics::UninitBuffer<std::uint32_t> elementCount{
		graphics::UninitBufferDescriptor{
			.label = "radix_sort_element_count",
			.usage = wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopyDst,
		}
	};

	RadixSortHistogramBindGroup histogramBindGroupA;
	RadixSortHistogramBindGroup histogramBindGroupB;
	RadixSortScatterBindGroup scatterBindGroupA;
	RadixSortScatterBindGroup scatterBindGroupB;

	std::vector<RadixSortScanLevel> scanLevels;

	bool areBindGroupsDirty = false;

	std::uint32_t capacity = 0;
	std::uint32_t workgroupCount = 0;
};

namespace radix
{

// Actually loads the shader sources only once (due to Assets::loadPersistent).
void load_shader_sources(entt::registry& registry);

void prepare_buffers(graphics::Device& device,
	RadixSortResources& resources, std::uint32_t capacity);

void prepare_bind_groups(graphics::Device& device,
	graphics::PipelineCache& pipelineCache, RadixSortResources& resources);

void sort(graphics::CommandEncoder& encoder,
	graphics::PipelineCache& pipelineCache,
	const RadixSortResources& resources,
	std::uint32_t bitCount = 32);

} // namespace radix

} // namespace engine