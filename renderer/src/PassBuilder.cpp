#include <renderer/PassBuilder.hpp>

#include <memory>

#include "renderer/Device.hpp"
#include "renderer/Shader.hpp"
#include "renderer/Pass.hpp"
#include "renderer/RenderTarget.hpp"
#include <renderer/RenderGraphResource.hpp>
#include "renderer/RenderGraph.hpp"
#include "resources/representations/PointCloudGpu.hpp"

namespace renderer
{

    PassBuilder& PassBuilder::read(std::string name, std::type_index type)
    {
        renderGraph_.logicalGraph().addEdge(ResourceHandle{ name, type }, pass_, ResourceAccess::Read);
        return *this;
    }

    PassBuilder& PassBuilder::write(std::string name, std::type_index type)
    {
        renderGraph_.logicalGraph().addEdge(pass_, ResourceHandle{ name, type }, ResourceAccess::Write);
        return *this;
    }

    ComputePassBuilder::ComputePassBuilder(RenderGraph& renderGraph, std::string name)
        : PassBuilder(renderGraph)
    {
        auto pass = std::make_unique<ComputePass>(name);

        renderGraph_.passes().push_back(std::move(pass)); // RenderGraph owns the pass

        pass_ = static_cast<ComputePass*>(renderGraph_.passes().back().get()); // store pointer to the pass

        renderGraph_.logicalGraph().addNode(pass_); // add pass node to the DAG
    }

    ComputePassBuilder& ComputePassBuilder::pipeline(Device& device, const ComputePipelineDescriptor& descriptor)
    {
        pass_->pipeline(ComputePipeline{descriptor, device});
        return *this;
    }

    RenderPassBuilder::RenderPassBuilder(RenderGraph& renderGraph, std::string name)
        : PassBuilder(renderGraph)
    {
        auto pass = std::make_unique<RenderPass>(name);

        renderGraph_.passes().push_back(std::move(pass)); // RenderGraph owns it
        pass_ = static_cast<RenderPass*>(renderGraph_.passes().back().get());

        renderGraph_.logicalGraph().addNode(pass_);
    }

    RenderPassBuilder& RenderPassBuilder::pipeline(Device& device, const RenderPipelineDescriptor& descriptor)
    {

        pass_->pipeline(RenderPipeline{descriptor, device});
        return *this;
    }
}