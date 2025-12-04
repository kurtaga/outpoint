#pragma once

#include <webgpu/webgpu_cpp.h>

namespace renderer
{
    class Device;

    inline size_t hash(wgpu::BindGroupLayout layout,
        const std::vector<wgpu::BindGroupEntry>& entries);

    // TODO: improve bind group cache hashing and API
    class BindGroupCache
    {
    public:
        BindGroupCache(Device& device)
            : device_(device)
        {
        }

        wgpu::BindGroup& getOrCreate(wgpu::BindGroupLayout layout,
            const std::vector<wgpu::BindGroupEntry>& entries);

    private:
        std::unordered_map<size_t, wgpu::BindGroup> cache_;

        Device& device_;
    };
}