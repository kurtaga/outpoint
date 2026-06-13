#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "renderer/Device.hpp"
#include "renderer/RenderGraphResources.hpp"
#include "renderer/TexturePool.hpp"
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

	// Declarations: the graph declares that resources exist, passes declare
	// how they use them (RenderGraphBuilder read/write). Declaring allocates
	// nothing — transients are realized during execute(), from the recorded
	// usage; imports wrap an externally owned view the graph never manages.
	template<typename T>
	[[nodiscard]] RenderGraphResource create(T data, std::string_view label = "")
	{
		return resources_.create(std::move(data), label);
	}

	template<typename T>
	[[nodiscard]] RenderGraphResource import(T data, std::string_view label = "")
	{
		return resources_.import(std::move(data), label);
	}

	// setup records the pass's reads/writes against a builder (runs
	// synchronously here) and fills Data with the handles it recorded;
	// execute records GPU work later, during execute(), and receives Data
	// back read-only. Defined below the builder include — the body needs a
	// complete RenderGraphBuilder, and the builder needs a complete
	// RenderGraph, so the two definitions can't both sit inside their classes.
	template<typename Data, typename Setup, typename Execute>
	void addPass(std::string_view label, Setup setup, Execute execute);

	void compile();

	void execute();

	void reset();

private:
	friend class RenderGraphBuilder;

	Device& device_;

	std::vector<RenderGraphPass> passes_;
	// Surviving passes in dependency order, filled by compile(), walked by
	// execute(). Indices into passes_.
	std::vector<uint32_t> sortedPasses_;
	RenderGraphResources resources_;
	TexturePool texturePool_;
};

} // namespace renderer

// Make <renderer/RenderGraph.hpp> the single entry point: anyone including it
// gets the builder (and, through RenderGraphPass, the context) too.
#include "renderer/detail/RenderGraphBuilder.hpp"

namespace renderer
{

template<typename Data, typename Setup, typename Execute>
void RenderGraph::addPass(std::string_view label, Setup setup, Execute execute)
{
	auto data = std::make_shared<Data>();

	RenderGraphPass& pass = passes_.emplace_back(RenderGraphPass{
		.label = std::string(label) });

	pass.execute = [data, execute = std::move(execute)](
		RenderGraphContext& context)
	{
		execute(std::as_const(*data), context);
	};

	RenderGraphBuilder builder(*this, pass);
	setup(*data, builder);
}

} // namespace renderer