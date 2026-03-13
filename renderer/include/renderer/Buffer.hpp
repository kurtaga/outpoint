#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include <webgpu/webgpu_cpp.h>

#include "renderer/BufferSpan.hpp"

namespace renderer
{

// Buffer usage that wraps wgpu::BufferUsage flags.
// Each usage implies the necessary flags for common operations.
enum class BufferUsage : uint8_t
{
	Upload, // staging buffer for CPU to GPU uploads
	Readback, // staging buffer for GPU back to CPU readback
	Uniform, // uniform buffer for shader constants
	Storage, // storage buffer for compute read/write
	Vertex, // vertex buffer
	Index, // index buffer
	Indirect, // indirect draw/dispatch args buffer
};

constexpr wgpu::BufferUsage to_wgpu(BufferUsage usage)
{
	switch (usage)
	{
	case BufferUsage::Upload:
		return wgpu::BufferUsage::MapWrite | wgpu::BufferUsage::CopySrc;
	case BufferUsage::Readback:
		return wgpu::BufferUsage::MapRead | wgpu::BufferUsage::CopyDst;
	case BufferUsage::Uniform:
		return wgpu::BufferUsage::Uniform | wgpu::BufferUsage::CopyDst;
	case BufferUsage::Storage:
		return wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::CopySrc;
	case BufferUsage::Vertex:
		// TODO: below storage is a tem porary hack.
		return wgpu::BufferUsage::Vertex | wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::Storage;
	case BufferUsage::Index:
		return wgpu::BufferUsage::Index | wgpu::BufferUsage::CopyDst;
	case BufferUsage::Indirect:
		return wgpu::BufferUsage::Indirect | wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopyDst;
	default:
		return wgpu::BufferUsage::None;
	}
}

constexpr const char* to_string(BufferUsage usage)
{
	switch (usage)
	{
	case BufferUsage::Upload:
		return "Upload";
	case BufferUsage::Readback:
		return "Readback";
	case BufferUsage::Uniform:
		return "Uniform";
	case BufferUsage::Storage:
		return "Storage";
	case BufferUsage::Vertex:
		return "Vertex";
	case BufferUsage::Index:
		return "Index";
	case BufferUsage::Indirect:
		return "Indirect";
	default:
		return "Unknown";
	}
}

// Non-owning view - caller must keep label alive during creation.
struct BufferDesc
{
	uint64_t size = 0;
	BufferUsage usage = BufferUsage::Uniform;
	bool mappedAtCreation = false;
	std::string_view label = {};
};

// Thin wrapper around wgpu::Buffer.
// Created by Device::createBuffer(), not directly.
// Copyable - wgpu handles are reference-counted internally.
// GPU memory is freed once all references are released and the GPU is done.
class Buffer
{
public:
	Buffer() = default;
	Buffer(wgpu::Buffer handle, const BufferDesc& desc);
	~Buffer() = default;

	// Non-copyable.
	Buffer(const Buffer& other) = delete;
	Buffer& operator=(const Buffer& other) = delete;

	// Moveable.
	Buffer(Buffer&& other) noexcept = default;
	Buffer& operator=(Buffer&& other) noexcept = default;

	// Validity check.
	explicit operator bool() const { return static_cast<bool>(buffer_); }

	// Explicit conversion only.
	// Span of the whole buffer.
	explicit operator BufferSpan() { return { this, 0, size_ }; }

	// Capability queries.
	bool canMapWrite() const { return usage_ == BufferUsage::Upload; }
	bool canMapRead() const { return usage_ == BufferUsage::Readback; }
	bool canCopyTo() const { return (to_wgpu(usage_) & wgpu::BufferUsage::CopyDst) != 0; }
	bool canCopyFrom() const { return (to_wgpu(usage_) & wgpu::BufferUsage::CopySrc) != 0; }

	// Getters.
	wgpu::Buffer& handle() { return buffer_; }
	const wgpu::Buffer& handle() const { return buffer_; }
	uint64_t size() const { return size_; }
	BufferUsage usage() const { return usage_; }
	const std::string& label() const { return label_; }

private:
	wgpu::Buffer buffer_;
	uint64_t size_ = 0;
	BufferUsage usage_ = BufferUsage::Uniform;
	std::string label_;
};

} // namespace renderer
