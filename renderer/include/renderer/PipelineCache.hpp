#pragma once

#include <string>
#include <sstream>
#include <unordered_map>
#include <memory>

#include "core/Utils.hpp"
#include "renderer/RenderPipeline.hpp"
#include "renderer/ComputePipeline.hpp"


namespace renderer
{
    using PipelineKey = size_t;

    // TODO: different method of hashing descriptors
    // Hash ComputePipelineDesc
    inline PipelineKey makePipelineKey(const ComputePipelineDesc& desc)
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
    inline PipelineKey makePipelineKey(const RenderPipelineDesc& desc)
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
    class PipelineCache
    {
    public:
        explicit PipelineCache(Device& device)
            : device_(device)
        {
        }

        RenderPipeline& acquire(const RenderPipelineDesc& desc)
        {
            return getOrCreate<RenderPipeline, RenderPipelineDesc>(desc, renderPipelines_);
        }

        ComputePipeline& acquire(const ComputePipelineDesc& desc)
        {
            return getOrCreate<ComputePipeline, ComputePipelineDesc>(desc, computePipelines_);
        }

    private:
        template<typename P, typename PD> // Pipeline, PipelineDesc
        P& getOrCreate(const PD& desc, std::unordered_map<PipelineKey, std::unique_ptr<P>>& cache)
        {
            // Get
            auto hash = makePipelineKey(desc);
            if (auto it = cache.find(hash); it != cache.end())
            {
                return *it->second;
            }

            // Create
            auto pipeline = std::make_unique<P>(desc, device_);
            auto& ref = *pipeline;
            cache[hash] = std::move(pipeline);

            return ref;
        }

        // Pipeline cache storage
        std::unordered_map<PipelineKey, std::unique_ptr<RenderPipeline>> renderPipelines_;
        std::unordered_map<PipelineKey, std::unique_ptr<ComputePipeline>> computePipelines_;

        Device& device_;
    };

}