#include <renderer/PassBuilder.hpp>

#include <memory>

#include "renderer/GpuDevice.hpp"
#include "renderer/Shader.hpp"
#include "renderer/Pass.hpp"
#include "renderer/RenderTarget.hpp"
#include <renderer/RenderGraphResource.hpp>
#include "renderer/RenderGraph.hpp"
#include "resources/representations/PointCloudGpu.hpp"

namespace renderer
{

    ComputePassBuilder::ComputePassBuilder(RenderGraph& renderGraph, std::string name)
        : renderGraph_(renderGraph)
    {
        auto pass = std::make_unique<ComputePass>(name);

        renderGraph_.passes().push_back(std::move(pass)); // RenderGraph owns the pass

        pass_ = static_cast<ComputePass*>(renderGraph_.passes().back().get()); // store pointer to the pass

        renderGraph_.graph().addNode(pass_); // add pass node to the DAG
    }

    ComputePassBuilder& ComputePassBuilder::read(RenderGraphResource& resource)
    {
        renderGraph_.graph().addEdge(&resource, pass_, ResourceGraphResourceAccess::Read);

        return *this;
    }

    ComputePassBuilder& ComputePassBuilder::write(RenderGraphResource& resource)
    {
        renderGraph_.graph().addEdge(pass_, &resource, ResourceGraphResourceAccess::Write);

        return *this;
    }

    ComputePassBuilder& ComputePassBuilder::pipeline(GpuDevice& device, const ComputePipelineDescriptor& descriptor)
    {
        ComputePipeline pipeline(descriptor, device);

        pass_->pipeline_ = pipeline;

        return *this;
    }

    RenderPassBuilder::RenderPassBuilder(RenderGraph& renderGraph, std::string name)
        : renderGraph_(renderGraph)
    {
        auto pass = std::make_unique<RenderPass>(name);

        renderGraph_.passes().push_back(std::move(pass)); // RenderGraph owns it
        pass_ = static_cast<RenderPass*>(renderGraph_.passes().back().get());

        renderGraph_.graph().addNode(pass_);
    }

    RenderPassBuilder& RenderPassBuilder::read(RenderGraphResource& resource)
    {
        renderGraph_.graph().addEdge(&resource, pass_, ResourceGraphResourceAccess::Read);
        return *this;
    }

    RenderPassBuilder& RenderPassBuilder::write(RenderGraphResource& resource)
    {
        renderGraph_.graph().addEdge(pass_, &resource, ResourceGraphResourceAccess::Write);
        return *this;
    }

    RenderPassBuilder& RenderPassBuilder::pipeline(GpuDevice& device, const RenderPipelineDescriptor& descriptor)
    {
        RenderPipeline pipeline(descriptor, device);
        pass_->pipeline_ = pipeline;
        return *this;
    }
}