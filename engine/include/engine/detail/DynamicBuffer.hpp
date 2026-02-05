#pragma once

#include <algorithm>
#include <cstdint>
#include <span>

#include "renderer/Buffer.hpp"
#include "renderer/Device.hpp"

namespace engine
{

struct DynamicBufferDesc
{
	renderer::BufferUsage usage = renderer::BufferUsage::Uniform;
	std::string label = {};
};

// Manages a buffer with dynamic offsets for arrays of T.
// Handles alignment, capacity growth, and element writes.
// Created directly (not via Device factory).
template<typename T>
class DynamicBuffer
{
public:
	static constexpr size_t MinCapacity = 4;

	// TODO
	// Default constructor - creates an uninitialized buffer.
	// Must call init() or move-assign from a valid buffer before use.
	DynamicBuffer() = default;

	explicit DynamicBuffer(renderer::Device& device, const DynamicBufferDesc& desc = {})
		: device_(&device), usage_(desc.usage), label_(desc.label)
	{
		stride_ = alignUp(sizeof(T), getAlignment(device, desc.usage));
	}

	~DynamicBuffer() = default;

	// Non-copyable.
	DynamicBuffer(const DynamicBuffer&) = delete;
	DynamicBuffer& operator=(const DynamicBuffer&) = delete;

	// Moveable.
	DynamicBuffer(DynamicBuffer&& other) noexcept
		: device_(other.device_), usage_(other.usage_),
		buffer_(std::move(other.buffer_)), stride_(other.stride_),
		capacity_(other.capacity_), label_(std::move(other.label_))
	{
		other.device_ = nullptr;
		other.capacity_ = 0;
	}

	DynamicBuffer& operator=(DynamicBuffer&& other) noexcept
	{
		if (this != &other)
		{
			device_ = other.device_;
			usage_ = other.usage_;
			buffer_ = std::move(other.buffer_);
			stride_ = other.stride_;
			capacity_ = other.capacity_;
			label_ = std::move(other.label_);

			other.device_ = nullptr;
			other.capacity_ = 0;
		}

		return *this;
	}

	// Ensure capacity for at least count elements.
	// Returns true if buffer was reallocated (bind groups need rebuild).
	bool reserve(size_t count)
	{
		if (count == 0 || count <= capacity_)
		{
			return false;
		}

		// Grow with headroom (minimum 4 elements).
		size_t newCapacity = std::max(
			std::max(count, capacity_ * 2),
			MinCapacity
		);

		buffer_ = device_->createBuffer({
			.size = stride_ * newCapacity,
			.usage = usage_,
			.label = label_
			});

		capacity_ = newCapacity;

		return true;
	}

	// Write element at index. Caller must ensure reserve() was called.
	void write(size_t index, const T& value)
	{
		device_->writeBuffer(buffer_, index * stride_,
			std::as_bytes(std::span{ &value, 1 })
		);
	}

	// Calculate dynamic offset for element at index.
	[[nodiscard]] uint32_t offset(size_t index) const
	{
		return static_cast<uint32_t>(index) * stride_;
	}

	// Getters
	[[nodiscard]] renderer::Buffer& buffer() { return buffer_; }
	[[nodiscard]] const renderer::Buffer& buffer() const { return buffer_; }
	[[nodiscard]] uint32_t stride() const { return stride_; }
	[[nodiscard]] size_t capacity() const { return capacity_; }

private:
	static constexpr uint32_t alignUp(uint32_t value, uint32_t alignment)
	{
		return (value + alignment - 1) & ~(alignment - 1);
	}

	static uint32_t getAlignment(renderer::Device& device,
		renderer::BufferUsage usage)
	{
		switch (usage)
		{
		case renderer::BufferUsage::Uniform:
			return static_cast<uint32_t>(
				device.limits().minUniformOffsetAlignmentBytes);
		case renderer::BufferUsage::Storage:
			return static_cast<uint32_t>(
				device.limits().minStorageOffsetAlignmentBytes);
		default:
			return static_cast<uint32_t>(1);
		}
	}

	renderer::Device* device_ = nullptr;
	renderer::BufferUsage usage_ = renderer::BufferUsage::Uniform;

	renderer::Buffer buffer_;
	std::string label_;

	uint32_t stride_ = 0;
	size_t capacity_ = 0;
};

} // namespace engine
