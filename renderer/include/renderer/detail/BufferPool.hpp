#pragma once

#include <cstdint>
#include <memory>
#include <vector>
#include <optional>

#include "renderer/detail/BufferPage.hpp"

namespace renderer
{

#if OP_RENDERER_ENABLE_METRICS
struct BufferPoolMetrics
{
	size_t pageCount = 0;

	uint64_t capacityBytes = 0;
	uint64_t usedBytes = 0;
	float utilization = 0.0f;

	uint64_t largestFreeRangeBytes = 0;
	float averageFragmentation = 0.0f;
	float maxFragmentation = 0.0f;

	std::vector<BufferPageMetrics> pages;
};
#endif

// Manages a collection of BufferPages.
// BufferPool is a simple container that does not know how Buffers are created.
// The parent is responsible for creating Buffers and adding them
// as pages via addPage.
// Freeing segments goes directly through the BufferPage (via segment.page->free()),
// not through BufferPool.
class BufferPool
{
public:
	BufferPool() = default;

	// Non-copyable, as it owns BufferPages which own GPU resources.
	BufferPool(const BufferPool&) = delete;
	BufferPool& operator=(const BufferPool&) = delete;

	// Moveable.
	BufferPool(BufferPool&&) noexcept = default;
	BufferPool& operator=(BufferPool&&) noexcept = default;

	// Add a new page. Takes ownership of the buffer.
	void addPage(Buffer buffer);

	// Allocate a segment from existing pages (first-fit).
	// Returns nullopt if no page can satisfy the request.
	// Does not create new pages, caller has to decide when to grow.
	[[nodiscard]] std::optional<BufferSegment> allocate(uint64_t sizeBytes,
		uint64_t alignmentBytes = BufferPage::DefaultAlignment);

	// Remove empty pages. Returns total bytes reclaimed.
	uint64_t reclaim();

	// Metrics
#if OP_RENDERER_ENABLE_METRICS
	[[nodiscard]] BufferPoolMetrics metrics() const;
#endif

	[[nodiscard]] uint64_t capacityBytes() const;
	[[nodiscard]] uint64_t usedBytes() const;
	[[nodiscard]] uint64_t freeBytes() const;
	[[nodiscard]] float utilization() const;
	[[nodiscard]] uint64_t largestFreeRangeBytes() const noexcept;
	[[nodiscard]] float averageFragmentation() const noexcept;
	[[nodiscard]] float maxFragmentation() const noexcept;

	// Accessors
	[[nodiscard]] bool empty() const noexcept { return pages_.empty(); }
	[[nodiscard]] size_t pageCount() const noexcept { return pages_.size(); }

private:
	std::vector<std::unique_ptr<BufferPage>> pages_;
};

} // namespace renderer
