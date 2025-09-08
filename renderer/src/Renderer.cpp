#include "renderer/Renderer.hpp"

#include <memory>
#include <vector>

#include <webgpu/webgpu_cpp.h>

#include "rrc/Registry.hpp"
#include "core/Utils.hpp"
#include "renderer/Device.hpp"
#include "renderer/RenderTarget.hpp"
#include "renderer/RenderGraph.hpp"
#include "renderer/PassBuilder.hpp"
#include "renderer/RenderPassBuilder.hpp"
#include "renderer/ComputePassBuilder.hpp"
#include "resources/representations/PointCloudGpu.hpp"
#include "resources/representations/Framebuffer.hpp"

namespace renderer
{
    Renderer::Renderer(Device& device)
        : device_(device)
    {
        init();
    }

    void Renderer::init()
    {
        renderGraph_.input<resources::PointCloudGpu>("pointcloud");

        renderGraph_.addPass("render",
            [&](RenderPassBuilder& builder)
            {
                builder.read<resources::PointCloudGpu>("pointcloud");
                builder.read<resources::BufferGpu>("camera");
                builder.write<resources::TextureGpu>("targetColor");
                builder.write<resources::TextureGpu>("targetDepth");

                builder.bind<resources::BufferGpu>(0, 0, "camera");
                builder.vertex<resources::PointCloudGpu>(0, "pointcloud");
                builder.attach<resources::TextureGpu>(0, "targetColor");
                builder.attach<resources::TextureGpu>("targetDepth");

                builder.vertexShader(core::asset("shaders/render.wgsl"), "vs_main");
                builder.fragmentShader(core::asset("shaders/render.wgsl"), "fs_main");

                // Bind layouts are also auto-generated if not defined
                // This is just for convenience
                builder.bindLayout(0, 0, wgpu::ShaderStage::Vertex, wgpu::BufferBindingType::Uniform);

                builder.vertexLayout(0, wgpu::VertexStepMode::Instance, {
                    wgpu::VertexFormat::Float32x3, // position
                    wgpu::VertexFormat::Uint32, // color
                    });

                builder.attachment(0, {
                    .format = wgpu::TextureFormat::BGRA8Unorm,
                    .loadOp = wgpu::LoadOp::Clear,
                    .storeOp = wgpu::StoreOp::Store,
                    .clearColor = {0.2f, 0.2f, 0.2f, 1.0f}
                    });

                builder.attachment({
                    .format = wgpu::TextureFormat::Depth24Plus,
                    .loadOp = wgpu::LoadOp::Clear,
                    .storeOp = wgpu::StoreOp::Store,
                    .clearDepth = 1.0f
                    });

                builder.callback(
                    [&](wgpu::RenderPassEncoder& passEncoder, rrc::Registry& registry)
                    {
                        auto& pointcloud = registry.get<resources::PointCloudGpu>("pointcloud");
                        passEncoder.Draw(6, pointcloud.count, 0, 0);
                    }
                );

                builder.build(device_);
            }
        );

        renderGraph_.output<resources::TextureGpu>("targetColor");
        renderGraph_.output<resources::TextureGpu>("targetDepth");

        renderGraph_.compile();
    }

    void Renderer::render(RenderTarget& renderTarget, rrc::Registry& registry)
    {
        // Acquire render target texture views
        std::vector<Texture> colorTextures = renderTarget.acquire();

        // Update framebuffer with the acquired views
        registry.update<resources::TextureGpu>("targetColor",
            [&](auto& representation)
            {
                representation.texture = colorTextures[0];
            }
        );

        wgpu::CommandEncoder encoder = device_.handle().CreateCommandEncoder();

        renderGraph_.execute(device_, encoder, registry);

        wgpu::CommandBuffer cmd = encoder.Finish();
        device_.queue().Submit(1, &cmd);

        renderTarget.present();
    }
}