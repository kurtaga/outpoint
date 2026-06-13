#pragma once

#include "renderer/RenderGraph.hpp"

namespace renderer
{

// Pure usage recorder: declares how one pass touches resources that already
// exist in the graph (RenderGraph create/import). It never creates anything.
class RenderGraphBuilder
{
public:
	RenderGraphBuilder(RenderGraph& graph, RenderGraphPass& pass)
		: graph_(graph), pass_(pass)
	{
	}

	RenderGraphResource read(RenderGraphResource handle)
	{
		pass_.reads.push_back(handle);

		return handle;
	}

	[[nodiscard]] RenderGraphResource write(RenderGraphResource handle)
	{
		RenderGraphResourceEntry& entry = graph_.resources_.entry(handle);

		if (entry.type == RenderGraphResourceType::Imported)
		{
			setSideEffect();
		}

		pass_.reads.push_back(handle); // edge to the prior version

		const RenderGraphResource next = graph_.resources_.bump(handle);
		pass_.writes.push_back(next);

		return next; // advance the caller's handle to the new version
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
