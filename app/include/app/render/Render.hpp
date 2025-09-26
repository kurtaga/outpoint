#pragma once

#include <variant>

#include "rrc/Registry.hpp"
#include "renderer/Buffer.hpp"
#include "renderer/RenderPass.hpp"
#include "renderer/RenderGraph.hpp"
#include "renderer/WgpuUtils.hpp"
#include "renderer/RenderPassBuilder.hpp"
#include "renderer/RenderTarget.hpp"

#include "app/resources/Transform.hpp"
#include "app/resources/Camera.hpp"
#include "app/resources/PointCloud.hpp"
#include "app/resources/GaussianSplat.hpp"

namespace app
{
    struct FrameItem
    {
        std::variant<PointCloud::Gpu, GaussianSplat::Gpu> geometry; // TODO: maybe custom Any class (more ergonomic)
        Transform::Gpu transform;
    };
}

namespace renderer
{
    struct FrameInput
    {
        app::Camera::Gpu camera;
        std::vector<app::FrameItem> items;
    };
}

namespace app
{
    renderer::RenderGraph createRenderGraph()
    {
        renderer::RenderGraph graph{};

        auto& pointCloud = graph.artifact(renderer::ArtifactKind::Virtual);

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
                        if (!std::holds_alternative<PointCloud::Gpu>(item.geometry))
                        {
                            continue;
                        }

                        auto& geometry = std::get<app::PointCloud::Gpu>(item.geometry);

                        encoder.bind(1, 0, item.transform.buffer);
                        encoder.apply(1);

                        encoder.setVertices(0, geometry.buffer);

                        encoder.draw(6, geometry.count, 0, 0);
                    }

                    encoder.end();
                }
            )

            .build()
        );

        graph.compile();

        return graph;
    }
}