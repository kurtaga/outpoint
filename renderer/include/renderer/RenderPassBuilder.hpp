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

    struct ColorAttachment
    {
        wgpu::TextureFormat format = wgpu::TextureFormat::RGBA8Unorm;
        wgpu::ColorWriteMask writeMask = wgpu::ColorWriteMask::All;
        wgpu::LoadOp loadOp = wgpu::LoadOp::Clear;
        wgpu::StoreOp storeOp = wgpu::StoreOp::Store;
        wgpu::Color clearColor = { 0, 0, 0, 1 };
    };

    struct DepthAttachment
    {
        wgpu::TextureFormat format = wgpu::TextureFormat::Depth24Plus;
        wgpu::CompareFunction compare = wgpu::CompareFunction::Less;
        wgpu::LoadOp loadOp = wgpu::LoadOp::Clear;
        wgpu::StoreOp storeOp = wgpu::StoreOp::Store;
        float clearDepth = 1.0f;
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

            PassBinding binding{ index, ResourceId{ name, typeid(T) } };

            if (index >= renderPass->bindings_.vertexBuffers.size())
            {
                renderPass->bindings_.vertexBuffers.resize(index + 1);
            }

            renderPass->bindings_.vertexBuffers[index] = binding;

            return *this;
        }

        // Bind color attachments
        template <typename T>
        RenderPassBuilder& attach(uint32_t index, const std::string& name)
        {
            auto* renderPass = static_cast<RenderPass*>(pass_);

            PassBinding binding{ index, ResourceId{ name, typeid(T) } };

            if (index >= renderPass->bindings_.colorAttachments.size())
            {
                renderPass->bindings_.colorAttachments.resize(index + 1);
            }

            renderPass->bindings_.colorAttachments[index] = binding;

            return *this;
        }

        // Bind depth attachment
        template <typename T>
        RenderPassBuilder& attach(const std::string& name)
        {
            auto* renderPass = static_cast<RenderPass*>(pass_);

            PassBinding binding{ 0, ResourceId{ name, typeid(T )} };

            renderPass->bindings_.depthAttachment = binding;

            return *this;
        }

        RenderPassBuilder& vertexShader(const std::filesystem::path& path, const std::string& entry);

        RenderPassBuilder& fragmentShader(const std::filesystem::path& path, const std::string& entry);

        RenderPassBuilder& vertexLayout(uint32_t slot, wgpu::VertexStepMode stepMode,
            const std::vector<wgpu::VertexFormat>& formats);

        // Depth attachment
        RenderPassBuilder& attachment(uint32_t slot, const ColorAttachment& attachment);

        // Color attachment
        RenderPassBuilder& attachment(const DepthAttachment& attachment);

        RenderPassBuilder& callback(RenderPass::Callback callback);

        RenderPassBuilder& build(Device& device) override;

        // Getters
        PipelineDesc& pipelineDescriptor() override { return pipelineDescriptor_; }


    private:
        RenderPipelineDesc pipelineDescriptor_;
    };
}