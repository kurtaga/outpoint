#pragma once

#include <optional>

#include "core/Utils.hpp"
#include "renderer/Buffer.hpp"
#include "renderer/BufferSegment.hpp"
#include "renderer/Allocator.hpp"

namespace renderer
{
	struct BufferRange
	{
		uint64_t offset;
		uint64_t size;
	};

	class BufferPage
	{
	public:
		BufferPage(size_t id, Allocator& allocator, uint64_t size, BufferUsage usage)
			: id_(id), buffer_(allocator.createBuffer(size, usage)), size_(size)
		{
			free_.push_back({ 0, size });
		}

		// Alignment is not a thing of the buffers per se. It's the bindings that care about alignment.
		// But if we just use normal buffers the offset is set to 0, thus matching any possible alignment.
		// Once we go to segments, we need to make sure that the segment starts at the correct alignment for that usage.
        std::optional<BufferSegment> allocate(uint64_t size, uint64_t alignment = 0)
        {
            // Loop through all free ranges and find the first one that fits
            for (auto it = free_.begin(); it != free_.end(); it++)
            {
                BufferRange& freeRange = *it;

                // Align the start offset
                uint64_t alignedOffset = core::round_up_to_multiple(freeRange.offset, alignment);
                uint64_t alignmentPadding = alignedOffset - freeRange.offset;
                uint64_t totalSize = alignmentPadding + size;

                // Check if this range can fit the requested size
                if (freeRange.size < totalSize)
                {
                    continue;
                }

                // Compute end of segment
                uint64_t segmentEnd = alignedOffset + size;
                uint64_t rangeEnd = freeRange.offset + freeRange.size;

                // Optional left padding remains if alignment bumped the start
                bool hasLeftGap = (alignmentPadding > 0);
                bool hasRightGap = (segmentEnd < rangeEnd);

                // Remove or adjust the current free range
                if (hasLeftGap && hasRightGap)
                {
                    // Split into two free ranges - left and right
                    uint64_t rightSize = rangeEnd - segmentEnd;
                    freeRange.size = alignmentPadding; // keep the left range
                    free_.insert(it + 1, BufferRange{ segmentEnd, rightSize }); // add the right range
                }
                else if (hasLeftGap)
                {
                    // Keep the left range only
                    freeRange.size = alignmentPadding;
                }
                else if (hasRightGap)
                {
                    // Move the free range start past the allocation
                    freeRange.offset = segmentEnd;
                    freeRange.size = rangeEnd - segmentEnd;
                }
                else
                {
                    // Perfect fit, remove the range completely
                    free_.erase(it);
                }

                // Return the allocated segment
                return BufferSegment{ this, alignedOffset, size };
            }

            // No suitable range found
            return std::nullopt;
        }

		void free(const BufferSegment& segment)
		{
            BufferRange newRange{ segment.offset, segment.size };

            // Find insert position to keep freeList sorted by offset
            auto it = std::lower_bound(free_.begin(), free_.end(), newRange.offset,
                [](const BufferRange& r, uint64_t off) { return r.offset < off; });

            // Insert the freed range
            it = free_.insert(it, newRange);

            // Try to merge with previous
            if (it != free_.begin())
            {
                auto previous = std::prev(it);
                if (previous->offset + previous->size == it->offset)
                {
                    previous->size += it->size;
                    it = free_.erase(it); // erase current (merged)
                    it = previous;
                }
            }

            // Try to merge with next
            if (it + 1 != free_.end())
            {
                auto next = it + 1;
                if (it->offset + it->size == next->offset)
                {
                    it->size += next->size;
                    free_.erase(next);
                }
            }
        }

        // Accessors
        float availableRatio()
        {
            return static_cast<float>(availableBytes()) / static_cast<float>(size_); // percentage
        }

        uint64_t availableBytes()
        {
            uint64_t free = 0;
            for (const auto& freeRange : free_)
            {
                free += freeRange.size;
            }

            return free; // bytes
        }

        // Getters
        size_t id() const { return id_; }
        uint64_t size() const { return size_; }
		Buffer& buffer() { return buffer_; }

        void debug() const
        {
            std::cout << "BufferPage " << id_ << " free ranges:\n";
            if (free_.empty())
            {
                std::cout << "  (none)\n";
                return;
            }

            for (size_t i = 0; i < free_.size(); ++i)
            {
                const auto& range = free_[i];
                std::cout << "  [" << i << "] offset: "
                    << range.offset
                    << ", size: "
                    << range.size
                    << " (end: "
                    << (range.offset + range.size)
                    << ")\n";
            }
            std::cout << std::endl;
        }


	private:
		size_t id_;

        uint64_t size_;
		Buffer buffer_;

		//uint64_t defaultAlignment_;

		std::vector<BufferRange> free_;
	};

    class BufferPagePool
    {
    public:
        BufferPagePool(Allocator& allocator, BufferUsage usage, uint64_t pageSize)
            : allocator_(allocator), usage_(usage), pageSize_(pageSize)
        {
        }

        BufferPage& addPage(uint64_t size)
        {
            size_t id = pages_.size();
            auto page = std::make_unique<BufferPage>(id, allocator_, size, usage_);

            pages_.push_back(std::move(page));

            return *pages_.back();
        }

        std::optional<BufferSegment> allocate(uint64_t size, uint64_t align)
        {
            for (auto& page : pages_)
            {
                if (auto segment = page->allocate(size, align))
                {
                    return segment;
                }
            }

            // No fitting page found — let the heap decide if we can grow
            return std::nullopt;
        }

        //void free(const BufferSegment& segment)
        //{
        //    segment.bufferPage->free(segment);

        //  /*  for (auto& page : pages_)
        //    {
        //        if (&page->buffer() == &segment.buffer())
        //        {
        //            page->free(segment);

        //            return;
        //        }
        //    }

        //    throw std::runtime_error("Tried to free a segment not belonging to this pool");*/
        //}

        void debug() const
        {
            std::cout << "=== BufferSegmentPool ===\n";
            for (const auto& page : pages_)
            {
                std::cout << "Page ID " << page->id()
                    << " free " << page->availableBytes()
                    << " / " << page->size() << " bytes\n";

                page->debug();
            }
            std::cout << std::endl;
        }

    private:
        Allocator& allocator_;

        BufferUsage usage_;
        uint64_t pageSize_;

        std::vector<std::unique_ptr<BufferPage>> pages_;
    };

    inline uint64_t usage_alignment(BufferUsage usage, const DeviceLimits& limits) noexcept
    {
        if (to_wgpu_usage(usage) & wgpu::BufferUsage::Uniform)
        {
            return limits.minUniformAlignment;
        }
        else if (to_wgpu_usage(usage) & wgpu::BufferUsage::Storage)
        {
            return limits.minStorageAlignment;
        }

        return 1;
    }

    class BufferHeap
    {
    public:
        BufferHeap(Device& device, Allocator& allocator,
            uint64_t defaultPageSize, uint64_t maxSize)
            : device_(device), limits_(device.limits()), allocator_(allocator),
            defaultPageSize_(defaultPageSize), maxSize_(maxSize)
        {
        }

        std::optional<BufferSegment> allocate(BufferUsage usage, uint64_t size)
        {
            uint64_t alignment = usage_alignment(usage, limits_);

            auto it = pools_.find(usage);

            if (it == pools_.end())
            {
                // No pool found for this usage

                // Create it
                BufferPagePool pool(allocator_, usage, defaultPageSize_);
                auto [inserted, ok] = pools_.emplace(usage, std::move(pool));
                it = inserted;
            }

            auto& pool = it->second;

            // Try to allocate from this pool
            if (std::optional<BufferSegment> segment = pool.allocate(size, alignment))
            {
                return segment;
            }

            uint64_t newPageSize = std::max(defaultPageSize_, size);

            // Check if there is enough space
            if (currentSize_ + newPageSize > maxSize_)
            {
                return std::nullopt;
            }

            pool.addPage(newPageSize);
            currentSize_ += newPageSize;
            
            std::optional<BufferSegment> segment = pool.allocate(size, alignment);

            return segment;
        }

        void free(BufferSegment& segment)
        {
            if (!segment.valid()) 
            {
                return;
            }

            segment.bufferPage->free(segment);

            segment.invalidate();
        }

        void debug() const
        {
            std::cout << "=== BufferHeap Debug ===\n";
            std::cout << "Total heap capacity: " << maxSize_ << " bytes\n";
            std::cout << "Current heap capacity: " << currentSize_ << " bytes\n";
            std::cout << "Default page size: " << defaultPageSize_ << " bytes\n";
            std::cout << "Pools: " << pools_.size() << "\n\n";

            if (pools_.empty())
            {
                std::cout << "  (no pools yet)\n";
                return;
            }

            for (const auto& [usage, pool] : pools_)
            {
            /*    std::cout << "Usage: " << to_string(usage)
                    << "  (pageSize=" << pool.si() << ")\n";*/
                pool.debug();
                std::cout << std::endl;
            }

            std::cout << "========================\n";
        }

    private:
        Device& device_;
        const DeviceLimits& limits_;
        Allocator& allocator_;

        uint64_t currentSize_ = 0;
        const uint64_t maxSize_; // total heap capacity of all pools combined in bytes

        const uint64_t defaultPageSize_;

        std::unordered_map<BufferUsage, BufferPagePool> pools_;
    };

    struct BufferCachedSegment
    {
        BufferSegment segment;
        uint64_t lastUsed = 0;
    };

    struct BufferCacheLine
    {
        BufferSegment segment;
        bool valid;
        size_t tag;
        size_t lastUsed;
    };

    class BufferCache
    {
    public:
        BufferCache(BufferHeap& heap)
            : heap_(heap)
        {
        }

        BufferSegment* allocate(BufferUsage usage, uint64_t size)
        {

            std::optional<BufferSegment> segmentOpt = heap_.allocate(usage, size);

            if (segmentOpt.has_value())
            {
                BufferSegment segment = std::move(segmentOpt.value());
                BufferSegmentCacheLine line;
                line.segment = std::move(segment);
                line.lastUsed = currentTick_;
                cache_.push_back(std::move(line));
                return &cache_.back().segment;
            }
            else
            {
                // find least recently used and free and try to allocate
                while (true)
                {
                    evictLeastRecentlyUsed();

                    std::optional<BufferSegment> segmentOpt = heap_.allocate(usage, size);
                    if (segmentOpt.has_value())
                    {
                        BufferSegment segment = std::move(segmentOpt.value());
                        BufferSegmentCacheLine line;
                        line.segment = std::move(segment);
                        line.lastUsed = currentTick_;
                        cache_.push_back(std::move(line));
                        return &cache_.back().segment;
                    }
                }
            }
        }

        void evictLeastRecentlyUsed()
        {
            if (cache_.empty())
            {
                return;
            }

            std::cout << "evicting" << std::endl;
            auto it = std::min_element(cache_.begin(), cache_.end(),
                [](auto& a, auto& b)
                {
                    return a.lastUsed < b.lastUsed;
                }
            );

            heap_.free(it->segment);
            cache_.erase(it);
        }

        void touch(BufferSegment& segment)
        {
            for (auto& cacheLine : cache_)
            {
                if (&cacheLine.segment == &segment)
                {
                    cacheLine.lastUsed = currentTick_;
                }
            }
        }

        void tick()
        {
            currentTick_++;
        }

    private:
        size_t currentTick_ = 0;

        BufferHeap& heap_;

        struct BufferSegmentCacheLine
        {
            BufferSegment segment;
            uint64_t lastUsed = 0;

            BufferSegmentCacheLine() = default;

            // move-only
            BufferSegmentCacheLine(BufferSegmentCacheLine&& other) noexcept
                : segment(std::move(other.segment)),
                lastUsed(other.lastUsed) {
            }

            BufferSegmentCacheLine& operator=(BufferSegmentCacheLine&& other) noexcept {
                segment = std::move(other.segment);
                lastUsed = other.lastUsed;
                return *this;
            }

            BufferSegmentCacheLine(const BufferSegmentCacheLine&) = delete;
            BufferSegmentCacheLine& operator=(const BufferSegmentCacheLine&) = delete;
        };


        std::vector<BufferSegmentCacheLine> cache_;
        //std::unordered_map<BufferSegment, size_t> cache_;
    };
}