#include "renderer/Renderer.hpp"

#include <memory>
#include <vector>

#include <webgpu/webgpu_cpp.h>

#include "rrc/Registry.hpp"
#include "rc/r/BufferGpu.hpp"
#include "rc/r/TextureGpu.hpp"
#include "core/Utils.hpp"
#include "renderer/Device.hpp"
#include "renderer/RenderTarget.hpp"
#include "renderer/RenderGraph.hpp"
#include "renderer/PassBuilder.hpp"
#include "renderer/RenderPassBuilder.hpp"
#include "renderer/ComputePassBuilder.hpp"


namespace renderer
{
    Renderer::Renderer(Device& device)
        : device_(device)
    {
        init();
    }

    void Renderer::init()
    {
        renderGraph_.input<rc::PointCloudGpu>("pointcloud");

        renderGraph_.addPass("renderPointCloud",
            [&](RenderPassBuilder& builder)
            {
                builder.read<rc::PointCloudGpu>("pointcloud");
                builder.read<rc::BufferGpu>("camera");
                builder.write<rc::TextureGpu>("targetColor");
                builder.write<rc::TextureGpu>("targetDepth");

                builder.bind<rc::BufferGpu>(0, 0, "camera");
                builder.vertex<rc::PointCloudGpu>(0, "pointcloud");
                builder.attach<rc::TextureGpu>(0, "targetColor");
                builder.attach<rc::TextureGpu>("targetDepth");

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
                        auto& pointcloud = registry.get<rc::PointCloudGpu>("pointcloud");
                        passEncoder.Draw(6, pointcloud.count, 0, 0);
                    }
                );

                builder.build(device_);
            }
        );

        renderGraph_.output<rc::TextureGpu>("targetColor");
        renderGraph_.output<rc::TextureGpu>("targetDepth");

        renderGraph_.compile();
    }

    void Renderer::render(RenderTarget& renderTarget, rrc::Registry& registry)
    {
        // Acquire render target texture views
        std::vector<Texture> colorTextures = renderTarget.acquire();

        // Update framebuffer with the acquired views
        registry.update<rc::TextureGpu>("targetColor",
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