#include <renderer/ComputePassBuilder.hpp>

#include <memory>
#include <string>

#include "renderer/Device.hpp"
#include "renderer/RenderGraph.hpp"
#include "renderer/ComputePass.hpp"


namespace renderer
{
    ComputePassBuilder::ComputePassBuilder(RenderGraph& renderGraph, std::string name)
        : PassBuilder(renderGraph)
    {
        auto pass = std::make_unique<ComputePass>(name);

        renderGraph_.passes().push_back(std::move(pass)); // RenderGraph owns the pass

        pass_ = static_cast<ComputePass*>(renderGraph_.passes().back().get()); // store pointer to the pass

        renderGraph_.logicalGraph().addNode(pass_); // add pass node to the DAG
    }

    ComputePassBuilder& ComputePassBuilder::shader(const std::filesystem::path& path, const std::string& entry)
    {
        pipelineDescriptor_.computeShader = { path, entry };
        return *this;
    }

    ComputePassBuilder& ComputePassBuilder::callback(ComputePass::Callback callback)
    {
        static_cast<ComputePass*>(pass_)->callback_ = std::move(callback);
        return *this;
    }

    ComputePassBuilder& ComputePassBuilder::build(Device& device)
    {
        static_cast<ComputePass*>(pass_)->pipeline_ = ComputePipeline(pipelineDescriptor_, device);
        return *this;
    }
}