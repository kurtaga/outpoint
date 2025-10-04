#include "renderer/PipelineCache.hpp"

#include <cstdint>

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

        for (auto& group : desc.layout.bindGroupLayouts)
        {
            core::hash_combine(key, group.group);

            for (auto& e : group.bindGroupLayoutEntries)
            {
                core::hash_combine(key, e.index);
                core::hash_combine(key, static_cast<uint32_t>(e.visibility));
                core::hash_combine(key, static_cast<uint32_t>(e.type));
                core::hash_combine(key, e.isDynamic);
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

        for (auto& group : desc.layout.bindGroupLayouts)
        {
            core::hash_combine(key, group.group);

            for (auto& e : group.bindGroupLayoutEntries)
            {
                core::hash_combine(key, e.index);
                core::hash_combine(key, static_cast<uint32_t>(e.visibility));
                core::hash_combine(key, static_cast<uint32_t>(e.type));
                core::hash_combine(key, e.isDynamic);
            }
        }

        core::hash_combine(key, static_cast<uint32_t>(desc.rasterState.topology));
        core::hash_combine(key, static_cast<uint32_t>(desc.rasterState.frontFace));
        core::hash_combine(key, static_cast<uint32_t>(desc.rasterState.cullMode));

        return key;
    }
}