#pragma once

#include <algorithm>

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
	[[nodiscard]] RenderGraphResource create(T data)
	{
		RenderGraphResource handle =
			graph_.resources_.create(std::move(data));

		pass_.creates.push_back(handle);

		return handle;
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

		// Created by this pass?
		bool created = std::ranges::find(pass_.creates,
			handle) != pass_.creates.end();

		if (!created)
		{
			pass_.reads.push_back(handle); // edge to prior version
		}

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