#pragma once

#include <webgpu/webgpu_cpp.h>

#include "rrc/Representation.hpp"
#include "renderer/GpuBuffer.hpp"

namespace resources
{

	struct PointCloudGpu : rrc::Representation
	{
		renderer::GpuBuffer buffer;
		size_t count = 0;
			
		const char* name() const override { return "PointCloudGpu"; }
	};
}