#pragma once

#include "renderer/RenderGraph.hpp"

namespace renderer
{

class RenderGraphBuilder
{
public:
	RenderGraphBuilder(RenderGraph& graph, RenderGraphPass& pass)
		: graph_(graph), pass_(pass)
	{
	}

	template<typename T>
	RenderGraphResource create(std::string_view label, T data)
	{
		uint32_t index = static_cast<uint32_t>(graph_.resources_.size());
		graph_.resources_.push_back(RenderGraphResourceEntry{
			.label = std::string(label),
			.type = RenderGraphResourceType::Transient,
			.data = std::move(data)
		});
		pass_.creates.push_back(index);
		return index;
	}

	RenderGraphResource read(RenderGraphResource resource)
	{
		pass_.reads.push_back(resource);
		return resource;
	}

	RenderGraphResource write(RenderGraphResource resource)
	{
		pass_.writes.push_back(resource);

		// Auto-detect side effect when writing to an imported resource.
		if (graph_.resources_[resource].type == RenderGraphResourceType::Imported)
		{
			pass_.hasSideEffect = true;
		}

		return resource;
	}

	void setSideEffect()
	{
		pass_.hasSideEffect = true;
	}

private:
	RenderGraph& graph_;
	RenderGraphPass& pass_;
};

} // namespace renderer
