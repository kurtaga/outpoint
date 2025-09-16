#pragma once

#include "rrc/Representation.hpp"
#include "rc/r/BufferGpu.hpp"

#include "core/Point.hpp"
#include "core/Gaussian.hpp"

namespace rc
{
	template <typename T>
	struct ArrayGpu : public BufferGpu
	{
		size_t count;
		size_t stride = sizeof(T);

		ArrayGpu() = default;

		ArrayGpu(wgpu::BufferUsage usage_)
			: BufferGpu(usage_)
		{
		}

		ArrayGpu(renderer::Allocator& allocator, uint64_t size, wgpu::BufferUsage usage = wgpu::BufferUsage::Storage)
			: BufferGpu(allocator, size, usage)
		{
			count = size / stride;
		}

		const char* name() const override { return "ArrayGpu"; }
	};

	using PointCloudGpu = ArrayGpu<core::Point>;
}