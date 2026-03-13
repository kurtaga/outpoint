#include "renderer/detail/BufferPage.hpp"

#include <algorithm>
#include <cassert>

namespace renderer
{

namespace // anonymous
{

uint64_t round_up_to_multiple(uint64_t value, uint64_t multiple)
{
	if (multiple == 0)
	{
		return value;
	}

	// Arithmetic version (slower).
	// ((offset + align - 1) / align) * align;

	// Bitmask version (faster).
	return (value + (multiple - 1)) & ~(multiple - 1);
}

} // anonymous namespace

BufferPage::BufferPage(Buffer buffer)
	: buffer_(std::move(buffer)), capacityBytes_(buffer_.size())
	, usedBytes_(0), largestFreeRangeBytes_(buffer_.size())
{
	freeRanges_.push_back(BufferRange{ 0, capacityBytes_ });
}

std::optional<BufferSegment> BufferPage::allocate(uint64_t sizeBytes, uint64_t alignmentBytes)
{
	if (sizeBytes == 0 || sizeBytes > largestFreeRangeBytes_)
	{
		return std::nullopt;
	}

	std::optional<size_t> rangeIndex = findFreeRangeIndex(sizeBytes, alignmentBytes);
	if (!rangeIndex)
	{
		return std::nullopt;
	}

	BufferRange& range = freeRanges_[*rangeIndex];
	uint64_t originalRangeSize = range.sizeBytes;

	uint64_t rangeStart = range.offsetBytes;
	uint64_t rangeEnd = range.offsetBytes + range.sizeBytes;

	uint64_t alignedOffset = alignOffset(rangeStart, alignmentBytes);
	uint64_t padding = alignedOffset - rangeStart;

	// Regions: [leftGap][segment][rightGap]
	uint64_t leftGapSize = padding;
	uint64_t rightGapStart = alignedOffset + sizeBytes;
	uint64_t rightGapSize = rangeEnd - rightGapStart;

	if (leftGapSize > 0 && rightGapSize > 0)
	{
		// Split into two free ranges.
		range.sizeBytes = leftGapSize;

		BufferRange rightGap{ rightGapStart, rightGapSize };
		freeRanges_.insert(freeRanges_.begin() + *rangeIndex + 1, rightGap);
	}
	else if (leftGapSize > 0)
	{
		// Only left gap remains.
		range.sizeBytes = leftGapSize;
	}
	else if (rightGapSize > 0)
	{
		// Only right gap remains.
		range.offsetBytes = rightGapStart;
		range.sizeBytes = rightGapSize;
	}
	else
	{
		// Perfect fit, remove range entirely.
		freeRanges_.erase(freeRanges_.begin() + *rangeIndex);
	}

	usedBytes_ += sizeBytes;

	// Only rescan if we split what might have been the largest range.
	if (originalRangeSize == largestFreeRangeBytes_)
		updateLargestFreeRange();

	return BufferSegment{ this, alignedOffset, sizeBytes };
}

void BufferPage::free(const BufferSegment& segment)
{
	assert(segment.isValid() && "Attempting to free an invalid segment.");

	assert(segment.page == this && "Segment does not belong to this page.");

	if (!segment.isValid() || segment.page != this)
	{
		return;
	}

	BufferRange freed{ segment.offsetBytes, segment.sizeBytes };

	// Find insertion point to maintain sorted order.
	auto it = std::lower_bound(freeRanges_.begin(),	freeRanges_.end(), freed.offsetBytes,
		[](const BufferRange& range, uint64_t offsetBytes)
		{
			return range.offsetBytes < offsetBytes;
		}
	);

	it = freeRanges_.insert(it, freed);

	// Try to merge with previous range.
	if (it != freeRanges_.begin())
	{
		auto prev = std::prev(it);
		if (prev->offsetBytes + prev->sizeBytes == it->offsetBytes)
		{
			prev->sizeBytes += it->sizeBytes;
			it = freeRanges_.erase(it);
			it = prev;
		}
	}

	// Try to merge with next range.
	auto next = std::next(it);
	if (next != freeRanges_.end())
	{
		if (it->offsetBytes + it->sizeBytes == next->offsetBytes)
		{
			it->sizeBytes += next->sizeBytes;
			freeRanges_.erase(next);
		}
	}

	usedBytes_ -= segment.sizeBytes;
	largestFreeRangeBytes_ = std::max(largestFreeRangeBytes_, it->sizeBytes);
}


bool BufferPage::fits(uint64_t sizeBytes, uint64_t alignmentBytes) const noexcept
{
	return findFreeRangeIndex(sizeBytes, alignmentBytes).has_value();
}

#if OP_RENDERER_ENABLE_METRICS
BufferPageMetrics BufferPage::metrics() const
{
	BufferPageMetrics metrics;

	metrics.capacityBytes = capacityBytes_;
	metrics.usedBytes = usedBytes_;
	metrics.utilization = utilization();
	metrics.largestFreeRangeBytes = largestFreeRangeBytes();
	metrics.fragmentation = fragmentation();
	metrics.freeRanges = freeRanges_;

	return metrics;
}
#endif

bool BufferPage::empty() const noexcept
{
	return freeRanges_.size() == 1 && freeRanges_[0].offsetBytes == 0
		&& freeRanges_[0].sizeBytes == capacityBytes_;
}

uint64_t BufferPage::capacityBytes() const
{
	return capacityBytes_;
}

uint64_t BufferPage::usedBytes() const
{
	return usedBytes_;
}

uint64_t BufferPage::freeBytes() const
{
	return capacityBytes_ - usedBytes_;
}

float BufferPage::utilization() const
{
	if (capacityBytes_ == 0)
	{
		return 0.0f;
	}

	return static_cast<float>(usedBytes_) / static_cast<float>(capacityBytes_);
}

uint64_t BufferPage::largestFreeRangeBytes() const noexcept
{
	return largestFreeRangeBytes_;
}

void BufferPage::updateLargestFreeRange() noexcept
{
	largestFreeRangeBytes_ = 0;
	for (const BufferRange& range : freeRanges_)
	{
		largestFreeRangeBytes_ = std::max(largestFreeRangeBytes_, range.sizeBytes);
	}
}

float BufferPage::fragmentation() const noexcept
{
	uint64_t free = freeBytes();

	if (free == 0)
	{
		return 0.0f;
	}

	uint64_t largest = largestFreeRangeBytes();

	return 1.0f - static_cast<float>(largest) / static_cast<float>(free);
}

uint64_t BufferPage::alignOffset(uint64_t offsetBytes, uint64_t alignmentBytes) noexcept
{
	return round_up_to_multiple(offsetBytes, alignmentBytes);
}

std::optional<size_t> BufferPage::findFreeRangeIndex(uint64_t sizeBytes,
	uint64_t alignmentBytes) const noexcept
{
	for (size_t i = 0; i < freeRanges_.size(); i++)
	{
		const BufferRange& range = freeRanges_[i];

		uint64_t alignedOffset = alignOffset(range.offsetBytes, alignmentBytes);
		uint64_t padding = alignedOffset - range.offsetBytes;

		if (range.sizeBytes >= padding + sizeBytes)
		{
			return i;
		}
	}

	return std::nullopt;
}

} // namespace renderer
