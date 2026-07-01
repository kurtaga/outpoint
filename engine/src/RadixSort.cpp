#include "engine/RadixSort.hpp"

#include <array>
#include <cmath>
#include <utility>

#include "core/Assert.hpp"
#include "engine/Assets.hpp"
#include "engine/Engine.hpp"
#include "engine/RenderPlugin.hpp"
#include "graphics/CommandEncoder.hpp"
#include "graphics/Descriptors.hpp"
#include "graphics/Device.hpp"

namespace engine
{
namespace // anonymous
{

// 16x16 = 256 threads per workgroup; the scan processes 2 items per thread.
constexpr uint32_t WORKGROUP_SIZE_X = 16;
constexpr uint32_t WORKGROUP_SIZE_Y = 16;
constexpr uint32_t THREADS_PER_WORKGROUP = WORKGROUP_SIZE_X * WORKGROUP_SIZE_Y;
constexpr uint32_t ITEMS_PER_WORKGROUP = 2 * THREADS_PER_WORKGROUP;

const graphics::BindGroupLayoutDescriptor HISTOGRAM_LAYOUT = {
	.label = "radix_histogram",
	.entries = {
		graphics::layout_entry::storage(0,
			wgpu::ShaderStage::Compute, /*isReadOnly=*/true), // input keys
		graphics::layout_entry::storage(1, wgpu::ShaderStage::Compute), // localPrefix
		graphics::layout_entry::storage(2, wgpu::ShaderStage::Compute), // blockSums
	},
};

const graphics::BindGroupLayoutDescriptor SCAN_LAYOUT = {
	.label = "radix_scan",
	.entries = {
		graphics::layout_entry::storage(0, wgpu::ShaderStage::Compute), // items
		graphics::layout_entry::storage(1, wgpu::ShaderStage::Compute), // blockSums
	},
};

const graphics::BindGroupLayoutDescriptor SCATTER_LAYOUT = {
	.label = "radix_scatter",
	.entries = {
		graphics::layout_entry::storage(0,
			wgpu::ShaderStage::Compute, /*isReadOnly=*/true), // inputKeys
		graphics::layout_entry::storage(1, wgpu::ShaderStage::Compute), // outputKeys
		graphics::layout_entry::storage(2,
			wgpu::ShaderStage::Compute, /*isReadOnly=*/true), // localPrefixSum
		graphics::layout_entry::storage(3,
			wgpu::ShaderStage::Compute, /*isReadOnly=*/true), // prefixBlockSum
		graphics::layout_entry::storage(4,
			wgpu::ShaderStage::Compute, /*isReadOnly=*/true), // inputValues
		graphics::layout_entry::storage(5, wgpu::ShaderStage::Compute), // outputValues
	},
};

struct DispatchSize
{
	uint32_t x = 1;
	uint32_t y = 1;
};

// Fold a linear workgroup count into 2D when it exceeds the per-dimension limit
// (the WebGPU guaranteed minimum is 65535). Shaders reconstruct the linear id.
DispatchSize optimal_dispatch(uint32_t workgroupCount)
{
	if (workgroupCount <= 65535u)
	{
		return { workgroupCount, 1u };
	}

	const uint32_t x =
		static_cast<uint32_t>(std::sqrt(static_cast<double>(workgroupCount)));
	const uint32_t y = (workgroupCount + x - 1u) / x;
	return { x, y };
}

wgpu::ConstantEntry constant(std::string_view key, uint32_t value)
{
	return { .key = key, .value = static_cast<double>(value) };
}

} // namespace anonymous

RadixSort::RadixSort(graphics::ShaderModuleKey histogram,
	graphics::ShaderModuleKey scan, graphics::ShaderModuleKey scatter)
	: histogram_{ std::move(histogram) },
	  scan_{ std::move(scan) },
	  scatter_{ std::move(scatter) }
{
}

void RadixSort::reserve(graphics::Device& device, Buffers& buffers,
	uint32_t count)
{
	const uint32_t workgroupCount = (count + THREADS_PER_WORKGROUP - 1u)
		/ THREADS_PER_WORKGROUP;

	buffers.tmpKeys.reserve(device, count);
	buffers.tmpValues.reserve(device, count);
	buffers.localPrefixSum.reserve(device, count);
	buffers.prefixBlockSum.reserve(device, 4u * workgroupCount);

	// Size one block-sum buffer per recursive scan level over the 4*wgc
	// prefix-block-sum array.
	uint32_t levelCount = 4u * workgroupCount;
	uint32_t level = 0;
	for (;;)
	{
		const uint32_t levelWorkgroups = (levelCount + ITEMS_PER_WORKGROUP - 1u)
			/ ITEMS_PER_WORKGROUP;

		if (level >= buffers.scanBlockSums.size())
		{
			buffers.scanBlockSums.emplace_back(
				graphics::UninitBufferDescriptor{ .label = "radix_scan_block_sum" });
		}
		buffers.scanBlockSums[level].reserve(device, levelWorkgroups);

		if (levelWorkgroups <= 1u)
		{
			break;
		}
		levelCount = levelWorkgroups;
		level++;
	}

	buffers.capacity = count;
}

void RadixSort::encode_scan(graphics::Device& device,
	graphics::PipelineCache& cache, wgpu::ComputePassEncoder& pass,
	Buffers& buffers, wgpu::Buffer data, uint32_t count, uint32_t level)
{
	const uint32_t workgroupCount = (count + ITEMS_PER_WORKGROUP - 1u)
		/ ITEMS_PER_WORKGROUP;
	const DispatchSize dispatch = optimal_dispatch(workgroupCount);
	const wgpu::Buffer blockSums =
		static_cast<wgpu::Buffer>(buffers.scanBlockSums[level]);

	const std::array scanConstants = {
		constant("WORKGROUP_SIZE_X", WORKGROUP_SIZE_X),
		constant("WORKGROUP_SIZE_Y", WORKGROUP_SIZE_Y),
		constant("THREADS_PER_WORKGROUP", THREADS_PER_WORKGROUP),
		constant("ITEMS_PER_WORKGROUP", ITEMS_PER_WORKGROUP),
		constant("ELEMENT_COUNT", count),
	};

	const wgpu::BindGroup bindGroup = device.createBindGroup(
		graphics::BindGroupDescriptor{
			.label = "radix_scan",
			.layout = *cache.load(SCAN_LAYOUT),
			.entries = std::array{
				graphics::entry::buffer(0, data),
				graphics::entry::buffer(1, blockSums),
			},
		});

	const wgpu::ComputePipeline scanPipeline =
		*cache.load(graphics::ComputePipelineKeyDescriptor{
			.label = "radix_scan_reduce_downsweep",
			.layout = { SCAN_LAYOUT },
			.shader = scan_,
			.entryPoint = "reduce_downsweep",
			.constants = { scanConstants.begin(), scanConstants.end() },
		});

	pass.SetPipeline(scanPipeline);
	pass.SetBindGroup(0, bindGroup);
	pass.DispatchWorkgroups(dispatch.x, dispatch.y, 1);

	if (workgroupCount <= 1u)
	{
		return;
	}

	// Scan the block sums, then fold them back into this level's items.
	encode_scan(device, cache, pass, buffers, blockSums, workgroupCount,
		level + 1u);

	const wgpu::ComputePipeline addPipeline =
		*cache.load(graphics::ComputePipelineKeyDescriptor{
			.label = "radix_scan_add_block_sums",
			.layout = { SCAN_LAYOUT },
			.shader = scan_,
			.entryPoint = "add_block_sums",
			.constants = { scanConstants.begin(), scanConstants.end() },
		});

	pass.SetPipeline(addPipeline);
	pass.SetBindGroup(0, bindGroup);
	pass.DispatchWorkgroups(dispatch.x, dispatch.y, 1);
}

void RadixSort::encode(graphics::Device& device, graphics::PipelineCache& cache,
	graphics::CommandEncoder& encoder, Buffers& buffers, wgpu::Buffer keys,
	wgpu::Buffer values, uint32_t count, uint32_t bitCount)
{
	OP_CHECK(bitCount % 4u == 0u);
	if (count == 0u)
	{
		return;
	}

	const uint32_t workgroupCount = (count + THREADS_PER_WORKGROUP - 1u)
		/ THREADS_PER_WORKGROUP;
	const DispatchSize dispatch = optimal_dispatch(workgroupCount);

	const wgpu::Buffer localPrefixSum =
		static_cast<wgpu::Buffer>(buffers.localPrefixSum);
	const wgpu::Buffer prefixBlockSum =
		static_cast<wgpu::Buffer>(buffers.prefixBlockSum);
	const wgpu::Buffer tmpKeys = static_cast<wgpu::Buffer>(buffers.tmpKeys);
	const wgpu::Buffer tmpValues = static_cast<wgpu::Buffer>(buffers.tmpValues);

	wgpu::ComputePassEncoder pass = encoder.beginComputePass(graphics::ComputePassDescriptor{
		.label = "radix_sort",
	});

	for (uint32_t bit = 0; bit < bitCount; bit += 2u)
	{
		// Ping-pong: even 2-bit passes read the caller's buffers into tmp,
		// odd passes read tmp back into the caller's buffers. bitCount % 4 == 0
		// means an even number of passes, so the result ends in keys/values.
		const bool even = (bit % 4u == 0u);
		const wgpu::Buffer inKeys = even ? keys : tmpKeys;
		const wgpu::Buffer outKeys = even ? tmpKeys : keys;
		const wgpu::Buffer inValues = even ? values : tmpValues;
		const wgpu::Buffer outValues = even ? tmpValues : values;

		const std::array passConstants = {
			constant("WORKGROUP_SIZE_X", WORKGROUP_SIZE_X),
			constant("WORKGROUP_SIZE_Y", WORKGROUP_SIZE_Y),
			constant("WORKGROUP_COUNT", workgroupCount),
			constant("THREADS_PER_WORKGROUP", THREADS_PER_WORKGROUP),
			constant("ELEMENT_COUNT", count),
			constant("CURRENT_BIT", bit),
		};

		// Histogram + local prefix sums.
		const wgpu::BindGroup histogramBindGroup = device.createBindGroup(
			graphics::BindGroupDescriptor{
				.label = "radix_histogram",
				.layout = *cache.load(HISTOGRAM_LAYOUT),
				.entries = std::array{
					graphics::entry::buffer(0, inKeys),
					graphics::entry::buffer(1, localPrefixSum),
					graphics::entry::buffer(2, prefixBlockSum),
				},
			});

		const wgpu::ComputePipeline histogramPipeline =
			*cache.load(graphics::ComputePipelineKeyDescriptor{
				.label = "radix_histogram",
				.layout = { HISTOGRAM_LAYOUT },
				.shader = histogram_,
				.entryPoint = "radix_sort",
				.constants = { passConstants.begin(), passConstants.end() },
			});

		pass.SetPipeline(histogramPipeline);
		pass.SetBindGroup(0, histogramBindGroup);
		pass.DispatchWorkgroups(dispatch.x, dispatch.y, 1);

		// Exclusive scan of the per-(bucket, workgroup) block sums.
		encode_scan(device, cache, pass, buffers, prefixBlockSum,
			4u * workgroupCount, 0);

		// Scatter keys+values to their sorted slots.
		const wgpu::BindGroup scatterBindGroup = device.createBindGroup(
			graphics::BindGroupDescriptor{
				.label = "radix_scatter",
				.layout = *cache.load(SCATTER_LAYOUT),
				.entries = std::array{
					graphics::entry::buffer(0, inKeys),
					graphics::entry::buffer(1, outKeys),
					graphics::entry::buffer(2, localPrefixSum),
					graphics::entry::buffer(3, prefixBlockSum),
					graphics::entry::buffer(4, inValues),
					graphics::entry::buffer(5, outValues),
				},
			});

		const wgpu::ComputePipeline scatterPipeline =
			*cache.load(graphics::ComputePipelineKeyDescriptor{
				.label = "radix_scatter",
				.layout = { SCATTER_LAYOUT },
				.shader = scatter_,
				.entryPoint = "radix_sort_reorder",
				.constants = { passConstants.begin(), passConstants.end() },
			});

		pass.SetPipeline(scatterPipeline);
		pass.SetBindGroup(0, scatterBindGroup);
		pass.DispatchWorkgroups(dispatch.x, dispatch.y, 1);
	}

	pass.End();
}

void RadixSortPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(RadixSortPlugin, RenderPlugin);
}

void RadixSortPlugin::build(Engine& engine)
{
	auto& ctx = engine.registry<Render>().ctx();
	auto& assets = ctx.get<Assets<ShaderModuleKeyLoader>>();

	ctx.emplace<RadixSort>(
		*assets.loadPersistent("assets/shaders/radix_sort/radix_sort.wgsl"),
		*assets.loadPersistent("assets/shaders/radix_sort/prefix_sum.wgsl"),
		*assets.loadPersistent(
			"assets/shaders/radix_sort/radix_sort_reorder.wgsl"));
}

} // namespace engine
