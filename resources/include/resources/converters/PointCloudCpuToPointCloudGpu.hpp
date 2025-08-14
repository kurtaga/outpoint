#pragma once

#include "core/LasReader.hpp"

#include "resources/representations/PointCloudGpu.hpp"
#include "resources/representations/PointCloudCpu.hpp"
#include "renderer/GpuAllocator.hpp"

namespace resources
{

    struct PointGpu{
        
    };
    struct PointCloudCpuToPointCloudGpu
    {
        renderer::GpuAllocator& allocator;

        void operator()(PointCloudCpu& from, PointCloudGpu& to) const
        {

            const size_t n = from.positions.size() + from.colors.size();

            to.size = n;

            std::vector<float> vertices;
            vertices.resize(n);

            for (size_t i = 0; i < n; i++)
            {
                vertices.push_back(i);
            }

            allocator.createBuffer(to.size, to.usage);
            allocator.writeBuffer(to.vertexBuffer, vertices.data(), vertices.size());
        }
    };

    struct PointCloudGpuToPointCloudCpu
    {
        renderer::GpuAllocator& allocator;

        void operator()(PointCloudGpu& from, PointCloudCpu& to) const
        {

            std::vector<uint8_t> rb = allocator.readBuffer(from.vertexBuffer);

            to.positions[1] = rb[1];
        }
    };

}