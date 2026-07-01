#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>

#include <webgpu/webgpu_cpp.h>

#include "graphics/Device.hpp"

namespace graphics
{

struct UninitBufferDescriptor
{
	std::string_view label = {};
	wgpu::BufferUsage usage = wgpu::BufferUsage::Storage;
};

template<typename T>
	requires std::is_trivially_copyable_v<T>
class UninitBuffer
{
public:
	explicit UninitBuffer(const UninitBufferDescriptor& descriptor)
		: label_{ descriptor.label }, usage_{ descriptor.usage }
	{
	}

	explicit operator wgpu::Buffer() const { return buffer_; }

	bool reserve(Device& device, uint32_t count)
	{
		if (count <= capacity_)
		{
			return false;
		}

		// Grow to exactly what's needed: the contents are GPU-written each
		// pass, so realloc copies nothing and over-allocating only wastes VRAM.
		capacity_ = count;
		buffer_ = device.createBuffer(wgpu::BufferDescriptor{
			.label = label_.c_str(),
			.usage = usage_,
			.size = static_cast<uint64_t>(capacity_) * sizeof(T),
		});

		return true;
	}

	[[nodiscard]] uint32_t capacity() const { return capacity_; }

private:
	std::string label_;
	wgpu::BufferUsage usage_;
	uint32_t capacity_ = 0;
	wgpu::Buffer buffer_;
};

} // namespace graphics