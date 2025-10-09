#pragma once

#include "renderer/Buffer.hpp"
#include "renderer/Allocator.hpp"

namespace renderer
{
	class VramPage;

	struct VramSegment
	{
		VramPage* page = nullptr;
		uint64_t offset = 0;
		uint64_t size = 0;

		bool isValid() const noexcept { return page && size > 0; }
	};

	struct VramRange
	{
		uint64_t offset = 0;
		uint64_t size = 0;
	};

	class VramPage
	{
	public:
		VramPage(Allocator& allocator, BufferUsage usage, uint64_t pageSize)
			: allocator_(allocator), pageUsage_(usage), pageSize_(pageSize),
			buffer_(allocator.createBuffer(pageSize, usage))
		{
			free_.push_back(VramRange{ 0, pageSize });
		}

		std::optional<VramSegment> allocate(uint64_t size, uint64_t alignment = 256)
		{
			// Iterators are not neccessarry when working with vectors, especially
			// when you are modifying them (due to possible reallocation, which invalidates
			// them).
			for (size_t i = 0; i < free_.size(); i++)
			{
				VramRange& range = free_[i];

				uint64_t rangeStart = range.offset;
				uint64_t rangeEnd = range.offset + range.size;

				uint64_t alignedOffset = alignment != 0
					? core::round_up_to_multiple(range.offset, alignment) // align to next multiple of alignment
					: range.offset; // no alignment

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

					free_.insert(free_.begin() + i + 1, VramRange{segmentEnd, rightSize});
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
					free_.erase(free_.begin() + i);
				}

				return VramSegment{ this, segmentStart, size };
			}

			return std::nullopt;
		}

		void free(VramSegment& segment)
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
			auto it = std::lower_bound(free_.begin(), free_.end(), range.offset,
				[](const VramRange& range, uint64_t offset)
				{
					return range.offset < offset;
				}
			);

			// Insert might cause reallocation and thus always invalidates
			// all previous iterators. It returns the new correct iterator.
			it = free_.insert(it, range);

			VramRange& current = *it; // "it" points to the newly inserted free range

			// Merge with previous range (if adjacent)
			if (it != free_.begin())
			{
				auto prevIt = std::prev(it);
				VramRange& prev = *prevIt;

				// Check if previous block ends exactly where this one begins
				if (prev.offset + prev.size == current.offset)
				{
					// Extend previous range to include current
					prev.size += current.size;

					// Remove the current one (it’s now merged)
					it = free_.erase(it);

					// Continue working from the (now merged) previous range
					it = prevIt;
					current = *it;
				}
			}

			// Merge with next range (if adjacent)
			auto nextIt = std::next(it);
			if (nextIt != free_.end())
			{
				VramRange& next = *nextIt;

				// Check if current range ends exactly where next begins
				if (current.offset + current.size == next.offset)
				{
					// Extend current range to include the next one
					current.size += next.size;

					// Remove the next one
					free_.erase(nextIt);
				}
			}

			// Invalidate the segment
			segment.page = nullptr;
			segment.offset = 0;
			segment.size = 0;
		}

		bool isEmpty() const noexcept
		{
			return free_.size() == 1
				&& free_[0].offset == 0
				&& free_[0].size == pageSize_;
		}

		uint64_t totalBytes() const
		{
			return pageSize_;
		}

		uint64_t usedBytes() const
		{
			uint64_t freeBytes = 0;

			for (auto& range : free_)
			{
				freeBytes += range.size;
			}

			return totalBytes() - freeBytes;
		}

		float utilization() const
		{
			uint64_t total = totalBytes();

			if (total == 0)
			{
				return 0.0f;
			}

			return static_cast<float>(usedBytes()) / static_cast<float>(total);
		}

		void print(uint32_t width = 64) const
		{
			float usedMb = core::toMiB(usedBytes());
			float totalMb = core::toMiB(totalBytes());
			float usedPct = utilization() * 100.0f;

			std::string line(width, '#');
			for (const auto& range : free_)
			{
				size_t start = static_cast<size_t>(
					(range.offset / static_cast<float>(pageSize_)) * width
					);
				size_t end = static_cast<size_t>(
					((range.offset + range.size) / static_cast<float>(pageSize_)) * width
					);
				start = std::min(start, static_cast<size_t>(width));
				end = std::min(end, static_cast<size_t>(width));

				for (size_t i = start; i < end; ++i)
					line[i] = '.';
			}

			std::cout << std::fixed << std::setprecision(2)
				<< " " << " "
				<< "[VramPage] "
				<< usedMb << " / " << totalMb << " MiB "
				<< "(" << std::setw(6) << usedPct << "%) "
				<< line << std::endl;
		}

		Buffer& buffer() { return buffer_; }

	private:
		Allocator& allocator_;

		BufferUsage pageUsage_;
		uint64_t pageSize_;

		Buffer buffer_;

		std::vector<VramRange> free_; // must stay sorted by offset
	};

	class VramPool
	{
	public:
		VramPool(Allocator& allocator, BufferUsage poolUsage)
			: allocator_(allocator), poolUsage_(poolUsage)
		{
		}

		void addPage(uint64_t pageSize)
		{
			pages_.emplace_back(std::make_unique<VramPage>(allocator_, poolUsage_, pageSize));
		}

		std::optional<VramSegment> allocate(uint64_t size)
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

		uint64_t cleanup()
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

		uint64_t totalBytes() const
		{
			uint64_t total = 0;
			
			for (const auto& page : pages_)
			{
				total += page->totalBytes();
			}

			return total;
		}

		// Computes total used bytes across all pages
		uint64_t usedBytes() const
		{
			uint64_t usedBytes = 0;
			for (const auto& page : pages_)
			{
				usedBytes += page->usedBytes();
			}
			return usedBytes;
		}

		float utilization() const
		{
			uint64_t total = totalBytes();

			if (total == 0)
			{
				return 0.0f;
			}

			return static_cast<float>(usedBytes()) / static_cast<float>(total);
		}

		void print(uint32_t width = 64) const
		{
			float usedMb = core::toMiB(usedBytes());
			float totalMb = core::toMiB(totalBytes());
			float usedPct = utilization() * 100.0f;

			std::cout << std::fixed << std::setprecision(2)
				<< " "
				<< "[VramPool] "
				<< to_string(poolUsage_) << " usage | "
				<< usedMb << " / " << totalMb << " MiB "
				<< "(" << usedPct << "%)"
				<< std::endl;

			for (size_t i = 0; i < pages_.size(); i++)
			{
				pages_[i]->print(width);
			}
		}

	private:
		Allocator& allocator_;

		BufferUsage poolUsage_;

		std::vector<std::unique_ptr<VramPage>> pages_;
	};

	class VramHeap
	{
	public:
		VramHeap(Allocator& allocator, uint64_t minPageSize, uint64_t maxHeapSize)
			: allocator_(allocator), minPageSize_(minPageSize), maxHeapSize_(maxHeapSize)
		{
		}

		std::optional<VramSegment> allocate(BufferUsage usage, uint64_t size)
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

		void free(VramSegment& segment)
		{
			if (!segment.isValid())
			{
				return;
			}

			// TODO: should it go through pool, probably not
			segment.page->free(segment);
		}

		uint64_t cleanup()
		{
			uint64_t releasedBytes = 0;

			for (auto& [usage, pool] : pools_)
			{
				releasedBytes += pool.cleanup();
			}

			currentHeapSize_ -= releasedBytes;

			return releasedBytes;
		}

		void print(uint32_t width = 64) const
		{
			uint64_t total = 0;
			uint64_t used = 0;

			for (const auto& [usage, pool] : pools_)
			{
				total += pool.totalBytes();
				used += pool.usedBytes();
			}

			float usedMiB = core::toMiB(used);
			float totalMiB = core::toMiB(total);
			float pct = total == 0 ? 0.0f : (float(used) / float(total)) * 100.0f;

			std::cout << std::fixed << std::setprecision(2)
				<< "[VramHeap] "
				<< usedMiB << " / " << totalMiB << " MiB" << " (" << pct << "%)"
				<< std::endl;

			for (const auto& [usage, pool] : pools_)
			{
				pool.print(width);
			}
		}

	private:
		Allocator& allocator_;

		uint64_t minPageSize_;
		uint64_t maxHeapSize_;
		uint64_t currentHeapSize_ = 0;
		
		// TODO: why do I store pages in unique pointers but pools not
		std::unordered_map<BufferUsage, VramPool> pools_;
	};

	//struct VramHandle
	//{
	//	size_t id = 0;

	//	BufferUsage usage;
	//	uint64_t size;
	//};

	//class Vram
	//{
	//public:
	//	Vram(Allocator& allocator, uint64_t minPageSize, uint64_t maxHeapSize)
	//		: heap(allocator, minPageSize, maxHeapSize)
	//	{
	//	}

	//	VramHandle& createHandle()
	//	{

	//	}

	//	VramSegment& getOrAllocate(VramHandle handle)
	//	{
	//		// free most not used segments

	//		//
	//	}

	//	void evict()
	//	{

	//	}

	//	void cleanup()
	//	{
	//	}

	//private:
	//	VramHeap heap;

	//	size_t nextHandleId_ = 1;

	//	std::unordered_map<VramHandle, VramSegment> cache_;
	//};

	//class VramResidency
	//{
	//public:
	//	VramResidency(VramHeap& heap)
	//		: heap_(heap)
	//	{

	//	}

	//	VramSegment 

	//private:
	//	VramHeap& heap_;
	//};

	//struct VramCacheKey
	//{
	//	size_t id = 0;

	//	BufferUsage usage;
	//	uint64_t size;

	//	bool isValid() const { return id != 0; }
	//};

	//struct VramCacheEntry
	//{
	//	VramSegment segment;
	//	uint64_t lastUsed = 0;
	//};

	//class VramCache
	//{
	//public:
	//	VramCache()
	//	{
	//	}

	//	VramSegment getOrAllocate(VramHandle handle)
	//	{
	//		auto it = cache_.find(handle.id);

	//		if (it != cache_.end())
	//		{
	//			// Already in cache

	//			it->second.lastUsed = currentTick_;

	//			return it->second.segment; 
	//		}

	//		while (true)
	//		{
	//			std::optional<VramSegment> segment = heap_.allocate(handle.usage, handle.size);
	//			
	//			if (segment.has_value())
	//			{
	//				it->second.lastUsed = currentTick_;

	//				return segment.value();
	//			}

	//			evict();
	//		}
	//	}

	//	// Least recently used
	//	void evict()
	//	{
	//	}

	//	void tick()
	//	{
	//		currentTick_++;
	//	}

	//private:
	//	size_t currentTick_ = 0;

	//	VramHeap heap_;

	//	std::unordered_map<size_t, VramCacheEntry> cache_;
	//};

	//struct VramHandle
	//{
	//	size_t id = 0;
	//	uint32_t generation = 0;

	//	BufferUsage usage;
	//	uint64_t size;

	//	bool isValid() const { return id != 0; }
	//};

	//class Vram
	//{
	//public:
	//	Vram(uint64_t heapSize)
	//		: heapSize_(heapSize)
	//	{
	//	}

	//	VramHandle createHandle(BufferUsage usage, uint64_t size)
	//	{

	//	}

	//private:
	//	uint64_t heapSize_;

	//	VramCache cache;

	//	std::vector<VramHandle> handles_;
	//};
}