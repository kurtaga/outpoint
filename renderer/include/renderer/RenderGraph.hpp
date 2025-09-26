#pragma once

#include <vector>
#include <functional>

#include "renderer/RenderPass.hpp"
#include "renderer/ComputePass.hpp"
#include "renderer/RenderTarget.hpp"

namespace renderer
{
    class Device;
    class Allocator;
    class FrameInput;

    enum class ArtifactKind
    {
        Texture,
        Buffer,
        Virtual
    };

    struct Artifact
    {
        ArtifactKind kind;
        std::function<Texture()> provider;
    };

    class RenderGraph
    {
    public:

        Artifact& artifact(ArtifactKind kind)
        {
            artifacts_.push_back({ kind });

            return artifacts_.back();   
        }

        Artifact& artifact(ArtifactKind kind, std::function<Texture()> provider)
        {
            artifacts_.push_back({ kind, std::move(provider) });
            return artifacts_.back();
        }

        Pass& addPass(RenderPass pass)
        {
            auto ptr = std::make_unique<RenderPass>(std::move(pass));
            Pass& ref = *ptr;
            passes_.push_back(std::move(ptr));
            return ref;
        }

        Pass& addPass(ComputePass pass)
        {
            auto ptr = std::make_unique<ComputePass>(std::move(pass));
            Pass& ref = *ptr;
            passes_.push_back(std::move(ptr));
            return ref;
        }

        void compile()
        {
        }

        void execute(renderer::FrameInput& frameInput, renderer::RenderTarget& renderTarget,
            renderer::Device& device, renderer::Allocator& allocator)
        {
            // One encoder for the whole frame
            wgpu::CommandEncoderDescriptor encoderDesc{};
            wgpu::CommandEncoder commandEncoder = device.handle().CreateCommandEncoder(&encoderDesc);

            for (auto& pass : passes_)
            {
                // Execute the pass
                pass->execute(commandEncoder, frameInput, renderTarget,
                    device, allocator);
            }

            // Submit once
            wgpu::CommandBuffer commands = commandEncoder.Finish();
            device.queue().Submit(1, &commands);

            renderTarget.present();
        }

    private:
        std::vector<std::unique_ptr<Pass>> passes_;
        std::vector<Artifact> artifacts_;
    };
}