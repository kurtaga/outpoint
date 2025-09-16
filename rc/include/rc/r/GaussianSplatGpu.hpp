#pragma once

#include "rrc/Representation.hpp"

#include "renderer/Buffer.hpp"

namespace rc
{
	struct GaussianSplatGpu : public rrc::Representation
	{
		renderer::Buffer gaussiansBuffer;
		renderer::Buffer indicesBuffer;
		renderer::Buffer depthsBuffer;

		size_t count = 0;
		size_t countPow2 = 0;

		GaussianSplatGpu() = default;

		const char* name() const override { return "GaussianSplatGpu"; }
	};
}