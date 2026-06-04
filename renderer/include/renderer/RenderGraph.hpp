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

	template<typename Data>
	const Data& addPass(std::string_view label,
		std::function<void(RenderGraphBuilder&, Data&)> setup,
		std::function<void(const Data&, RenderGraphContext&)> execute);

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

namespace renderer
{

// Defined out-of-line so RenderGraphBuilder/RenderGraphContext are complete here.
template<typename Data>
const Data& RenderGraph::addPass(std::string_view label,
	std::function<void(RenderGraphBuilder&, Data&)> setup,
	std::function<void(const Data&, RenderGraphContext&)> execute)
{
	auto data = std::make_shared<Data>();

	RenderGraphPass& pass = passes_.emplace_back(RenderGraphPass{
		.label = std::string(label) });

	pass.execute = [execute = std::move(execute), data]
		(RenderGraphContext& context)
	{
		execute(*data, context);
	};

	RenderGraphBuilder builder(*this, pass);
	setup(builder, *data);

	return *data;
}

} // namespace renderer
