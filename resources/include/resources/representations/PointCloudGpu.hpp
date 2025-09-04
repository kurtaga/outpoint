#pragma once

#include <webgpu/webgpu_cpp.h>

#include "rrc/Representation.hpp"
#include "renderer/Buffer.hpp"

namespace resources
{
	struct BufferGpu : rrc::Representation
	{
		renderer::Buffer buffer;

		const char* name() const override { return "BufferGpu"; }
	};

	struct PointCloudGpu : public BufferGpu
	{
		size_t count = 0;

		const char* name() const override { return "PointCloudGpu"; }
	};
}