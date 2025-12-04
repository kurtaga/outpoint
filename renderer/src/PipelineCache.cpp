#include "renderer/PipelineCache.hpp"

#include <cstdint>
#include <variant>

#include "renderer/RenderPipeline.hpp"
#include "renderer/ComputePipeline.hpp"

namespace renderer
{
    // TODO: different method of hashing descriptors
    // Hash ComputePipelineDesc
    PipelineKey makePipelineKey(const ComputePipelineDesc& desc)
    {
        PipelineKey key = 0;

        core::hash_combine(key, desc.shader.path.string());
        core::hash_combine(key, desc.shader.entry);

        for (auto& group : desc.layout.bindGroups)
        {
            core::hash_combine(key, group.group);

            for (auto& e : group.entries)
            {
                core::hash_combine(key, e.index);
                core::hash_combine(key, static_cast<uint32_t>(e.visibility));

                std::visit(
                    [&](auto const& d)
                    {
                        using T = std::decay_t<decltype(d)>;

                        if constexpr (std::is_same_v<T, BufferEntryDesc>)
                        {
                            core::hash_combine(key, static_cast<uint32_t>(0));
                            core::hash_combine(key, static_cast<uint32_t>(d.type));
                            core::hash_combine(key, d.isDynamic);
                        }
                        else if constexpr (std::is_same_v<T, TextureEntryDesc>)
                        {
                            core::hash_combine(key, static_cast<uint32_t>(1));
                            core::hash_combine(key, static_cast<uint32_t>(d.sampleType));
                            core::hash_combine(key, static_cast<uint32_t>(d.viewDimension));
                            core::hash_combine(key, d.multisampled);
                        }
                        else if constexpr (std::is_same_v<T, SamplerEntryDesc>)
                        {
                            core::hash_combine(key, static_cast<uint32_t>(2));
                            core::hash_combine(key, static_cast<uint32_t>(d.type));
                        }
                    },
                    e.desc
                );
            }
        }

        return key;
    }

    // Hash RenderPipelineDesc
    PipelineKey makePipelineKey(const RenderPipelineDesc& desc)
    {
        PipelineKey key = 0;

        core::hash_combine(key, desc.vertexShader.path.string());
        core::hash_combine(key, desc.vertexShader.entry);

        core::hash_combine(key, desc.fragmentShader.path.string());
        core::hash_combine(key, desc.fragmentShader.entry);

        for (auto& group : desc.layout.bindGroups)
        {
            core::hash_combine(key, group.group);

            for (auto& e : group.entries)
            {
                core::hash_combine(key, e.index);
                core::hash_combine(key, static_cast<uint32_t>(e.visibility));

                std::visit(
                    [&](auto const& d)
                    {
                        using T = std::decay_t<decltype(d)>;

                        if constexpr (std::is_same_v<T, BufferEntryDesc>)
                        {
                            core::hash_combine(key, static_cast<uint32_t>(0));
                            core::hash_combine(key, static_cast<uint32_t>(d.type));
                            core::hash_combine(key, d.isDynamic);
                        }
                        else if constexpr (std::is_same_v<T, TextureEntryDesc>)
                        {
                            core::hash_combine(key, static_cast<uint32_t>(1));
                            core::hash_combine(key, static_cast<uint32_t>(d.sampleType));
                            core::hash_combine(key, static_cast<uint32_t>(d.viewDimension));
                            core::hash_combine(key, d.multisampled);
                        }
                        else if constexpr (std::is_same_v<T, SamplerEntryDesc>)
                        {
                            core::hash_combine(key, static_cast<uint32_t>(2));
                            core::hash_combine(key, static_cast<uint32_t>(d.type));
                        }
                    },
                    e.desc
                );
            }
        }

        core::hash_combine(key, static_cast<uint32_t>(desc.rasterState.topology));
        core::hash_combine(key, static_cast<uint32_t>(desc.rasterState.frontFace));
        core::hash_combine(key, static_cast<uint32_t>(desc.rasterState.cullMode));

        return key;
    }
}