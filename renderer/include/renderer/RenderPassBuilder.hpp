#pragma once

#include <string>
#include <filesystem>
#include <vector>
#include <cstdint>

#include <webgpu/webgpu_cpp.h>

#include "renderer/PassBuilder.hpp"
#include "renderer/RenderPipeline.hpp"
#include "renderer/RenderPass.hpp"

namespace renderer
{
    class RenderGraph;

    class RenderPassBuilder : public PassBuilder
    {
    public:
        RenderPassBuilder(RenderGraph& renderGraph, std::string name);

        // Bind vertex buffers
        template <typename T>
        RenderPassBuilder& vertex(uint32_t index, const std::string& name)
        {
            auto* renderPass = static_cast<RenderPass*>(pass_);

            VertexBinding binding{ index, ResourceId{ name, typeid(T) } };

            if (index >= renderPass->vertexBuffers_.size())
            {
                renderPass->vertexBuffers_.resize(index + 1);
            }

            renderPass->vertexBuffers_[index] = binding;

            return *this;
        }

        // Bind color attachments
        template <typename T>
        RenderPassBuilder& attach(uint32_t index, const std::string& name)
        {
            auto* renderPass = static_cast<RenderPass*>(pass_);

           ColorAttachment attachment{ index, ResourceId{ name, typeid(T) } };

            renderPass->colorAttachments_.push_back(attachment);

            return *this;
        }

        // Bind depth attachment
        template <typename T>
        RenderPassBuilder& attach(const std::string& name) {
            auto* renderPass = static_cast<RenderPass*>(pass_);

            DepthAttachment attachment{ ResourceId{name, typeid(T)} };
            
            renderPass->depthAttachment_ = attachment;

            return *this;
        }

        RenderPassBuilder& vertexShader(const std::filesystem::path& path, const std::string& entry);

        RenderPassBuilder& fragmentShader(const std::filesystem::path& path, const std::string& entry);

        RenderPassBuilder& vertexLayout(uint32_t index, wgpu::VertexStepMode stepMode,
            const std::vector<wgpu::VertexFormat>& formats);

        // Color attachment
        RenderPassBuilder& attachment(uint32_t index, wgpu::TextureFormat format,
            wgpu::Color clear = { 0, 0, 0, 1 }, wgpu::ColorWriteMask writeMask = wgpu::ColorWriteMask::All);

        // Depth attachment
        RenderPassBuilder& attachment(wgpu::TextureFormat format, wgpu::CompareFunction compare = wgpu::CompareFunction::Less, float clear = 1.0f);

        RenderPassBuilder& callback(RenderPass::Callback callback);
    };
}