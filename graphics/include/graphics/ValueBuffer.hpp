#pragma once

#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>

#include "graphics/Device.hpp"

namespace graphics
{

struct ValueBufferDescriptor
{
	std::string_view label = {};
	wgpu::BufferUsage usage =
		wgpu::BufferUsage::Uniform | wgpu::BufferUsage::CopyDst;
};

// Needs trivially copyable because of std::as_bytes,
// which reinterprets Element as raw bytes.
template<typename ValueType>
	requires std::is_trivially_copyable_v<ValueType>
class ValueBuffer
{
public:
	ValueBuffer(const ValueBufferDescriptor& descriptor)
		: label_{ descriptor.label },
		  usage_{ descriptor.usage | wgpu::BufferUsage::CopyDst }
	{
	}

	explicit operator wgpu::Buffer() const { return buffer_; }

	void set(const ValueType& newValue)
	{
		// Only re-upload when the value actually changed.
		// Compare bytes directly.
		// TODO: could compare with std::equality_comparable,
		// but it requires manual operator== for ValueType.
		// if (std::memcmp(&value_, &newValue, sizeof(ValueType)) == 0)
		// {
			// return;
		// }

		// dirty_ = true;
		currentValue_ = newValue;
	}

	bool flush(Device& device)
	{
		bool allocated = false;
		if (!buffer_)
		{
			buffer_ = device.createBuffer(wgpu::BufferDescriptor{
				.label = label_.c_str(),
				.usage = usage_,
				.size = sizeof(ValueType),
			});
			allocated = true;
		}

		// if (dirty_ || allocated)
		// {
			device.writeBuffer(buffer_, 0,
				std::as_bytes(std::span<const ValueType>{ &currentValue_, 1 }));
			// dirty_ = false;
		// }

		return allocated;
	}

private:
	std::string label_{};
	wgpu::BufferUsage usage_;

	ValueType currentValue_{};
	// TODO: decided to delegate dirty tracking to the caller
	// on purpose. Double check this decision.
	// bool dirty_ = true;
	wgpu::Buffer buffer_;
};

} // namespace graphics