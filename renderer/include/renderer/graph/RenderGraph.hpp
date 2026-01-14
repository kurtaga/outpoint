#pragma once

#include <vector>
#include <functional>

#include "renderer/RenderPass.hpp"
#include "renderer/ComputePass.hpp"
#include "renderer/GuiPass.hpp"
#include "renderer/RenderTarget.hpp"

namespace renderer
{
    class Device;
    class Allocator;
    struct RenderSubmission;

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

        template <typename T>
            requires std::derived_from<T, Pass>
        T& addPass(T pass)
        {
            auto ptr = std::make_unique<T>(std::move(pass));
            T& ref = *ptr;
            passes_.push_back(std::move(ptr));
            return ref;
        }

        void compile()
        {
        }

        void execute(const RenderSubmission& submission, RenderTarget& renderTarget,
            Device& device, Allocator& allocator)
        {
            // One encoder for the whole frame
            wgpu::CommandEncoderDescriptor encoderDesc{};
            wgpu::CommandEncoder commandEncoder = device.handle().CreateCommandEncoder(&encoderDesc);

            for (auto& pass : passes_)
            {
                // Execute the pass
                pass->execute(commandEncoder, submission, renderTarget,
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