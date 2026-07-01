#pragma once

#include <cstdint>
#include <vector>

#include <webgpu/webgpu_cpp.h>

#include "graphics/PipelineCache.hpp"
#include "graphics/UninitBuffer.hpp"

namespace graphics
{
class Device;
class PipelineCache;
class CommandEncoder;
} // namespace graphics

namespace engine
{

class Engine;

// GPU radix sort over u32 key/value pairs. Reusable and caller-agnostic:
// depends only on graphics primitives, knows nothing about who's sorting.
// Ported from kishimisu/WebGPU-Radix-Sort (2-bit LSD, reduce-then-scan).
class RadixSort
{
public:
	// Per-sort-site scratch. The caller owns one set per independent sort
	// (e.g. the gaussian plugin keeps one per view). Grown via reserve().
	struct Buffers
	{
		graphics::UninitBuffer<uint32_t> tmpKeys{ { .label = "radix_tmp_keys" } };
		graphics::UninitBuffer<uint32_t> tmpValues{
			{ .label = "radix_tmp_values" } };
		graphics::UninitBuffer<uint32_t> localPrefixSum{
			{ .label = "radix_local_prefix" } };
		graphics::UninitBuffer<uint32_t> prefixBlockSum{
			{ .label = "radix_prefix_block" } };
		// One block-sum buffer per recursive scan level (count-dependent).
		std::vector<graphics::UninitBuffer<uint32_t>> scanBlockSums;
		uint32_t capacity = 0;
	};

	RadixSort(graphics::ShaderModuleKey histogram, graphics::ShaderModuleKey scan,
		graphics::ShaderModuleKey scatter);

	// Grow scratch to fit `count` elements. Cheap when already large enough.
	void reserve(graphics::Device& device, Buffers& buffers, uint32_t count);

	// Record all passes: sorts `values` by `keys` ascending, in place, for
	// `count` elements. `bitCount` must be a multiple of 4 (so the pass count
	// is even and the result lands back in keys/values).
	void encode(graphics::Device& device, graphics::PipelineCache& cache,
		graphics::CommandEncoder& encoder, Buffers& buffers, wgpu::Buffer keys,
		wgpu::Buffer values, uint32_t count, uint32_t bitCount = 32);

private:
	// Records the recursive prefix-sum chain over `data` (`count` elements).
	void encode_scan(graphics::Device& device, graphics::PipelineCache& cache,
		wgpu::ComputePassEncoder& pass, Buffers& buffers, wgpu::Buffer data,
		uint32_t count, uint32_t level);

	graphics::ShaderModuleKey histogram_;
	graphics::ShaderModuleKey scan_;
	graphics::ShaderModuleKey scatter_;
};

struct RadixSortPlugin
{
	void require(Engine& engine);
	void build(Engine& engine);
};

} // namespace engine
