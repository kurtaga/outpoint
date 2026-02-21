#pragma once

#include <vector>
#include <cstring>
#include <cassert>
#include <type_traits>
#include <algorithm>

#include "renderer/Device.hpp"
#include "renderer/Buffer.hpp"

namespace renderer
{

namespace detail
{

inline uint64_t round_up_to_multiple(uint64_t value, uint64_t multiple)
{
	if (multiple == 0)
	{
		return value;
	}
	return (value + (multiple - 1)) & ~(multiple - 1);
}

} // namespace detail

// A buffer that grows dynamically and supports aligned writes.
// Used for dynamic uniform/storage buffers where multiple items
// are packed at aligned offsets.
//
// Usage:
//   DynamicBuffer<PerView> views(device.limits().minUniformOffsetAlignmentBytes);
//   views.reserve(cameraCount);
//   uint64_t offset1 = views.push(view1);
//   uint64_t offset2 = views.push(view2);
//   views.flush(device);
//   // use offset1, offset2 as dynamic offsets in bind group
//   views.reset();  // at end of frame
//
template<typename T>
class DynamicBuffer
{
	static_assert(std::is_trivially_copyable_v<T>,
		"DynamicBuffer<T> requires T to be trivially copyable");

public:
	DynamicBuffer() = default;

	explicit DynamicBuffer(uint64_t alignment,
		BufferUsage usage = BufferUsage::Uniform)
		: alignment_(alignment), usage_(usage)
	{
		assert(alignment > 0 && "Alignment must be > 0");

		alignedSize_ = detail::round_up_to_multiple(sizeof(T), alignment);
	}

	// Reserve CPU staging space for count items.
	void reserve(uint32_t count)
	{
		staging_.reserve(count * alignedSize_);
	}

	// Push a value and return its byte offset in the buffer.
	uint64_t push(const T& value)
	{
		uint64_t offset = staging_.size();

		// Resize to fit aligned data.
		staging_.resize(staging_.size() + alignedSize_);

		// Copy data at offset.
		std::memcpy(staging_.data() + offset, &value, sizeof(T));

		count_++;

		return offset;
	}

	// Flush all pending data to the GPU buffer.
	// Creates or resizes the buffer if needed.
	void flush(Device& device)
	{
		if (staging_.empty())
		{
			return;
		}

		uint64_t required = staging_.size();

		// Create or resize buffer if needed.
		if (!buffer_ || buffer_.size() < required)
		{
			// Grow: max of required size or double current, with minimum.
			uint64_t oldSize = buffer_ ? buffer_.size() : 0;
			uint64_t newSize = std::max(required, oldSize * 2);
			newSize = std::max(newSize, alignedSize_ * 4);  // minimum 4 items

			buffer_ = device.createBuffer(BufferDesc{
				.size = newSize,
				.usage = usage_,
				.label = "DynamicBuffer"
			});
		}

		// Upload data.
		device.writeBuffer(buffer_, 0, std::span<const std::byte>{
			reinterpret_cast<const std::byte*>(staging_.data()),
			staging_.size()
		});
	}

	// Reset for next frame.
	// Clears CPU staging, keeps GPU buffer.
	void reset()
	{
		staging_.clear();
		count_ = 0;
	}

	// Getters.
	bool hasBuffer() const { return static_cast<bool>(buffer_); }
	Buffer& buffer() { assert(hasBuffer()); return buffer_; }
	const Buffer& buffer() const { assert(hasBuffer()); return buffer_; }
	uint64_t alignment() const { return alignment_; }
	uint64_t alignedSize() const { return alignedSize_; }
	uint32_t count() const { return count_; }
	bool empty() const { return count_ == 0; }

private:
	Buffer buffer_;
	uint64_t alignment_ = 256;
	uint64_t alignedSize_ = 0;
	BufferUsage usage_ = BufferUsage::Uniform;

	std::vector<std::byte> staging_;
	uint32_t count_ = 0;
};

} // namespace renderer
