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
        auto& renderPipelineDesc = static_cast<RenderPipelineDesc&>(pass_->pipelineDescriptor());

        renderPipelineDesc.vertexShader = { path, entry };
        return *this;
    }

    RenderPassBuilder& RenderPassBuilder::fragmentShader(const std::filesystem::path& path, const std::string& entry)
    {
        auto& renderPipelineDesc = static_cast<RenderPipelineDesc&>(pass_->pipelineDescriptor());

        renderPipelineDesc.fragmentShader = { path, entry };
        return *this;
    }

    RenderPassBuilder& RenderPassBuilder::vertexLayout(uint32_t index, wgpu::VertexStepMode stepMode,
        const std::vector<wgpu::VertexFormat>& formats)
    {
        VertexLayoutDesc layout{};
        layout.stepMode = stepMode;

        uint64_t offset = 0;
        uint32_t location = 0;
        for (auto format : formats)
        {
            wgpu::VertexAttribute attribute{};
            attribute.format = format;
            attribute.offset = offset;
            attribute.shaderLocation = location++;

            layout.attributes.push_back(attribute);
            offset += vertex_format_size(format);
        }
        layout.stride = offset;

        auto& renderPipelineDesc = static_cast<RenderPipelineDesc&>(pass_->pipelineDescriptor());

        if (index >= renderPipelineDesc.vertexLayouts.size())
        {
            renderPipelineDesc.vertexLayouts.resize(index + 1);
        }
        renderPipelineDesc.vertexLayouts[index] = layout;

        return *this;
    }

    RenderPassBuilder& RenderPassBuilder::attachment(uint32_t index, wgpu::TextureFormat format,
        wgpu::Color clear, wgpu::ColorWriteMask writeMask)
    {
        auto* renderPass = static_cast<RenderPass*>(pass_);

        if (index >= renderPass->pipelineDescriptor_.colorTargets.size())
        {
            renderPass->pipelineDescriptor_.colorTargets.resize(index + 1);
        }
        renderPass->pipelineDescriptor_.colorTargets[index] = {
            .format = format,
            .writeMask = writeMask
        };

        if (index >= renderPass->colorOps_.size())
        {
            renderPass->colorOps_.resize(index + 1);
        }

        renderPass->colorOps_[index] = {
            .loadOp = wgpu::LoadOp::Undefined,
            .storeOp = wgpu::StoreOp::Undefined,
            .clear = clear,
        };

        return *this;
    }

    RenderPassBuilder& RenderPassBuilder::attachment(wgpu::TextureFormat format,
        wgpu::CompareFunction compare, float clear)
    {
        auto* renderPass = static_cast<RenderPass*>(pass_);

        renderPass->pipelineDescriptor_.depthTarget = {
            .format = format,
            .compare = compare
        };

        renderPass->depthOps_ = {
            .loadOp = wgpu::LoadOp::Undefined,
            .storeOp = wgpu::StoreOp::Undefined,
            .clear = clear,
        };

        return *this;
    }

    RenderPassBuilder& RenderPassBuilder::callback(RenderPass::Callback callback)
    {
        static_cast<RenderPass*>(pass_)->callback_ = std::move(callback);
        return *this;
    }
}