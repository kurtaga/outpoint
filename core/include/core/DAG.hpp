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
    };
}