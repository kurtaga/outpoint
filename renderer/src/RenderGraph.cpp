#include "renderer/RenderGraph.hpp"

namespace renderer
{

void RenderGraph::addPass(std::string_view label,
	std::function<void(RenderGraphBuilder&)> setup,
	std::function<void(RenderGraphResources&)> execute)
{
	RenderGraphPass& pass = passes_.emplace_back(RenderGraphPass{
		.label = std::string(label),
		.execute = std::move(execute)
	});

	RenderGraphBuilder builder(*this, pass);
	setup(builder);
}

void RenderGraph::compile()
{
	auto& entries = resources_.entries_;

	// Step 1: Count readers for each resource.
	for (auto& entry : entries)
	{
		entry.readerCount = 0;
	}

	for (auto& pass : passes_)
	{
		for (auto handle : pass.reads)
		{
			entries[handle].readerCount++;
		}
	}

	// Step 2: Initialize pass output counts.
	for (auto& pass : passes_)
	{
		pass.outputReaderCount = static_cast<uint32_t>(pass.writes.size());
	}

	// Step 3: Cull - flood fill from unreferenced resources.
	std::vector<RenderGraphResource> unreferenced;
	for (uint32_t i = 0; i < entries.size(); ++i)
	{
		if (entries[i].type == RenderGraphResourceType::Transient
			&& entries[i].readerCount == 0)
		{
			unreferenced.push_back(i);
		}
	}

	while (!unreferenced.empty())
	{
		auto handle = unreferenced.back();
		unreferenced.pop_back();

		for (auto& pass : passes_)
		{
			for (auto written : pass.writes)
			{
				if (written != handle)
				{
					continue;
				}

				pass.outputReaderCount--;

				if (pass.outputReaderCount == 0 && !pass.hasSideEffect)
				{
					for (auto read : pass.reads)
					{
						entries[read].readerCount--;

						if (entries[read].type == RenderGraphResourceType::Transient
							&& entries[read].readerCount == 0)
						{
							unreferenced.push_back(read);
						}
					}
				}
			}
		}
	}
}

void RenderGraph::execute()
{
	auto& entries = resources_.entries_;

	// Create all transient resources.
	for (auto& entry : entries)
	{
		if (entry.type == RenderGraphResourceType::Transient)
		{
			std::visit([&](auto& resource) { resource.create(device_); }, entry.data);
		}
	}

	// Run surviving passes in registration order.
	for (auto& pass : passes_)
	{
		if (pass.outputReaderCount > 0 || pass.hasSideEffect)
		{
			pass.execute(resources_);
		}
	}

	// Destroy all transient resources.
	for (auto& entry : entries)
	{
		if (entry.type == RenderGraphResourceType::Transient)
		{
			std::visit([&](auto& resource) { resource.destroy(); }, entry.data);
		}
	}
}

void RenderGraph::reset()
{
	passes_.clear();
	resources_.entries_.clear();
}

} // namespace renderer
