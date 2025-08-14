#pragma once

#include <webgpu/webgpu_cpp.h>

#include "rrc/Representation.hpp"

namespace resources
{

	struct PointCloudGpu : rrc::Representation
	{
		wgpu::Buffer vertexBuffer{};
		wgpu::BufferUsage usage = wgpu::BufferUsage::Vertex | wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::CopySrc;
		uint64_t size = 0;
		uint64_t count = 0;

		const char* name() const override { return "PointCloudGpu"; }
	};
}