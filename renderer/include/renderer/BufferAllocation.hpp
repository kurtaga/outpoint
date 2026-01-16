#pragma once

#include "renderer/detail/BufferPage.hpp"

namespace renderer
{

class BufferAllocator;

// RAII wrapper for a (sub-) allocation from a BufferAllocator.
class BufferAllocation
{
	friend class BufferAllocator;

	BufferAllocation(BufferAllocator& allocator, BufferSegment segment);

public:
	BufferAllocation() = default;
	// Automatically frees when destroyed.
	~BufferAllocation();

	// Non-copyable.
	BufferAllocation(const BufferAllocation&) = delete;
	BufferAllocation& operator=(const BufferAllocation&) = delete;

	// Moveable only.
	BufferAllocation(BufferAllocation&& other) noexcept;
	BufferAllocation& operator=(BufferAllocation&& other) noexcept;

	[[nodiscard]] bool isValid() const noexcept;

	// Access underlying buffer for GPU binding.
	[[nodiscard]] Buffer& buffer();
	[[nodiscard]] const Buffer& buffer() const;
	[[nodiscard]] uint64_t offsetBytes() const noexcept { return segment_.offsetBytes; }
	[[nodiscard]] uint64_t sizeBytes() const noexcept { return segment_.sizeBytes; }

	// Release ownership. Returns segment, destructor won't free.
	BufferSegment release() noexcept;

private:
	// Access raw segment (for internal use).
	[[nodiscard]] const BufferSegment& segment() const noexcept { return segment_; }

	BufferAllocator* allocator_ = nullptr;
	BufferSegment segment_;
};

} // namespace renderer
