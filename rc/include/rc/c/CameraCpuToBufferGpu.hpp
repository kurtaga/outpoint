#pragma once

#include "rc/r/CameraCpu.hpp"
#include "rc/r/BufferGpu.hpp"
#include "core/Camera.hpp"

namespace rc
{
    struct CameraCpuToBufferGpu
    {
        renderer::Allocator& allocator;

        void operator()(CameraCpu& from, BufferGpu& to) const
        {
            std::cout << "converting from cameracpu to buffergpu" << std::endl;

            if (!to.buffer)
            {
                to.buffer = allocator.createBuffer(sizeof(CameraCpu), wgpu::BufferUsage::CopyDst
                    | wgpu::BufferUsage::Uniform | wgpu::BufferUsage::Storage);
            }

            allocator.writeBuffer(to.buffer, &from.state, sizeof(core::CameraState));
        }
    };
}