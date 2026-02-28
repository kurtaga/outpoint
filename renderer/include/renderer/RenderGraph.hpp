#pragma once

#include <vector>
#include <functional>

#include "renderer/Device.hpp"
#include "renderer/RenderGraphResources.hpp"
#include "renderer/detail/RenderGraphPass.hpp"

namespace renderer
{

class RenderGraphBuilder;

class RenderGraph
{
public:
	RenderGraph(Device& device)
		: device_(device)
	{
	}

	RenderGraph(const RenderGraph& other) = delete;
	RenderGraph& operator=(const RenderGraph& other) = delete;

	RenderGraph(RenderGraph&& other) noexcept = default;
	RenderGraph& operator=(RenderGraph&& other) noexcept = default;

	RenderGraphResources& resources() { return resources_; }

	void addPass(std::string_view label,
		std::function<void(RenderGraphBuilder&)> setup,
		std::function<void(RenderGraphResources&)> execute);

	void compile();

	void execute();

	void reset();

private:
	friend class RenderGraphBuilder;

	Device& device_;

	std::vector<RenderGraphPass> passes_;
	RenderGraphResources resources_;
};

} // namespace renderer

#include "renderer/detail/RenderGraphBuilder.hpp"
