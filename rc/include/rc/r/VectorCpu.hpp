#pragma once

#include <vector>

#include "rrc/Representation.hpp"

#include "core/Point.hpp"
#include "core/Gaussian.hpp"

namespace rc
{
	template <typename T>
	class VectorCpu : public rrc::Representation
	{
	public:
		std::vector<T> data;

		VectorCpu() = default;

		VectorCpu(std::vector<T> d)
			: data(d)
		{
		}

		const char* name() const override { return typeid(VectorCpu<T>).name(); }
	};

	using PointCloudCpu = VectorCpu<core::Point>;
	using GaussianSplatCpu = VectorCpu<core::Gaussian>;
}