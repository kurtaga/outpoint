#pragma once

#include <type_traits>
#include <span>
#include <string_view>

#include <webgpu/webgpu_cpp.h>

#include "graphics/Device.hpp"

namespace graphics
{

template<typename T>
	requires std::is_trivially_copyable_v<T>
class SingleBuffer
{
public:
	SingleBuffer(Device& device,
		const wgpu::BufferUsage usage =
			wgpu::BufferUsage::Uniform | wgpu::BufferUsage::CopyDst,
		const std::string_view label = {})
		: device_(device), buffer_(device.createBuffer(wgpu::BufferDescriptor{
			.label = label,
			.usage = usage,
			.size = sizeof(T),
			}))
	{
	}

	explicit operator wgpu::Buffer() const { return buffer_; }

	void set(const T& value)
	{
		value_ = value;
		dirty_ = true;
	}

	void flush()
	{
		if (!dirty_)
		{
			return;
		}

		device_.writeBuffer(
			BufferSpan{ buffer_, 0, buffer_.GetSize() },
			0,
			std::as_bytes(std::span{ &value_, 1})
			);

		dirty_ = false;
	}

	[[nodiscard]] uint64_t size() const { return buffer_.GetSize(); }

private:
	Device& device_;
	wgpu::Buffer buffer_;
	T value_{};
	bool dirty_ = true;
};

} // namespace graphics
