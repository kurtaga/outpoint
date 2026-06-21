#pragma once

#include <cstdint>
#include <optional>
#include <span>

#include "graphics/Buffer.hpp"
#include "graphics/detail/BufferArena.hpp"
#include "graphics/BufferAllocation.hpp"

namespace graphics
{

class Device;

// Allocates segments within larger pages inside pools (arena).
// Returns move-only RAII BufferAllocation handles that free
// automatically on destruction.
class BufferAllocator
{
	// BufferAllocation needs access to free().
	friend class BufferAllocation;

public:
	BufferAllocator(Device& device, BufferArenaConfig config = {});

	// Non-copyable.
	BufferAllocator(const BufferAllocator&) = delete;
	BufferAllocator& operator=(const BufferAllocator&) = delete;

	// Moveable.
	BufferAllocator(BufferAllocator&&) noexcept = default;
	BufferAllocator& operator=(BufferAllocator&&) noexcept = default;

	// Allocate without writing data.
	[[nodiscard]] std::optional<BufferAllocation> allocate(wgpu::BufferUsage usage,
		uint64_t sizeBytes);

	// TODO: remove, go through device.
	// Write to an existing allocation.
	void write(const BufferAllocation& allocation,
		std::span<const std::byte> data);

	// Reclaim empty pages. Returns bytes reclaimed.
	uint64_t reclaim();

	// Metrics
	[[nodiscard]] uint64_t maxCapacityBytes() const noexcept
		{ return arena_.maxCapacityBytes(); }
	[[nodiscard]] uint64_t capacityBytes() const noexcept
		{ return arena_.capacityBytes(); }
	[[nodiscard]] uint64_t usedBytes() const { return arena_.usedBytes(); }
	[[nodiscard]] uint64_t freeBytes() const { return arena_.freeBytes(); }
	[[nodiscard]] float utilization() const { return arena_.utilization(); }

#if OP_GRAPHICS_ENABLE_METRICS
	[[nodiscard]] BufferArenaMetrics metrics() const
		{ return arena_.metrics(); }
#endif

private:
	// Called by BufferAllocation destructor.
	void free(const BufferSegment& segment);

	Device& device_;
	BufferArena arena_;
};

} // namespace graphics
