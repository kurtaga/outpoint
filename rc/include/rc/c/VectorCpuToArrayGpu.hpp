#pragma once

#include "rc/r/VectorCpu.hpp"
#include "rc/r/ArrayGpu.hpp"
#include "rc/r/GaussianSplatGpu.hpp"
#include "renderer/Allocator.hpp"

namespace rc
{
    template <typename T>
    struct VectorCpuToArrayGpu
    {
        renderer::Allocator& allocator;

        static_assert(std::is_trivially_copyable_v<T>, "T must be trivially copyable");

        void operator()(VectorCpu<T>& from, ArrayGpu<T>& to) const
        {
            std::cout << "VectorCpu<" << typeid(T).name() << "> to ArrayGpu<" << typeid(T).name() << ">" << std::endl;

            const size_t bytes = from.data.size() * sizeof(T);

            if (!to.buffer)
            {
                // TODO: either template usage in BufferGpu or think of some other smart approach (factories?)
                to = ArrayGpu<T>{ allocator, bytes, wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::CopySrc |
                wgpu::BufferUsage::Storage | wgpu::BufferUsage::Vertex };
            }

            allocator.writeBuffer(to.buffer, from.data.data(), bytes);
        }
    };

    static int nextPow2(size_t n)
    {
        int p = 1;
        while (p < n) p <<= 1;
        return p;
    }

    template <typename T>
    struct VectorCpuToGaussianSplatGpu
    {
        renderer::Allocator& allocator;

        static_assert(std::is_trivially_copyable_v<T>, "T must be trivially copyable");

        void operator()(VectorCpu<T>& from, GaussianSplatGpu& to) const
        {
            std::cout << "VectorCpu<" << typeid(T).name() << "> to GaussianSplatGpu" << std::endl;

            const size_t fromCount = from.data.size();

            const size_t countPow2 = nextPow2(fromCount);
            
            const size_t gaussiansBytes = fromCount * sizeof(T);
            const size_t indicesBytes = countPow2 * sizeof(uint32_t);
            const size_t depthsBytes = countPow2 * sizeof(float);

            std::vector<uint32_t> indices;
            indices.reserve(countPow2);
            for (size_t i = 0; i < countPow2; i++)
            {
                indices.push_back(i);
            }

            std::vector<float> depths;
            depths.resize(countPow2, 0.0f);

            if (to.count < fromCount)
            {
                to.count = fromCount;
                to.countPow2 = countPow2;
                to.gaussiansBuffer = allocator.createBuffer(gaussiansBytes, wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopyDst);
                to.indicesBuffer = allocator.createBuffer(indicesBytes, wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::CopySrc);
                to.depthsBuffer = allocator.createBuffer(depthsBytes, wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::CopySrc);
            }

            allocator.writeBuffer(to.gaussiansBuffer, from.data.data(), gaussiansBytes);
            allocator.writeBuffer(to.indicesBuffer, indices.data(), indicesBytes);
            allocator.writeBuffer(to.depthsBuffer, depths.data(), depthsBytes);
        }
    };
}