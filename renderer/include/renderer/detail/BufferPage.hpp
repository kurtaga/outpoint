#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include "renderer/Buffer.hpp"

namespace renderer
{

class BufferPage;

// Non-owning handle to a sub-allocation inside a BufferPage.
// BufferSegment is a lightweight copyable type.
// Ownership and lifetime are managed by higher-level classes.
// Double free protection is intentionally not handled at this layer.
struct BufferSegment
{
	BufferPage* page = nullptr;
	uint64_t offsetBytes = 0;
	uint64_t sizeBytes = 0;

	[[nodiscard]] bool isValid() const noexcept
	{
		return page != nullptr && sizeBytes > 0;
	}
};

// Represents a (free) range of memory inside a page.
struct BufferRange
{
	uint64_t offsetBytes = 0;
	uint64_t sizeBytes = 0;
};

#define OP_RENDERER_ENABLE_METRICS 1
#if OP_RENDERER_ENABLE_METRICS
struct BufferPageMetrics
{
	uint64_t capacityBytes = 0;
	uint64_t usedBytes = 0;
	float utilization = 0.0f;

	uint64_t largestFreeRangeBytes = 0;
	// Fragmentation metric in [0..1]:
	// 0 = all free is one contigous block (good).
	// 1 = highly fragmented, implies largest free block is tiny (bad).
	float fragmentation = 0.0f; // 1 - (largestFreeBlock / totalFree)

	std::vector<BufferRange> freeRanges;
};
#endif

class BufferPage
{
public:
	static constexpr uint64_t DefaultAlignment = 256;

	explicit BufferPage(Buffer buffer);

	// Non-copyable, as it owns a GPU resource.
	BufferPage(const BufferPage& page) = delete;
	BufferPage& operator=(const BufferPage& page) = delete;

	// Moveable.
	BufferPage(BufferPage&& page) noexcept = default;
	BufferPage& operator=(BufferPage&& page) noexcept = default;

	// Allocate a range of sizeBytes with an optional alignment.
	// Returns nullopt if no suitable free range exists.
	[[nodiscard]] std::optional<BufferSegment> allocate(uint64_t sizeBytes,
		uint64_t alignmentBytes = DefaultAlignment);

	// Free a previously allocated range.
	// The allocation must belong to this BufferPage.
	// Behaviour on invalid/double free is undefined in release builds,
	// however we do assert in debug builds.
	void free(const BufferSegment& segment);

	[[nodiscard]] bool fits(uint64_t size, uint64_t alignment = DefaultAlignment) const noexcept;

	// Metrics
#if OP_RENDERER_ENABLE_METRICS
	BufferPageMetrics metrics() const;
#endif

	// Accessors
	[[nodiscard]] bool empty() const noexcept;
	[[nodiscard]] uint64_t capacityBytes() const;
	[[nodiscard]] uint64_t usedBytes() const;
	[[nodiscard]] uint64_t freeBytes() const;
	[[nodiscard]] float utilization() const;
	[[nodiscard]] uint64_t largestFreeRangeBytes() const noexcept;
	[[nodiscard]] float fragmentation() const noexcept;

	// Getters
	[[nodiscard]] Buffer& buffer() noexcept { return buffer_; }
	[[nodiscard]] const Buffer& buffer() const noexcept { return buffer_; }

private:
	// Returns index into freeRanges_ if a suitable free range exists.
	std::optional<size_t> findFreeRangeIndex(uint64_t sizeBytes,
		uint64_t alignmentBytes) const noexcept;

	static uint64_t alignOffset(uint64_t offsetBytes, uint64_t alignmentBytes) noexcept;

	void updateLargestFreeRange() noexcept;

	Buffer buffer_;

	uint64_t capacityBytes_;
	uint64_t usedBytes_;
	uint64_t largestFreeRangeBytes_ = 0;

	// Non-overlapping and sorted by offsetBytes.
	std::vector<BufferRange> freeRanges_;
};

} // namespace renderer
