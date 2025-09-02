#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <webgpu/webgpu_cpp.h>

namespace renderer
{
	class GpuBuffer
	{
	public:
		GpuBuffer() = default;
		GpuBuffer(wgpu::Buffer handle, uint64_t size, wgpu::BufferUsage usage, std::string label = {})
			: handle_(handle), size_(size), usage_(usage), label_(std::move(label))
		{
		}

		explicit operator bool() const { return static_cast<bool>(handle_); }

		bool canCopyTo()  const { return (usage_ & wgpu::BufferUsage::CopyDst) != 0; }
		bool canCopyFrom()  const { return (usage_ & wgpu::BufferUsage::CopySrc) != 0; }
		bool canWrite() const { return (usage_ & wgpu::BufferUsage::MapWrite) != 0; }
		bool canRead() const { return (usage_ & wgpu::BufferUsage::MapRead) != 0; }

		// Getters
		wgpu::Buffer& handle() { return handle_; }
		uint64_t size() { return size_; }
		wgpu::BufferUsage usage() { return usage_; }
		std::string& label() { return label_; }
		
	private:
		wgpu::Buffer handle_{};
		uint64_t size_ = 0; // bytes, also Dawn uses uint64_t for all GPU buffer sizes and offsets (not size_t)
		wgpu::BufferUsage usage_ = wgpu::BufferUsage::None;
		std::string label_;
	};
}