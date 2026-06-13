#include "renderer/RenderGraph.hpp"

#include <algorithm>
#include <functional>
#include <queue>

namespace renderer
{

void RenderGraph::compile()
{
	auto& nodes = resources_.nodes_;

	// Count.
	for (uint32_t passIndex = 0; passIndex < passes_.size(); passIndex++)
	{
		RenderGraphPass& pass = passes_[passIndex];

		for (RenderGraphResource handle : pass.reads)
		{
			nodes[handle].readerCount++;
		}

		for (RenderGraphResource handle : pass.writes)
		{
			// NOTE: write produces a new node always.
			nodes[handle].producer = static_cast<int32_t>(passIndex);
		}

		pass.outputReaderCount = static_cast<uint32_t>(pass.writes.size());
	}

	// Cull (from unreferenced resources).
	std::vector<RenderGraphResource> unreferenced;
	for (uint32_t nodeIndex = 0; nodeIndex < nodes.size(); nodeIndex++)
	{
		if (nodes[nodeIndex].readerCount == 0)
		{
			unreferenced.push_back(nodeIndex);
		}
	}

	while (!unreferenced.empty())
	{
		auto handle = unreferenced.back();
		unreferenced.pop_back();

		int32_t producerPassIndex = nodes[handle].producer;

		if (producerPassIndex < 0)
		{
			continue;
		}

		RenderGraphPass& producerPass = passes_[producerPassIndex];

		if (producerPass.hasSideEffect)
		{
			continue;
		}

		producerPass.outputReaderCount--;

		if (producerPass.outputReaderCount == 0)
		{
			for (RenderGraphResource previousHandle : producerPass.reads)
			{
				nodes[previousHandle].readerCount--;

				if (nodes[previousHandle].readerCount == 0)
				{
					unreferenced.push_back(previousHandle);
				}
			}
		}
	}

	// Order surviving passes so each runs after the passes that produce the
	// resources it reads (Kahn's algorithm over the read/write edges). A pass
	// depends on another when it reads a node that the other produced; the
	// version model guarantees these edges form a DAG.
	const uint32_t passCount = static_cast<uint32_t>(passes_.size());

	auto survives = [&](uint32_t i)
	{
		return passes_[i].outputReaderCount > 0 || passes_[i].hasSideEffect;
	};

	std::vector<std::vector<uint32_t>> dependents(passCount);
	std::vector<uint32_t> dependencyCount(passCount, 0);

	for (uint32_t passIndex = 0; passIndex < passCount; passIndex++)
	{
		if (!survives(passIndex))
		{
			continue;
		}

		// Distinct surviving passes this one reads from.
		std::vector<uint32_t> producers;
		for (RenderGraphResource handle : passes_[passIndex].reads)
		{
			int32_t producer = nodes[handle].producer;
			if (producer < 0)
			{
				continue;
			}

			uint32_t producerIndex = static_cast<uint32_t>(producer);
			if (producerIndex == passIndex || !survives(producerIndex))
			{
				continue;
			}

			if (std::ranges::find(producers, producerIndex) == producers.end())
			{
				producers.push_back(producerIndex);
			}
		}

		for (uint32_t producerIndex : producers)
		{
			dependents[producerIndex].push_back(passIndex);
			dependencyCount[passIndex]++;
		}
	}

	// Start from passes with no dependencies, taking ready passes in
	// registration order (smallest index first) so independent passes keep
	// their authored order.
	std::priority_queue<uint32_t, std::vector<uint32_t>, std::greater<>> ready;
	for (uint32_t passIndex = 0; passIndex < passCount; passIndex++)
	{
		if (survives(passIndex) && dependencyCount[passIndex] == 0)
		{
			ready.push(passIndex);
		}
	}

	sortedPasses_.clear();
	sortedPasses_.reserve(passCount);

	while (!ready.empty())
	{
		uint32_t passIndex = ready.top();
		ready.pop();

		sortedPasses_.push_back(passIndex);

		for (uint32_t dependent : dependents[passIndex])
		{
			if (--dependencyCount[dependent] == 0)
			{
				ready.push(dependent);
			}
		}
	}
}

void RenderGraph::execute()
{
	auto& entries = resources_.entries_;

	// Acquire all transient resources from the pool.
	for (auto& entry : entries)
	{
		if (entry.type == RenderGraphResourceType::Transient)
		{
			std::visit(
				[&](auto& resource)
				{
					resource.create(texturePool_, device_);
				}, entry.data);
		}
	}

	// Create command encoder.
	wgpu::CommandEncoder encoder = device_.createCommandEncoder("render_graph");
	RenderGraphContext context{ resources_, encoder };

	// Run surviving passes in dependency order (computed in compile()).
	for (uint32_t passIndex : sortedPasses_)
	{
		passes_[passIndex].execute(context);
	}

	// Submit commands.
	wgpu::CommandBuffer commands = encoder.Finish();
	device_.submit({ &commands, 1});

	// Release all transient resources back to the pool.
	for (auto& entry : entries)
	{
		if (entry.type == RenderGraphResourceType::Transient)
		{
			std::visit(
				[&](auto& resource)
				{
					resource.destroy(texturePool_);
				}, entry.data);
		}
	}
}

void RenderGraph::reset()
{
	passes_.clear();
	sortedPasses_.clear();
	resources_.nodes_.clear();
	resources_.entries_.clear();

	// New frame: age idle pooled textures and evict the stale ones.
	texturePool_.tick();
}

} // namespace renderer
