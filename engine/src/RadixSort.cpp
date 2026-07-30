#include "engine/RadixSort.hpp"

#include <array>
#include <span>

#include "core/Assert.hpp"
#include "core/Assets.hpp"
#include "graphics/Device.hpp"
#include "graphics/PipelineCache.hpp"
#include "graphics/ShaderLoader.hpp"
#include "engine/DrawContext.hpp"

namespace engine::radix
{

// TODO: rework this whole file and its shaders.

namespace // anonymous
{

constexpr uint32_t SCAN_WORKGROUP_X = 16;
constexpr uint32_t SCAN_WORKGROUP_Y = 16;
constexpr uint32_t SCAN_THREADS_PER_WORKGROUP =
	SCAN_WORKGROUP_X * SCAN_WORKGROUP_Y;
// The scan handles 2 elements per thread.
constexpr uint32_t SCAN_ELEMENTS_PER_WORKGROUP =
	2 * SCAN_THREADS_PER_WORKGROUP;

constexpr uint32_t SORT_WORKGROUP_X = 16;
constexpr uint32_t SORT_WORKGROUP_Y = 16;
constexpr uint32_t SORT_THREADS_PER_WORKGROUP =
	SORT_WORKGROUP_X * SORT_WORKGROUP_Y;
// Histogram and scatter handle 8 elements per thread (a throughput choice,
// unlike the scan's 2 which the pairwise tree dictates).
constexpr uint32_t SORT_ELEMENTS_PER_THREAD = 8;
constexpr uint32_t SORT_ELEMENTS_PER_WORKGROUP =
	SORT_THREADS_PER_WORKGROUP * SORT_ELEMENTS_PER_THREAD;
// Scatter's per-digit thread bitmask: one u32 word per 32 threads.
constexpr uint32_t SORT_MASK_WORDS = SORT_THREADS_PER_WORKGROUP / 32;
// 4-bit digits: 16 buckets per workgroup in blockSums.
constexpr uint32_t SORT_BUCKET_COUNT = 16;

constexpr uint32_t ceil_div(uint32_t value, uint32_t divisor)
{
	return (value + divisor - 1) / divisor;
}

graphics::ComputePipelineKeyDescriptor specialize_reduce_downsweep_pipeline(
	core::Assets<graphics::ShaderLoader>& shaders)
{
	return graphics::ComputePipelineKeyDescriptor{
		.label = "scan_reduce_downsweep",
		.layout = { RadixSortScanBindGroup::LAYOUT },
		.shader = graphics::ShaderModuleKey{
			.shader = shaders.loadPersistent(
				"engine://shaders/sort/radix/scan.wgsl")
		},
		.entryPoint = "reduce_downsweep",
		.constants = {
			wgpu::ConstantEntry{
				.key = "WORKGROUP_SIZE_X",
				.value = SCAN_WORKGROUP_X
			},
			wgpu::ConstantEntry{
				.key = "WORKGROUP_SIZE_Y",
				.value = SCAN_WORKGROUP_Y
			},
			wgpu::ConstantEntry{
				.key = "THREADS_PER_WORKGROUP",
				.value = SCAN_THREADS_PER_WORKGROUP
			},
			wgpu::ConstantEntry{
				.key = "ELEMENTS_PER_WORKGROUP",
				.value = SCAN_ELEMENTS_PER_WORKGROUP
			},
		}
	};
}

graphics::ComputePipelineKeyDescriptor specialize_add_block_sums_pipeline(
	core::Assets<graphics::ShaderLoader>& shaders)
{
	return graphics::ComputePipelineKeyDescriptor{
		.label = "scan_add_block_sums",
		.layout = { RadixSortScanBindGroup::LAYOUT },
		.shader = graphics::ShaderModuleKey{
			.shader = shaders.loadPersistent(
				"engine://shaders/sort/radix/scan.wgsl")
		},
		.entryPoint = "add_block_sums",
		.constants = {
			wgpu::ConstantEntry{
				.key = "WORKGROUP_SIZE_X",
				.value = SCAN_WORKGROUP_X
			},
			wgpu::ConstantEntry{
				.key = "WORKGROUP_SIZE_Y",
				.value = SCAN_WORKGROUP_Y
			},
			wgpu::ConstantEntry{
				.key = "THREADS_PER_WORKGROUP",
				.value = SCAN_THREADS_PER_WORKGROUP
			},
			// Do not set ELEMENTS_PER_WORKGROUP as it is not used.
		}
	};
}

graphics::ComputePipelineKeyDescriptor specialize_histogram_pipeline(
	core::Assets<graphics::ShaderLoader>& shaders, uint32_t currentBit)
{
	const graphics::ShaderModuleKey shaderModule{
		.shader = shaders.loadPersistent(
			"engine://shaders/sort/radix/histogram.wgsl")
	};
	// The digit position is baked per pipeline, one pipeline per 4-bit pass.
	// ELEMENTS_PER_WORKGROUP is passed explicitly rather than derived in-shader:
	// derived override constants are the one place Chrome's Tint and native Dawn
	// could evaluate differently, so pin it to one authoritative CPU value.
	return graphics::ComputePipelineKeyDescriptor{
		.label = "radix_histogram",
		.layout = { RadixSortHistogramBindGroup::LAYOUT },
		.shader = shaderModule,
		.entryPoint = "main",
		.constants = {
			wgpu::ConstantEntry{
				.key = "WORKGROUP_SIZE_X",
				.value = SORT_WORKGROUP_X
			},
			wgpu::ConstantEntry{
				.key = "WORKGROUP_SIZE_Y",
				.value = SORT_WORKGROUP_Y
			},
			wgpu::ConstantEntry{
				.key = "THREADS_PER_WORKGROUP",
				.value = SORT_THREADS_PER_WORKGROUP
			},
			wgpu::ConstantEntry{
				.key = "CURRENT_BIT",
				.value = static_cast<double>(currentBit)
			},
			wgpu::ConstantEntry{
				.key = "ELEMENTS_PER_THREAD",
				.value = SORT_ELEMENTS_PER_THREAD
			},
			wgpu::ConstantEntry{
				.key = "ELEMENTS_PER_WORKGROUP",
				.value = SORT_ELEMENTS_PER_WORKGROUP
			},
		}
	};
}

graphics::ComputePipelineKeyDescriptor specialize_scatter_pipeline(
	core::Assets<graphics::ShaderLoader>& shaders, uint32_t currentBit,
	bool isFirstPass, bool isLastPass)
{
	const graphics::ShaderModuleKey shaderModule{
		.shader = shaders.loadPersistent(
			"engine://shaders/sort/radix/scatter.wgsl")
	};
	// ELEMENTS_PER_WORKGROUP and MASK_WORDS are passed explicitly rather than
	// derived in-shader: derived override constants are the one place Chrome's
	// Tint and native Dawn could evaluate differently, so pin them to one
	// authoritative CPU value.
	// The first pass synthesizes values from GID instead of reading
	// inputValues; the last pass may skip the key write when only values are
	// consumed afterwards.
	return graphics::ComputePipelineKeyDescriptor{
		.label = "radix_scatter",
		.layout = { RadixSortScatterBindGroup::LAYOUT },
		.shader = shaderModule,
		.entryPoint = "main",
		.constants = {
			wgpu::ConstantEntry{
				.key = "WORKGROUP_SIZE_X",
				.value = SORT_WORKGROUP_X
			},
			wgpu::ConstantEntry{
				.key = "WORKGROUP_SIZE_Y",
				.value = SORT_WORKGROUP_Y
			},
			wgpu::ConstantEntry{
				.key = "THREADS_PER_WORKGROUP",
				.value = SORT_THREADS_PER_WORKGROUP
			},
			wgpu::ConstantEntry{
				.key = "CURRENT_BIT",
				.value = static_cast<double>(currentBit)
			},
			wgpu::ConstantEntry{
				.key = "IS_FIRST_PASS",
				.value = isFirstPass ? 1.0 : 0.0
			},
			wgpu::ConstantEntry{
				.key = "IS_LAST_PASS",
				.value = isLastPass ? 1.0 : 0.0
			},
			wgpu::ConstantEntry{
				.key = "ELEMENTS_PER_THREAD",
				.value = SORT_ELEMENTS_PER_THREAD
			},
			wgpu::ConstantEntry{
				.key = "ELEMENTS_PER_WORKGROUP",
				.value = SORT_ELEMENTS_PER_WORKGROUP
			},
			wgpu::ConstantEntry{
				.key = "MASK_WORDS",
				.value = SORT_MASK_WORDS
			},
		}
	};
}

} // anonymous namespace

void prepare_buffers(graphics::Device& device,
	RadixSortResources& resources, uint32_t capacity)
{
	OP_CHECK(capacity > 0 && "Need a non-zero capacity");

	const uint32_t sortWorkgroupCount =
		ceil_div(capacity, SORT_ELEMENTS_PER_WORKGROUP);

	bool reallocated = false;
	reallocated |= resources.keys.reserve(device, capacity);
	reallocated |= resources.values.reserve(device, capacity);
	reallocated |= resources.tmpKeys.reserve(device, capacity);
	reallocated |= resources.tmpValues.reserve(device, capacity);
	reallocated |= resources.blockSums.reserve(device,
		SORT_BUCKET_COUNT * sortWorkgroupCount);
	reallocated |= resources.elementCount.reserve(device, 1);

	// Default to sorting everything; the caller overwrites with the actual
	// count when it knows better (CPU writeBuffer or GPU copyBuffer).
	device.writeBuffer(static_cast<wgpu::Buffer>(resources.elementCount), 0,
		std::as_bytes(std::span{ &capacity, 1 }));

	// Temporary: sort everything until per-frame counts arrive.
	resources.counts.set(RadixSortCountsGpu{
		.workgroupCount = sortWorkgroupCount,
		.elementCount = capacity,
	});
	reallocated |= resources.counts.flush(device);

	resources.workgroupCount = sortWorkgroupCount;

	// Scan levels: level 0 scans the histogram's digit-major blockSums; each
	// deeper level scans the previous level's chunk totals, until one
	// workgroup covers a whole level.
	if (reallocated || resources.scanLevels.empty())
	{
		resources.scanLevels.clear();
		uint32_t levelCount = SORT_BUCKET_COUNT * sortWorkgroupCount;
		while (true)
		{
			RadixSortScanLevel& level =
				resources.scanLevels.emplace_back();
			level.elementCount = levelCount;
			level.workgroupCount =
				ceil_div(levelCount, SCAN_ELEMENTS_PER_WORKGROUP);
			level.blockSums.reserve(device, level.workgroupCount);
			level.counts.set(RadixSortCountsGpu{
				.workgroupCount = level.workgroupCount,
				.elementCount = level.elementCount,
			});
			level.counts.flush(device);

			if (level.workgroupCount <= 1)
			{
				break;
			}
			levelCount = level.workgroupCount;
		}

		resources.areBindGroupsDirty = true;
	}

	resources.capacity = capacity;
}

void prepare_bind_groups(graphics::Device& device,
	graphics::PipelineCache& pipelineCache, RadixSortResources& resources)
{
	if (!resources.areBindGroupsDirty)
	{
		return;
	}
	resources.areBindGroupsDirty = false;

	// The ping-pong parities: A reads keys/values and scatters into the tmp
	// pair, B the reverse. Passes alternate A, B, A, B, ending in keys/values.
	const auto histogramBindGroup = [&](const wgpu::Buffer& input)
	{
		return device.createBindGroup(graphics::BindGroupDescriptor{
			.label = type::label<RadixSortHistogramBindGroup>(),
			.layout = *pipelineCache.load(RadixSortHistogramBindGroup::LAYOUT),
			.entries = std::array{
				graphics::entry::buffer(0, input),
				graphics::entry::buffer(1,
					static_cast<wgpu::Buffer>(resources.blockSums)),
				graphics::entry::buffer(2,
					static_cast<wgpu::Buffer>(resources.counts)),
				graphics::entry::buffer(3,
					static_cast<wgpu::Buffer>(resources.elementCount)),
			},
		});
	};
	resources.histogramBindGroupA =
		{ histogramBindGroup(static_cast<wgpu::Buffer>(resources.keys)) };
	resources.histogramBindGroupB =
		{ histogramBindGroup(static_cast<wgpu::Buffer>(resources.tmpKeys)) };

	const auto scatterBindGroup = [&](const wgpu::Buffer& inputKeys,
		const wgpu::Buffer& outputKeys, const wgpu::Buffer& inputValues,
		const wgpu::Buffer& outputValues)
	{
		return device.createBindGroup(graphics::BindGroupDescriptor{
			.label = type::label<RadixSortScatterBindGroup>(),
			.layout = *pipelineCache.load(RadixSortScatterBindGroup::LAYOUT),
			.entries = std::array{
				graphics::entry::buffer(0, inputKeys),
				graphics::entry::buffer(1, outputKeys),
				graphics::entry::buffer(2,
					static_cast<wgpu::Buffer>(resources.blockSums)),
				graphics::entry::buffer(3, inputValues),
				graphics::entry::buffer(4, outputValues),
				graphics::entry::buffer(5,
					static_cast<wgpu::Buffer>(resources.counts)),
				graphics::entry::buffer(6,
					static_cast<wgpu::Buffer>(resources.elementCount)),
			},
		});
	};
	resources.scatterBindGroupA = { scatterBindGroup(
		static_cast<wgpu::Buffer>(resources.keys),
		static_cast<wgpu::Buffer>(resources.tmpKeys),
		static_cast<wgpu::Buffer>(resources.values),
		static_cast<wgpu::Buffer>(resources.tmpValues)) };
	resources.scatterBindGroupB = { scatterBindGroup(
		static_cast<wgpu::Buffer>(resources.tmpKeys),
		static_cast<wgpu::Buffer>(resources.keys),
		static_cast<wgpu::Buffer>(resources.tmpValues),
		static_cast<wgpu::Buffer>(resources.values)) };

	for (size_t i = 0; i < resources.scanLevels.size(); i++)
	{
		RadixSortScanLevel& level = resources.scanLevels[i];

		level.bindGroup.bindGroup =
			device.createBindGroup(graphics::BindGroupDescriptor{
				.label = type::label<RadixSortScanBindGroup>(),
				.layout = *pipelineCache.load(RadixSortScanBindGroup::LAYOUT),
				.entries = std::array{
					// Chain the levels: level 0 scans the histogram's
					// digit-major counts, each deeper level scans the
					// previous level's chunk totals.
					graphics::entry::buffer(0, i == 0
						? static_cast<wgpu::Buffer>(resources.blockSums)
						: static_cast<wgpu::Buffer>(
							resources.scanLevels[i - 1].blockSums)),
					graphics::entry::buffer(1,
						static_cast<wgpu::Buffer>(level.blockSums)),
					graphics::entry::buffer(2,
						static_cast<wgpu::Buffer>(level.counts)),
				},
			});
	}
}

void sort(DrawContext& draw,
	graphics::PipelineCache& pipelineCache,
	core::Assets<graphics::ShaderLoader>& shaders,
	const RadixSortResources& resources, uint32_t bitCount)
{
	OP_CHECK(resources.capacity > 0 &&
		"RadixSortResources not prepared");
	// 4 bits per pass; an even pass count keeps the ping-pong ending in
	// keys/values.
	OP_CHECK(bitCount % 8 == 0 && bitCount > 0 && bitCount <= 32 &&
		"bitCount must be 8, 16, 24 or 32");

	// One compute pass for the whole sort: all dependent dispatches (histogram
	// -> scan -> scatter, ping-ponging per digit) share it. WebGPU auto-inserts
	// the storage barriers between consecutive dispatches WITHIN a pass. We do
	// this rather than a pass-per-dispatch because Chrome's Dawn mishandles the
	// cross-pass barriers (same class of bug as its compute->indirect hazard) —
	// separate passes left the sort output unsorted in-browser. This intra-pass
	// form is what kishimisu's browser-proven WebGPU radix sort uses.
	wgpu::ComputePassEncoder passEncoder = draw.beginProfiledComputePass({
		.label = "radix_sort",
	});

	// Passes of 4-bit digits, least significant first; each pass counts,
	// scans the counts into offsets, then scatters keys and values to their
	// sorted positions, ping-ponging between the key/value pairs.
	const uint32_t passCount = bitCount / 4;
	for (uint32_t pass = 0; pass < passCount; pass++)
	{
		const uint32_t currentBit = pass * 4;
		const bool even = pass % 2 == 0;

		passEncoder.SetPipeline(*pipelineCache.load(
			specialize_histogram_pipeline(shaders, currentBit)));
		passEncoder.SetBindGroup(0, even
			? resources.histogramBindGroupA
			: resources.histogramBindGroupB);
		passEncoder.DispatchWorkgroups(resources.workgroupCount, 1, 1);

		// Exclusive scan of blockSums in place: digit-major counts become
		// each (digit, block)'s global start offset.
		passEncoder.SetPipeline(*pipelineCache.load(
			specialize_reduce_downsweep_pipeline(shaders)));
		for (const RadixSortScanLevel& scanLevel : resources.scanLevels)
		{
			passEncoder.SetBindGroup(0, scanLevel.bindGroup);
			passEncoder.DispatchWorkgroups(scanLevel.workgroupCount, 1, 1);
		}

		passEncoder.SetPipeline(*pipelineCache.load(
			specialize_add_block_sums_pipeline(shaders)));
		// NOTE: "-- >" is known as the goes-to operator.
		for (size_t i = resources.scanLevels.size() - 1; i-- > 0;)
		{
			const RadixSortScanLevel& scanLevel = resources.scanLevels[i];
			passEncoder.SetBindGroup(0, scanLevel.bindGroup);
			passEncoder.DispatchWorkgroups(scanLevel.workgroupCount, 1, 1);
		}

		// TODO: last pass could skip the key write (isLastPass) once only
		// values are consumed downstream; kept off so the sorted keys can be
		// verified.
		passEncoder.SetPipeline(*pipelineCache.load(
			specialize_scatter_pipeline(shaders, currentBit,
				/*isFirstPass=*/pass == 0, /*isLastPass=*/false)));
		passEncoder.SetBindGroup(0, even
			? resources.scatterBindGroupA
			: resources.scatterBindGroupB);
		passEncoder.DispatchWorkgroups(resources.workgroupCount, 1, 1);
	}

	passEncoder.End();
}

} // namespace engine::radix