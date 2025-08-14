#pragma once

#include <vector>

#include "rrc/Representation.hpp"

namespace resources
{
	struct PointCloudCpu : rrc::Representation
	{
		std::vector<float> positions; // Interleaved 3*N
		std::vector<uint32_t>  colors;    

		const char* name() const override { return "PointCloudCpu"; }
	};
}