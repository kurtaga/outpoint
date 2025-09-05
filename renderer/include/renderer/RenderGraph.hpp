#pragma once

#include <string>
#include <vector>
#include <functional>
#include <iostream>
#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <typeindex>

#include <core/DAG.hpp>
#include <rrc/Representation.hpp>
#include <renderer/Pass.hpp>
#include <renderer/PassBuilder.hpp>
#include <renderer/RenderGraphResource.hpp>

namespace renderer
{
	class RenderGraph
	{
	public:
		using LogicalGraphNode = std::variant<Pass*, ResourceHandle>;
		using LogicalGraphEdge = ResourceAccess;

		using ExecutionGraphNode = Pass*;
		using ExecutionGraphEdge = std::monostate; // trivial empty struct

		RenderGraph() = default;
		~RenderGraph() = default;

		template<typename T>
		void input(const std::string& name)
		{
			inputs_.insert({ name, typeid(T) });
		}

		template<typename T>
		void output(const std::string& name)
		{
			outputs_.insert({ name, typeid(T) });
		}


		void addPass(std::string name, std::function<void(ComputePassBuilder&)> setup)
		{
			ComputePassBuilder builder{ *this, std::move(name) };
			
			setup(builder);
		}

		void addPass(std::string name, std::function<void(RenderPassBuilder&)> setup)
		{
			RenderPassBuilder builder{ *this, std::move(name) };

			setup(builder);
		}

		void printExecution()
		{
			auto nodePrinter = [](const ExecutionGraphNode& node) -> std::string {
				return node->name();
			};
			auto edgePrinter = [](const ExecutionGraphEdge&) -> std::string {
				return "";
			};
			executionGraph().printGraph(nodePrinter, edgePrinter);
		}

		void printLogical() {
			auto nodePrinter = [](const LogicalGraphNode& node) -> std::string { 
				if (std::holds_alternative<renderer::Pass*>(node)) 
				{ // static cast to Pass* 
					Pass* pass = std::get<renderer::Pass*>(node);
					return std::string("Pass ") + pass->name();
				} 
				else if (std::holds_alternative<renderer::ResourceHandle>(node))
				{ 
					ResourceHandle res = std::get<renderer::ResourceHandle>(node);
					return std::string("Resource ") + res.name; 
				} 
				return "";
			};

			auto edgePrinter = [](const LogicalGraphEdge& e) -> std::string { 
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
			logicalGraph().printGraph(nodePrinter, edgePrinter); 
		}

		// todo: redo
		void compile()
		{
			printLogical();
			// Step 1: mark reachable logical nodes
			std::unordered_set<LogicalGraphNode> reachable;
			{
				std::queue<LogicalGraphNode> work;
				for (const ResourceHandle& out : outputs_)
				{
					work.push(out);
				}
				while (!work.empty()) {
					auto n = work.front();
					work.pop();
					if (reachable.insert(n).second) {
						for (auto& pred : logicalGraph_.predecessors(n)) {
							work.push(pred);
						}
					}
				}
			}

			// Step 2: collapse resources -> build executionGraph_
			for (auto& [node, edges] : logicalGraph_.adjacency()) {
				if (!reachable.count(node)) continue;

				if (auto* pass = std::get_if<Pass*>(&node)) {
					executionGraph_.addNode(*pass);

					for (auto& edge : edges) {
						if (!reachable.count(edge.to)) continue;

						if (std::holds_alternative<ResourceHandle>(edge.to)) {
							auto res = std::get<ResourceHandle>(edge.to);
							// Follow resource to its consumers
							for (auto& resEdge : logicalGraph_.adjacency().at(edge.to)) {
								if (auto* consumer = std::get_if<Pass*>(&resEdge.to)) {
									if (*consumer != *pass) {   // prevent self-loop
										executionGraph_.addEdge(*pass, *consumer, {});
									}
								}
							}
						}
					}
				}
			}
			printExecution();
			// Step 3: topo sort the executionGraph_
			executionOrder_.clear();
			auto sorted = executionGraph_.topologicalSort();
			for (auto& n : sorted) {
				executionOrder_.push_back(n); // n is Pass*
			}
		}

		void execute(Device& device, wgpu::CommandEncoder& encoder, rrc::Registry& registry)
		{
			for (Pass* pass : executionOrder_)
			{
				pass->execute(device, encoder, registry);
			}
		}

		// Getters
		std::vector<std::unique_ptr<Pass>>& passes() { return passes_; }
		core::DG<LogicalGraphNode, LogicalGraphEdge>& logicalGraph() { return logicalGraph_; }
		core::DAG<ExecutionGraphNode, ExecutionGraphEdge>& executionGraph() { return executionGraph_; }
	
	private:
		// Owns memory and lifetime of passes and resources
		std::vector<std::unique_ptr<Pass>> passes_; // passes need to be on the heap due to polymorphism

		std::unordered_set<ResourceHandle> inputs_;
		std::unordered_set<ResourceHandle> outputs_;

		core::DG<LogicalGraphNode, LogicalGraphEdge> logicalGraph_;
		core::DAG<ExecutionGraphNode, ExecutionGraphEdge> executionGraph_;
		
		std::vector<Pass*> executionOrder_;
	};
}