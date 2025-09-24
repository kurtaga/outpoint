#pragma once

#include <webgpu/webgpu_cpp.h>

#include "rrc/Registry.hpp"
#include "app/resources/PointCloud.hpp"
#include "app/resources/Transform.hpp"
#include "app/resources/Camera.hpp"
#include "core/Utils.hpp"
#include "renderer/Device.hpp"
#include "renderer/FrameInput.hpp"
#include "renderer/RenderTarget.hpp"

#include "renderer/RenderPipeline.hpp"
#include "renderer/Texture.hpp"
#include "renderer/Allocator.hpp"

namespace app
{
    renderer::RenderPipelineDesc desc = {
        // Shaders
        .vertexShaderDesc = {
            .path = core::asset("shaders/renderPoint.wgsl"),
            .entry = "vs_main",
        },
        .fragmentShaderDesc = {
            .path = core::asset("shaders/renderPoint.wgsl"),
            .entry = "fs_main",
        },
        .layoutDesc = {
            .bindGroupDescs = {
                {
                    .index = 0, // Camera group
                    .entryDescs = {
                        {
                            .slot = 0,
                            .visibility = wgpu::ShaderStage::Vertex,
                            .type = wgpu::BufferBindingType::Uniform,   // Camera is uniform
                            .isDynamic = false
                        }
                    }
                },
                {
                    .index = 1, // Transform group
                    .entryDescs = {
                        {
                            .slot = 0,
                            .visibility = wgpu::ShaderStage::Vertex,
                            .type = wgpu::BufferBindingType::ReadOnlyStorage, // Transform is storage
                            .isDynamic = false
                        }
                    }
                }
            }
        },
        .vertexBufferDescs = {
            {
                .attributes = {
                    {
                        .format = wgpu::VertexFormat::Float32x3,
                        .offset = 0,
                        .shaderLocation = 0
                    },  // position
                    {
                        .format = wgpu::VertexFormat::Uint32,
                        .offset = 12,
                        .shaderLocation = 1
                    } // color
                },
                .stride = 16,
                .stepMode = wgpu::VertexStepMode::Instance
            }
        },
        .colorTargetDescs = {
            {
                .format = wgpu::TextureFormat::BGRA8Unorm,
                .writeMask = wgpu::ColorWriteMask::All,
                .blendMode = renderer::BlendMode::None
            }
        },
        .depthTargetDesc = renderer::DepthTargetDesc{
            .format = wgpu::TextureFormat::Depth24Plus,
            .compare = wgpu::CompareFunction::Less,
            .write = true
        },

        // Rasterizer
        .rasterStateDesc = {
            .topology = wgpu::PrimitiveTopology::TriangleList,
            .frontFace = wgpu::FrontFace::CCW,
            .cullMode = wgpu::CullMode::None
        }
    };


    void myRender(rrc::Registry& rrc, renderer::FrameInput& frameInput, renderer::RenderTarget& renderTarget,
        renderer::Device& device, renderer::Allocator& allocator)
    {
        // --- Acquire pipeline ---
        renderer::RenderPipeline& pipeline = device.pipelineCache().acquire(desc);

        // --- Command encoder ---
        wgpu::CommandEncoderDescriptor encoderDesc{};
        wgpu::CommandEncoder encoder = device.handle().CreateCommandEncoder(&encoderDesc);

        // --- Render pass descriptor ---
        wgpu::RenderPassColorAttachment colorAttachment{};
        colorAttachment.view = renderTarget.acquire()[0].view();
        colorAttachment.resolveTarget = nullptr;
        colorAttachment.loadOp = wgpu::LoadOp::Clear;
        colorAttachment.storeOp = wgpu::StoreOp::Store;
        colorAttachment.clearValue = { 1.0f, 1.0f, 1.0f, 1.0f };

        renderer::Texture depthTexture = allocator.createTexture(1280, 720, wgpu::TextureFormat::Depth24Plus, wgpu::TextureUsage::RenderAttachment);

        wgpu::RenderPassDepthStencilAttachment depthAttachment{};
        depthAttachment.view = depthTexture.view();
        depthAttachment.depthLoadOp = wgpu::LoadOp::Clear;
        depthAttachment.depthStoreOp = wgpu::StoreOp::Store;
        depthAttachment.depthClearValue = 1.0f;
        depthAttachment.depthReadOnly = false;
        depthAttachment.stencilReadOnly = true;

        wgpu::RenderPassDescriptor passDesc{};
        passDesc.colorAttachmentCount = 1;
        passDesc.colorAttachments = &colorAttachment;
        passDesc.depthStencilAttachment = &depthAttachment;

        // --- Begin pass ---
        wgpu::RenderPassEncoder passEncoder = encoder.BeginRenderPass(&passDesc);

        // --- Set pipeline ---
        passEncoder.SetPipeline(pipeline.handle());

        // --- Camera uniform bind group ---
        {
            auto camHandle = rrc.castHandle<Camera>(frameInput.camera);
            auto& cameraGpu = rrc.get<Camera::Gpu>(camHandle);
            wgpu::BindGroupDescriptor bgDesc{};
            bgDesc.layout = pipeline.bindGroupLayout(0);

            wgpu::BindGroupEntry bgEntry{};
            bgEntry.binding = 0;
            bgEntry.buffer = cameraGpu.buffer.handle();
            bgEntry.offset = 0;
            bgEntry.size = cameraGpu.buffer.size();

            bgDesc.entryCount = 1;
            bgDesc.entries = &bgEntry;

            wgpu::BindGroup bindGroup = device.handle().CreateBindGroup(&bgDesc);
            passEncoder.SetBindGroup(0, bindGroup);
        }

        // --- Draw renderables ---
        for (auto& renderable : frameInput.renderables)
        {
            if (!rrc.is<PointCloud>(renderable.geometry))
            {
                continue;
            }

            auto pcHandle = rrc.castHandle<PointCloud>(renderable.geometry);
            auto& pointCloudGpu = rrc.get<PointCloud::Gpu>(pcHandle);

            auto trHandle = rrc.castHandle<Transform>(renderable.transform);
            auto& transformGpu = rrc.get<Transform::Gpu>(trHandle);

            // Bind transform as storage/uniform buffer
            {
                wgpu::BindGroupDescriptor bgDesc{};
                bgDesc.layout = pipeline.bindGroupLayout(1);

                wgpu::BindGroupEntry bgEntry{};
                bgEntry.binding = 0;
                bgEntry.buffer = transformGpu.buffer.handle();
                bgEntry.offset = 0;
                bgEntry.size = transformGpu.buffer.size();

                bgDesc.entryCount = 1;
                bgDesc.entries = &bgEntry;

                wgpu::BindGroup bindGroup = device.handle().CreateBindGroup(&bgDesc);
                passEncoder.SetBindGroup(1, bindGroup);
            }

            // --- Vertex buffer ---
            passEncoder.SetVertexBuffer(0, pointCloudGpu.buffer.handle());

            // --- Draw ---
            passEncoder.Draw(6, pointCloudGpu.count, 0, 0);
        }

        // --- End pass ---
        passEncoder.End();

        // --- Finish command buffer ---
        wgpu::CommandBuffer commandBuffer = encoder.Finish();
        device.queue().Submit(1, &commandBuffer);

        renderTarget.present();
    }
}