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
    
    struct VertexAttribute
    {
        wgpu::VertexFormat format;
        std::optional<uint64_t> offset;        // leave empty = auto
        //std::optional<uint32_t> location;      // leave empty = auto
    };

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

           ColorBinding binding{ index, ResourceId{ name, typeid(T) } };

           if (index >= renderPass->colorAttachments_.size())
           {
               renderPass->colorAttachments_.resize(index + 1);
           }

           renderPass->colorAttachments_[index].binding = binding;

            return *this;
        }

        // Bind depth attachment
        template <typename T>
        RenderPassBuilder& attach(const std::string& name) {
            auto* renderPass = static_cast<RenderPass*>(pass_);

            ResourceId resourceId{ name, typeid(T) };
            
            if (!renderPass->depthAttachment_)
            {
                renderPass->depthAttachment_.emplace();
            }

            renderPass->depthAttachment_.value().resourceId = resourceId;

            return *this;
        }

        RenderPassBuilder& vertexShader(const std::filesystem::path& path, const std::string& entry);

        RenderPassBuilder& fragmentShader(const std::filesystem::path& path, const std::string& entry);

        // Automatic offsets and stride
        RenderPassBuilder& vertexLayout(uint32_t index, wgpu::VertexStepMode stepMode,
            const std::vector<wgpu::VertexFormat>& formats);

        // Manual offsets and stride
        RenderPassBuilder& vertexLayout(uint32_t index, wgpu::VertexStepMode stepMode,
            uint32_t stride, const std::vector<VertexAttribute>& attributes);

        // Color attachment
        RenderPassBuilder& attachment(uint32_t index, wgpu::TextureFormat format, BlendMode blendMode = BlendMode::None,
            wgpu::Color clear = { 0, 0, 0, 1 }, wgpu::ColorWriteMask writeMask = wgpu::ColorWriteMask::All);

        // Depth attachment
        RenderPassBuilder& attachment(wgpu::TextureFormat format,
            wgpu::CompareFunction compare = wgpu::CompareFunction::Less, bool write = true, float clear = 1.0f);

        RenderPassBuilder& callback(RenderPass::Callback callback);
    };
}