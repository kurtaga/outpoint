#pragma once

#include <vector>

#include "core/Point.hpp"
#include "rrc/Representation.hpp"

namespace resources
{
	struct PointCloudCpu : rrc::Representation
	{
		//std::vector<float> positions; // Interleaved 3*N
		//std::vector<uint32_t>  colors;    

		std::vector<core::Point> points;

		PointCloudCpu() = default;

		PointCloudCpu(std::vector<core::Point> points)
			: points(points)
		{
			
		}

		const char* name() const override { return "PointCloudCpu"; }
	};
}