#pragma once

#include <memory>
#include <vector>

#include <webgpu/webgpu_cpp.h>

#include "core/Point.hpp"
#include "rrc/Registry.hpp"
#include "resources/representations/PointCloudGpu.hpp"
#include "renderer/GpuDevice.hpp"
#include "renderer/GpuAllocator.hpp"
#include "renderer/GpuBuffer.hpp"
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

        Renderer(GpuDevice& gpuDevice, GpuAllocator& allocator)
            : gpuDevice_(gpuDevice), allocator_(allocator)
        {
        }

        void initialize()
        {
            createRenderGraph();
        }

        void createRenderGraph()
        {     
			RenderGraphResource r1 = renderGraph_.addResource<resources::PointCloudGpu>("PointCloudGpu");
			RenderGraphResource r2 = renderGraph_.addResource<resources::PointCloudGpu>("PointCloudGpuMoved");
            RenderGraphResource target = renderGraph_.addResource<RenderTarget>("RenderTarget");

            renderGraph_.markInput(r1);
            renderGraph_.markOutput(target);

            renderGraph_.addPass("preprocess",
                [&](ComputePassBuilder& builder)
                {
                    builder.pipeline(gpuDevice_, {
                        .computeShader = {
                            .path = "D:/Projects/outpoint/renderer/shaders/compute.wgsl",
                            .entry = "cs_main",
                            .stage = wgpu::ShaderStage::Compute
                        },
                    });
                    builder.read(r1);
                    builder.write(r2);
                }
            );

            renderGraph_.addPass("render",
                [&](RenderPassBuilder& builder)
                {
                    builder.pipeline(gpuDevice_, {
                        .vertexShader = {
                            .path = "D:/Projects/outpoint/renderer/shaders/point.wgsl",
                            .entry = "vs_main",
                            .stage = wgpu::ShaderStage::Vertex
                        },
                        .fragmentShader = {
                            .path = "D:/Projects/outpoint/renderer/shaders/point.wgsl",
                            .entry = "fs_main",
                            .stage = wgpu::ShaderStage::Fragment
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
                                .writeMask = wgpu::ColorWriteMask::All
                            }
                        },
                        .depthTargetState = std::nullopt,
                    });
                    builder.read(r2);
                    builder.write(target);
                }
            );

            renderGraph_.compile();
        }

        void render(rrc::Registry& registry, std::vector<rrc::Resource*> resources, RenderTarget& renderTarget)
        {
            wgpu::CommandEncoder encoder = gpuDevice_.handle().CreateCommandEncoder();

            //renderGraph.bindResource("PointCloudGpu", resources[0]);
            renderGraph_.execute(
                { encoder, gpuDevice_, registry, resources, {1,1,1} },
                { encoder, gpuDevice_, registry, resources, renderTarget,
                    { { .loadOp = wgpu::LoadOp::Clear, .storeOp = wgpu::StoreOp::Store, .clearColor = {0.1, 0.1, 0.1, 1.0} } },
                    std::nullopt }
		    );

            wgpu::CommandBuffer cmd = encoder.Finish();
            gpuDevice_.queue().Submit(1, &cmd);

            renderTarget.present();
        }

    private:
        GpuDevice& gpuDevice_;
        GpuAllocator& allocator_;
        RenderGraph renderGraph_;
             
        std::unique_ptr<Pass> renderPass_;
        std::unique_ptr<Pass> computePass_;

    };
}