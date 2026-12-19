#pragma once

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

#include <webgpu/webgpu_cpp.h>

#include "graphics/detail/BufferGrowth.hpp"
#include "graphics/Device.hpp"
#include "graphics/Resource.hpp"

namespace graphics
{

struct UninitBufferDescriptor
{
	std::string_view label = {};
	wgpu::BufferUsage usage = wgpu::BufferUsage::Storage;
};

// TODO: really require trivially copyablehere, probably not?
template<typename ValueType>
	requires std::is_trivially_copyable_v<ValueType>
class UninitBuffer
{
public:
	explicit UninitBuffer(const UninitBufferDescriptor& descriptor)
		: label_{ descriptor.label }, usage_{ descriptor.usage }
	{
	}

	~UninitBuffer() { destroy(); }

	UninitBuffer(const UninitBuffer&) = delete;
	UninitBuffer& operator=(const UninitBuffer&) = delete;

	UninitBuffer(UninitBuffer&&) noexcept = default;

	UninitBuffer& operator=(UninitBuffer&& other) noexcept
	{
		if (this != &other)
		{
			destroy();
			label_ = std::move(other.label_);
			usage_ = other.usage_;
			capacity_ = std::exchange(other.capacity_, 0);
			buffer_ = std::move(other.buffer_);
		}
		return *this;
	}

	explicit operator wgpu::Buffer() const { return buffer_; }

	[[nodiscard]] ResourceId id() const { return buffer_.id(); }

	bool reserve(Device& device, std::uint32_t count)
	{
		if (count <= capacity_)
		{
			return false;
		}

		const wgpu::Limits limits = device.limits();
		const std::uint64_t maxBytes =
			(usage_ & wgpu::BufferUsage::Storage) != wgpu::BufferUsage::None
			? std::min(limits.maxStorageBufferBindingSize, limits.maxBufferSize)
			: limits.maxBufferSize;

		const std::uint64_t grown = std::min<std::uint64_t>(
			grown_capacity(capacity_),
			maxBytes / sizeof(ValueType));

		capacity_ = static_cast<std::uint32_t>(
			std::max<std::uint64_t>(count, grown));
		destroy();
		buffer_ = device.createBuffer(wgpu::BufferDescriptor{
			.label = label_.c_str(),
			.usage = usage_,
			.size = static_cast<std::uint64_t>(capacity_) * sizeof(ValueType),
		});

		return true;
	}

	[[nodiscard]] std::uint32_t capacity() const { return capacity_; }

private:
	void destroy()
	{
		if (buffer_)
		{
			buffer_->Destroy();
			buffer_ = {};
		}
	}

	std::string label_;
	wgpu::BufferUsage usage_;
	std::uint32_t capacity_ = 0;
	Resource<wgpu::Buffer> buffer_;
};

} // namespace graphics