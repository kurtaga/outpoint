#pragma once

#include <variant>

#include "ecs/Loop.hpp"
#include "core/BitonicScheduler.hpp"
#include "renderer/Buffer.hpp"
#include "renderer/RenderTarget.hpp"
#include "renderer/RenderGraph.hpp"
#include "renderer/RenderPassBuilder.hpp"
#include "renderer/ComputePassBuilder.hpp"
#include "renderer/WgpuUtils.hpp"
#include "renderer/ImGuiContext.hpp"
#include "renderer/GuiPass.hpp"
#include "renderer/GuiPassBuilder.hpp"

#include "app/renderer/FrameInput.hpp"
#include "app/renderer/gui/PerformancePanel.hpp"
#include "app/renderer/gui/ThreadPoolPanel.hpp"
#include "app/renderer/gui/LoopPanel.hpp"
#include "app/renderer/gui/VramPanel.hpp"
#include "app/renderer/gui/RendererPanel.hpp"
#include "app/rrc/Resources.hpp"

namespace app
{
    renderer::RenderGraph createRenderGraph(renderer::Allocator& allocator,
        renderer::ImGuiContext& imguiContext, core::Timer& timer, core::ThreadPool& threadPool,
        renderer::VramHeap& vramHeap, ecs::Loop<Context>& loop,
        size_t& maxPointCount, float& pointSize, float& clodFactor, renderer::Buffer& pointSizeBuffer,
        renderer::Buffer& clodFactorBuffer,
        renderer::Texture& temporaryColorTexture, renderer::Texture& temporaryDepthTexture)
    {
        renderer::RenderGraph graph{};

        //graph.addPass(
        //    renderer::RenderPassBuilder{ "Render axis gizmo" }

        //    .vertexShader(core::asset("shaders/axisGizmo.wgsl"), "vs_main")
        //    .fragmentShader(core::asset("shaders/axisGizmo.wgsl"), "fs_main")

        //    .layout(0, 0, wgpu::ShaderStage::Fragment, wgpu::BufferBindingType::Uniform)

        //    .colorTarget(0, wgpu::TextureFormat::BGRA8Unorm,
        //        wgpu::ColorWriteMask::All, renderer::BlendMode::None)

        //    .depthTarget(wgpu::TextureFormat::Depth24Plus,
        //        wgpu::CompareFunction::Less, true)

        //    .rasterState(wgpu::PrimitiveTopology::TriangleList,
        //        wgpu::FrontFace::CCW, wgpu::CullMode::None)

        //    .implement(
        //        [](renderer::RenderPassEncoder& encoder,
        //            const renderer::FrameInput& frameInput,
        //            renderer::RenderTarget& renderTarget)
        //        {
        //            encoder.attachColor(renderTarget.colorTextures()[0], wgpu::LoadOp::Clear);
        //            encoder.attachDepth(renderTarget.depthTexture().value(), wgpu::LoadOp::Clear);

        //            encoder.begin();

        //            encoder.bind(0, 0, frameInput.camera->buffer);
        //            encoder.apply(0);

        //            // Hardcoded 6 vertices, 1 instance
        //            encoder.draw(3, 1, 0, 0);

        //            encoder.end();
        //        }
        //    )

        //    .build()
        //);

       graph.addPass(
            renderer::RenderPassBuilder{ "Render meshes" }

            .vertexShader(core::asset("shaders/passes/mesh_render.wgsl"), "vs_main")
            .fragmentShader(core::asset("shaders/passes/mesh_render.wgsl"), "fs_main")

            // Camera
            .layout(0, 0, wgpu::ShaderStage::Vertex, wgpu::BufferBindingType::Uniform)

            // Transform
            .layout(1, 0, wgpu::ShaderStage::Vertex, wgpu::BufferBindingType::ReadOnlyStorage)

            .vertexBuffer(0, wgpu::VertexStepMode::Vertex, sizeof(MeshVertex))
            .vertexAttribute(0, 0,wgpu::VertexFormat::Float32x3, offsetof(MeshVertex, position))
            .vertexAttribute(0, 1, wgpu::VertexFormat::Float32x3, offsetof(MeshVertex, normal))
            .vertexAttribute(0, 2, wgpu::VertexFormat::Uint32, offsetof(MeshVertex, rgba))

            .colorTarget(0, wgpu::TextureFormat::BGRA8Unorm,
                wgpu::ColorWriteMask::All, renderer::BlendMode::None)

            .depthTarget(wgpu::TextureFormat::Depth24Plus,
                wgpu::CompareFunction::Less, true)

            .rasterState(
                wgpu::PrimitiveTopology::TriangleList,
                wgpu::FrontFace::CCW,
                wgpu::CullMode::Back
            )

            .implement(
                [&](renderer::RenderPassEncoder& encoder,
                    const renderer::FrameInput& frameInput,
                    renderer::RenderTarget& renderTarget)
                {
                    encoder.attachColor(temporaryColorTexture, wgpu::LoadOp::Clear);
                    encoder.attachDepth(temporaryDepthTexture, wgpu::LoadOp::Clear);

                    encoder.begin();

                    // Camera
                    encoder.bind(0, 0, frameInput.camera->buffer);
                    encoder.apply(0);

                    std::cout << frameInput.meshes.size() << std::endl;
                    for (auto& item : frameInput.meshes)
                    {
                        // Identity transform
                        encoder.bind(1, 0, item.transform.buffer);
                        encoder.apply(1, false);

                        // Sphere vertices
                        encoder.setVertices(0, item.vertices->page->buffer(),
                            item.vertices->offset, item.vertices->size);

                        encoder.setIndices(item.indices->page->buffer(), wgpu::IndexFormat::Uint32,
                            item.indices->offset, item.indices->size);

                        encoder.drawIndexed(24); // 24 vertices = 8 triangles
                    }
             

                    encoder.end();
                }
            )

            .build()
        );


        graph.addPass(
            renderer::RenderPassBuilder{ "Render point clouds" }

            .vertexShader(core::asset("shaders/passes/point_cloud_render.wgsl"), "vs_main")
            .fragmentShader(core::asset("shaders/passes/point_cloud_render.wgsl"), "fs_main")

            .layout(0, 0, wgpu::ShaderStage::Vertex, wgpu::BufferBindingType::Uniform)
            .layout(0, 1, wgpu::ShaderStage::Vertex, wgpu::BufferBindingType::Uniform)
            .layout(0, 2, wgpu::ShaderStage::Vertex, wgpu::BufferBindingType::Uniform)
            .layout(1, 0, wgpu::ShaderStage::Vertex, wgpu::BufferBindingType::ReadOnlyStorage)
            .layout(1, 1, wgpu::ShaderStage::Vertex, wgpu::BufferBindingType::Uniform)

            .vertexBuffer(0, wgpu::VertexStepMode::Instance, 16)
            .vertexAttribute(0, 0, wgpu::VertexFormat::Float32x3, 0)
            .vertexAttribute(0, 1, wgpu::VertexFormat::Uint32, 12)

            .colorTarget(0, wgpu::TextureFormat::BGRA8Unorm,
                wgpu::ColorWriteMask::All, renderer::BlendMode::None)

            .depthTarget(wgpu::TextureFormat::Depth24Plus,
                wgpu::CompareFunction::Less, true)

            .rasterState(wgpu::PrimitiveTopology::TriangleList,
                wgpu::FrontFace::CCW, wgpu::CullMode::None)

            .implement(
                [&](renderer::RenderPassEncoder& encoder,
                    const renderer::FrameInput& frameInput,
                    renderer::RenderTarget& renderTarget)
                {
                    std::vector<renderer::Texture> textures = renderTarget.colorTextures();
                    encoder.attachColor(temporaryColorTexture, wgpu::LoadOp::Load);
                    encoder.attachDepth(temporaryDepthTexture, wgpu::LoadOp::Load);

                    encoder.begin();

                    allocator.writeBuffer(pointSizeBuffer, &frameInput.pointSize, sizeof(float));
                    
                    allocator.writeBuffer(clodFactorBuffer, &frameInput.clodFactor, sizeof(float));

                    encoder.bind(0, 0, frameInput.camera->buffer);
                    encoder.bind(0, 1, pointSizeBuffer);
                    encoder.bind(0, 2, clodFactorBuffer);   
                    encoder.apply(0);

                    for (auto& item : frameInput.items)
                    {
                        renderer::Buffer spacingBuffer =
                            allocator.createBuffer(sizeof(float),
                                renderer::BufferUsage::Uniform);

                        allocator.writeBuffer(spacingBuffer, &item.spacing, sizeof(float));

                        encoder.bind(1, 0, item.transform.buffer);
                        // TODO: line below memory leaks, each new frame, new spacingBuffer is created
                        // which then doesn't find the bind group in cache which then creates new,
                        // same for pointSizeBuffer and clodFactorBuffer
                        encoder.bind(1, 1, spacingBuffer);
                        encoder.apply(1, false);

                        if (item.geometry->isValid())
                        {
                            encoder.setVertices(0, item.geometry->page->buffer(),
                                item.geometry->offset, item.geometry->size);
                        }

                        encoder.draw(6, item.count, 0, 0);
                    }

                    encoder.end();

                }
            )

            .build()
        );

        graph.addPass(
            renderer::RenderPassBuilder{ "Render atmosphere" }

            .vertexShader(core::asset("shaders/passes/atmosphere.wgsl"), "vs_main")
            .fragmentShader(core::asset("shaders/passes/atmosphere.wgsl"), "fs_main")

            .layout(0, 0, wgpu::ShaderStage::Fragment, wgpu::BufferBindingType::Uniform)
            
            // Framebuffer detph
            .layout(0, 1, wgpu::ShaderStage::Fragment, wgpu::TextureSampleType::Depth)
            .layout(0, 2, wgpu::ShaderStage::Fragment, wgpu::SamplerBindingType::NonFiltering)

            // Framebuffer color
            .layout(0, 3, wgpu::ShaderStage::Fragment, wgpu::TextureSampleType::Float)
            .layout(0, 4, wgpu::ShaderStage::Fragment, wgpu::SamplerBindingType::Filtering)

            .colorTarget(0, wgpu::TextureFormat::BGRA8Unorm,
                wgpu::ColorWriteMask::All, renderer::BlendMode::None)

            //.depthTarget(wgpu::TextureFormat::Depth24Plus,
            //    wgpu::CompareFunction::Less, true)

            .rasterState(wgpu::PrimitiveTopology::TriangleList,
                wgpu::FrontFace::CCW, wgpu::CullMode::None)

            .implement(
                [&](renderer::RenderPassEncoder& encoder,
                    const renderer::FrameInput& frameInput,
                    renderer::RenderTarget& renderTarget)
                {
                    // clear color once here
                    std::vector<renderer::Texture> textures = renderTarget.colorTextures();
                    encoder.attachColor(textures[0], wgpu::LoadOp::Load);
                    //encoder.attachDepth(renderTarget.depthTexture().value(), wgpu::LoadOp::Load);

                    encoder.begin();

                    encoder.bind(0, 0, frameInput.camera->buffer);
                    encoder.bind(0, 1, temporaryDepthTexture);

                    renderer::Sampler depthSampler = allocator.createSampler(
                        wgpu::AddressMode::ClampToEdge,
                        wgpu::FilterMode::Nearest,
                        "Depth"
                    );
                    encoder.bind(0, 2, depthSampler);

                    encoder.bind(0, 3, temporaryColorTexture);

                    renderer::Sampler colorSampler = allocator.createSampler(
                        wgpu::AddressMode::ClampToEdge,
                        wgpu::FilterMode::Nearest,
                        "Color"
                    );

                    encoder.bind(0, 4, colorSampler);     // linear sampler
                    encoder.apply(0);

                    // fullscreen triangle: 3 verts, 1 instance
                    encoder.draw(3, 1, 0, 0);

                    encoder.end();
                }
            )

            .build()
        );

        graph.addPass(
            renderer::GuiPassBuilder{ "Render Gui", imguiContext }

            .panel<PerformancePanel>(timer)
            .panel<VramPanel>(vramHeap)
            .panel<RendererPanel>(maxPointCount, pointSize, clodFactor)
            .panel<ThreadPoolPanel>(threadPool)
            .panel<LoopPanel<Context>>(loop)

            .build()
        );

        graph.compile();

        return graph;
    }
}