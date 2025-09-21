//#include "renderer/RenderPassBuilder.hpp"
//
//#include <string>
//#include <filesystem>
//
//#include "renderer/WgpuUtils.hpp"
//#include "renderer/RenderGraph.hpp"
//#include "renderer/RenderPass.hpp"
//
//namespace renderer
//{
//    RenderPassBuilder::RenderPassBuilder(RenderGraph& renderGraph, std::string name)
//        : PassBuilder(renderGraph)
//    {
//        auto pass = std::make_unique<RenderPass>(name);
//
//        renderGraph_.passes().push_back(std::move(pass)); // RenderGraph owns it
//        pass_ = static_cast<RenderPass*>(renderGraph_.passes().back().get());
//
//        renderGraph_.logicalGraph().addNode(pass_);
//    }
//
//    RenderPassBuilder& RenderPassBuilder::vertexShader(const std::filesystem::path& path, const std::string& entry)
//    {
//        auto& renderPipelineDesc = static_cast<RenderPipelineDesc&>(pass_->pipelineDescriptor());
//
//        renderPipelineDesc.vertexShader = { path, entry };
//        return *this;
//    }
//
//    RenderPassBuilder& RenderPassBuilder::fragmentShader(const std::filesystem::path& path, const std::string& entry)
//    {
//        auto& renderPipelineDesc = static_cast<RenderPipelineDesc&>(pass_->pipelineDescriptor());
//
//        renderPipelineDesc.fragmentShader = { path, entry };
//        return *this;
//    }
//
//    RenderPassBuilder& RenderPassBuilder::vertexLayout(uint32_t index, wgpu::VertexStepMode stepMode,
//        const std::vector<wgpu::VertexFormat>& formats)
//    {
//        VertexLayoutDesc layout{};
//        layout.stepMode = stepMode;
//
//        uint64_t runningOffset = 0;
//        uint32_t runningLocation = 0;
//        for (const auto& format : formats)
//        {
//            uint64_t size = vertex_format_size(format);
//
//            wgpu::VertexAttribute vertexAttribute{};
//            vertexAttribute.format = format;
//            vertexAttribute.offset = runningOffset;
//            runningOffset += size;
//            vertexAttribute.shaderLocation = runningLocation++;
//
//            layout.attributes.push_back(vertexAttribute);
//        }
//
//        layout.stride = runningOffset;
//
//        auto& renderPipelineDesc = static_cast<RenderPipelineDesc&>(pass_->pipelineDescriptor());
//
//        if (index >= renderPipelineDesc.vertexLayouts.size())
//        {
//            renderPipelineDesc.vertexLayouts.resize(index + 1);
//        }
//        renderPipelineDesc.vertexLayouts[index] = layout;
//
//        return *this;
//    }
//
//    RenderPassBuilder& RenderPassBuilder::vertexLayout(uint32_t index, wgpu::VertexStepMode stepMode,
//        uint32_t stride, const std::vector<VertexAttribute>& attributes)
//    {
//        VertexLayoutDesc layout{};
//        layout.stepMode = stepMode;
//
//        uint64_t runningOffset = 0;
//        uint32_t runningLocation = 0;
//        for (const auto& attribute : attributes)
//        {
//            uint64_t size = vertex_format_size(attribute.format);
//
//            runningOffset = attribute.offset ? attribute.offset.value() : runningOffset;
//
//            wgpu::VertexAttribute vertexAttribute{};
//            vertexAttribute.format = attribute.format;
//            vertexAttribute.offset = runningOffset;
//            runningOffset += size;
//            vertexAttribute.shaderLocation = runningLocation++;
//
//            layout.attributes.push_back(vertexAttribute);
//
//        }
//        layout.stride = stride;
//
//        auto& renderPipelineDesc = static_cast<RenderPipelineDesc&>(pass_->pipelineDescriptor());
//
//        if (index >= renderPipelineDesc.vertexLayouts.size())
//        {
//            renderPipelineDesc.vertexLayouts.resize(index + 1);
//        }
//        renderPipelineDesc.vertexLayouts[index] = layout;
//
//        return *this;
//    }
//
//    RenderPassBuilder& RenderPassBuilder::attachment(uint32_t index, wgpu::TextureFormat format,
//        BlendMode blendMode, wgpu::Color clear, wgpu::ColorWriteMask writeMask)
//    {
//        auto* renderPass = static_cast<RenderPass*>(pass_);
//        auto& renderPipelineDesc = static_cast<RenderPipelineDesc&>(pass_->pipelineDescriptor());
//
//        if (index >= renderPipelineDesc.colorTargets.size())
//        {
//            renderPipelineDesc.colorTargets.resize(index + 1);
//        }
//        renderPipelineDesc.colorTargets[index] = {
//            .format = format,
//            .writeMask = writeMask,
//            .blendMode = blendMode
//        };
//
//        if (index >= renderPass->colorAttachments_.size())
//        {
//            renderPass->colorAttachments_.resize(index + 1);
//        }
//
//        renderPass->colorAttachments_[index].ops.clear = clear;
//
//        return *this;
//    }
//
//    RenderPassBuilder& RenderPassBuilder::attachment(wgpu::TextureFormat format,
//        wgpu::CompareFunction compare, bool write, float clear)
//    {
//        auto* renderPass = static_cast<RenderPass*>(pass_);
//        auto& renderPipelineDesc = static_cast<RenderPipelineDesc&>(pass_->pipelineDescriptor());
//
//        renderPipelineDesc.depthTarget = {
//            .format = format,
//            .compare = compare
//        };
//
//        if (!renderPass->depthAttachment_)
//        {
//            renderPass->depthAttachment_.emplace();
//        }
//
//        renderPass->depthAttachment_.value().ops.clear = clear;
//
//        return *this;
//    }
//
//    RenderPassBuilder& RenderPassBuilder::callback(RenderPass::Callback callback)
//    {
//        static_cast<RenderPass*>(pass_)->callback_ = std::move(callback);
//        return *this;
//    }
//}