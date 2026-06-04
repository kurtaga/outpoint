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
		RenderGraphResource handle =
			graph_.resources_.create(std::move(data), label);

		pass_.creates.push_back(handle);

		return handle;
	}

	RenderGraphResource read(RenderGraphResource handle)
	{
		pass_.reads.push_back(handle);

		return handle;
	}

	void write(RenderGraphResource& handle)
	{
		RenderGraphResourceEntry& entry = graph_.resources_.entry(handle);

		if (entry.type == RenderGraphResourceType::Imported)
		{
			pass_.hasSideEffect = true;
		}

		pass_.reads.push_back(handle); // writing reads the prior version first
		RenderGraphResource next = graph_.resources_.bump(handle);
		pass_.writes.push_back(next);

		handle = next; // advance the caller's handle to the new version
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
