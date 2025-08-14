#pragma once
#include <webgpu/webgpu_cpp.h>

#include "rrc/Representation.hpp"

namespace resources
{
    template<wgpu::BufferUsage Usage>
    struct BufferGPU : rrc::Representation
    {
        //static constexpr wgpu::BufferUsage kUsage = Usage;
        wgpu::Buffer handle{};
        uint64_t size = 0;
        wgpu::BufferUsage usage = Usage;

        const char* name() const override { return typeid(BufferGPU<Usage>).name(); }
    };

    // Lives entirely in GPU-accessible memory, invisible to the CPU
    using DeviceBufferGPU = BufferGPU<wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::CopySrc>;  

    using VertexBufferGPU = BufferGPU<wgpu::BufferUsage::Vertex | wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::CopySrc>;

    // CPU-accessible memory for uploading data to GPU
    using UploadBufferGPU = BufferGPU<wgpu::BufferUsage::MapWrite | wgpu::BufferUsage::CopySrc>;

    // CPU-accessible memory for downloading data from GPU
    using ReadbackBufferGPU = BufferGPU<wgpu::BufferUsage::MapRead | wgpu::BufferUsage::CopyDst>;
} 
