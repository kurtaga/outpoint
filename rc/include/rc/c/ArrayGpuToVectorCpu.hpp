#pragma once

#include "rc/r/ArrayGpu.hpp"
#include "rc/r/VectorCpu.hpp"
#include "renderer/Allocator.hpp"

namespace rc
{
    template <typename T>
    struct ArrayGpuToVectorCpu
    {
        renderer::Allocator& allocator;

        static_assert(std::is_trivially_copyable_v<T>, "T must be trivially copyable");

        void operator()(ArrayGpu<T>& from, VectorCpu<T>& to) const
        {
            std::cout << "ArrayGpu<" << typeid(T).name() << "> to VectorCpu<" << typeid(T).name() << ">" << std::endl;

            allocator.readBuffer<T>(from.buffer, to.data);
        }
    };
}