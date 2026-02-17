#include "renderer/RenderGraph.hpp"

namespace renderer
{

void RenderGraph::addPass(
	std::string_view label,
	std::function<void(RenderGraphBuilder&)> setup,
	std::function<void()> execute)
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
	// Step 1: Count readers for each resource.
	for (auto& entry : resources_)
	{
		entry.readerCount = 0;
	}

	for (auto& pass : passes_)
	{
		for (auto handle : pass.reads)
		{
			resources_[handle].readerCount++;
		}
	}

	// Step 2: Initialize pass output counts.
	for (auto& pass : passes_)
	{
		pass.outputReaderCount = static_cast<uint32_t>(pass.writes.size());
	}

	// Step 3: Cull - flood fill from unreferenced resources.
	std::vector<RenderGraphResource> unreferenced;
	for (uint32_t i = 0; i < resources_.size(); ++i)
	{
		if (resources_[i].type == RenderGraphResourceType::Transient
			&& resources_[i].readerCount == 0)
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
						resources_[read].readerCount--;

						if (resources_[read].type == RenderGraphResourceType::Transient
							&& resources_[read].readerCount == 0)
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
	// Create all transient resources.
	for (auto& entry : resources_)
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
			pass.execute();
		}
	}

	// Destroy all transient resources.
	for (auto& entry : resources_)
	{
		if (entry.type == RenderGraphResourceType::Transient)
		{
			std::visit([&](auto& resource) { resource.destroy(); }, entry.data);
		}
	}
}

} // namespace renderer
