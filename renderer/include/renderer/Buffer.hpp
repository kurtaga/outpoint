#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <webgpu/webgpu_cpp.h>

namespace renderer
{
	enum class BufferUsage
	{
		Upload,
		Readback,
		Uniform,
		Storage,
		Vertex,
		Index
	};

	inline wgpu::BufferUsage wgpu(BufferUsage usage)
	{
		switch (usage)
		{
		case BufferUsage::Upload:
			return wgpu::BufferUsage::CopySrc | wgpu::BufferUsage::MapWrite;
		case BufferUsage::Readback:
			return wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::MapRead;
		case BufferUsage::Uniform:
			return wgpu::BufferUsage::Uniform | wgpu::BufferUsage::CopyDst;
		case BufferUsage::Storage:
			return wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::CopySrc;
		case BufferUsage::Vertex:
			return wgpu::BufferUsage::Vertex | wgpu::BufferUsage::CopyDst;
		case BufferUsage::Index:
			return wgpu::BufferUsage::Index | wgpu::BufferUsage::CopyDst;
		default:
			return wgpu::BufferUsage::None;
		}
	}

	class Buffer
	{
	public:
		friend class Allocator;
		
		Buffer() = default;

		explicit operator bool() const { return static_cast<bool>(handle_); }

		bool canCopyTo()  const { return (usage_ & wgpu::BufferUsage::CopyDst) != 0; }
		bool canCopyFrom()  const { return (usage_ & wgpu::BufferUsage::CopySrc) != 0; }
		bool canWrite() const { return (usage_ & wgpu::BufferUsage::MapWrite) != 0; }
		bool canRead() const { return (usage_ & wgpu::BufferUsage::MapRead) != 0; }

		// Getters
		wgpu::Buffer& handle() { return handle_; }
		const wgpu::Buffer& handle() const { return handle_; }
		uint64_t size() const { return size_; }
		wgpu::BufferUsage usage() const { return usage_; }
		std::string& label() { return label_; }
		const std::string& label() const { return label_; }
		
	private:
		Buffer(wgpu::Buffer handle, uint64_t size, wgpu::BufferUsage usage, std::string label = {})
			: handle_(handle), size_(size), usage_(usage), label_(std::move(label))
		{
		}

		Buffer(wgpu::Buffer handle, uint64_t size, BufferUsage usage, std::string label = {})
			: handle_(handle), size_(size), usage_(wgpu(usage)), label_(std::move(label))
		{
		}

		wgpu::Buffer handle_{};
		uint64_t size_ = 0; // bytes, also Dawn uses uint64_t for all GPU buffer sizes and offsets (not size_t)
		wgpu::BufferUsage usage_ = wgpu::BufferUsage::None;
		std::string label_;
	};
}