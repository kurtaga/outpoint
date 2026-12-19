#pragma once

#include <algorithm>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "core/Assert.hpp"
#include "graphics/detail/BufferGrowth.hpp"
#include "graphics/Device.hpp"
#include "graphics/Resource.hpp"

namespace graphics
{

struct VectorBufferDescriptor
{
	std::string_view label = {};
	wgpu::BufferUsage usage =
		wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopyDst;
};

// Needs trivially copyable because of std::as_bytes,
// which reinterprets ValueType as raw bytes.
template<typename ValueType>
	requires std::is_trivially_copyable_v<ValueType>
class VectorBuffer
{
public:
	explicit VectorBuffer(const VectorBufferDescriptor& descriptor)
		:  label_{ descriptor.label },
		  usage_{ descriptor.usage | wgpu::BufferUsage::CopyDst }
	{
	}

	~VectorBuffer() { destroy(); }

	VectorBuffer(const VectorBuffer&) = delete;
	VectorBuffer& operator=(const VectorBuffer&) = delete;

	VectorBuffer(VectorBuffer&&) noexcept = default;

	VectorBuffer& operator=(VectorBuffer&& other) noexcept
	{
		if (this != &other)
		{
			destroy();
			label_ = std::move(other.label_);
			usage_ = other.usage_;
			capacity_ = std::exchange(other.capacity_, 0);
			buffer_ = std::move(other.buffer_);
			staging_ = std::move(other.staging_);
		}
		return *this;
	}

	explicit operator wgpu::Buffer() const { return buffer_; }

	[[nodiscard]] ResourceId id() const { return buffer_.id(); }

	bool reserve(Device& device, std::uint32_t capacity)
	{
		staging_.reserve(capacity);

		if (capacity <= capacity_)
		{
			return false;
		}
		
		capacity_ = std::max(capacity, grown_capacity(capacity_));
		destroy();
		buffer_ = device.createBuffer(wgpu::BufferDescriptor{
			.label = label_.c_str(),
			.usage = usage_,
			.size = static_cast<std::uint64_t>(capacity_) * sizeof(ValueType),
		});

		return true;
	}

	std::uint32_t push(const ValueType& value)
	{
		staging_.emplace_back(value);

		return static_cast<std::uint32_t>(staging_.size() - 1);
	}

	void set(std::uint32_t index, const ValueType& value)
	{
		OP_CHECK(index < staging_.size());

		staging_[index] = value;
	}

	bool flush(Device& device)
	{
		if (staging_.empty())
		{
			return false;
		}

		const bool reallocated =
			reserve(device, size());

		device.writeBuffer(buffer_, 0,
			std::as_bytes(std::span<const ValueType>{ staging_ }));

		return reallocated;
	}

	void clear()
	{
		staging_.clear();
	}

	[[nodiscard]] std::uint32_t size() const
	{
		return static_cast<std::uint32_t>(staging_.size());
	}

	[[nodiscard]] std::uint32_t capacity() const { return capacity_; }

	[[nodiscard]] bool empty() const { return staging_.empty(); }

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

	std::uint32_t capacity_ = 0; // elements the GPU buffer can hold
	Resource<wgpu::Buffer> buffer_;

	std::vector<ValueType> staging_;
};

} // namespace graphics