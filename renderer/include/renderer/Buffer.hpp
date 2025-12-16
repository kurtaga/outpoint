#pragma once

#include <iostream>
#include <cstdint>
#include <string>
#include <vector>

#include <webgpu/webgpu_cpp.h>

namespace renderer
{
	enum class BufferUsage
	{
		None,
		Upload,
		Readback,
		Uniform,
		Storage,
		Vertex,
		Index
	};

	wgpu::BufferUsage to_wgpu(BufferUsage usage);

	const char* to_string(BufferUsage usage);


	struct BufferDesc
	{
		// Bytes, also Dawn uses uint64_t for all GPU buffer
		// sizes and offsets (not size_t)
		uint64_t size = 0;
		BufferUsage usage = BufferUsage::None;
		std::string label = "";
	};

	class Buffer
	{
	public:
		Buffer() = default;

		Buffer(wgpu::Buffer handle, BufferDesc desc)
			: handle_(handle), desc_(std::move(desc))
		{
		}

		~Buffer()
		{
			// Drops the reference, GPU memory freed,
			// when internal refcount hits zero
			handle_ = nullptr;
		}

		// Delete copy
		Buffer(const Buffer&) = delete;

		// Delete copy assignment
		Buffer& operator=(const Buffer&) = delete;

		// Move constructor
		Buffer(Buffer&& other) noexcept
			: handle_(other.handle_), desc_(std::move(other.desc_))
		{
			other.handle_ = nullptr;
		}

		// Move assignment
		Buffer& operator=(Buffer&& other) noexcept
		{
			if (this != &other)
			{
				// Release currently owned resource
				handle_ = nullptr;

				// Steal other's state
				handle_ = other.handle_;
				desc_ = std::move(other.desc_);

				// Leave other in valid empty state
				other.handle_ = nullptr;
			}
			return *this;
		}

		explicit operator bool() const { return static_cast<bool>(handle_); }

		bool canCopyTo()  const { return (to_wgpu(desc_.usage) & wgpu::BufferUsage::CopyDst) != 0; }
		bool canCopyFrom()  const { return (to_wgpu(desc_.usage) & wgpu::BufferUsage::CopySrc) != 0; }
		bool canWrite() const { return (to_wgpu(desc_.usage) & wgpu::BufferUsage::MapWrite) != 0; }
		bool canRead() const { return (to_wgpu(desc_.usage) & wgpu::BufferUsage::MapRead) != 0; }

		// Getters
		wgpu::Buffer& handle() { return handle_; }
		const wgpu::Buffer& handle() const { return handle_; }
		uint64_t size() const { return desc_.size; }
		BufferUsage usage() const { return desc_.usage; }
		std::string& label() { return desc_.label; }
		const std::string& label() const { return desc_.label; }
		
	private:
		wgpu::Buffer handle_;
		
		BufferDesc desc_;
	};
}