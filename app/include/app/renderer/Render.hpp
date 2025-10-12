#pragma once

#include <variant>

#include "core/BitonicScheduler.hpp"
#include "renderer/Buffer.hpp"
#include "renderer/RenderTarget.hpp"
#include "renderer/RenderGraph.hpp"
#include "renderer/RenderPassBuilder.hpp"
#include "renderer/ComputePassBuilder.hpp"
#include "renderer/WgpuUtils.hpp"

#include "app/rrc/Resources.hpp"

namespace app
{
    struct FrameItem
    {
        // TODO: maybe custom Any class, more ergonomic than
        // std::variant
        renderer::VramSegment* geometry;
        size_t count;

        Buffer<renderer::BufferUsage::Storage> transform;
    };
}

namespace renderer
{
    struct FrameInput
    {
        app::Buffer<renderer::BufferUsage::Uniform> camera;
        std::vector<app::FrameItem> items;
    };
}

namespace app
{
    renderer::RenderGraph createRenderGraph()
    {
        renderer::RenderGraph graph{};

        // TODO: real render graph, that manages resources
        // auto& pointCloud = graph.artifact(renderer::ArtifactKind::Virtual);

        graph.addPass(
            renderer::RenderPassBuilder{ "Render axis gizmo" }

            .vertexShader(core::asset("shaders/axisGizmo.wgsl"), "vs_main")
            .fragmentShader(core::asset("shaders/axisGizmo.wgsl"), "fs_main")

            .layout(0, 0, wgpu::ShaderStage::Fragment, wgpu::BufferBindingType::Uniform)

            .colorTarget(0, wgpu::TextureFormat::BGRA8Unorm,
                wgpu::ColorWriteMask::All, renderer::BlendMode::None)

            .depthTarget(wgpu::TextureFormat::Depth24Plus,
                wgpu::CompareFunction::Less, true)

            .rasterState(wgpu::PrimitiveTopology::TriangleList,
                wgpu::FrontFace::CCW, wgpu::CullMode::None)

            .implement(
                [](renderer::RenderPassEncoder& encoder, renderer::FrameInput& frameInput,
                    renderer::RenderTarget& renderTarget)
                {
                    encoder.attachColor(renderTarget.colorTextures()[0], wgpu::LoadOp::Clear);
                    encoder.attachDepth(renderTarget.depthTexture().value(), wgpu::LoadOp::Clear);

                    encoder.begin();

                    encoder.bind(0, 0, frameInput.camera.buffer);
                    encoder.apply(0);

                    // Hardcoded 6 vertices, 1 instance
                    encoder.draw(3, 1, 0, 0);

                    encoder.end();
                }
            )

            .build()
        );

        graph.addPass(
            renderer::RenderPassBuilder{ "Render point clouds" }

            .vertexShader(core::asset("shaders/renderPoint.wgsl"), "vs_main")
            .fragmentShader(core::asset("shaders/renderPoint.wgsl"), "fs_main")

            .layout(0, 0, wgpu::ShaderStage::Vertex, wgpu::BufferBindingType::Uniform)
            .layout(1, 0, wgpu::ShaderStage::Vertex, wgpu::BufferBindingType::ReadOnlyStorage)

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
                [](renderer::RenderPassEncoder& encoder, renderer::FrameInput& frameInput,
                    renderer::RenderTarget& renderTarget)
                {
                    encoder.attachColor(renderTarget.colorTextures()[0]);

                    encoder.attachDepth(renderTarget.depthTexture().value());

                    encoder.begin();

                    encoder.bind(0, 0, frameInput.camera.buffer);
                    encoder.apply(0);

                    for (auto& item : frameInput.items)
                    {
                    /*    if (!std::holds_alternative<ArrayBuffer<Vertex>>(item.geometry))
                        {
                            continue;
                        }*/

                        /*auto& geometry = std::get<ArrayBuffer<Vertex>>(item.geometry);*/
                        std::cout << " points yupi" << std::endl;
                        encoder.bind(1, 0, item.transform.buffer);
                        encoder.apply(1);

                        encoder.setVertices(0, item.geometry->page->buffer(), item.geometry->offset, item.geometry->size);

                        encoder.draw(6, item.count, 0, 0);
                    }

                    encoder.end();
                }
            )

            .build()
        );

        //graph.addPass(
        //    renderer::ComputePassBuilder{ "Preprocess gaussian splats" }

        //    .shader(core::asset("shaders/preprocess.wgsl"), "cs_main")

        //    .layout(0, 0, wgpu::BufferBindingType::Uniform)
        //    .layout(1, 0, wgpu::BufferBindingType::ReadOnlyStorage)
        //    .layout(1, 1, wgpu::BufferBindingType::ReadOnlyStorage)
        //    .layout(2, 0, wgpu::BufferBindingType::Storage)

        //    //.workgroup(256)

        //    .implement(
        //        [](renderer::ComputePassEncoder& encoder, renderer::FrameInput& frameInput,
        //            renderer::RenderTarget& renderTarget)
        //        {
        //            encoder.begin();

        //            encoder.bind(0, 0, frameInput.camera.buffer);
        //            encoder.apply(0);

        //            for (auto& item : frameInput.items)
        //            {
        //                if (!std::holds_alternative<GaussianSplatGpu>(item.geometry))
        //                {
        //                    continue;
        //                }

        //                auto& geometry = std::get<app::GaussianSplatGpu>(item.geometry);

        //                encoder.bind(1, 0, geometry.gaussiansBuffer);
        //                encoder.bind(1, 1, item.transform.buffer);
        //                encoder.apply(1);

        //                encoder.bind(2, 0, geometry.depthsBuffer);
        //                encoder.apply(2);

        //                uint32_t workgroupSize = 256;
        //                uint32_t numWorkgroups = (geometry.countPow2 + workgroupSize - 1) / workgroupSize;

        //                encoder.dispatch(numWorkgroups, 1, 1);
        //            }

        //            encoder.end();
        //        }

        //    )
        //    .build()
        //);

        //graph.addPass(
        //    renderer::ComputePassBuilder{ "Bitonic sort gaussian splats" }

        //    .shader(core::asset("shaders/bitonicSort.wgsl"), "cs_main")

        //    .layout(0, 0, wgpu::BufferBindingType::ReadOnlyStorage)
        //    .layout(0, 1, wgpu::BufferBindingType::Storage)
        //    .layout(1, 0, wgpu::BufferBindingType::Uniform, true) // dynamic

        //    .implement(
        //        [](renderer::ComputePassEncoder& encoder, renderer::FrameInput& frameInput,
        //            renderer::RenderTarget& renderTarget)
        //        {
        //            encoder.begin();

        //            for (auto& item : frameInput.items)
        //            {
        //                if (!std::holds_alternative<GaussianSplatGpu>(item.geometry))
        //                {
        //                    continue;
        //                }
        //                auto& geometry = std::get<app::GaussianSplatGpu>(item.geometry);

        //                encoder.bind(0, 0, geometry.depthsBuffer);
        //                encoder.bind(0, 1, geometry.indicesBuffer);
        //                encoder.apply(0);

        //                core::BitonicScheduler bitonicScheduler{ geometry.countPow2 };
        //                renderer::Buffer bitonicBuffer = encoder.allocator().createBuffer(
        //                    bitonicScheduler.size(),
        //                    renderer::BufferUsage::Uniform
        //                );
        //               
        //                encoder.allocator().writeBuffer(bitonicBuffer, bitonicScheduler.serialize().data(), 0, bitonicScheduler.size());

        //                bitonicScheduler.forEachStage(
        //                    [&](core::BitonicStage stage, uint32_t dynOffset)
        //                    {
        //                        encoder.bind(1, 0, bitonicBuffer, true, sizeof(stage), dynOffset);
        //                        encoder.apply(1);

        //                        uint32_t workgroupSize = 256;
        //                        uint32_t numWorkgroups = (geometry.countPow2 + workgroupSize - 1) / workgroupSize;

        //                        encoder.dispatch(numWorkgroups, 1, 1);
        //                    }
        //                );
        //            }
        //           
        //            encoder.end();
        //        }

        //    )
        //    .build()
        //);

        //graph.addPass(
        //    renderer::RenderPassBuilder{ "Render gaussian splats" }

        //    .vertexShader(core::asset("shaders/renderGaussian.wgsl"), "vs_main")
        //    .fragmentShader(core::asset("shaders/renderGaussian.wgsl"), "fs_main")

        //    .layout(0, 0, wgpu::ShaderStage::Vertex, wgpu::BufferBindingType::Uniform)
        //    .layout(1, 0, wgpu::ShaderStage::Vertex, wgpu::BufferBindingType::ReadOnlyStorage)
        //    .layout(1, 1, wgpu::ShaderStage::Vertex, wgpu::BufferBindingType::ReadOnlyStorage)
        //    .layout(2, 0, wgpu::ShaderStage::Vertex, wgpu::BufferBindingType::ReadOnlyStorage)

        //    .colorTarget(0, wgpu::TextureFormat::BGRA8Unorm,
        //        wgpu::ColorWriteMask::All, renderer::BlendMode::Blend)

        //    .depthTarget(wgpu::TextureFormat::Depth24Plus,
        //        wgpu::CompareFunction::Less, false)

        //    .rasterState(wgpu::PrimitiveTopology::TriangleList,
        //        wgpu::FrontFace::CCW, wgpu::CullMode::None)

        //    .implement(
        //        [](renderer::RenderPassEncoder& encoder, renderer::FrameInput& frameInput,
        //            renderer::RenderTarget& renderTarget)
        //        {
        //            encoder.attachColor(renderTarget.colorTextures()[0]);

        //            encoder.attachDepth(renderTarget.depthTexture().value());

        //            encoder.begin();

        //            encoder.bind(0, 0, frameInput.camera.buffer);
        //            encoder.apply(0);

        //            for (auto& item : frameInput.items)
        //            {
        //                if (!std::holds_alternative<GaussianSplatGpu>(item.geometry))
        //                {
        //                    continue;
        //                }

        //                auto& geometry = std::get<app::GaussianSplatGpu>(item.geometry);

        //                encoder.bind(1, 0, geometry.gaussiansBuffer);
        //                encoder.bind(1, 1, geometry.indicesBuffer);
        //                encoder.apply(1);

        //                encoder.bind(2, 0, item.transform.buffer);
        //                encoder.apply(2);

        //                encoder.draw(6 * geometry.count);
        //            }

        //            encoder.end();
        //        }
        //    )

        //    .build()
        //);

        graph.compile();

        return graph;
    }
}