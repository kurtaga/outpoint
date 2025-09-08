#include "renderer/RenderPassBuilder.hpp"

#include <string>
#include <filesystem>

#include "renderer/WgpuUtils.hpp"
#include "renderer/RenderGraph.hpp"
#include "renderer/RenderPass.hpp"

namespace renderer
{
    RenderPassBuilder::RenderPassBuilder(RenderGraph& renderGraph, std::string name)
        : PassBuilder(renderGraph)
    {
        auto pass = std::make_unique<RenderPass>(name);

        renderGraph_.passes().push_back(std::move(pass)); // RenderGraph owns it
        pass_ = static_cast<RenderPass*>(renderGraph_.passes().back().get());

        renderGraph_.logicalGraph().addNode(pass_);
    }

    RenderPassBuilder& RenderPassBuilder::vertexShader(const std::filesystem::path& path, const std::string& entry)
    {
        pipelineDescriptor_.vertexShader = { path, entry };
        return *this;
    }

    RenderPassBuilder& RenderPassBuilder::fragmentShader(const std::filesystem::path& path, const std::string& entry)
    {
        pipelineDescriptor_.fragmentShader = { path, entry };
        return *this;
    }

    RenderPassBuilder& RenderPassBuilder::vertexLayout(uint32_t slot, wgpu::VertexStepMode stepMode,
        const std::vector<wgpu::VertexFormat>& formats)
    {
        VertexLayoutDesc layout{};
        layout.stepMode = stepMode;

        uint64_t offset = 0;
        uint32_t location = 0;

        for (auto fmt : formats)
        {
            wgpu::VertexAttribute attr{};
            attr.format = fmt;
            attr.offset = offset;
            attr.shaderLocation = location++;

            layout.attributes.push_back(attr);
            offset += vertex_format_size(fmt);
        }

        layout.stride = offset;

        if (slot >= pipelineDescriptor_.vertexLayouts.size())
        {
            pipelineDescriptor_.vertexLayouts.resize(slot + 1);
        }
        pipelineDescriptor_.vertexLayouts[slot] = layout;

        return *this;
    }

    RenderPassBuilder& RenderPassBuilder::attachment(uint32_t slot, const ColorAttachment& attachment)
    {
        if (slot >= pipelineDescriptor_.colorTargets.size())
        {
            pipelineDescriptor_.colorTargets.resize(slot + 1);
        }
        pipelineDescriptor_.colorTargets[slot] = {
            .format = attachment.format,
            .writeMask = attachment.writeMask
        };

        static_cast<RenderPass*>(pass_)->colorOps_.push_back(
            ColorAttachmentOps{
                .loadOp = attachment.loadOp,
                .storeOp = attachment.storeOp,
                .clearColor = attachment.clearColor
            }
        );

        return *this;
    }

    RenderPassBuilder& RenderPassBuilder::attachment(const DepthAttachment& attachment)
    {
        pipelineDescriptor_.depthTarget = {
            .format = attachment.format,
            .compare = attachment.compare
        };

        static_cast<RenderPass*>(pass_)->depthOps_ = DepthAttachmentOps{
            .loadOp = attachment.loadOp,
            .storeOp = attachment.storeOp,
            .clearDepth = attachment.clearDepth
        };

        return *this;
    }

    RenderPassBuilder& RenderPassBuilder::callback(RenderPass::Callback callback)
    {
        static_cast<RenderPass*>(pass_)->callback_ = std::move(callback);
        return *this;
    }

    RenderPassBuilder& RenderPassBuilder::build(Device& device)
    {
        static_cast<RenderPass*>(pass_)->pipeline_ = RenderPipeline(pipelineDescriptor_, device);
        return *this;
    }
}