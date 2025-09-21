//#include "renderer/Renderer.hpp"
//
//#include <memory>
//#include <vector>
//
//#include <webgpu/webgpu_cpp.h>
//
//#include "rrc/Registry.hpp"
//#include "rc/PointCloud.hpp"
//#include "rc/GaussianSplat.hpp"
//#include "rc/Camera.hpp"
//#include "rc/Texture.hpp"
//#include "rc/r/VectorCpu.hpp"
//#include "rc/r/BufferGpu.hpp"
//#include "rc/r/ArrayGpu.hpp"
//#include "rc/r/GaussianSplatGpu.hpp"
//#include "rc/r/TextureGpu.hpp"
//#include "rc/r/CameraCpu.hpp"
//#include "core/BitonicScheduler.hpp"
//#include "core/Utils.hpp"
//#include "renderer/Device.hpp"
//#include "renderer/RenderTarget.hpp"
//#include "renderer/RenderGraph.hpp"
//#include "renderer/PassBuilder.hpp"
//#include "renderer/RenderPassBuilder.hpp"
//#include "renderer/ComputePassBuilder.hpp"
//#include "core/FrameInput.hpp"
//
//namespace renderer
//{
//    Renderer::Renderer(Device& device, Allocator& allocator, rrc::Registry& registry)
//        : device_(device), allocator_(allocator), registry_(registry)
//    {
//        init();
//    }
//
//    void Renderer::init()
//    {
//        renderGraph_.addPass("preprocess",
//            [&](ComputePassBuilder& builder)
//            {
//                builder.read<rc::BufferGpu>("camera");
//                builder.read<rc::GaussianSplatGpu>("gaussian_splat");
//                builder.write<rc::GaussianSplatGpu>("gaussian_preprocessed");
//
//                builder.shader(core::asset("shaders/preprocess.wgsl"), "cs_main");
//
//                builder.workgroup(256, 1, 1);
//
//                builder.bindLayout(0, 0, wgpu::ShaderStage::Compute, wgpu::BufferBindingType::Uniform);
//                builder.bindLayout(1, 0, wgpu::ShaderStage::Compute, wgpu::BufferBindingType::ReadOnlyStorage);
//                builder.bindLayout(1, 1, wgpu::ShaderStage::Compute, wgpu::BufferBindingType::Storage);
//
//                builder.callback(
//                    [&](ComputePass& pass, wgpu::ComputePassEncoder& passEncoder,
//                        rrc::Registry& registry, core::FrameInput& frameInput, core::FrameBuffer frameBuffer)
//                    {
//                        pass.bind(0, 0, registry.get<rrc::Camera::Gpu>(frameInput.camera.handle).buffer);
//
//                        for (auto renderItem : frameInput.renderItems)
//                        {
//                            if (!registry.is<rrc::GaussianSplat>(renderItem.handle))
//                            {
//                                continue;
//                            }
//
//                            auto gpuRep = registry.get<rrc::GaussianSplat::Gpu>(renderItem.handle);
//
//                            pass.bind(1, 0, gpuRep.gaussiansBuffer);
//                            pass.bind(1, 1, gpuRep.depthsBuffer);
//
//                            pass.prepare(passEncoder, device_);
//
//                            pass.dispatch(passEncoder, gpuRep.count);                       
//                        }
//                    }
//                );
//            }
//        );
//
//        renderGraph_.addPass("bitonic_sort",
//            [&](ComputePassBuilder& builder)
//            {
//                /*builder.read<rc::GaussianSplatGpu>("gaussian_preprocessed");
//                builder.write<rc::GaussianSplatGpu>("gaussian_sorted");*/
//
//                builder.shader(core::asset("shaders/bitonicSort.wgsl"), "cs_main");
//                
//                builder.workgroup(256, 1, 1);
//
//                builder.bindLayout(0, 0, wgpu::ShaderStage::Compute, wgpu::BufferBindingType::ReadOnlyStorage);
//                builder.bindLayout(0, 1, wgpu::ShaderStage::Compute, wgpu::BufferBindingType::Storage);
//                builder.bindLayout(1, 0, wgpu::ShaderStage::Compute, wgpu::BufferBindingType::Uniform, true); // dynamic
//
//                builder.callback(
//                    [&](ComputePass& pass, wgpu::ComputePassEncoder& passEncoder,
//                        rrc::Registry& registry, core::FrameInput& frameInput, core::FrameBuffer frameBuffer)
//                    {
//                        for (auto renderItem : frameInput.renderItems)
//                        {
//                            if (!registry.is<rrc::GaussianSplat>(renderItem.handle))
//                            {
//                                continue;
//                            }
//
//                            auto gpuRep = registry.get<rrc::GaussianSplat::Gpu>(renderItem.handle);
//
//                            // TODO: bitonic scheduler should be cached/reused by power of two size
//                            core::BitonicScheduler bitonicScheduler{ gpuRep.countPow2 };
//                            Buffer bitonicBuffer = allocator_.createBuffer(bitonicScheduler.size(),
//                                wgpu::BufferUsage::Uniform | wgpu::BufferUsage::CopyDst);
//                            allocator_.writeBuffer(bitonicBuffer, bitonicScheduler.serialize().data(), bitonicScheduler.size());
//
//                            pass.bind(0, 0, gpuRep.depthsBuffer);
//                            pass.bind(0, 1, gpuRep.indicesBuffer);
//
//                            bitonicScheduler.forEachStage(
//                                [&](core::BitonicStage stage, uint32_t dynOffset)
//                                {
//                                    pass.bind(1, 0, bitonicBuffer, true, sizeof(stage), dynOffset);
//
//                                    pass.prepare(passEncoder, device_);
//
//                                    pass.dispatch(passEncoder, gpuRep.countPow2);
//                                }
//                            );
//                        }
//                    }
//                );
//            }
//        );
//
//        renderGraph_.addPass("render_gaussian_splat",
//            [&](RenderPassBuilder& builder)
//            {
//       /*         builder.read<rc::BufferGpu>("camera");
//                builder.read<rc::GaussianSplatGpu>("gaussian_sorted");
//                builder.read<rc::TextureGpu>("target_depth");
//                builder.write<rc::TextureGpu>("target_color");
//
//                builder.attach<rc::TextureGpu>(0, "target_color");
//                builder.attach<rc::TextureGpu>("target_depth");*/
//
//                builder.vertexShader(core::asset("shaders/renderGaussian.wgsl"), "vs_main");
//                builder.fragmentShader(core::asset("shaders/renderGaussian.wgsl"), "fs_main");
//
//                builder.bindLayout(0, 0, wgpu::ShaderStage::Vertex, wgpu::BufferBindingType::Uniform);
//                builder.bindLayout(1, 0, wgpu::ShaderStage::Vertex, wgpu::BufferBindingType::ReadOnlyStorage);
//                builder.bindLayout(1, 1, wgpu::ShaderStage::Vertex, wgpu::BufferBindingType::ReadOnlyStorage);
//
//                builder.attachment(0, wgpu::TextureFormat::BGRA8Unorm, BlendMode::Blend);
//                builder.attachment(wgpu::TextureFormat::Depth24Plus, wgpu::CompareFunction::Less, /*write=*/ false);
//
//                builder.callback(
//                    [&](RenderPass& pass, wgpu::RenderPassEncoder& passEncoder,
//                        rrc::Registry& registry, core::FrameInput& frameInput, core::FrameBuffer frameBuffer)
//                    {
//                        pass.bind(0, 0, registry.get<rrc::Camera::Gpu>(frameInput.camera.handle).buffer);
//
//                        for (auto renderItem : frameInput.renderItems)
//                        {
//                            if (!registry.is<rrc::GaussianSplat>(renderItem.handle))
//                            {
//                                continue;
//                            }
//
//                            auto gpuRep = registry.get<rrc::GaussianSplat::Gpu>(renderItem.handle);
//
//                            pass.bind(1, 0, gpuRep.gaussiansBuffer);
//                            pass.bind(1, 1, gpuRep.indicesBuffer);
//
//                            pass.prepare(passEncoder, device_);
//
//                            passEncoder.Draw(6 * gpuRep.count, 1, 0, 0);
//                        }
//                    }
//                );
//            }
//        );
//
//        renderGraph_.addPass("render_point_cloud",
//            [&](RenderPassBuilder& builder)
//            {
//                //builder.read<rc::BufferGpu>("camera");
//                //builder.read<rc::PointCloudGpu>("point_cloud");
//                //builder.write<rc::TextureGpu>("target_color");
//                //builder.write<rc::TextureGpu>("target_depth");
//
//                //builder.attach<rc::TextureGpu>(0, "target_color");
//                //builder.attach<rc::TextureGpu>("target_depth");
//
//                builder.vertexShader(core::asset("shaders/renderPoint.wgsl"), "vs_main");
//                builder.fragmentShader(core::asset("shaders/renderPoint.wgsl"), "fs_main");
//
//                builder.bindLayout(0, 0, wgpu::ShaderStage::Vertex, wgpu::BufferBindingType::Uniform);
//                builder.bindLayout(0, 1, wgpu::ShaderStage::Vertex, wgpu::BufferBindingType::ReadOnlyStorage);
//
//                builder.vertexLayout(0, wgpu::VertexStepMode::Instance, {
//                    wgpu::VertexFormat::Float32x3, // position
//                    wgpu::VertexFormat::Uint32 , // color
//                    });
//
//                builder.attachment(0, wgpu::TextureFormat::BGRA8Unorm, BlendMode::None, { 1.0f, 1.0f, 1.0f, 1.0f });
//
//                builder.attachment(wgpu::TextureFormat::Depth24Plus, wgpu::CompareFunction::Less, /*write=*/ true);
//
//                builder.callback(
//                    [&](RenderPass& pass, wgpu::RenderPassEncoder& passEncoder,
//                        rrc::Registry& registry, core::FrameInput& frameInput, core::FrameBuffer frameBuffer)
//                    {
//                        pass.bind(0, 0, registry.get<rrc::Camera::Gpu>(frameInput.camera.handle).buffer);
//
//                        for (auto renderItem : frameInput.renderItems)
//                        {
//                            if (!registry.is<rrc::PointCloud>(renderItem.handle))
//                            {
//                                continue;
//                            }
//
//                            auto gpuRep = registry.get<rrc::PointCloud::Gpu>(renderItem.handle);
//
//                            pass.vertex(0, gpuRep.buffer);
//
//                            pass.prepare(passEncoder, device_);
//
//                            passEncoder.Draw(6, gpuRep.count, 0, 0);
//                        }
//                    }
//                );
//            }
//        );
//
//   /*     renderGraph_.output<rc::TextureGpu>("target_color");
//        renderGraph_.output<rc::TextureGpu>("target_depth");*/
//
//        renderGraph_.compile(device_);
//
//        // TODO: separate depth buffer class or maybe framebuffer (color and depth target)
//        renderer::Texture depthTexture = allocator_.createTexture(1280, 720,
//            wgpu::TextureFormat::Depth24Plus, wgpu::TextureUsage::RenderAttachment);
//    }
//
//    void Renderer::render(rrc::Registry& registry, core::FrameInput& frameInput, RenderTarget& renderTarget)
//    {
//        // Acquire render target texture views
//        std::vector<Texture> colorTextures = renderTarget.acquire();
//
//        core::FrameBuffer frameBuffer;
//        for (const auto& colorTexture : colorTextures)
//        {
//            auto textureResource = registry.load<rrc::Texture>(colorTexture);
//            frameBuffer.colorTextures.push_back(textureResource);
//        }
//		frameBuffer.depthTexture = registry.load<rrc::Texture>(depthTexture_);
//
//        wgpu::CommandEncoder encoder = device_.handle().CreateCommandEncoder();
//
//        renderGraph_.execute(device_, encoder, registry, frameInput, frameBuffer);
//
//        wgpu::CommandBuffer cmd = encoder.Finish();
//        device_.queue().Submit(1, &cmd);
//
//        renderTarget.present();
//    }
//}