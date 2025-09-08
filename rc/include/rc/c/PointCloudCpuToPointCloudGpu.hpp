#pragma once

#include "core/LasReader.hpp"

#include "rc/r/VectorCpu.hpp"
#include "rc/r/BufferGpu.hpp"
#include "renderer/Allocator.hpp"

namespace rc
{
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