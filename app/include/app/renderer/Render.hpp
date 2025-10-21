#pragma once

#include <variant>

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
    renderer::RenderGraph createRenderGraph(renderer::Allocator& allocator,
        renderer::ImGuiContext& imguiContext, core::Timer& timer, renderer::VramHeap& vramHeap)
    {
        renderer::RenderGraph graph{};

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
                [&](renderer::RenderPassEncoder& encoder, renderer::FrameInput& frameInput,
                    renderer::RenderTarget& renderTarget)
                {
                    encoder.attachColor(renderTarget.colorTextures()[0]);

                    encoder.attachDepth(renderTarget.depthTexture().value());

                    encoder.begin();

                    encoder.bind(0, 0, frameInput.camera.buffer);
                    encoder.apply(0);

                    for (auto& item : frameInput.items)
                    {
                        encoder.bind(1, 0, item.transform.buffer);
                        encoder.apply(1);

                        if (item.geometry->isValid())
                        {
                            encoder.setVertices(0, item.geometry->page->buffer(), item.geometry->offset, item.geometry->size);
                        }

                        encoder.draw(6, item.count, 0, 0);
                    }

                    encoder.end();
                }
            )

            .build()
        );

        graph.addPass(
            renderer::GuiPassBuilder{ "GuiPass", imguiContext }
            .addPanel<renderer::PerformancePanel>(timer)
            .addPanel<renderer::VramPanel>(vramHeap)
            .build()
        );

        graph.compile();

        return graph;
    }
}