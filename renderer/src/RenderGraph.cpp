#include "renderer/RenderGraph.hpp"

namespace renderer
{

void RenderGraph::addPass(std::string_view label,
	std::function<void(RenderGraphBuilder&)> setup,
	std::function<void(RenderGraphContext&)> execute)
{
	RenderGraphPass& pass = passes_.emplace_back(RenderGraphPass{
		.label = std::string(label) });

	pass.execute = std::move(execute);

	// setup runs now: it records this pass's reads/writes/creates.
	RenderGraphBuilder builder(*this, pass);
	setup(builder);
}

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
}

void RenderGraph::execute()
{
	auto& entries = resources_.entries_;

	// Create all transient resources.
	for (auto& entry : entries)
	{
		if (entry.type == RenderGraphResourceType::Transient)
		{
			std::visit(
				[&](auto& resource)
				{
					resource.create(device_);
				}, entry.data);
		}
	}

	// Create command encoder.
	wgpu::CommandEncoder encoder = device_.createCommandEncoder("render_graph");
	RenderGraphContext context{ resources_, encoder };

	// Run surviving passes in registration order.
	for (auto& pass : passes_)
	{
		if (pass.outputReaderCount > 0 || pass.hasSideEffect)
		{
			pass.execute(context);
		}
	}

	// Submit commands.
	wgpu::CommandBuffer commands = encoder.Finish();
	device_.submit({ &commands, 1});

	// Destroy all transient resources.
	for (auto& entry : entries)
	{
		if (entry.type == RenderGraphResourceType::Transient)
		{
			std::visit(
				[&](auto& resource)
				{
					resource.destroy();
				}, entry.data);
		}
	}
}

void RenderGraph::reset()
{
	passes_.clear();
	resources_.nodes_.clear();
	resources_.entries_.clear();
}

} // namespace renderer
