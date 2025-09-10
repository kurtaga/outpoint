#pragma once

#include "rrc/Representation.hpp"
#include "renderer/Buffer.hpp"
#include "renderer/Allocator.hpp"

namespace rc
{
	struct BufferGpu : rrc::Representation
	{
		renderer::Buffer buffer;

		BufferGpu() = default;

		BufferGpu(renderer::Allocator& allocator, uint64_t size)
		{
			buffer = allocator.createBuffer(size, wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::CopySrc
				| wgpu::BufferUsage::Vertex | wgpu::BufferUsage::Storage | wgpu::BufferUsage::Uniform);
		}

		const char* name() const override { return "BufferGpu"; }
	};

	struct PointCloudGpu : public BufferGpu
	{
		size_t count = 0;

		const char* name() const override { return "PointCloudGpu"; }
	};

	struct GaussianSplatGpu : public BufferGpu
	{
		size_t count = 0;

		GaussianSplatGpu() = default;

		GaussianSplatGpu(renderer::Allocator& allocator, uint64_t size, size_t c)
			: BufferGpu(allocator, size), count(c)
		{
		}

		const char* name() const override { return "GaussianSplatGpu"; }
	};
}