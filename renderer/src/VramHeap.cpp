#include "renderer/VramHeap.hpp"

#include "renderer/Buffer.hpp"
#include "renderer/Allocator.hpp"

namespace renderer
{
	VramPage::VramPage(Allocator& allocator, size_t index, BufferUsage usage, uint64_t pageSize)
		: allocator_(allocator), pageIndex_(index), pageUsage_(usage), pageSize_(pageSize),
		buffer_(allocator.createBuffer({ pageSize, usage }))
	{
		freeRanges_.push_back(VramRange{ 0, pageSize });
	}

	std::optional<VramSegment> VramPage::allocate(uint64_t size, uint64_t alignment)
	{
		// Iterators are not neccessarry when working with vectors, especially
		// when you are modifying them (due to possible reallocation, which invalidates
		// them).
		for (size_t i = 0; i < freeRanges_.size(); i++)
		{
			VramRange& range = freeRanges_[i];

			uint64_t rangeStart = range.offset;
			uint64_t rangeEnd = range.offset + range.size;

			uint64_t alignedOffset = alignment != 0
				? core::round_up_to_multiple(range.offset, alignment) // align to next multiple of alignment
				: rangeStart; // no alignment

			uint64_t segmentStart = alignedOffset;
			uint64_t segmentEnd = alignedOffset + size;

			// Check if fits
			if (segmentEnd > rangeEnd)
			{
				continue; // free range to small to allocate
			}

			// Free range big enough to allocate

			const bool hasLeftGap = (segmentStart > rangeStart);
			const bool hasRightGap = (segmentEnd < rangeEnd);

			if (hasLeftGap && hasRightGap)
			{
				// Split into two free ranges
				uint64_t leftSize = segmentStart - rangeStart;
				uint64_t rightSize = rangeEnd - segmentEnd;

				range.offset = rangeStart; // redundant, already equals
				range.size = leftSize;

				freeRanges_.insert(freeRanges_.begin() + i + 1, VramRange{ segmentEnd, rightSize });
			}
			else if (hasLeftGap)
			{
				// Only left gap remains
				range.size = segmentStart - rangeStart;
			}
			else if (hasRightGap)
			{
				// Only right gap remains
				range.offset = segmentEnd;
				range.size = rangeEnd - segmentEnd;
			}
			else
			{
				// Perfect fit, remove range entirely
				freeRanges_.erase(freeRanges_.begin() + i);
			}

			return VramSegment{ this, segmentStart, size };
		}

		return std::nullopt;
	}

	void VramPage::free(const VramSegment& segment)
	{
		if (!segment.isValid())
		{
			return;
		}

		VramRange range{ segment.offset, segment.size };

		// NOTE: std::lower_bound finds the first element in a sorted range
		// that is not less than a given value. Only works correctly
		// if the range is already sorted.
		// It returns an iterator pointing to where an element should be
		// inserted to keep the container sorted.
		auto it = std::lower_bound(freeRanges_.begin(), freeRanges_.end(), range.offset,
			[](const VramRange& freeRange, uint64_t offset)
			{
				return freeRange.offset < offset;
			}
		);

		// Insert might cause reallocation and thus always invalidates
		// all previous iterators. It returns the new correct iterator.
		it = freeRanges_.insert(it, range);

		VramRange& current = *it; // "it" points to the newly inserted free range

		// Merge with previous range (if adjacent)
		if (it != freeRanges_.begin())
		{
			auto prevIt = std::prev(it);
			VramRange& prev = *prevIt;

			// Check if previous block ends exactly where this one begins
			if (prev.offset + prev.size == current.offset)
			{
				// Extend previous range to include current
				prev.size += current.size;

				// Remove the current one (it’s now merged)
				it = freeRanges_.erase(it);

				// Continue working from the (now merged) previous range
				it = prevIt;
			}
		}

		// Merge with next range (if adjacent)
		auto nextIt = std::next(it);
		if (nextIt != freeRanges_.end())
		{
			VramRange& next = *nextIt;

			// Check if current range ends exactly where next begins
			if (current.offset + current.size == next.offset)
			{
				// Extend current range to include the next one
				current.size += next.size;

				// Remove the next one
				freeRanges_.erase(nextIt);
			}
		}

		// Invalidate the segment
		//segment.page = nullptr;
		//segment.offset = 0;
		//segment.size = 0;
	}

	bool VramPage::isEmpty() const noexcept
	{
		return freeRanges_.size() == 1
			&& freeRanges_[0].offset == 0
			&& freeRanges_[0].size == pageSize_;
	}

	uint64_t VramPage::totalBytes() const
	{
		return pageSize_;
	}

	uint64_t VramPage::usedBytes() const
	{
		uint64_t freeBytes = 0;

		for (auto& freeRange : freeRanges_)
		{
			freeBytes += freeRange.size;
		}

		return totalBytes() - freeBytes;
	}

	float VramPage::utilization() const
	{
		uint64_t total = totalBytes();

		if (total == 0)
		{
			return 0.0f;
		}

		return static_cast<float>(usedBytes()) / static_cast<float>(total);
	}

	uint64_t VramPage::largestFreeRange() const noexcept
	{
		uint64_t largest = 0;

		for (const auto& freeRange : freeRanges_)
		{
			largest = std::max(largest, freeRange.size);
		}

		return largest;
	}

	float VramPage::fragmentation() const noexcept
	{
		uint64_t totalFree = 0;
		for (const auto& freeRange : freeRanges_)
		{
			totalFree += freeRange.size;
		}

		uint64_t largest = largestFreeRange();

		return (totalFree > 0)
			? 1.f - (float(largest) / float(totalFree))
			: 0.0f;
	}

	VramPageSnapshot VramPage::snapshot() const
	{
		VramPageSnapshot snap;

		snap.pageIndex = index();
		snap.usage = pageUsage_;
		snap.totalBytes = totalBytes();
		snap.usedBytes = usedBytes();
		snap.utilization = utilization();
		snap.largestFreeRange = largestFreeRange();
		snap.fragmentation = fragmentation();
		snap.freeRanges = freeRanges_;

		return snap;
	}

	void VramPool::addPage(uint64_t pageSize)
	{
		size_t pageIndex = pages_.size();
		pages_.emplace_back(std::make_unique<VramPage>(allocator_, pageIndex, poolUsage_, pageSize));
	}

	std::optional<VramSegment> VramPool::allocate(uint64_t size)
	{
		for (std::unique_ptr<VramPage>& page : pages_)
		{
			std::optional<VramSegment> segmentOpt = page->allocate(size);

			if (segmentOpt != std::nullopt)
			{
				return segmentOpt.value();
			}
		}

		return std::nullopt;
	}

	uint64_t VramPool::cleanup()
	{
		uint64_t releasedBytes = 0;

		size_t i = 0;
		while (i < pages_.size())
		{
			if (pages_[i]->isEmpty()) // && i > 0) // keeps atleast one page
			{
				releasedBytes += pages_[i]->totalBytes();

				pages_.erase(pages_.begin() + i);
			}
			else
			{
				i++;
			}
		}

		return releasedBytes;
	}

	uint64_t VramPool::totalBytes() const
	{
		uint64_t total = 0;

		for (const auto& page : pages_)
		{
			total += page->totalBytes();
		}

		return total;
	}

	// Computes total used bytes across all pages
	uint64_t VramPool::usedBytes() const
	{
		uint64_t usedBytes = 0;

		for (const auto& page : pages_)
		{
			usedBytes += page->usedBytes();
		}

		return usedBytes;
	}

	float VramPool::utilization() const
	{
		uint64_t total = totalBytes();

		if (total == 0)
		{
			return 0.0f;
		}

		return static_cast<float>(usedBytes()) / static_cast<float>(total);
	}

	uint64_t VramPool::largestFreeRange() const noexcept
	{
		uint64_t largest = 0;

		for (const auto& page : pages_)
		{
			largest = std::max(largest, page->largestFreeRange());
		}

		return largest;
	}

	// Average fragmentation over all pages in the pool
	float VramPool::avgFragmentation() const noexcept
	{
		if (pages_.empty())
		{
			return 0.f;
		}

		float total = 0.f;
		for (const auto& p : pages_)
		{
			total += p->fragmentation();
		}

		return total / static_cast<float>(pages_.size());
	}

	// Maximum (worst) fragmentation of a page in the pool.
	float VramPool::maxFragmentation() const noexcept
	{
		float max = 0.f;
		for (const auto& p : pages_)
		{
			max = std::max(max, p->fragmentation());
		}

		return max;
	}

	VramPoolSnapshot VramPool::snapshot() const
	{
		VramPoolSnapshot snap{};

		snap.usage = poolUsage_;
		snap.numberOfPages = pages_.size();
		snap.totalBytes = totalBytes();
		snap.usedBytes = usedBytes();
		snap.utilization = utilization();
		snap.largestFreeRange = largestFreeRange();
		snap.avgFragmentation = avgFragmentation();
		snap.maxFragmentation = maxFragmentation();

		snap.pages.reserve(pages_.size());
		for (const auto& page : pages_)
		{
			snap.pages.push_back(page->snapshot());
		}

		return snap;
	}

	std::optional<VramSegment> VramHeap::allocate(BufferUsage usage, uint64_t size)
	{
		auto it = pools_.find(usage);

		if (it == pools_.end())
		{
			auto [inserted, ok] = pools_.emplace(usage, VramPool{ allocator_, usage });
			it = inserted;
		}

		auto& pool = it->second;

		// Try to allocate from this pool
		if (std::optional<VramSegment> segment = pool.allocate(size))
		{
			return segment;
		}

		uint64_t newPageSize = std::max(minPageSize_, size);

		// Check if there is enough space
		if (currentHeapSize_ + newPageSize > maxHeapSize_)
		{
			return std::nullopt;
		}

		pool.addPage(newPageSize);
		currentHeapSize_ += newPageSize;

		std::optional<VramSegment> segment = pool.allocate(size);

		return segment;
	}

	void VramHeap::free(const VramSegment& segment)
	{
		if (!segment.isValid())
		{
			return;
		}

		// TODO: should it go through pool, probably not
		segment.page->free(segment);
	}

	uint64_t VramHeap::totalBytes() const
	{
		uint64_t total = 0;

		for (const auto& [usage, pool] : pools_)
		{
			total += pool.totalBytes();
		}

		return total;
	}

	uint64_t VramHeap::usedBytes() const
	{
		uint64_t used = 0;

		for (const auto& [usage, pool] : pools_)
		{
			used += pool.usedBytes();
		}

		return used;
	}

	float VramHeap::utilization() const
	{
		uint64_t total = totalBytes();
		return total > 0 ? static_cast<float>(usedBytes()) / static_cast<float>(total) : 0.0f;
	}

	// Reclaims empty pages across all pools
	uint64_t VramHeap::reclaim()
	{
		uint64_t releasedBytes = 0;

		for (auto& [usage, pool] : pools_)
		{
			releasedBytes += pool.cleanup();
		}

		currentHeapSize_ -= releasedBytes;

		return releasedBytes;
	}

	VramHeapSnapshot VramHeap::snapshot() const
	{
		VramHeapSnapshot snap{};

		snap.minPageSize = minPageSize_;
		snap.maxHeapSize = maxHeapSize_;
		snap.currentHeapSize = currentHeapSize_;

		snap.totalBytes = totalBytes();
		snap.usedBytes = usedBytes();
		snap.utilization = utilization();

		snap.numberOfPools = pools_.size();

		snap.pools.reserve(pools_.size());
		for (const auto& [usage, pool] : pools_)
		{
			snap.pools.push_back(pool.snapshot());
		}

		return snap;
	}
}