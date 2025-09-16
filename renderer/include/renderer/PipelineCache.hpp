#pragma once

#include <unordered_map>
#include <memory>

#include "renderer/RenderPipeline.hpp"
#include "renderer/ComputePipeline.hpp"

namespace renderer
{
    class PipelineCache {
    public:
        explicit PipelineCache(Device& device)
            : device_(device)
        {
        }

        RenderPipeline& acquire(const RenderPipelineDesc& desc)
        {
            return ensure<RenderPipeline, RenderPipelineDesc>(desc, renderPipelines_);
        }

        ComputePipeline& acquire(const ComputePipelineDesc& desc)
        {
            return ensure<ComputePipeline, ComputePipelineDesc>(desc, computePipelines_);
        }

        Pipeline& acquirePolymorphic(const PipelineDesc& desc)
        {
            if (auto const* r = dynamic_cast<const RenderPipelineDesc*>(&desc))
            {
                return acquire(*r);
            }
            else if (auto const* c = dynamic_cast<const ComputePipelineDesc*>(&desc))
            {
                return acquire(*c);
            }
            throw std::runtime_error("Unknown pipeline descriptor type");
        }

    private:
        template<typename PipelineT, typename DescT>
        PipelineT& ensure(const DescT& desc, std::unordered_map<size_t, std::unique_ptr<PipelineT>>& cache)
        {
            auto hash = std::hash<DescT>{}(desc);
            if (auto it = cache.find(hash); it != cache.end())
                return *it->second;

            auto pipeline = std::make_unique<PipelineT>(desc, device_);
            auto& ref = *pipeline;
            cache[hash] = std::move(pipeline);
            return ref;
        }

        Device& device_;

        // Cache storage
        std::unordered_map<size_t, std::unique_ptr<RenderPipeline>> renderPipelines_;
        std::unordered_map<size_t, std::unique_ptr<ComputePipeline>> computePipelines_;
    };

}