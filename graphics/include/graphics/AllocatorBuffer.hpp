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
#include "graphics/detail/BufferGrowth.hpp"
#include "graphics/Device.hpp"

namespace graphics
{

struct AllocatorBufferDescriptor
{
	std::string_view label = {};
	std::uint32_t maxSize = 0;
	wgpu::BufferUsage usage =
		wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopyDst;
};

struct BufferAllocation
{
	OffsetAllocator::Allocation offsetAllocation;
	std::uint32_t count = 0;

	[[nodiscard]] std::uint32_t offset() const { return offsetAllocation.offset; }
};

template<typename ValueType>
	requires std::is_trivially_copyable_v<ValueType>
class AllocatorBuffer
{
public:
	explicit AllocatorBuffer(const AllocatorBufferDescriptor& descriptor)
		: allocator_{ descriptor.maxSize },
		  maxSize_{ descriptor.maxSize },
		  usage_{ descriptor.usage | wgpu::BufferUsage::CopyDst |
			wgpu::BufferUsage::CopySrc },
		  label_{ descriptor.label }
	{
		OP_CHECK(maxSize_ > 0);
	}

	[[nodiscard]] const wgpu::Buffer& buffer() const { return buffer_; }

	[[nodiscard]] std::uint32_t capacity() const { return capacity_; }

	[[nodiscard]] std::optional<BufferAllocation> allocate(Device& device,
		std::uint32_t count)
	{
		OP_CHECK(count > 0);

		const OffsetAllocator::Allocation offsetAllocation =
			allocator_.allocate(count);
		if (offsetAllocation.offset == OffsetAllocator::Allocation::NO_SPACE)
		{
			return std::nullopt;
		}

		ensureCapacity(device, offsetAllocation.offset + count);

		return BufferAllocation{
			.offsetAllocation = offsetAllocation,
			.count = count
		};
	}

	void write(Device& device, const BufferAllocation& allocation,
		std::span<const ValueType> data)
	{
		OP_CHECK(data.size() <= allocation.count);

		device.writeBuffer(buffer_,
			static_cast<std::uint64_t>(allocation.offset()) * sizeof(ValueType),
			std::as_bytes(data));
	}

	void free(const BufferAllocation& allocation)
	{
		allocator_.free(allocation.offsetAllocation);
	}

private:
	void ensureCapacity(Device& device, std::uint32_t capacity)
	{
		if (capacity <= capacity_)
		{
			return;
		}

		const std::uint32_t newCapacity = std::min(
			std::max(grown_capacity(capacity_), capacity),
			maxSize_
			);

		wgpu::Buffer newBuffer = device.createBuffer(wgpu::BufferDescriptor{
			.label = label_.c_str(),
			.usage = usage_,
			.size = static_cast<std::uint64_t>(newCapacity) * sizeof(ValueType),
		});

		if (buffer_)
		{
			CommandEncoder encoder = device.createCommandEncoder({
				.label = "slab_buffer_ensure_capacity"
			});

			encoder.copyBuffer(buffer_, 0, newBuffer, 0,
				static_cast<std::uint64_t>(capacity_) * sizeof(ValueType));

			const wgpu::CommandBuffer commands = encoder.finish({});

			device.submit(std::span{ &commands, 1 });
		}

		capacity_ = newCapacity;
		buffer_ = std::move(newBuffer);
	}

	OffsetAllocator::Allocator allocator_;

	std::uint32_t maxSize_ = 0; // max addressable elements
	std::uint32_t capacity_ = 0; // physical buffer capacity

	wgpu::BufferUsage usage_;
	std::string label_;
	wgpu::Buffer buffer_;
};

} // namespace graphics