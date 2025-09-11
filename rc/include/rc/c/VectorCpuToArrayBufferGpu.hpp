#pragma once

#include "rc/r/VectorCpu.hpp"
#include "rc/r/ArrayBufferGpu.hpp"
#include "renderer/Allocator.hpp"

namespace rc
{
    template <typename T>
    struct VectorCpuToArrayBufferGpu
    {
        renderer::Allocator& allocator;

        static_assert(std::is_trivially_copyable_v<T>, "T must be trivially copyable");

        void operator()(VectorCpu<T>& from, ArrayBufferGpu<T>& to) const
        {
            std::cout << "VectorCpu<" << typeid(T).name() << "> to BufferGpu<" << typeid(T).name() << ">" << std::endl;

            const size_t bytes = from.data.size() * sizeof(T);

            if (!to.buffer)
            {
                // TODO: either template usage in BufferGpu or think of some other smart approach (factories?)
                to = ArrayBufferGpu<T>{ allocator, bytes, wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::CopySrc |
                wgpu::BufferUsage::Storage | wgpu::BufferUsage::Vertex };
            }

            allocator.writeBuffer(to.buffer, from.data.data(), bytes);
        }
    };
}