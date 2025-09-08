#pragma once

#include "core/DG.hpp"

namespace core
{
    // Directed acyclic graph
    template<typename N, typename E>
	class DAG : public DG<N, E>
    {
    public:
        using Base = DG<N, E>;

        using Base::addNode;

        using Base::removeNode;

        void addEdge(const N& from, const N& to, const E& value)
        {
            if (this->findPath(to, from))
            {
                throw std::runtime_error("Cycle detected!");
            }

            Base::addEdge(from, to, value);
        }

        using Base::removeEdge;

        using Base::successors;

        using Base::predecessors;

        using Base::findPath;

        // Kahn's algorithm
        std::vector<N> topologicalSort() const
        {
            std::vector<N> result;

            // Initialize indegrees for all nodes
            std::unordered_map<N, int> indegree;
            for (auto& [node, edges] : this->adjacency())
            {
                indegree.try_emplace(node, 0); // no-op if already exists

                for (auto& edge : edges)
                {
                    indegree.try_emplace(edge.to, 0); // no-op if already exists
                    indegree[edge.to]++;
                }
            }

            // Push all nodes with indegree 0 to the queue
            std::queue<N> queue;
            for (auto& [node, deg] : indegree)
            {
                if (deg == 0)
                {
                    queue.push(node);
                }
            }

            // Process the queue
            while (!queue.empty()) // queue always contains only nodes that have 0 indegree
            {
                N node = queue.front(); 
                queue.pop();

                result.push_back(node);

                for (auto& edge : this->adjacency().at(node))
                {
                    N successor = edge.to;
                    indegree[successor] -= 1;

                    if (indegree[successor] == 0)
                    {
                        queue.push(successor);
                    }
                }
            }

            // Check
            if (result.size() != indegree.size())
            {
                throw std::runtime_error("Topological sort failed, graph has a cycle");
            }

            return result;
        }

        using Base::print;

        // Getters
        using Base::adjacency;
    };
}