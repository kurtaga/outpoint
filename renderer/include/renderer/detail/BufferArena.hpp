#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <vector>

#include "renderer/detail/BufferPool.hpp"

namespace renderer
{

class Device;

struct BufferArenaConfig
{
	uint64_t minPageSizeBytes = 1024 * 1024; // 1 MB
	// Max arena (all pages combined) capacity in bytes.
	uint64_t maxCapacityBytes = 256 * 1024 * 1024; // 256 MB
	uint64_t uniformOffsetAlignmentBytes = 256;
	uint64_t storageOffsetAlignmentBytes = 256;
};

#if OP_RENDERER_ENABLE_METRICS
struct BufferArenaMetrics
{
	uint64_t maxCapacityBytes = 0;
	uint64_t capacityBytes = 0;
	uint64_t usedBytes = 0;
	float utilization = 0.0f;

	size_t poolCount = 0;
	std::vector<BufferPoolMetrics> pools;
};
#endif

// Manages pooled buffer allocation across multiple usage types.
// BufferArena creates and manages BufferPools (one per wgpu::BufferUsage combo). When
// an allocation cannot be satisfied by existing pages, BufferArena creates new pages up
// to the configured maximum capacity.
// Alignment is determined internally based on the usage flags and config.
class BufferArena
{
public:
	BufferArena(Device& device, BufferArenaConfig config = {});

	// Non-copyable.
	BufferArena(const BufferArena& other) = delete;
	BufferArena& operator=(const BufferArena& other) = delete;

	// Moveable.
	BufferArena(BufferArena&& other) noexcept = default;
	BufferArena& operator=(BufferArena&& other) noexcept = default;

	// Allocate a segment for the given usage.
	// Creates a new page if needed (up to maxCapacityBytes).
	// Returns nullopt if allocation cannot be satisfied.
	[[nodiscard]] std::optional<BufferSegment> allocate(wgpu::BufferUsage usage,
		uint64_t sizeBytes);

	// Free a previously allocated segment.
	// Routes to the segment's owning page.
	void free(const BufferSegment& segment);

	// Remove empty pages across all pools.
	// Returns total bytes reclaimed.
	uint64_t reclaim();

	// Metrics
#if OP_RENDERER_ENABLE_METRICS
	[[nodiscard]] BufferArenaMetrics metrics() const;
#endif

	[[nodiscard]] uint64_t maxCapacityBytes() const noexcept { return config_.maxCapacityBytes; }
	[[nodiscard]] uint64_t capacityBytes() const noexcept { return capacityBytes_; }
	[[nodiscard]] uint64_t usedBytes() const;
	[[nodiscard]] uint64_t freeBytes() const;
	[[nodiscard]] float utilization() const;

	// Accessors
	[[nodiscard]] size_t poolCount() const noexcept { return pools_.size(); }

private:
	// Get or create pool for the given usage.
	BufferPool& getOrCreatePool(wgpu::BufferUsage usage);

	// Determine alignment for a buffer usage type.
	uint64_t alignmentForUsage(wgpu::BufferUsage usage) const noexcept;

	Device& device_;
	BufferArenaConfig config_;

	uint64_t capacityBytes_ = 0; // current capacity of all pages

	// One pool per usage combination.
	// Using std::map for simplicity (small number of keys).
	std::map<wgpu::BufferUsage, BufferPool> pools_;
};

} // namespace renderer
