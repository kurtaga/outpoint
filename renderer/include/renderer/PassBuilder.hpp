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
        PassBuilder& bind(uint32_t binding, const std::string& name)
        {
            return bind(binding, name, typeid(T));
        }

        PassBuilder& bind(uint32_t binding, const std::string& name, std::type_index type)
        {
            pass_->bindings_.push_back({ binding, name, type });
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

        ComputePassBuilder& pipeline(Device& device, const ComputePipelineDescriptor& descriptor);

        ComputePassBuilder& callback(ComputePass::Callback callback)
        {
            static_cast<ComputePass*>(pass_)->callback_ = std::move(callback);
            return *this;
		}

    private:
        const ComputePipeline* pipeline_ = nullptr;
    };

    class RenderPassBuilder : public PassBuilder
    {
    public:
        RenderPassBuilder(RenderGraph& renderGraph, std::string name);

        RenderPassBuilder& pipeline(Device& device, const RenderPipelineDescriptor& descriptor);

        RenderPassBuilder& callback(RenderPass::Callback callback)
        {
            static_cast<RenderPass*>(pass_)->callback_ = std::move(callback);
            return *this;
        }

        RenderPassBuilder& attachmentOps(size_t index, const ColorAttachmentOps& ops)
        {
            auto* pass = static_cast<RenderPass*>(pass_);

            // Arbitrary index, can't use push_back()
            if (pass->colorOps_.size() <= index)
            {
                pass->colorOps_.resize(index + 1);
            }

            pass->colorOps_[index] = ops;
            return *this;
        }

        RenderPassBuilder& attachmentOps(const DepthAttachmentOps& ops)
        {
            auto* pass = static_cast<RenderPass*>(pass_);
            pass->depthOps_ = ops;
            return *this;
        }

    private:
        const RenderPipeline* pipeline_ = nullptr;
    };
}