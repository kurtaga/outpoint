#pragma once

#include "renderer/Pass.hpp"
#include "renderer/Device.hpp"
#include "renderer/Buffer.hpp"
#include "renderer/ComputePipeline.hpp"

namespace renderer
{
    struct RenderSubmission;
    class RenderTarget;
    class Allocator;

    class ComputePassEncoder
    {
    public:
        ComputePassEncoder(wgpu::CommandEncoder& commandEncoder,
            ComputePipeline& pipeline,
            renderer::Device& device,
            renderer::Allocator& allocator)
            : commandEncoder_(commandEncoder), pipeline_(pipeline),
            device_(device), allocator_(allocator)
        {
        }

        ~ComputePassEncoder()
        {
            // Safeguard
            if (begun_)
            {
                end();
            }
        }

        void begin()
        {
            assert(!begun_ && "ComputePass has already begun!");

            handle_ = commandEncoder_.BeginComputePass();
            handle_.SetPipeline(pipeline_.handle());

            begun_ = true;
        }

        void end()
        {
            assert(begun_ && "ComputePass has not begun!");

            handle_.End();

            begun_ = false;
        }

        ComputePassEncoder& bind(uint32_t group, uint32_t binding, const Buffer& buffer,
            bool dynamic = false, uint64_t size = 0, uint32_t dynamicOffset = 0)
        {
            auto& entries = pendingBindings_[group];
            core::ensure_size(entries, binding + 1);

            wgpu::BindGroupEntry entry{};
            entry.binding = binding;
            entry.buffer = buffer.handle();
            entry.offset = 0;
            if (dynamic) {
                // must set correct slice size (per-stage struct size, not buffer.size)
                entry.size = size;
            }
            else {
                entry.size = buffer.size();
            }

            entries[binding] = entry;

            if (dynamic)
            {
                // replace instead of accumulate
                dynamicOffsets_[group].resize(1);
                dynamicOffsets_[group][0] = dynamicOffset;
            }

            return *this;
        }



        ComputePassEncoder& bind(uint32_t group, uint32_t binding, const Texture& texture)
        {
            auto& entries = pendingBindings_[group];
            core::ensure_size(entries, binding + 1);

            wgpu::BindGroupEntry entry{};
            entry.binding = binding;
            entry.textureView = texture.view();

            entries[binding] = entry;
            return *this;
        }

        void apply(uint32_t group)
        {
            auto it = pendingBindings_.find(group);
            if (it == pendingBindings_.end())
            {
                return;
            }

            auto& entries = it->second;
            wgpu::BindGroup& bindGroup =
                device_.bindGroupCache().getOrCreate(pipeline_.bindGroupLayout(group), entries);

            auto dynIt = dynamicOffsets_.find(group);
            if (dynIt != dynamicOffsets_.end() && !dynIt->second.empty()) {
                handle_.SetBindGroup(group, bindGroup,
                    static_cast<uint32_t>(dynIt->second.size()), dynIt->second.data());
            }
            else {
                handle_.SetBindGroup(group, bindGroup);
            }
        }

        // --- Dispatch ---
        void dispatch(uint32_t x, uint32_t y = 1, uint32_t z = 1) const
        {
            handle_.DispatchWorkgroups(x, y, z);
        }

        renderer::Allocator& allocator() { return allocator_; }
    private:
        wgpu::CommandEncoder& commandEncoder_;
        wgpu::ComputePassEncoder handle_{ nullptr };

        ComputePipeline& pipeline_;

        renderer::Device& device_;
        renderer::Allocator& allocator_;

        std::unordered_map<uint32_t, std::vector<wgpu::BindGroupEntry>> pendingBindings_;
        std::unordered_map<uint32_t, std::vector<uint32_t>> dynamicOffsets_;

        bool begun_ = false;
    };

    class ComputePass : public Pass
    {
    public:
        using Callback = std::function<void(ComputePassEncoder&, const RenderSubmission&, RenderTarget&)>;

        ComputePass(std::string name, ComputePipelineDesc pipelineDesc,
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

            ComputePassEncoder passEncoder{ commandEncoder, *pipeline_, device, allocator };

            callback_(passEncoder, submission, renderTarget);
        }

    private:
        ComputePipelineDesc pipelineDesc_;
        ComputePipeline* pipeline_ = nullptr;

        Callback callback_;
    };
}
