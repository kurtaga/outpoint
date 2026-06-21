#pragma once

#include <vector>
#include <cstring>
#include <string>
#include <string_view>
#include <type_traits>
#include <algorithm>

#include "core/Assert.hpp"
#include "graphics/Device.hpp"

namespace graphics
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
template<typename T>
	requires std::is_trivially_copyable_v<T>
class DynamicBuffer
{
public:
	explicit DynamicBuffer(Device& device, uint64_t alignment,
		wgpu::BufferUsage usage =
			wgpu::BufferUsage::Uniform | wgpu::BufferUsage::CopyDst,
		std::string_view label = {})
		: device_(device), alignment_(alignment), usage_(usage),
		  label_(std::move(label))
	{
		OP_CHECK(alignment > 0);

		alignedSize_ = static_cast<uint32_t>(
			detail::round_up_to_multiple(sizeof(T), alignment));
	}

	explicit operator wgpu::Buffer() const { return buffer_; }

	// Reserve CPU staging space for count items.
	void reserve(uint32_t count)
	{
		cpuStaging_.reserve(count * alignedSize_);
	}

	// Push a value and return its byte offset in the buffer.
	// Returns uint32_t because WebGPU dynamic offsets are uint32_t.
	uint32_t push(const T& value)
	{
		uint32_t offset = static_cast<uint32_t>(cpuStaging_.size());

		// Resize to fit aligned data.
		cpuStaging_.resize(cpuStaging_.size() + alignedSize_);

		// Copy data at offset.
		std::memcpy(cpuStaging_.data() + offset, &value, sizeof(T));

		count_++;

		return offset;
	}

	// Flush all pending data to the GPU buffer.
	// Creates or resizes the buffer if needed.
	// Returns whether it reallocated the buffer due to size increase.
	bool flush()
	{
		bool hasReallocated = false;

		if (cpuStaging_.empty())
		{
			return hasReallocated;
		}

		uint64_t required = cpuStaging_.size();

		// Create or resize buffer if needed.
		if (!buffer_ || buffer_.GetSize() < required)
		{
			// Grow: max of required size or double current, with minimum.
			uint64_t oldSize = buffer_ ? buffer_.GetSize() : 0;
			uint64_t newSize = std::max(required, oldSize * 2);
			newSize = std::max(newSize,
				static_cast<uint64_t>(alignedSize_) * 4);  // minimum 4 items

			buffer_ = device_.createBuffer(wgpu::BufferDescriptor{
				.label = label_.c_str(),
				.usage = usage_,
				.size = newSize,
			});

			hasReallocated = true;
		}

		// Upload data.
		device_.writeBuffer(
			BufferSpan{ buffer_, 0, buffer_.GetSize()},
			0,
			std::span<const std::byte>{reinterpret_cast<const std::byte*>
				(cpuStaging_.data()),
			cpuStaging_.size()
		});

		return hasReallocated;
	}

	// Reset for next frame.
	// Clears Cpu staging, keeps Gpu buffer.
	void reset()
	{
		cpuStaging_.clear();
		count_ = 0;
	}

	[[nodiscard]] bool empty() const
	{
		return count_ == 0;
	}

private:
	Device& device_;
	wgpu::Buffer buffer_;
	uint64_t alignment_ = 256;
	uint32_t alignedSize_ = 0;
	wgpu::BufferUsage usage_ =
		wgpu::BufferUsage::Uniform | wgpu::BufferUsage::CopyDst;
	std::string label_{};

	std::vector<std::byte> cpuStaging_;
	uint32_t count_ = 0;
};

} // namespace graphics
