#pragma once

#include <unordered_map>

#include <webgpu/webgpu_cpp.h>

#include "renderer/Sampler.hpp"
#include "renderer/Allocator.hpp"

namespace renderer
{
    struct SamplerDesc
    {
        wgpu::AddressMode address;
        wgpu::FilterMode filter;
    };

    inline size_t hash(SamplerDesc& desc)
    {
        size_t seed = 0;

        auto hashCombine = [&](size_t v)
            {
                seed ^= v + 0x9e3779b97f4a7c15ull + (seed << 6) + (seed >> 2);
            };

        hashCombine(static_cast<size_t>(desc.address));
        hashCombine(static_cast<size_t>(desc.filter));

        return seed;
    }

    class SamplerCache
    {
    public:
        SamplerCache(Allocator& allocator)
            : allocator_(allocator)
        {
        }

        Sampler& getOrCreate(SamplerDesc desc)
        {
            auto key = hash(desc);
            
            auto it = cache_.find(key);
            if (it != cache_.end())
            {
                return it->second;
            }

            Sampler sampler = allocator_.createSampler(
                desc.address,
                desc.filter,
                "Sampler"
            );

            auto [insertIt, inserted] = cache_.emplace(key, std::move(sampler));

            return insertIt->second;
        }

    private:
        Allocator& allocator_;

        std::unordered_map<size_t, Sampler> cache_;
    };

}