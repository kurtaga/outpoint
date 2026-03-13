#include "renderer/detail/BufferPool.hpp"

#include <algorithm>

namespace renderer
{

void BufferPool::addPage(Buffer buffer)
{
	pages_.push_back(std::make_unique<BufferPage>(std::move(buffer)));
}

std::optional<BufferSegment> BufferPool::allocate(uint64_t sizeBytes, uint64_t alignmentBytes)
{
	// Search newest page first — most likely to have free space.
	for (auto it = pages_.rbegin(); it != pages_.rend(); ++it)
	{
		std::optional<BufferSegment> segment = (*it)->allocate(sizeBytes, alignmentBytes);

		if (segment.has_value())
		{
			return segment;
		}
	}

	return std::nullopt;
}

uint64_t BufferPool::reclaim()
{
	uint64_t reclaimedBytes = 0;

	auto it = pages_.begin();
	while (it != pages_.end())
	{
		if ((*it)->empty())
		{
			reclaimedBytes += (*it)->capacityBytes();
			it = pages_.erase(it);
		}
		else
		{
			it++;
		}
	}

	return reclaimedBytes;
}

#if OP_RENDERER_ENABLE_METRICS
BufferPoolMetrics BufferPool::metrics() const
{
	BufferPoolMetrics metrics;

	metrics.pageCount = pages_.size();
	metrics.capacityBytes = capacityBytes();
	metrics.usedBytes = usedBytes();
	metrics.utilization = utilization();
	metrics.largestFreeRangeBytes = largestFreeRangeBytes();
	metrics.averageFragmentation = averageFragmentation();
	metrics.maxFragmentation = maxFragmentation();

	metrics.pages.reserve(pages_.size());
	for (const std::unique_ptr<BufferPage>& page : pages_)
	{
		metrics.pages.push_back(page->metrics());
	}

	return metrics;
}
#endif

uint64_t BufferPool::capacityBytes() const
{
	uint64_t total = 0;

	for (const std::unique_ptr<BufferPage>& page : pages_)
	{
		total += page->capacityBytes();
	}

	return total;
}

uint64_t BufferPool::usedBytes() const
{
	uint64_t total = 0;

	for (const std::unique_ptr<BufferPage>& page : pages_)
	{
		total += page->usedBytes();
	}

	return total;
}

uint64_t BufferPool::freeBytes() const
{
	return capacityBytes() - usedBytes();
}

float BufferPool::utilization() const
{
	uint64_t capacity = capacityBytes();

	if (capacity == 0)
	{
		return 0.0f;
	}

	return static_cast<float>(usedBytes()) / static_cast<float>(capacity);
}

uint64_t BufferPool::largestFreeRangeBytes() const noexcept
{
	uint64_t largest = 0;

	for (const std::unique_ptr<BufferPage>& page : pages_)
	{
		largest = std::max(largest, page->largestFreeRangeBytes());
	}

	return largest;
}

float BufferPool::averageFragmentation() const noexcept
{
	if (pages_.empty())
	{
		return 0.0f;
	}

	float total = 0.0f;

	for (const std::unique_ptr<BufferPage>& page : pages_)
	{
		total += page->fragmentation();
	}

	return total / static_cast<float>(pages_.size());
}

float BufferPool::maxFragmentation() const noexcept
{
	float maxFrag = 0.0f;

	for (const std::unique_ptr<BufferPage>& page : pages_)
	{
		maxFrag = std::max(maxFrag, page->fragmentation());
	}

	return maxFrag;
}

} // namespace renderer
