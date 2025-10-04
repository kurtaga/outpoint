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

    // Hash ComputePipelineDesc
    PipelineKey makePipelineKey(const ComputePipelineDesc& desc);

    // Hash RenderPipelineDesc
    PipelineKey makePipelineKey(const RenderPipelineDesc& desc);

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