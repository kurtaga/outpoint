#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>
#include <functional>

#include "renderer/Device.hpp"
#include "renderer/RenderGraphResources.hpp"
#include "renderer/detail/RenderGraphPass.hpp"

namespace renderer
{

class RenderGraphBuilder;
class RenderGraphContext;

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
	RenderGraph& operator=(RenderGraph&& other) noexcept = delete;

	RenderGraphResources& resources() { return resources_; }

	// setup records the pass's reads/writes (runs synchronously here); execute
	// records GPU work later, during execute(). How you carry data from setup to
	// execute is up to you (capture it, or stash it in a component) — the graph
	// doesn't impose a Data type.
	void addPass(std::string_view label,
		std::function<void(RenderGraphBuilder&)> setup,
		std::function<void(RenderGraphContext&)> execute);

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

// Make <renderer/RenderGraph.hpp> the single entry point: anyone including it
// gets the builder (and, through RenderGraphPass, the context) too.
#include "renderer/detail/RenderGraphBuilder.hpp"
