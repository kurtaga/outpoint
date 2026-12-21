#pragma once

#include <array>
#include <limits>

#include <webgpu/webgpu_cpp.h>

#include "engine/ScanPlugin.hpp"
#include "graphics/BindGroup.hpp"
#include "graphics/CommandEncoder.hpp"
#include "graphics/PipelineCache.hpp"
#include "graphics/UninitBuffer.hpp"
#include "graphics/ValueBuffer.hpp"

namespace engine
{

class Engine;

struct RadixSortParametersGpu
{
	// Configurable key count prevents always sorting the whole keys buffer
	// (key count is lower than buffer's capacity).
	std::uint32_t keyCount = 0;
};

struct RadixSortResources
{
	// Input (by what values are we sorting).
	graphics::UninitBuffer<std::uint32_t> keys{
		graphics::UninitBufferDescriptor{
			.label = "radix_sort_keys",
			.usage = wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopyDst |
				wgpu::BufferUsage::CopySrc,
		},
	};
	// Will become output (what we are sorting).
	graphics::UninitBuffer<std::uint32_t> values{
		graphics::UninitBufferDescriptor{
			.label = "radix_sort_values",
			.usage = wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopyDst |
				wgpu::BufferUsage::CopySrc,
		},
	};

	// Scratch buffers (for ping-ponging).
	graphics::UninitBuffer<std::uint32_t> scratchKeys{
		graphics::UninitBufferDescriptor{
			.label = "radix_sort_scratch_keys",
			.usage = wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopyDst |
				wgpu::BufferUsage::CopySrc,
		},
	};
	graphics::UninitBuffer<std::uint32_t> scratchValues{
		graphics::UninitBufferDescriptor{
			.label = "radix_sort_scratch_values",
			.usage = wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopyDst |
				wgpu::BufferUsage::CopySrc,
		},
	};

	ScanResources histograms;

	graphics::ValueBuffer<RadixSortParametersGpu> parameters{
		graphics::ValueBufferDescriptor{.label = "radix_sort_parameters"},
	};

	// 2 bind groups, for ping-ponging between passes.
	std::array<graphics::BindGroup, 2> pingPongBindGroups;
};

namespace radix
{

bool prepare(graphics::Device& device, graphics::PipelineCache& pipelineCache,
	RadixSortResources& resources, std::uint32_t capacity);

// NOTE: indirect dispatch is expensive, especially in browsers,
// due to validation dispatches.
// TODO: research this further.
// This is why we dispatch by the capacity value and then early exit.
// Below are two functions, which help determine when to early exit.

// Write key count from the CPU memory.
void write_key_count(const graphics::Device& device,
	RadixSortResources& resources, std::uint32_t keyCount);

// Copy key count from the GPU memory (conceptually sort of
// similar to indirect dispatch).
void copy_key_count(graphics::CommandEncoder& encoder,
	const RadixSortResources& resources, const wgpu::Buffer& source,
	std::uint64_t sourceOffset);

void sort(graphics::CommandEncoder& encoder,
	graphics::PipelineCache& pipelineCache, const RadixSortResources& resources,
	std::uint32_t keyBits = std::numeric_limits<std::uint32_t>::digits);

} // namespace radix

struct RadixSortPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine
