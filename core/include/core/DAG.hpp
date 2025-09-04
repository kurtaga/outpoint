#pragma once

#include "DG.hpp"

namespace core
{
    template<typename N, typename E>
	class DAG : public DG<N, E>
    {
    public:
        using Base = DG<N, E>;
        using Base::addNode;
        using Base::removeNode;
        using Base::removeEdge;
        using Base::adjacency;
		using Base::successors;
        using Base::predecessors;
        using Base::findPath;

        void addEdge(const N& from, const N& to, const E& value)
        {
            if (this->findPath(to, from))
            {
                throw std::runtime_error("Cycle detected!");
            }

            Base::addEdge(from, to, value);
        }

        // Kahn's algorithm
        std::vector<N> topologicalSort() const
        {
            std::unordered_map<N, int> indegree;
            std::queue<N> q;
            std::vector<N> result;

            // 1. Initialize indegrees for all nodes
            for (auto& [node, edges] : this->adjacency()) {
                indegree.try_emplace(node, 0);
                for (auto& edge : edges) {
                    indegree.try_emplace(edge.to, 0);
                    indegree[edge.to]++;
                }
            }

            // 2. Push all nodes with indegree 0
            for (auto& [node, deg] : indegree) {
                if (deg == 0) {
                    q.push(node);
                }
            }

            // 3. Process queue
            while (!q.empty()) {
                N n = q.front();
                q.pop();
                result.push_back(n);

                for (auto& edge : this->adjacency().at(n)) {
                    N succ = edge.to;
                    if (--indegree[succ] == 0) {
                        q.push(succ);
                    }
                }
            }

            // Sanity check: cycle?
            if (result.size() != indegree.size()) {
                throw std::runtime_error("Topological sort failed: graph has a cycle");
            }

            return result;
        }

    };
}