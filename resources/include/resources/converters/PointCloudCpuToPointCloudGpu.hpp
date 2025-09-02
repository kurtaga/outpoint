#pragma once

#include "core/LasReader.hpp"

#include "resources/representations/PointCloudGpu.hpp"
#include "resources/representations/PointCloudCpu.hpp"
#include "renderer/GpuAllocator.hpp"

namespace resources
{

    struct PointCloudCpuToPointCloudGpu
    {
        renderer::GpuAllocator& allocator;

        void operator()(PointCloudCpu& from, PointCloudGpu& to) const
        {
            std::cout << "converting from cpu to gpu" << std::endl;
            to.count = from.points.size();

            uint64_t sizeInBytes = from.points.size() * sizeof(core::Point);

            if (!to.buffer)
            {
                to.buffer = allocator.createBuffer(sizeInBytes, wgpu::BufferUsage::CopyDst 
                    | wgpu::BufferUsage::Vertex | wgpu::BufferUsage::Storage);
            }

            allocator.writeBuffer(to.buffer, from.points.data(), sizeInBytes);
        }
    };

    //struct PointCloudGpuToPointCloudCpu
    //{
    //    renderer::GpuAllocator& allocator;

    //    void operator()(PointCloudGpu& from, PointCloudCpu& to) const
    //    {

    //        std::vector<uint8_t> rb = allocator.readBuffer(from.vertexBuffer);

    //        to.positions[1] = rb[1];
    //    }
    //};

}