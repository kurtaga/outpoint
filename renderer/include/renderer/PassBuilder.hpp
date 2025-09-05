#pragma once

#include <memory>
#include <string>

#include "renderer/RenderGraphResource.hpp"
#include "renderer/Pass.hpp"

namespace renderer
{
	class RenderGraph;
    //class Pass;
    class GpuDevice;
    class ComputePipeline;
    class RenderPipeline;
    struct ComputePipelineDescriptor;
    struct RenderPipelineDescriptor;

    class PassBuilder
    {
    public:
        template <typename T>
        PassBuilder& read(std::string name)
        {
            return read(name, typeid(T));
        }

        PassBuilder& read(std::string name, std::type_index type);

        template <typename T>
        PassBuilder& write(std::string name)
        {
            return write(name, typeid(T));
        }

        PassBuilder& write(std::string name, std::type_index type);

        template <typename T>
        PassBuilder& bind(Bind kind, uint32_t slot, const std::string& name)
        {
            return bind(kind, slot, name, typeid(T));
        }

        PassBuilder& bind(Bind kind, uint32_t slot, const std::string& name,
            std::type_index type)
        {
            pass_->bindings_.push_back({ kind, slot, name, type });
            return *this;
        }

        PassBuilder& autoBind(bool enable)
        {
            pass_->autoBind_ = enable;
            return *this;
		}

    protected:
        PassBuilder(RenderGraph& renderGraph)
            : renderGraph_(renderGraph)
        {
        }

        virtual ~PassBuilder() = default; // keep polymorphic

        RenderGraph& renderGraph_;
        Pass* pass_ = nullptr;
    };

    class ComputePassBuilder : public PassBuilder
    {
    public:
        ComputePassBuilder(RenderGraph& renderGraph, std::string name);

        ComputePassBuilder& shader(const std::string& path, const std::string& entry)
        {
            pipelineDescriptor_.computeShader = { path, entry };
            return *this;
        }

        ComputePassBuilder& callback(ComputePass::Callback callback)
        {
            static_cast<ComputePass*>(pass_)->callback_ = std::move(callback);
            return *this;
		}

        ComputePassBuilder& build(Device device)
        {
            static_cast<ComputePass*>(pass_)->pipeline_ = ComputePipeline(pipelineDescriptor_, device);
            return *this;
        }

    private:
        ComputePipelineDescriptor pipelineDescriptor_;
    };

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

        RenderPassBuilder& vertexShader(const std::string& path, const std::string& entry)
        {
            pipelineDescriptor_.vertexShader = { path, entry };
            return *this;
        }

        RenderPassBuilder& fragmentShader(const std::string& path, const std::string& entry)
        {
            pipelineDescriptor_.fragmentShader = { path, entry };
            return *this;
        }

        RenderPassBuilder& vertexLayout(uint32_t slot, wgpu::VertexStepMode stepMode,
            const std::vector<wgpu::VertexFormat>& formats)
        {
            VertexBufferLayout layout{};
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
                offset += vertexFormatSize(fmt);
            }

            layout.stride = offset;

            if (slot >= pipelineDescriptor_.vertexLayouts.size())
            {
                pipelineDescriptor_.vertexLayouts.resize(slot + 1);
            }
            pipelineDescriptor_.vertexLayouts[slot] = layout;

            return *this;
        }

        RenderPassBuilder& attachment(uint32_t slot, const ColorAttachment& attachment)
        {
            if (slot >= pipelineDescriptor_.colorTargetStates.size())
            {
                pipelineDescriptor_.colorTargetStates.resize(slot + 1);
            }
            pipelineDescriptor_.colorTargetStates[slot] = {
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

        RenderPassBuilder& attachment(const DepthAttachment& attachment)
        {
            pipelineDescriptor_.depthTargetState = {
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

        RenderPassBuilder& callback(RenderPass::Callback callback)
        {
            static_cast<RenderPass*>(pass_)->callback_ = std::move(callback);
            return *this;
        }

        RenderPassBuilder& build(Device device)
        {
            static_cast<RenderPass*>(pass_)->pipeline_ = RenderPipeline(pipelineDescriptor_, device);
            return *this;
		}

    private:

        uint64_t vertexFormatSize(wgpu::VertexFormat fmt) {
            switch (fmt) {
            case wgpu::VertexFormat::Uint8x2:     return 2;
            case wgpu::VertexFormat::Uint8x4:     return 4;
            case wgpu::VertexFormat::Sint8x2:     return 2;
            case wgpu::VertexFormat::Sint8x4:     return 4;
            case wgpu::VertexFormat::Unorm8x2:    return 2;
            case wgpu::VertexFormat::Unorm8x4:    return 4;
            case wgpu::VertexFormat::Snorm8x2:    return 2;
            case wgpu::VertexFormat::Snorm8x4:    return 4;

            case wgpu::VertexFormat::Uint16x2:    return 4;
            case wgpu::VertexFormat::Uint16x4:    return 8;
            case wgpu::VertexFormat::Sint16x2:    return 4;
            case wgpu::VertexFormat::Sint16x4:    return 8;
            case wgpu::VertexFormat::Unorm16x2:   return 4;
            case wgpu::VertexFormat::Unorm16x4:   return 8;
            case wgpu::VertexFormat::Snorm16x2:   return 4;
            case wgpu::VertexFormat::Snorm16x4:   return 8;

            case wgpu::VertexFormat::Float16x2:   return 4;
            case wgpu::VertexFormat::Float16x4:   return 8;

            case wgpu::VertexFormat::Float32:     return 4;
            case wgpu::VertexFormat::Float32x2:   return 8;
            case wgpu::VertexFormat::Float32x3:   return 12;
            case wgpu::VertexFormat::Float32x4:   return 16;

            case wgpu::VertexFormat::Uint32:      return 4;
            case wgpu::VertexFormat::Uint32x2:    return 8;
            case wgpu::VertexFormat::Uint32x3:    return 12;
            case wgpu::VertexFormat::Uint32x4:    return 16;

            case wgpu::VertexFormat::Sint32:      return 4;
            case wgpu::VertexFormat::Sint32x2:    return 8;
            case wgpu::VertexFormat::Sint32x3:    return 12;
            case wgpu::VertexFormat::Sint32x4:    return 16;

            default: throw std::runtime_error("Unsupported VertexFormat");
            }
        }

        RenderPipelineDescriptor pipelineDescriptor_;
    };
}