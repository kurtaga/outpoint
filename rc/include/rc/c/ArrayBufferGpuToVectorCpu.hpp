#pragma once

#include "rc/r/ArrayBufferGpu.hpp"
#include "rc/r/VectorCpu.hpp"
#include "renderer/Allocator.hpp"

namespace rc
{
    template <typename T>
    struct ArrayBufferGpuToVectorCpu
    {
        renderer::Allocator& allocator;

        static_assert(std::is_trivially_copyable_v<T>, "T must be trivially copyable");

        void operator()(ArrayBufferGpu<T>& from, VectorCpu<T>& to) const
        {
            std::cout << "BufferGpu<" << typeid(T).name() << "> to VectorCpu<" << typeid(T).name() << ">" << std::endl;

            allocator.readBuffer<T>(from.buffer, to.data);
        }
    };
}