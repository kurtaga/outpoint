#include "renderer/detail/BufferArena.hpp"

#include <algorithm>

#include "renderer/Device.hpp"

namespace renderer
{

BufferArena::BufferArena(Device& device, BufferArenaConfig config)
	: device_(device), config_(config)
{
}

std::optional<BufferSegment> BufferArena::allocate(wgpu::BufferUsage usage, uint64_t sizeBytes)
{
	BufferPool& pool = getOrCreatePool(usage);
	uint64_t alignment = alignmentForUsage(usage);

	// Try to allocate from existing pages.
	std::optional<BufferSegment> segment = pool.allocate(sizeBytes, alignment);
	if (segment.has_value())
	{
		return segment;
	}

	// Need a new page.
	// Size is at least minPageSizeBytes, but larger if needed.
	uint64_t newPageSizeBytes = std::max(config_.minPageSizeBytes, sizeBytes);

	// Check if we have space for a new page.
	if (capacityBytes_ + newPageSizeBytes > config_.maxCapacityBytes)
	{
		return std::nullopt; // no space
	}

	// Create a new page.
	Buffer buffer = device_.createBuffer({ newPageSizeBytes, usage, false, "BufferArenaPage" });
	pool.addPage(std::move(buffer));
	capacityBytes_ += newPageSizeBytes;

	// Allocation should succeed now.
	return pool.allocate(sizeBytes, alignment);
}

void BufferArena::free(const BufferSegment& segment)
{
	if (!segment.isValid())
	{
		return;
	}

	segment.page->free(segment);
}

uint64_t BufferArena::reclaim()
{
	uint64_t reclaimedBytes = 0;

	for (auto& [usage, pool] : pools_)
	{
		reclaimedBytes += pool.reclaim();
	}

	capacityBytes_ -= reclaimedBytes;

	return reclaimedBytes;
}

#if RENDERER_ENABLE_METRICS
BufferArenaMetrics BufferArena::metrics() const
{
	BufferArenaMetrics metrics;

	metrics.maxCapacityBytes = config_.maxCapacityBytes;
	metrics.capacityBytes = capacityBytes_;
	metrics.usedBytes = usedBytes();
	metrics.utilization = utilization();
	metrics.poolCount = pools_.size();

	metrics.pools.reserve(pools_.size());
	for (const auto& [usage, pool] : pools_)
	{
		metrics.pools.push_back(pool.metrics());
	}

	return metrics;
}
#endif

uint64_t BufferArena::usedBytes() const
{
	uint64_t total = 0;

	for (const auto& [usage, pool] : pools_)
	{
		total += pool.usedBytes();
	}

	return total;
}

uint64_t BufferArena::freeBytes() const
{
	return capacityBytes() - usedBytes();
}

float BufferArena::utilization() const
{
	uint64_t capacity = capacityBytes();

	if (capacity == 0)
	{
		return 0.0f;
	}

	return static_cast<float>(usedBytes()) / static_cast<float>(capacity);
}

BufferPool& BufferArena::getOrCreatePool(wgpu::BufferUsage usage)
{
	auto [it, inserted] = pools_.try_emplace(usage);

	return it->second;
}

uint64_t BufferArena::alignmentForUsage(wgpu::BufferUsage usage) const noexcept
{
	if ((usage & wgpu::BufferUsage::Uniform) != 0)
	{
		return config_.uniformOffsetAlignmentBytes;
	}
	if ((usage & wgpu::BufferUsage::Storage) != 0)
	{
		return config_.storageOffsetAlignmentBytes;
	}
	return 4; // basic alignment for vertex/index
}

} // namespace renderer
