#pragma once

#include <webgpu/webgpu_cpp.h>

#include <type_traits>
#include <span>
#include <string_view>

#include "core/Assert.hpp"
#include "renderer/Buffer.hpp"
#include "renderer/Device.hpp"

namespace renderer
{

template<typename T>
	requires std::is_trivially_copyable_v<T>
class SingleBuffer
{
public:
	SingleBuffer() = default;

	SingleBuffer(Device& device, BufferUsage usage = BufferUsage::Uniform,
		std::string_view label = {})
		: device_(&device), buffer_(device.createBuffer(BufferDesc{
			.size = sizeof(T),
			.usage = usage,
			.label = label
			}))
	{
	}

	void set(const T& value)
	{
		value_ = value;
		dirty_ = true;
	}

	void flush()
	{
		OP_ASSERT(device_);

		if (!dirty_)
		{
			return;
		}

		device_->writeBuffer(buffer_, 0, std::as_bytes(std::span{ &value_, 1}));

		dirty_ = false;
	}

	[[nodiscard]] const Buffer& buffer() const { return buffer_; }

private:
	Device* device_ = nullptr;
	Buffer buffer_;
	T value_{};
	bool dirty_ = true;
};

} // namespace renderer
