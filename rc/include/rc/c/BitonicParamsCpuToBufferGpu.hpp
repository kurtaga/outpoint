#pragma once

#include "rc/r/BitonicParamsCpu.hpp"
#include "rc/r/BufferGpu.hpp"

namespace rc
{
    struct BitonicParamsCpuToBufferGpu
    {
        renderer::Allocator& allocator;

        void operator()(BitonicParamsCpu& from, BufferGpu& to) const
        {
            std::cout << "BitonicParamsCpu to BufferGpu" << std::endl;

            if (!to.buffer)
            {
                to.buffer = allocator.createBuffer(sizeof(BitonicParams), wgpu::BufferUsage::CopyDst
                    | wgpu::BufferUsage::Uniform);
            }

            allocator.writeBuffer(to.buffer, &from.params, sizeof(BitonicParams));
        }
    };
}