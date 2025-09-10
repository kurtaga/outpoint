#pragma once

#include "core/LasReader.hpp"

#include "rc/r/VectorCpu.hpp"
#include "rc/r/BufferGpu.hpp"
#include "renderer/Allocator.hpp"

namespace rc
{
    template <typename T>
    struct VectorCpuToBufferGpu
    {
        renderer::Allocator& allocator;

        static_assert(std::is_trivially_copyable_v<T>, "T must be trivially copyable");

        void operator()(VectorCpu<T>& from, BufferGpu& to) const
        {
            std::cout << "VectorCpu<" << typeid(T).name() << "> to BufferGpu" << std::endl;

            const size_t bytes = from.data.size() * sizeof(T);

            if (!to.buffer)
            {
                to = BufferGpu{ allocator, bytes };
            }

            allocator.writeBuffer(to.buffer, from.data.data(), bytes);
        }
    };

    template <typename T>
    struct BufferGpuToVectorCpu
    {
        renderer::Allocator& allocator;

        static_assert(std::is_trivially_copyable_v<T>, "T must be trivially copyable");

        void operator()(BufferGpu& from, VectorCpu<T>& to) const
        {
            //std::cout << "BufferGpu to VectorCpu<" << typeid(T).name() << ">" << std::endl;

            std::vector<uint8_t> bytes = allocator.readBuffer(from.buffer);

            const size_t byteSize = bytes.size();
            const size_t elemSize = sizeof(T);

            if (byteSize == 0)
            {
                to.data.clear();
                return;
            }

            const size_t count = byteSize / elemSize;
            to.data.resize(count);

            // 4) Copy (no aliasing UB; to.data is properly aligned for T)
            std::memcpy(to.data.data(), bytes.data(), count * elemSize);
        }
    };
    
    struct PointCloudCpuToPointCloudGpu
    {
        renderer::Allocator& allocator;

        void operator()(PointCloudCpu& from, PointCloudGpu& to) const
        {
            std::cout << "PointCloudCpu to PointCloudGpu" << std::endl;
            to.count = from.data.size();

            uint64_t sizeInBytes = from.data.size() * sizeof(core::Point);

            if (!to.buffer)
            {
                to.buffer = allocator.createBuffer(sizeInBytes, wgpu::BufferUsage::CopyDst 
                    | wgpu::BufferUsage::Vertex | wgpu::BufferUsage::Storage);
            }

            allocator.writeBuffer(to.buffer, from.data.data(), sizeInBytes);
        }
    };

    struct GaussianSplatCpuToGaussianSplatGpu
    {
        renderer::Allocator& allocator;

        void operator()(GaussianSplatCpu& from, GaussianSplatGpu& to) const
        {
            std::cout << "GaussianSplatCpu to GaussianSplatGpu" << std::endl;
            to.count = from.data.size();

            uint64_t sizeInBytes = from.data.size() * sizeof(core::Gaussian);

            if (!to.buffer)
            {
                to.buffer = allocator.createBuffer(sizeInBytes, wgpu::BufferUsage::CopyDst
                    | wgpu::BufferUsage::Vertex | wgpu::BufferUsage::Storage);
            }

            allocator.writeBuffer(to.buffer, from.data.data(), sizeInBytes);
        }
    };
}