#pragma once

#include "rrc/Representation.hpp"
#include "renderer/Buffer.hpp"

namespace rc
{
	struct BufferGpu : rrc::Representation
	{
		renderer::Buffer buffer;

		BufferGpu() = default;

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

		const char* name() const override { return "GaussianSplatGpu"; }
	};
}