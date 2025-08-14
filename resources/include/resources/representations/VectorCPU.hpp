#pragma once

#include <vector>

#include "rrc/Representation.hpp"

namespace resources
{
	template <typename T>
	class VectorCPU : public rrc::Representation
	{
	public:
		std::vector<T> data;

		const char* name() const override { return typeid(VectorCPU<T>).name(); }
	};

	using VectorIntCPU = VectorCPU<int>;
}