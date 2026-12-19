#pragma once

#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

#include "graphics/Device.hpp"
#include "graphics/Resource.hpp"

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

	~ValueBuffer() { destroy(); }

	ValueBuffer(const ValueBuffer&) = delete;
	ValueBuffer& operator=(const ValueBuffer&) = delete;

	ValueBuffer(ValueBuffer&&) noexcept = default;

	ValueBuffer& operator=(ValueBuffer&& other) noexcept
	{
		if (this != &other)
		{
			destroy();
			label_ = std::move(other.label_);
			usage_ = other.usage_;
			currentValue_ = other.currentValue_;
			buffer_ = std::move(other.buffer_);
		}
		return *this;
	}

	explicit operator wgpu::Buffer() const { return buffer_; }

	[[nodiscard]] ResourceId id() const { return buffer_.id(); }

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

	bool flush(const Device& device)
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
	void destroy()
	{
		if (buffer_)
		{
			buffer_->Destroy();
			buffer_ = {};
		}
	}

	std::string label_{};
	wgpu::BufferUsage usage_;

	ValueType currentValue_{};
	// TODO: decided to delegate dirty tracking to the caller
	// on purpose. Double check this decision.
	// bool dirty_ = true;
	Resource<wgpu::Buffer> buffer_;
};

} // namespace graphics