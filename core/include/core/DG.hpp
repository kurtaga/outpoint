#pragma once

#include <iostream>
#include <string>
#include <vector>
#include <queue>
#include <unordered_map>
#include <unordered_set>
#include <optional>
#include <algorithm>
#include <functional>

namespace core
{
	// Directed graph
	template <typename N, typename E>
	class DG
	{
	public:
		struct Edge
		{
			N to;
			E value;
		};

		// findPath() return struct
		struct PathStep
		{
			N from;
			N to;
			E value;
		};

		void addNode(const N& node)
		{
			adjacency_.try_emplace(node); // no-op if already exists
		}

		void removeNode(const N& node)
		{
			adjacency_.erase(node); // remove outgoing edges

			// Remove incoming edges from other nodes
			for (auto& [from, edges] : adjacency_)
			{
				// "erase" removes elements between two iterators
				edges.erase(
					// "remove_if" rearranges the vector so that all elements matching the predicate
					// are moved to the end. It returns an iterator to the first moved (removed) element.
					std::remove_if(edges.begin(), edges.end(),
						[&](const Edge& edge)
						{
							return edge.to == node;
						}
					),
					edges.end());
			}
		}

		void addEdge(const N& from, const N& to, const E& value)
		{
			addNode(from);
			addNode(to);

			adjacency_[from].push_back(Edge{ to, value });
		}

		void removeEdge(const N& from, const N& to)
		{
			auto it = adjacency_.find(from);
			if (it == adjacency_.end())
			{
				return;
			}

			auto& edges = it->second;

			edges.erase(
				std::remove_if(edges.begin(), edges.end(),
					[&](const Edge& edge)
					{
						return edge.to == to;
					}
				),
				edges.end());
		}

		const std::vector<Edge>& successors(const N& node) const
		{
			const std::vector<Edge> empty{};
			auto it = adjacency_.find(node);
			return (it != adjacency_.end()) ? it->second : empty;
		}

		std::vector<N> predecessors(const N& node) const
		{
			std::vector<N> result;
			for (auto& [from, edges] : adjacency_)
			{
				for (auto& e : edges)
				{
					if (e.to == node)
					{
						result.push_back(from);
					}
				}
			}
			return result;
		}

		// BFS to find the shortest path
		std::optional<std::vector<PathStep>> findPath(const N& from, const N& to)
		{
			if (adjacency_.find(from) == adjacency_.end() || adjacency_.find(to) == adjacency_.end())
			{
				return std::nullopt; // nodes aren't added
			}

			std::queue<std::vector<PathStep>> queue; // each element is a full path to explore
			std::unordered_set<N> visited; // to avoid revisiting the same node

			queue.push(std::vector<PathStep>{});

			while (!queue.empty())
			{
				std::vector<PathStep> currentPath = queue.front(); // take the front-most element (FIFO)
				queue.pop(); // remove the front-most element

				// Current node is the last node in the current path
				const N& currentNode = currentPath.empty() ? from : currentPath.back().to;

				if (currentNode == to)
				{
					return currentPath; // found a path
				}

				if (visited.contains(currentNode))
				{
					continue; // skip this path if the current node was already visited
				}

				visited.insert(currentNode); // mark current node as visited

				// Explore neighbours
				auto it = adjacency_.find(currentNode);
				if (it != adjacency_.end())
				{
					for (const auto& edge : it->second)
					{
						if (visited.contains(edge.to))
						{
							continue; // skip already visited nodes
						}

						// Extend the current path with new neigbour
						std::vector<PathStep> newPath = currentPath;
						newPath.push_back(PathStep{ currentNode, edge.to, edge.value });
						queue.push(std::move(newPath));
					}
				}
			}

			return std::nullopt;
		}

		void print(std::function<std::string(const N&)> nodeToString,
			std::function<std::string(const E&)> edgeToString = [](const E&) { return ""; }) const
		{
			std::cout << "============= Graph =============" << std::endl;
			for (const auto& [node, edges] : adjacency_)
			{
				std::cout << "Node " << nodeToString(node) << " -> { ";
				for (const auto& edge : edges)
				{
					std::cout << nodeToString(edge.to);
					std::string ev = edgeToString(edge.value);
					if (!ev.empty())
					{
						std::cout << " [" << ev << "]";
					}
					std::cout << " ";
				}
				std::cout << "}\n";
			}
			std::cout << "=================================" << std::endl;
		}

		// Getters
		const std::unordered_map<N, std::vector<Edge>>& adjacency() const { return adjacency_; }

	private:
		std::unordered_map<N, std::vector<Edge>> adjacency_;
	};
}