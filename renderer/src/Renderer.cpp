#include "renderer/Renderer.hpp"

#include <memory>
#include <vector>

#include <webgpu/webgpu_cpp.h>

#include "rrc/Registry.hpp"
#include "rc/r/VectorCpu.hpp"
#include "rc/r/ArrayBufferGpu.hpp"
#include "rc/r/TextureGpu.hpp"
#include "rc/r/CameraCpu.hpp"
#include "rc/r/BitonicParamsCpu.hpp"
#include "core/Utils.hpp"
#include "renderer/Device.hpp"
#include "renderer/RenderTarget.hpp"
#include "renderer/RenderGraph.hpp"
#include "renderer/PassBuilder.hpp"
#include "renderer/RenderPassBuilder.hpp"
#include "renderer/ComputePassBuilder.hpp"

namespace renderer
{
    static int nextPow2(int n)
    {
        int p = 1;
        while (p < n) p <<= 1;
        return p;
    }

    Renderer::Renderer(Device& device, Allocator& allocator)
        : device_(device), allocator_(allocator)
    {
        init();
    }

    void Renderer::init()
    {
        // Debug
        renderGraph_.addPass("preprocess",
            [&](ComputePassBuilder& builder)
            {
                builder.read<rc::GaussianSplatGpu>("gaussian_splat");
                builder.write<rc::ArrayBufferGpu<float>>("depths");

                builder.bind<rc::BufferGpu>(0, 0, "camera");
                builder.bind<rc::GaussianSplatGpu>(0, 1, "gaussian_splat");
                builder.bind<rc::ArrayBufferGpu<float>>(0, 2, "depths");

                builder.shader(core::asset("shaders/preprocess.wgsl"), "cs_main");

                // Bind layouts are also auto-generated if not defined
                // This is just for convenience
                builder.bindLayout(0, 0, wgpu::ShaderStage::Compute, wgpu::BufferBindingType::Uniform);
                builder.bindLayout(0, 1, wgpu::ShaderStage::Compute, wgpu::BufferBindingType::ReadOnlyStorage);
                builder.bindLayout(0, 2, wgpu::ShaderStage::Compute, wgpu::BufferBindingType::Storage);

                builder.callback(
                    [&](wgpu::ComputePassEncoder& passEncoder, rrc::Registry& registry, ComputePass& pass)
                    {
                        auto& gaussiansplat = registry.get<rc::GaussianSplatGpu>("gaussian_splat");

                        uint32_t workgroupSize = 256;
                        uint32_t numGroups = (gaussiansplat.count + workgroupSize - 1) / workgroupSize;

                        passEncoder.DispatchWorkgroups(numGroups, 1, 1);
                    }
                );
            }
        );

        renderGraph_.addPass("bitonicSort",
            [&](ComputePassBuilder& builder)
            {
                builder.read<rc::ArrayBufferGpu<float>>("depths");
                builder.read<rc::ArrayBufferGpu<uint32_t>>("indices");
                builder.write<rc::ArrayBufferGpu<uint32_t>>("indices");

                builder.bind<rc::ArrayBufferGpu<float>>(0, 0, "depths");
                builder.bind<rc::ArrayBufferGpu<uint32_t>>(0, 1, "indices");

                builder.shader(core::asset("shaders/bitonicSort.wgsl"), "cs_main");

                builder.bindLayout(0, 0, wgpu::ShaderStage::Compute, wgpu::BufferBindingType::ReadOnlyStorage);
                builder.bindLayout(0, 1, wgpu::ShaderStage::Compute, wgpu::BufferBindingType::Storage);
                builder.bindLayout(1, 0, wgpu::ShaderStage::Compute, wgpu::BufferBindingType::Uniform, true); // dynamic

                builder.callback(
                    [&](wgpu::ComputePassEncoder& passEncoder, rrc::Registry& registry, ComputePass& pass)
                    {
                        auto values = registry.get<rc::VectorCpu<float>>("depths");

                        const uint32_t n = (uint32_t)values.data.size();
                        const uint32_t p2 = nextPow2(n);
                        const uint32_t groups = (p2 + 256 - 1) / 256;

                        values.data.resize(p2, 0.0f);

                        // Build and upload param table once
                        struct Params { uint32_t n, k, j, dir; };
                        const uint32_t stride = 256;
                        uint32_t stageCount = 0;
                        for (uint32_t k = 2; k <= p2; k <<= 1)
                        {
                            for (uint32_t j = k >> 1; j > 0; j >>= 1)
                            {
                                ++stageCount;
                            }
                        }

                        std::vector<std::byte> paramBlob(stageCount * stride);
                        uint32_t s = 0;
                        for (uint32_t k = 2; k <= p2; k <<= 1)
                        {
                            for (uint32_t j = k >> 1; j > 0; j >>= 1)
                            {
                                Params p{ p2, k, j, 0 };
                                std::memcpy(paramBlob.data() + s * stride, &p, sizeof(p));
                                ++s;
                            }
                        }

                        //auto& paramsBuf = registry.create<rc::BufferGpu>("bitonicParams", allocator_, paramBlob.size());

                        Buffer paramsBuf = allocator_.createBuffer(paramBlob.size(), wgpu::BufferUsage::Uniform | wgpu::BufferUsage::CopyDst);

                        // Upload the big table once
                        device_.queue().WriteBuffer(paramsBuf.handle(), 0,
                            paramBlob.data(), paramBlob.size());

                        // Create ONE bind group for Params
                        wgpu::BindGroupEntry entry{};
                        entry.binding = 0;
                        entry.buffer = paramsBuf.handle();
                        entry.offset = 0;
                        entry.size = sizeof(Params);

                        wgpu::BindGroupDescriptor desc{};
                        desc.layout = pass.pipeline().bindGroupLayout(1); // params group
                        desc.entryCount = 1;
                        desc.entries = &entry;

                        wgpu::BindGroup paramsBG = device_.handle().CreateBindGroup(&desc);

                        // Now just override params with dynamic offset each stage:
                        uint32_t stage = 0;
                        for (uint32_t k = 2; k <= p2; k <<= 1)
                        {
                            for (uint32_t j = k >> 1; j > 0; j >>= 1)
                            {
                                uint32_t dynOffset = stage * stride;
                                passEncoder.SetBindGroup(1, paramsBG, 1, &dynOffset);
                                passEncoder.DispatchWorkgroups(groups, 1, 1);
                                ++stage;
                            }
                        }
                    }
                );
            }
        );

        // TODO: do not reorder, use storage buffer instead of vertex buffer in rendering
        renderGraph_.addPass("reorder",
            [&](ComputePassBuilder& builder)
            {
                builder.read<rc::ArrayBufferGpu<uint32_t>>("indices");
                builder.read<rc::GaussianSplatGpu>("gaussian_splat");
                builder.write<rc::GaussianSplatGpu>("reordered_gaussian_splat");
      
                builder.bind<rc::ArrayBufferGpu<uint32_t>>(0, 0, "indices");
                builder.bind<rc::GaussianSplatGpu>(0, 1, "gaussian_splat");
                builder.bind<rc::GaussianSplatGpu>(0, 2, "reordered_gaussian_splat");

                builder.shader(core::asset("shaders/reorder.wgsl"), "cs_main");

                builder.bindLayout(0, 0, wgpu::ShaderStage::Compute, wgpu::BufferBindingType::ReadOnlyStorage);
                builder.bindLayout(0, 1, wgpu::ShaderStage::Compute, wgpu::BufferBindingType::ReadOnlyStorage);
                builder.bindLayout(0, 2, wgpu::ShaderStage::Compute, wgpu::BufferBindingType::Storage);

                builder.callback(
                    [&](wgpu::ComputePassEncoder& passEncoder, rrc::Registry& registry, ComputePass& pass)
                    {
                        auto& gaussiansplat = registry.get<rc::GaussianSplatGpu>("gaussian_splat");

                        uint32_t workgroupSize = 256;
                        uint32_t numGroups = (gaussiansplat.count + workgroupSize - 1) / workgroupSize;

                        passEncoder.DispatchWorkgroups(numGroups, 1, 1);
                    }
                );
            }
        );

        renderGraph_.addPass("render_gaussian_splat",
            [&](RenderPassBuilder& builder)
            {
                builder.read<rc::BufferGpu>("camera");
                builder.read<rc::ArrayBufferGpu<uint32_t>>("indices");
                builder.read<rc::GaussianSplatGpu>("reordered_gaussian_splat");
                builder.read<rc::TextureGpu>("target_depth");
                builder.write<rc::TextureGpu>("target_color");

                builder.bind<rc::BufferGpu>(0, 0, "camera");
                builder.vertex<rc::GaussianSplatGpu>(0, "reordered_gaussian_splat");
                builder.attach<rc::TextureGpu>(0, "target_color");
                builder.attach<rc::TextureGpu>("target_depth");

                builder.vertexShader(core::asset("shaders/renderGaussian.wgsl"), "vs_main");
                builder.fragmentShader(core::asset("shaders/renderGaussian.wgsl"), "fs_main");

                builder.bindLayout(0, 0, wgpu::ShaderStage::Vertex, wgpu::BufferBindingType::Uniform);

                builder.vertexLayout(0, wgpu::VertexStepMode::Instance, 64, {
                    { wgpu::VertexFormat::Float32x3, 0 }, // position
                    { wgpu::VertexFormat::Float32x3, 16 }, // scale
                    { wgpu::VertexFormat::Float32x4, 32 }, // rotation
                    { wgpu::VertexFormat::Uint32, 48 }, // sh_dc
                    { wgpu::VertexFormat::Float32, 52}, // opacity
                });

                builder.attachment(0, wgpu::TextureFormat::BGRA8Unorm, BlendMode::Blend);

                builder.attachment(wgpu::TextureFormat::Depth24Plus, wgpu::CompareFunction::Less, false);

                builder.callback(
                    [&](wgpu::RenderPassEncoder& passEncoder, rrc::Registry& registry)
                    {
                        auto& gaussiansplat = registry.get<rc::GaussianSplatGpu>("reordered_gaussian_splat");

                        passEncoder.Draw(6, gaussiansplat.count, 0, 0);
                    }
                );
            }
        );

        renderGraph_.addPass("render_point_cloud",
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
                    wgpu::VertexFormat::Uint32 , // color
                    });

                builder.attachment(0, wgpu::TextureFormat::BGRA8Unorm, BlendMode::None, { 1.0f, 1.0f, 1.0f, 1.0f });

                builder.attachment(wgpu::TextureFormat::Depth24Plus, wgpu::CompareFunction::Less, true);

                builder.callback(
                    [&](wgpu::RenderPassEncoder& passEncoder, rrc::Registry& registry)
                    {
                        auto& pointcloud = registry.get<rc::PointCloudGpu>("point_cloud");

                        passEncoder.Draw(6, pointcloud.count, 0, 0);
                    }
                );
            }
        );

        renderGraph_.output<rc::TextureGpu>("target_color");
        renderGraph_.output<rc::TextureGpu>("target_depth");

        renderGraph_.compile(device_);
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