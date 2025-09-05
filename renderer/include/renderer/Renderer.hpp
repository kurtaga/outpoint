#pragma once

#include <memory>
#include <vector>

#include <webgpu/webgpu_cpp.h>

#include "core/Point.hpp"
#include "rrc/Registry.hpp"
#include "resources/representations/PointCloudGpu.hpp"
#include "resources/representations/Framebuffer.hpp"
#include "renderer/Device.hpp"
#include "renderer/Allocator.hpp"
#include "renderer/Buffer.hpp"
#include "renderer/RenderTarget.hpp"
#include "renderer/Shader.hpp"
#include "renderer/Pass.hpp"
#include "renderer/Pipeline.hpp"
#include "renderer/RenderGraph.hpp"

namespace renderer
{
    class Renderer
    {
    public:

        Renderer(Device& device)
            : device_(device)
        {
        }

        void initialize()
        {
            createRenderGraph();
        }

        void createRenderGraph()
        {     
            renderGraph_.input<resources::PointCloudGpu>("pointcloud");

            renderGraph_.addPass("preprocess",
                [&](ComputePassBuilder& builder)
                {
                    builder.shader("D:/Projects/outpoint/renderer/shaders/compute.wgsl", "cs_main");

                    builder.callback(
                        [&](wgpu::ComputePassEncoder& passEncoder, rrc::Registry& registry)
                        {
                            auto& pointcloud = registry.read<resources::PointCloudGpu>("pointcloud");
                            passEncoder.DispatchWorkgroups(pointcloud.count, 1, 1); // todo: correct workgroups
                        }
                    );

                    builder.read<resources::PointCloudGpu>("pointcloud");
                    builder.write<resources::PointCloudGpu>("pointcloud");

                    builder.bind<resources::PointCloudGpu>(Bind::Group, 0, "pointcloud");
                    
					builder.build(device_);
                }
            );

            renderGraph_.addPass("render",
                [&](RenderPassBuilder& builder)
                {
                    builder.vertexShader("D:/Projects/outpoint/renderer/shaders/point.wgsl", "vs_main");
                    builder.fragmentShader("D:/Projects/outpoint/renderer/shaders/point.wgsl", "fs_main");
                    
                    builder.vertexLayout(0, wgpu::VertexStepMode::Instance, {
                        wgpu::VertexFormat::Float32x3,
                        wgpu::VertexFormat::Uint32
                    });
    
                    builder.attachment(0, {
                        .format = wgpu::TextureFormat::BGRA8Unorm,
                        .loadOp = wgpu::LoadOp::Clear,
                        .storeOp = wgpu::StoreOp::Store,
                        .clearColor = {0.1f, 0.1f, 0.1f, 1.0f}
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
                            auto& pointcloud = registry.read<resources::PointCloudGpu>("pointcloud");

                            passEncoder.Draw(6, pointcloud.count, 0, 0);
                        }
					);

                    builder.read<resources::PointCloudGpu>("pointcloud");
                    builder.write<resources::TextureGpu>("targetColor");
                    builder.write<resources::TextureGpu>("targetDepth");

                    builder.bind<resources::PointCloudGpu>(Bind::Vertex, 0, "pointcloud");
                    builder.bind<resources::TextureGpu>(Bind::Color, 0, "targetColor");
                    builder.bind<resources::TextureGpu>(Bind::Depth, 0, "targetDepth");

                    builder.build(device_);
                }
            );
            
            renderGraph_.output<resources::TextureGpu>("targetColor");

            renderGraph_.compile();
        }

        void render(RenderTarget& renderTarget, rrc::Registry& registry)
        {
            // Acquire render target texture views
            RenderTargetTextures textures = renderTarget.acquire();

            // Update framebuffer with the acquired views
            registry.modify<resources::TextureGpu>("targetColor",
                [&](auto& representation)
                {
                    representation.view = textures.colors[0].view();
                }
            );

            registry.modify<resources::TextureGpu>("targetDepth",
                [&](auto& representation)
                {
                    representation.view = textures.depth.value().view();
                }
            );

            wgpu::CommandEncoder encoder = device_.handle().CreateCommandEncoder();

            renderGraph_.execute(device_, encoder, registry);

            wgpu::CommandBuffer cmd = encoder.Finish();
            device_.queue().Submit(1, &cmd);

            renderTarget.present();
        }

    private:
        Device& device_;
        RenderGraph renderGraph_;    
    };
}