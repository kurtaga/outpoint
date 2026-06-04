#pragma once

#include <string>
#include <vector>
#include <functional>
#include "renderer/detail/RenderGraphContext.hpp"

namespace renderer
{

struct RenderGraphPass
{
	std::string label;

	std::vector<RenderGraphResource> creates;
	std::vector<RenderGraphResource> reads;
	std::vector<RenderGraphResource> writes;

	uint32_t outputReaderCount = 0;
	bool hasSideEffect = false;

	std::function<void(RenderGraphContext&)> execute;
};

} // namespace renderer
