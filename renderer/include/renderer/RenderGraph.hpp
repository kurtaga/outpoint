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
		using Node = std::variant<Pass*, RenderGraphResource*>;
		using Edge = ResourceGraphResourceAccess;

		RenderGraph() = default;
		~RenderGraph() = default;

		template<typename T>
		RenderGraphResource& addResource(std::string name)
		{
			return addResource(std::move(name), typeid(T));
		}

		RenderGraphResource& addResource(std::string name, std::type_index type)
		{
			RenderGraphResource resource{ std::move(name), type };
			resources_.push_back(resource);
			
			return resources_.back();
		}

		void markInput(RenderGraphResource& resource)
		{
			inputs_.insert(&resource);
		}

		void markOutput(RenderGraphResource& resource)
		{
			outputs_.insert(&resource);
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

		template <typename T>
		void printVector(const std::vector<T>& vec, const std::string& label = "")
		{
			if (!label.empty()) {
				std::cout << label << ": ";
			}
			std::cout << "[";
			for (size_t i = 0; i < vec.size(); ++i) {
				std::cout << vec[i];
				if (i + 1 < vec.size()) {
					std::cout << ", ";
				}
			}
			std::cout << "]\n";
		}

		template <>
		void printVector<Pass*>(const std::vector<Pass*>& v, const std::string& label)
		{
			if (!label.empty()) std::cout << label << ": ";
			std::cout << "[";
			for (size_t i = 0; i < v.size(); ++i) {
				std::cout << v[i]->name();
				if (i + 1 < v.size()) std::cout << " -> ";
			}
			std::cout << "]\n";
		}

		void compile()
		{
			// Step 1: gather all nodes reachable from outputs
			std::queue<Node> work; // nodes to explore with bfs

			for (RenderGraphResource* out : outputs_)
			{
				work.push(out); // start from all outputs
			}

			std::cout << "work size: " << work.size() << std::endl;

			std::unordered_set<Node> reachable; // anything reachable from outputs

			while (!work.empty())
			{
				Node n = work.front();
				work.pop();

				auto [_, inserted] = reachable.insert(n);
				if (inserted) // if node was not alredy inserted, thus explored
				{
					for (auto pred : graph_.predecessors(n))
					{
						work.push(pred);
					}
				}
			}

			for (auto& n : reachable) {
				if (std::holds_alternative<RenderGraphResource*>(n)) {
					auto& res = std::get<RenderGraphResource*>(n);
					std::cout << "Resource: " << res->name << std::endl;
				}
				else if (std::holds_alternative<Pass*>(n)) {
					auto* pass = std::get<Pass*>(n);
					std::cout << "Pass: " << pass->name() << std::endl;
				}
			}

			// Step 2: topological sort restricted to reachable nodes
			std::unordered_map<Pass*, int> indegree;

			for (auto& [node, edges] : graph_.adjacency())
			{
				if (!reachable.count(node))
				{
					continue; // skip nodes that are not reachable
				}

				for (auto& edge : edges)
				{
					if (!reachable.count(edge.to))
					{
						continue; // skip edges to nodes that are not reachable
					}

					if (auto pass = std::get_if<Pass*>(&edge.to))
					{
						// Only count as dependency if the "from" is not an input resource
						if (std::holds_alternative<RenderGraphResource*>(node))
						{
							auto res = std::get<RenderGraphResource*>(node);
							if (!inputs_.count(res))
							{
								indegree[*pass]++;
							}
						}

					}
				}
			}

			// print indegree
			for (auto& [pass, deg] : indegree)
			{
				std::cout << "Pass: " << pass->name() << ", indegree: " << deg << std::endl;
			}
			
			// Queue of passes with no incoming edges, i.e. ready to execute
			std::queue<Pass*> q;
			for (auto& uptr : passes_)
			{
				Pass* p = uptr.get();
				if (reachable.count(p) && indegree[p] == 0)
				{
					q.push(p);
				}
			}
			
			// print queue
			std::queue<Pass*> copy = q;
			std::cout << "Queue: ";
			while (!copy.empty()) {
				Pass* p = copy.front();
				std::cout << p->name() << " ";
				copy.pop();
			}
			std::cout << std::endl;

			std::vector<Pass*> ordered;  // topologically sorted passes

			while (!q.empty())
			{
				Pass* p = q.front();
				q.pop();
				ordered.push_back(p);

				Node node = p;
				for (auto& edge : graph_.adjacency().at(node)) {
					Node succNode = edge.to;

					if (std::holds_alternative<RenderGraphResource*>(succNode)) {
						auto* res = std::get<RenderGraphResource*>(succNode);
						// Look at passes that read this resource
						for (auto& resEdge : graph_.adjacency().at(succNode)) {
							if (auto succPass = std::get_if<Pass*>(&resEdge.to)) {
								if (--indegree[*succPass] == 0) {
									q.push(*succPass);
								}
							}
						}
					}
					else if (auto succPass = std::get_if<Pass*>(&succNode)) {
						// In case your graph has direct pass->pass edges
						if (--indegree[*succPass] == 0) {
							q.push(*succPass);
						}
					}
				}
			}

			executionOrder_ = std::move(ordered);

			printVector<Pass*>(executionOrder_, "execution: ");
		}

		void execute(const ComputeExecuteContext& computeContext, const RenderExecuteContext& renderContext)
		{
			for (Pass* pass : executionOrder_)
			{
				if (auto computePass = dynamic_cast<ComputePass*>(pass))
				{
					computePass->execute(computeContext);
				}
				else if (auto renderPass = dynamic_cast<RenderPass*>(pass))
				{
					renderPass->execute(renderContext);
				}
				else
				{
					throw std::runtime_error("Unknown pass type");
				}
			}
		}

		// Getters
		std::vector<std::unique_ptr<Pass>>& passes() { return passes_; }
		core::DAG<Node, Edge>& graph() { return graph_; }
	
	private:
		std::vector<Pass*> executionOrder_;
		std::vector<std::unique_ptr<Pass>> passes_; // owns memory/lifetime of the passes
		std::vector<RenderGraphResource> resources_;
		std::unordered_set<RenderGraphResource*, std::hash<RenderGraphResource*>> inputs_;
		std::unordered_set<RenderGraphResource*, std::hash<RenderGraphResource*>> outputs_;
		core::DAG<Node, Edge> graph_;
	};
}