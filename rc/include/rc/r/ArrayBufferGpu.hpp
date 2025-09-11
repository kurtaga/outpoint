#pragma once

#include "rrc/Representation.hpp"
#include "rc/r/BufferGpu.hpp"

#include "core/Point.hpp"
#include "core/Gaussian.hpp"

namespace rc
{
	template <typename T>
	struct ArrayBufferGpu : public BufferGpu
	{
		size_t count;
		size_t stride = sizeof(T);

		ArrayBufferGpu() = default;

		ArrayBufferGpu(wgpu::BufferUsage usage_)
			: BufferGpu(usage_)
		{
		}

		ArrayBufferGpu(renderer::Allocator& allocator, uint64_t size, wgpu::BufferUsage usage = wgpu::BufferUsage::Storage)
			: BufferGpu(allocator, size, usage)
		{
			count = size / stride;
		}

		const char* name() const override { return "ArrayBufferGpu"; }
	};

	using PointCloudGpu = ArrayBufferGpu<core::Point>;
	using GaussianSplatGpu = ArrayBufferGpu<core::Gaussian>;
}