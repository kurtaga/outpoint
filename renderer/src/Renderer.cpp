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
        renderGraph_.input<rc::PointCloudGpu>("point_cloud");
        renderGraph_.input<rc::GaussianSplatGpu>("gaussian_splat");

        // TODO: add gaussian splatting sorting compute pass

        renderGraph_.addPass("renderGaussianSplat",
            [&](RenderPassBuilder& builder)
            {
                builder.read<rc::GaussianSplatGpu>("gaussian_splat");
                builder.read<rc::BufferGpu>("camera");
                builder.write<rc::TextureGpu>("target_color");
                builder.write<rc::TextureGpu>("target_depth");

                builder.bind<rc::BufferGpu>(0, 0, "camera");
                builder.vertex<rc::GaussianSplatGpu>(0, "gaussian_splat");
                builder.attach<rc::TextureGpu>(0, "target_color");
                builder.attach<rc::TextureGpu>("target_depth");

                builder.vertexShader(core::asset("shaders/renderGaussian.wgsl"), "vs_main");
                builder.fragmentShader(core::asset("shaders/renderGaussian.wgsl"), "fs_main");

                // Bind layouts are also auto-generated if not defined
                // This is just for convenience
                builder.bindLayout(0, 0, wgpu::ShaderStage::Vertex, wgpu::BufferBindingType::Uniform);

                builder.vertexLayout(0, wgpu::VertexStepMode::Instance, {
                    wgpu::VertexFormat::Float32x3, // position
                    wgpu::VertexFormat::Float32x3, // scale
                    wgpu::VertexFormat::Float32x4, // rotation
                    wgpu::VertexFormat::Uint32, // sh_dc
                    wgpu::VertexFormat::Float32, // opacity
                    });

                // TODO: first writer to a resource must clear,
                // subsequent writes must load (do it automatically)
                builder.attachment(0, {
                    .format = wgpu::TextureFormat::BGRA8Unorm,
                    .loadOp = wgpu::LoadOp::Clear,
                    .storeOp = wgpu::StoreOp::Store,
                    .clearColor = {0.3f, 0.3f, 0.3f, 1.0f}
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
                        auto& gaussiansplat = registry.get<rc::GaussianSplatGpu>("gaussian_splat");

                        passEncoder.Draw(6, gaussiansplat.count, 0, 0);
                    }
                );

                builder.build(device_);
            }
        );

        renderGraph_.addPass("renderPointCloud",
            [&](RenderPassBuilder& builder)
            {
                builder.read<rc::PointCloudGpu>("point_cloud");
                builder.read<rc::BufferGpu>("camera");
                builder.write<rc::TextureGpu>("target_color");
                builder.write<rc::TextureGpu>("target_depth");

                builder.bind<rc::BufferGpu>(0, 0, "camera");
                builder.vertex<rc::PointCloudGpu>(0, "point_cloud");
                builder.attach<rc::TextureGpu>(0, "target_color");
                builder.attach<rc::TextureGpu>("target_depth");

                builder.vertexShader(core::asset("shaders/renderPoint.wgsl"), "vs_main");
                builder.fragmentShader(core::asset("shaders/renderPoint.wgsl"), "fs_main");

                // Bind layouts are also auto-generated if not defined
                // This is just for convenience
                builder.bindLayout(0, 0, wgpu::ShaderStage::Vertex, wgpu::BufferBindingType::Uniform);

                builder.vertexLayout(0, wgpu::VertexStepMode::Instance, {
                    wgpu::VertexFormat::Float32x3, // position
                    wgpu::VertexFormat::Uint32, // color
                    });

                // TODO: first writer to a resource must clear,
                // subsequent writes must load (do it automatically)
                builder.attachment(0, {
                    .format = wgpu::TextureFormat::BGRA8Unorm,
                    .loadOp = wgpu::LoadOp::Load,
                    .storeOp = wgpu::StoreOp::Store,
                    .clearColor = {0.3f, 0.3f, 0.3f, 1.0f}
                    });

                builder.attachment({
                    .format = wgpu::TextureFormat::Depth24Plus,
                    .loadOp = wgpu::LoadOp::Load,
                    .storeOp = wgpu::StoreOp::Store,
                    .clearDepth = 1.0f
                    });

                builder.callback(
                    [&](wgpu::RenderPassEncoder& passEncoder, rrc::Registry& registry)
                    {
                        auto& pointcloud = registry.get<rc::PointCloudGpu>("point_cloud");

                        passEncoder.Draw(6, pointcloud.count, 0, 0);
                    }
                );

                builder.build(device_);
            }
        );

        renderGraph_.output<rc::TextureGpu>("target_color");
        renderGraph_.output<rc::TextureGpu>("target_depth");

        renderGraph_.compile();
    }

    void Renderer::render(RenderTarget& renderTarget, rrc::Registry& registry)
    {
        // Acquire render target texture views
        std::vector<Texture> colorTextures = renderTarget.acquire();

        // Update framebuffer with the acquired views
        registry.update<rc::TextureGpu>("target_color",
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