#pragma once

#include <algorithm>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

#include <webgpu/webgpu_cpp.h>
#include <offsetAllocator.hpp>

#include "core/Assert.hpp"
#include "graphics/Device.hpp"

namespace graphics
{

struct SlabBufferDescriptor
{
	std::string_view label = {};
	uint32_t maxCapacity = 0;
	wgpu::BufferUsage usage =
		wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopyDst;
};

struct SlabAllocation
{
	OffsetAllocator::Allocation handle;
	uint32_t count = 0;

	[[nodiscard]] uint32_t offset() const { return handle.offset; }
};

template<typename T>
	requires std::is_trivially_copyable_v<T>
class SlabBuffer
{
public:
	explicit SlabBuffer(const SlabBufferDescriptor& descriptor)
		: allocator_{ descriptor.maxCapacity },
		  maxCapacity_{ descriptor.maxCapacity },
		  usage_{ descriptor.usage | wgpu::BufferUsage::CopyDst |
			wgpu::BufferUsage::CopySrc },
		  label_{ descriptor.label }
	{
		OP_CHECK(maxCapacity_ > 0);
	}

	explicit operator wgpu::Buffer() const { return buffer_; }

	[[nodiscard]] uint32_t capacity() const { return capacity_; }

	[[nodiscard]] std::optional<SlabAllocation> allocate(Device& device,
		uint32_t count)
	{
		OP_CHECK(count > 0);

		const OffsetAllocator::Allocation handle = allocator_.allocate(count);
		if (handle.offset == OffsetAllocator::Allocation::NO_SPACE)
		{
			return std::nullopt;
		}

		ensureCapacity(device, handle.offset + count);

		return SlabAllocation{ .handle = handle, .count = count };
	}

	void write(Device& device, const SlabAllocation& allocation,
		std::span<const T> data)
	{
		OP_CHECK(data.size() <= allocation.count);

		device.writeBuffer(buffer_,
			static_cast<uint64_t>(allocation.offset()) * sizeof(T),
			std::as_bytes(data));
	}

	void free(const SlabAllocation& allocation)
	{
		allocator_.free(allocation.handle);
	}

private:
	void ensureCapacity(Device& device, uint32_t required)
	{
		if (required <= capacity_)
		{
			return;
		}

		const uint32_t newCapacity = std::min(
			std::max(capacity_ + capacity_ / 2, required),
			maxCapacity_
			);

		wgpu::Buffer newBuffer = device.createBuffer(wgpu::BufferDescriptor{
			.label = label_.c_str(),
			.usage = usage_,
			.size = static_cast<uint64_t>(newCapacity) * sizeof(T),
		});

		if (buffer_)
		{
			CommandEncoder encoder = device.createCommandEncoder({});
			encoder.copyBuffer(buffer_, 0, newBuffer, 0,
				static_cast<uint64_t>(capacity_) * sizeof(T));
			const wgpu::CommandBuffer commands = encoder.finish({});
			device.submit(std::span{ &commands, 1 });
		}

		capacity_ = newCapacity;
		buffer_ = std::move(newBuffer);
	}

	OffsetAllocator::Allocator allocator_;

	uint32_t maxCapacity_ = 0;
	uint32_t capacity_ = 0; // physical buffer capacity

	wgpu::BufferUsage usage_;
	std::string label_;
	wgpu::Buffer buffer_;
};

} // namespace graphics