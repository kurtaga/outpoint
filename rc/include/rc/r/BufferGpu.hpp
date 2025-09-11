#pragma once

#include "rrc/Representation.hpp"
#include "renderer/Buffer.hpp"
#include "renderer/Allocator.hpp"

namespace rc
{
	struct BufferGpu : rrc::Representation
	{
		renderer::Buffer buffer;
		wgpu::BufferUsage usage = wgpu::BufferUsage::Storage;

		BufferGpu() = default;

		BufferGpu(wgpu::BufferUsage usage_)
			: usage(usage_)
		{
		}

		BufferGpu(renderer::Allocator& allocator, uint64_t size, wgpu::BufferUsage usage_)
			: usage(usage_)
		{
			buffer = allocator.createBuffer(size, usage);
		}

		const char* name() const override { return "BufferGpu"; }
	};
}