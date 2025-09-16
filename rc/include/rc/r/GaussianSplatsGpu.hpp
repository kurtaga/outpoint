#pragma once

#include <vector>

#include "rrc/Representation.hpp"
#include "rc/r/GaussianSplatGpu.hpp"

namespace rc
{
	struct GaussianSplatsGpu : public rrc::Representation
	{
		std::vector<rc::GaussianSplatGpu*> gaussianSplats;

		GaussianSplatsGpu() = default;

		const char* name() const override { return "GaussianSplatsGpu"; }
	};
}