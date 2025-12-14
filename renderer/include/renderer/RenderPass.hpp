#pragma once

#include "renderer/Pass.hpp"
#include "renderer/Device.hpp"
#include "renderer/Texture.hpp"
#include "renderer/RenderPipeline.hpp"

namespace renderer
{
	struct RenderSubmission;
	class RenderTarget;
	class Allocator;

    class RenderPassEncoder
    {
    public:
        RenderPassEncoder(wgpu::CommandEncoder& commandEncoder, RenderPipeline& pipeline,
            renderer::Device& device, renderer::Allocator& allocator)
            : commandEncoder_(commandEncoder), pipeline_(pipeline)
            , device_(device) , allocator_(allocator)
        {
        }

        ~RenderPassEncoder()
        {
            // Safeguard
            if (begun_)
            {
                end();
            }
        }

        void attachColor(const Texture& texture, wgpu::LoadOp loadOp = wgpu::LoadOp::Load, 
            wgpu::StoreOp storeOp = wgpu::StoreOp::Store, wgpu::Color clear = { 0.45f, 0.45f, 0.45f, 1.0f })
        {
            wgpu::RenderPassColorAttachment& ca = colorAttachments_.emplace_back();
            ca.view = texture.view();
            ca.resolveTarget = nullptr;
            ca.loadOp = loadOp;
            ca.storeOp = storeOp;
            ca.clearValue = clear;
        }

        void attachDepth(const Texture& texture, wgpu::LoadOp loadOp = wgpu::LoadOp::Load, 
            wgpu::StoreOp storeOp = wgpu::StoreOp::Store, float clearDepth = 1.0f)
        {
            depthAttachment_.emplace();
            auto& d = depthAttachment_.value();
            d.view = texture.view();
            d.depthLoadOp = loadOp;
            d.depthStoreOp = storeOp;
            d.depthClearValue = clearDepth;
            d.depthReadOnly = false;

            d.stencilLoadOp = wgpu::LoadOp::Undefined;
            d.stencilStoreOp = wgpu::StoreOp::Undefined;
            d.stencilClearValue = 0;
            d.stencilReadOnly = false;
        }

        void begin()
        {
            assert(!begun_ && "RenderPass has already begun!");

            wgpu::RenderPassDescriptor desc{};
            desc.colorAttachmentCount = static_cast<uint32_t>(colorAttachments_.size());
            desc.colorAttachments = colorAttachments_.data();
            desc.depthStencilAttachment = depthAttachment_ ? &depthAttachment_.value() : nullptr;

            handle_ = commandEncoder_.BeginRenderPass(&desc);
            handle_.SetPipeline(pipeline_.handle());

            begun_ = true;
        }

        void end()
        {
            assert(begun_ && "RenderPass has not begun!");

            handle_.End();

            begun_ = false;
        }

        RenderPassEncoder& bind(uint32_t group, uint32_t binding,
            const Buffer& buffer)
        {
            auto& entries = pendingBindings_[group];
            core::ensure_size(entries, binding + 1);

            wgpu::BindGroupEntry entry{};
            entry.binding = binding;
            entry.buffer = buffer.handle();
            entry.offset = 0;
            entry.size = buffer.size();

            entries[binding] = entry;
            return *this;
        }

        RenderPassEncoder& bind(uint32_t group, uint32_t binding,
            const Texture& texture)
        {
            auto& entries = pendingBindings_[group];
            core::ensure_size(entries, binding + 1);

            wgpu::BindGroupEntry entry{};
            entry.binding = binding;
            entry.textureView = texture.view();

            entries[binding] = entry;

            return *this;
        }

        RenderPassEncoder& bind(uint32_t group, uint32_t binding,
            const Sampler& sampler)
        {
            auto& entries = pendingBindings_[group];
            core::ensure_size(entries, binding + 1);

            wgpu::BindGroupEntry entry{};
            entry.binding = binding;
            entry.sampler = sampler.handle();

            entries[binding] = entry;
              
            return *this;
        }

        // TODO: deal with this cache issue
        void apply(uint32_t group, bool useCache = true)
        {
            auto it = pendingBindings_.find(group);
            if (it == pendingBindings_.end())
                return;

            auto& entries = it->second;

            wgpu::BindGroup bindGroup;

            if (useCache)
            {
                bindGroup = device_.bindGroupCache().getOrCreate(
                    pipeline_.bindGroupLayout(group),
                    entries
                );
            }
            else
            {
                wgpu::BindGroupDescriptor desc{};
                desc.layout = pipeline_.bindGroupLayout(group);
                desc.entryCount = static_cast<uint32_t>(entries.size());
                desc.entries = entries.data();

                bindGroup = device_.handle().CreateBindGroup(&desc);
            }

            if (!bindGroup)
                throw std::runtime_error("Bind group error");

            // This is ok bindGroup is a value type, copied by reference-count
            handle_.SetBindGroup(group, bindGroup);
        }


        void setVertices(uint32_t slot, const Buffer& buffer,
            uint64_t offset, uint64_t size) const
        {
            handle_.SetVertexBuffer(slot, buffer.handle(), offset, size);
        }

        void setIndices(const Buffer& buffer, wgpu::IndexFormat format,
            uint64_t offset, uint64_t size) const
        {
            handle_.SetIndexBuffer(buffer.handle(), format, offset, size);
        }

        // Non-indexed draw
        // finalVertexId = firstVertex + vertexId
        // finalInstanceId = firstInstance + instanceId
        // Example:
        // firstVertex = 6, vertexCount = 3, uses vertices [6,7,8]
        // firstInstance = 2, instanceCount = 2, uses instances [2,3]
        void draw(uint32_t vertexCount, uint32_t instanceCount = 1,
            uint32_t firstVertex = 0, uint32_t firstInstance = 0) const
        {
            handle_.Draw(vertexCount, instanceCount, firstVertex, firstInstance);
        }

        // Indexed draw
        // finalIndex = indexBuffer[firstIndex + index]
        // vertexId = finalIndex + baseVertex
        // instanceId = firstInstance + instanceId
        // Example:
        // indexBuffer = [0,1,2,2,1,3]
        // firstIndex = 3, indexCount = 3, indices [2,1,3]
        // baseVertex = 100, vertices [102,101,103]
        // firstInstance = 1, instanceCount = 2, instances [1,2]
        void drawIndexed(uint32_t indexCount, uint32_t instanceCount = 1,
            uint32_t firstIndex = 0, int32_t baseVertex = 0,
            uint32_t firstInstance = 0) const
        {
            handle_.DrawIndexed(indexCount, instanceCount, firstIndex,
                baseVertex, firstInstance);
        }

    private:
        wgpu::CommandEncoder& commandEncoder_;

        wgpu::RenderPassEncoder handle_{ nullptr };

        RenderPipeline& pipeline_;

        renderer::Device& device_;
        renderer::Allocator& allocator_;

        std::vector<wgpu::RenderPassColorAttachment> colorAttachments_;
        std::optional<wgpu::RenderPassDepthStencilAttachment> depthAttachment_;

        std::unordered_map<uint32_t, std::vector<wgpu::BindGroupEntry>> pendingBindings_;

        bool begun_ = false;
    };


	class RenderPass : public Pass
	{
	public:
		using Callback = std::function<void(RenderPassEncoder&, const RenderSubmission&, RenderTarget&)>;

		RenderPass(std::string name, RenderPipelineDesc pipelineDesc,
			Callback callback)
			: Pass(std::move(name)), pipelineDesc_(std::move(pipelineDesc)),
			callback_(std::move(callback))
		{
		}

		void execute(wgpu::CommandEncoder commandEncoder, const RenderSubmission& submission,
			RenderTarget& renderTarget, Device& device, Allocator& allocator) override
		{
			// Acquire pipeline on first execute
			if (!pipeline_)
			{
				pipeline_ = &device.pipelineCache().acquire(pipelineDesc_);
			}

			// Create render pass encoder, which enables easier work 
			// with native wgpu::RenderPassEncoder
			RenderPassEncoder passEncoder{ commandEncoder, *pipeline_, device, allocator };

			// Execute the callback
			callback_(passEncoder, submission, renderTarget);
		}


	private:
		RenderPipelineDesc pipelineDesc_;
		RenderPipeline* pipeline_ = nullptr;
		
		Callback callback_;
	};
}