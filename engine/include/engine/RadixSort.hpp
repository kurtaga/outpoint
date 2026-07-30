#pragma once

#include <cstdint>
#include <vector>

#include <webgpu/webgpu_cpp.h>

#include "graphics/Descriptors.hpp"
#include "graphics/UninitBuffer.hpp"
#include "graphics/ValueBuffer.hpp"
#include "engine/Type.hpp"

// Forward declarations.
namespace core
{

template <typename AssetLoaderType>
class Assets;

} // namespace core

namespace graphics
{

class CommandEncoder;
class GpuProfiler;
class PipelineCache;
struct ShaderLoader;

} // namespace graphics

namespace engine
{

struct DrawContext;

struct RadixSortCountsGpu
{
	uint32_t workgroupCount = 0;
	uint32_t elementCount = 0;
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
	graphics::UninitBuffer<uint32_t> blockSums{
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

	uint32_t elementCount = 0;
	uint32_t workgroupCount = 0;
};

struct RadixSortResources
{
	graphics::UninitBuffer<uint32_t> keys{
		graphics::UninitBufferDescriptor{
			.label = "radix_sort_keys",
			// CopyDst so the GPU sort self-test can seed known keys via
			// writeBuffer (the real path writes keys from the project compute);
			// CopySrc so the test can read the sorted keys back.
			.usage = wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopyDst |
				wgpu::BufferUsage::CopySrc,
		}
	};
	graphics::UninitBuffer<uint32_t> values{
		graphics::UninitBufferDescriptor{
			.label = "radix_sort_values",
			.usage = wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopySrc,
		}
	};
	graphics::UninitBuffer<uint32_t> tmpKeys{
		graphics::UninitBufferDescriptor{
			.label = "radix_sort_tmp_keys",
		}
	};
	graphics::UninitBuffer<uint32_t> tmpValues{
		graphics::UninitBufferDescriptor{
			.label = "radix_sort_tmp_values",
		}
	};
	graphics::UninitBuffer<uint32_t> blockSums{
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
	graphics::UninitBuffer<uint32_t> elementCount{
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

	uint32_t capacity = 0;
	uint32_t workgroupCount = 0;
};

namespace radix
{

void prepare_buffers(graphics::Device& device,
	RadixSortResources& resources, uint32_t capacity);

void prepare_bind_groups(graphics::Device& device,
	graphics::PipelineCache& pipelineCache, RadixSortResources& resources);

void sort(DrawContext& draw,
	graphics::PipelineCache& pipelineCache,
	core::Assets<graphics::ShaderLoader>& shaders,
	const RadixSortResources& resources,
	uint32_t bitCount = 32);

} // namespace radix

} // namespace engine