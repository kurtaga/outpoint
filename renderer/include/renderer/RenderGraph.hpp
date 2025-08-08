#pragma once

#include <string>
#include <vector>
#include <functional>
#include <iostream>

#include <renderer/GraphNode.hpp>

namespace renderer
{
	class RenderGraph
	{
	public:
		RenderGraph() = default;
		~RenderGraph() = default;

		GraphNode* addNode(const std::string& name, std::function<void()> callback)
		{
			nodes_.emplace_back(name, callback);
			return &nodes_.back();
		}
		
		void execute()
		{
			for (GraphNode node : nodes_)
			{
				std::cout << "Executing Node: " << node.getName()<< std::endl;
				node.execute();
			}
		}
	
	private:
		std::vector<GraphNode> nodes_;
	};
}