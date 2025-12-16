#include "renderer/BindGroupCache.hpp"

#include <webgpu/webgpu_cpp.h>

#include "renderer/Device.hpp"

namespace renderer
{
    inline size_t hash(wgpu::BindGroupLayout layout,
        const std::vector<wgpu::BindGroupEntry>& entries)
    {
        size_t seed = std::hash<void*>{}(layout.Get());

        for (const wgpu::BindGroupEntry& e : entries)
        {
            // Index
            seed ^= std::hash<uint32_t>{}(e.binding) + 0x9e3779b9 + (seed << 6) + (seed >> 2);

            if (e.buffer)
            {
                seed ^= std::hash<void*>{}(e.buffer.Get()) + 0x9e3779b9 + (seed << 6) + (seed >> 2);
                seed ^= std::hash<uint64_t>{}(e.offset) + 0x9e3779b9 + (seed << 6) + (seed >> 2);
                seed ^= std::hash<uint64_t>{}(e.size) + 0x9e3779b9 + (seed << 6) + (seed >> 2);
            }
            if (e.textureView)
            {
                seed ^= std::hash<void*>{}(e.textureView.Get()) + 0x9e3779b9 + (seed << 6) + (seed >> 2);
            }
            if (e.sampler)
            {
                seed ^= std::hash<void*>{}(e.sampler.Get()) + 0x9e3779b9 + (seed << 6) + (seed >> 2);
            }
        }

        return seed;
    }

    wgpu::BindGroup& BindGroupCache::getOrCreate(wgpu::BindGroupLayout layout,
        const std::vector<wgpu::BindGroupEntry>& entries)
    {
        auto key = hash(layout, entries);
        if (auto it = cache_.find(key); it != cache_.end())
        {
            return it->second;
        }
        wgpu::BindGroupDescriptor desc{};
        desc.layout = layout;
        desc.entryCount = static_cast<uint32_t>(entries.size());
        desc.entries = entries.data();

        wgpu::BindGroup bindGroup = device_.handle().CreateBindGroup(&desc);

        // TODO: deep dive why the commented out version is worse
        /*cache_[key] = std::move(bindGroup);

        return cache_[key];*/

        auto [it, inserted] = cache_.emplace(key, std::move(bindGroup));

        return it->second;
    }
}