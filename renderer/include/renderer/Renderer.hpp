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
                    builder.pipeline(device_, {
                        .computeShader = {
                            .path = "D:/Projects/outpoint/renderer/shaders/compute.wgsl",
                            .entry = "cs_main",
                        },
                    });

                    builder.callback(
                        [&](wgpu::ComputePassEncoder& passEncoder, rrc::Registry& registry)
                        {
                            auto& pointcloud = registry.read<resources::PointCloudGpu>("pointcloud");
                            passEncoder.DispatchWorkgroups(pointcloud.count, 1, 1); // todo: correct workgroups
                        }
                    );

                    builder.autoBind(true);
                    builder.bind<resources::PointCloudGpu>(0, "pointcloud");

                    builder.read<resources::PointCloudGpu>("pointcloud");
                    builder.write<resources::PointCloudGpu>("pointcloud");
                }
            );

            renderGraph_.addPass("render",
                [&](RenderPassBuilder& builder)
                {
                    builder.pipeline(device_, {
                        .vertexShader = {
                            .path = "D:/Projects/outpoint/renderer/shaders/point.wgsl",
                            .entry = "vs_main",
                        },
                        .fragmentShader = {
                            .path = "D:/Projects/outpoint/renderer/shaders/point.wgsl",
                            .entry = "fs_main",
                        },
                        .vertexLayouts = {
                            {
                                .attributes = {
                                    {
                                        .format = wgpu::VertexFormat::Float32x3,
                                        .offset = 0,
                                        .shaderLocation = 0
                                    },
                                    {
                                        .format = wgpu::VertexFormat::Uint32,
                                        .offset = 3 * sizeof(float),
                                        .shaderLocation = 1
                                    }
                                },
                                .stride = sizeof(core::Point),
                                .stepMode = wgpu::VertexStepMode::Instance
                            }
                        },
                        .colorTargetStates = {
                            {
                                .format = wgpu::TextureFormat::BGRA8Unorm,
                            }
                        },
                        .depthTargetState = std::nullopt,
                    });

                    // Operations for attachments, must match number of attachments in framebuffer
                    // and target states in the pipeline
                    builder.attachmentOps(0, {
                        wgpu::LoadOp::Clear,
                        wgpu::StoreOp::Store,
                        {0.2f, 0.2f, 0.2f, 1.0f}
                    });

                    builder.callback(
                        [&](wgpu::RenderPassEncoder& passEncoder, rrc::Registry& registry)
                        {
                            auto& pointcloud = registry.read<resources::PointCloudGpu>("pointcloud");

                            passEncoder.SetVertexBuffer(0, pointcloud.buffer.handle());
                            passEncoder.Draw(6, pointcloud.count, 0, 0);
                        }
					);

                    builder.autoBind(true);

                    builder.read<resources::PointCloudGpu>("pointcloud");
                    builder.write<resources::Framebuffer>("framebuffer");
                }
            );

            renderGraph_.output<resources::Framebuffer>("framebuffer");

            renderGraph_.compile();
        }

        void render(RenderTarget& renderTarget, rrc::Registry& registry)
        {
            // Acquire render target texture views
            RenderTargetViews targetViews = renderTarget.acquire();

            // Update framebuffer with the acquired views
            registry.modify<resources::Framebuffer>("framebuffer",
                [&](auto& representation)
                {
                    representation.colorAttachments = targetViews.colors;
                    representation.depthAttachment = targetViews.depth;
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