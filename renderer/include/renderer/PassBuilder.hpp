#pragma once

#include <memory>
#include <string>

#include "renderer/RenderGraphResource.hpp"

namespace renderer
{
	class RenderGraph;
    class ComputePass;
    class RenderPass;
    class GpuDevice;
    class ComputePipeline;
    class RenderPipeline;
    struct ComputePipelineDescriptor;
    struct RenderPipelineDescriptor;

    class ComputePassBuilder
    {
    public:
        ComputePassBuilder(RenderGraph& renderGraph, std::string name);

        ComputePassBuilder& read(RenderGraphResource& resource);

        ComputePassBuilder& write(RenderGraphResource& resource);

        ComputePassBuilder& pipeline(GpuDevice& device, const ComputePipelineDescriptor& descriptor);

        // TODO: execute callback

    private:
        ComputePass* pass_;
        RenderGraph& renderGraph_;
        const ComputePipeline* pipeline_ = nullptr;
    };

    class RenderPassBuilder
    {
    public:
        RenderPassBuilder(RenderGraph& renderGraph, std::string name);

        RenderPassBuilder& read(RenderGraphResource& resource);

        RenderPassBuilder& write(RenderGraphResource& resource);

        RenderPassBuilder& pipeline(GpuDevice& device, const RenderPipelineDescriptor& descriptor);

        // TODO: execute callback

    private:
        RenderPass* pass_;
        RenderGraph& renderGraph_;
        const RenderPipeline* pipeline_ = nullptr;
    };
}