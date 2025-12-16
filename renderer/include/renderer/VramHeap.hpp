#pragma once

#include <cstdint>
#include <unordered_map>
#include <vector>

#include "renderer/Buffer.hpp"
#include "renderer/Allocator.hpp"

namespace renderer
{
	class VramPage;

	// Note: VramSegment is a "pointer" to a segment in a certain buffer (page).
	// It can be copied around and acts as a handle. 
	// VramSegment is a non-owning view into VRAM.
	// Lifetime and uniqueness are enforced by higher-level systems (e.g. VramCache).
	// Double free protection is intentionally not handled at this layer.
	struct VramSegment
	{
		VramPage* page = nullptr;
		uint64_t offset = 0;
		uint64_t size = 0;

		bool isValid() const { return page && size > 0; }
	};

	// Free ranges
	struct VramRange
	{
		uint64_t offset = 0;
		uint64_t size = 0;
	};

	struct VramPageSnapshot
	{
		size_t pageIndex = 0;

		BufferUsage usage;

		uint64_t totalBytes = 0;
		uint64_t usedBytes = 0;
		float utilization = 0.0f;

		uint64_t largestFreeRange = 0;
		float fragmentation = 0.0f; // 1 - (largestFreeBlock / totalFree)

		std::vector<VramRange> freeRanges;
	};

	class VramPage
	{
	public:
		VramPage(Allocator& allocator, size_t index, BufferUsage usage, uint64_t pageSize);

		std::optional<VramSegment> allocate(uint64_t size, uint64_t alignment = 256);
		void free(const VramSegment& segment); // freeing does not mutate the segment

		uint64_t totalBytes() const;
		uint64_t usedBytes() const;
		float utilization() const;
		uint64_t largestFreeRange() const noexcept;
		float fragmentation() const noexcept;

		VramPageSnapshot snapshot() const;

		// Accessors
		bool isEmpty() const noexcept;

		// Getters
		size_t index() const noexcept { return pageIndex_; }
		Buffer& buffer() { return buffer_; }

	private:
		Allocator& allocator_;

		size_t pageIndex_;
		BufferUsage pageUsage_;
		uint64_t pageSize_;

		Buffer buffer_;

		std::vector<VramRange> freeRanges_; // must stay sorted by offset
	};

	struct VramPoolSnapshot
	{
		BufferUsage usage;
		size_t numberOfPages = 0;

		uint64_t totalBytes = 0;
		uint64_t usedBytes = 0;
		float utilization = 0.0f;

		// Aggregated metrics
		uint64_t largestFreeRange = 0; // largest contiguous block across all pages
		float avgFragmentation = 0.0f; // average of page fragmentations
		float maxFragmentation = 0.0f; // worst page fragmentation

		std::vector<VramPageSnapshot> pages;
	};

	class VramPool
	{
	public:
		VramPool(Allocator& allocator, BufferUsage poolUsage)
			: allocator_(allocator), poolUsage_(poolUsage)
		{
		}

		void addPage(uint64_t pageSize);

		std::optional<VramSegment> allocate(uint64_t size);

		uint64_t cleanup();

		uint64_t totalBytes() const;
		uint64_t usedBytes() const; // computes total used bytes across all pages
		float utilization() const;
		uint64_t largestFreeRange() const noexcept;
		// Average fragmentation over all pages in the pool
		float avgFragmentation() const noexcept;
		// Maximum (worst) fragmentation of a page in the pool.
		float maxFragmentation() const noexcept;

		VramPoolSnapshot snapshot() const;

	private:
		Allocator& allocator_;

		BufferUsage poolUsage_;
		std::vector<std::unique_ptr<VramPage>> pages_;
	};

	struct VramHeapSnapshot
	{
		uint64_t minPageSize = 0;
		uint64_t maxHeapSize = 0;
		uint64_t currentHeapSize = 0;

		uint64_t totalBytes = 0;
		uint64_t usedBytes = 0;
		float utilization = 0.0f;

		size_t numberOfPools = 0;
		std::vector<VramPoolSnapshot> pools;
	};

	class VramHeap
	{
	public:
		VramHeap(Allocator& allocator, uint64_t minPageSize,
			uint64_t maxHeapSize)
			: allocator_(allocator), minPageSize_(minPageSize),
			maxHeapSize_(maxHeapSize)
		{
		}

		std::optional<VramSegment> allocate(BufferUsage usage, uint64_t size);
		void free(const VramSegment& segment);

		uint64_t totalBytes() const;
		uint64_t usedBytes() const;
		float utilization() const;

		uint64_t reclaim(); // reclaims empty pages across all pools

		VramHeapSnapshot snapshot() const;

	private:
		Allocator& allocator_;

		uint64_t minPageSize_;
		uint64_t maxHeapSize_;
		uint64_t currentHeapSize_ = 0;

		// TODO: why do I store pages in unique pointers but pools not
		std::unordered_map<BufferUsage, VramPool> pools_;
	};
}