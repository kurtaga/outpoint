#include "renderer/RenderGraph.hpp"

#include <string>
#include <functional>

#include <renderer/ResourceId.hpp>
#include <renderer/RenderPassBuilder.hpp>
#include <renderer/ComputePassBuilder.hpp>

namespace renderer
{
	void RenderGraph::addPass(std::string name, std::function<void(ComputePassBuilder&)> setup)
	{
		ComputePassBuilder builder{ *this, std::move(name) };

		setup(builder);
	}

	void RenderGraph::addPass(std::string name, std::function<void(RenderPassBuilder&)> setup)
	{
		RenderPassBuilder builder{ *this, std::move(name) };

		setup(builder);
	}

	void RenderGraph::compile()
	{
		// Get reachable nodes from the outputs
		std::unordered_set<LogicalGraphNode> reachable;
		{
			std::queue<LogicalGraphNode> work;
			
			// Start with outputs
			for (const ResourceId& output : outputs_)
			{
				work.push(output);
			}

			// Follow predeccessors
			while (!work.empty())
			{
				auto node = work.front();
				work.pop();
				if (reachable.insert(node).second)
				{
					for (auto& pred : logicalGraph_.predecessors(node))
					{
						work.push(pred);
					}
				}
			}
		}

		// Build execution graph
		for (const auto& node : reachable)
		{
			if (auto* pass = std::get_if<Pass*>(&node)) // only add passes to the execution graph
			{
				executionGraph_.addNode(*pass); // add pass

				// Follow the pass
				for (const auto& edge : logicalGraph_.successors(node))
				{
					// Pass should always lead to a resource
					if (auto* resourceId = std::get_if<ResourceId>(&edge.to))
					{
						// Find passes that consume this resource
						for (const auto& resEdge : logicalGraph_.successors(*resourceId))
						{
							if (auto* consumer = std::get_if<Pass*>(&resEdge.to))
							{
								if (*consumer != *pass) // avoid self-loops
								{
									executionGraph_.addEdge(*pass, *consumer, {});
								}
							}
						}
					}
				}
			}
		}

		executionOrder_.clear();

		auto sortedPasses = executionGraph_.topologicalSort();
		for (auto& pass : sortedPasses)
		{
			executionOrder_.push_back(pass);
		}

		// Debugging
		printLogical();
		printExecution();
	}

	void RenderGraph::execute(Device& device, wgpu::CommandEncoder& encoder, rrc::Registry& registry)
	{
		for (Pass* pass : executionOrder_)
		{
			pass->execute(device, encoder, registry);

			// After pass execution, commit all resources this pass wrote
			for (auto edge : logicalGraph().successors(pass))
			{
				if (std::holds_alternative<ResourceId>(edge.to))
				{
					const auto& resourceId = std::get<ResourceId>(edge.to);

					registry.commit(resourceId.name, resourceId.type);
				}
			}
		}
	}

	void RenderGraph::printExecution()
	{
		std::cout << "Execution graph: " << std::endl;

		auto nodePrinter = [](const ExecutionGraphNode& node) -> std::string
			{
				return node->name();
			};
		auto edgePrinter = [](const ExecutionGraphEdge&) -> std::string
			{
				return "";
			};

		executionGraph().print(nodePrinter, edgePrinter);
	}

	void RenderGraph::printLogical()
	{
		std::cout << "Logical graph: " << std::endl;

		auto nodePrinter = [](const LogicalGraphNode& node) -> std::string
			{
				if (std::holds_alternative<renderer::Pass*>(node))
				{
					Pass* pass = std::get<renderer::Pass*>(node);
					return std::string("Pass ") + pass->name();
				}
				else if (std::holds_alternative<renderer::ResourceId>(node))
				{
					ResourceId res = std::get<renderer::ResourceId>(node);
					return std::string("Resource ") + res.name;
				}
				return "";
			};

		auto edgePrinter = [](const LogicalGraphEdge& e) -> std::string
			{
				switch (e)
				{
				case ResourceAccess::Read:
					return "Read";
				case ResourceAccess::Write:
					return "Write";
				default:
					return "";
				}
			};

		logicalGraph().print(nodePrinter, edgePrinter);
	}
}