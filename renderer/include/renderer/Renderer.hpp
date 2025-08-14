#pragma once

#include <webgpu/webgpu_cpp.h>

#include "renderer/GpuDevice.hpp"
#include "renderer/GpuAllocator.hpp"
#include "renderer/GpuBuffer.hpp"
#include "renderer/RenderTarget.hpp"

namespace renderer
{
    class Renderer
    {
    public:

        struct Point {
            float x, y, z;
            uint32_t rgba;
        };

        Renderer(GpuDevice& gpuDevice, GpuAllocator& allocator)
            : gpuDevice_(gpuDevice), allocator_(allocator)
        {
        }

        void initialize()
        {
            // set up shader
            // set up pipeline
            createPipeline();

        }

        void createPipeline()
        {

            static const char* VS = R"WGSL(
                struct VSIn {
                  @location(0) pos   : vec3<f32>, // kept only to match your layout
                  @location(1) color : u32,       // kept only to match your layout
                };

                struct VSOut {
                  @builtin(position) clip : vec4<f32>,
                  @location(0) color : vec4<f32>,
                };

                @vertex
                fn vs_main(@builtin(vertex_index) vid : u32, in : VSIn) -> VSOut {
                  // classic fullscreen-ish tri
                  let tri = array<vec2<f32>, 3>(
                    vec2<f32>(-0.6, -0.6),
                    vec2<f32>( 0.6, -0.6),
                    vec2<f32>( 0.0,  0.6)
                  );

                  var out : VSOut;
                  out.clip  = vec4<f32>(tri[vid], 0.0, 1.0);
                  out.color = vec4<f32>(1.0, 0.6, 0.2, 1.0);  // constant debug color
                  return out;
                }
            )WGSL";

            static const char* FS = R"WGSL(
                struct VSOut {
                  @builtin(position) clip : vec4<f32>,
                  @location(0) color : vec4<f32>,
                };

                @fragment
                fn fs_main(in : VSOut) -> @location(0) vec4<f32> {
                  return in.color;
                }
            )WGSL";

            auto makeShader = [&](const char* code, const char* label) {
                wgpu::ShaderModuleWGSLDescriptor wgsl{}; wgsl.code = code;
                wgpu::ShaderModuleDescriptor sd{}; sd.nextInChain = &wgsl; sd.label = label;
                return gpuDevice_.handle().CreateShaderModule(&sd);
                };
            wgpu::ShaderModule vs = makeShader(VS, "VS");
            wgpu::ShaderModule fs = makeShader(FS, "FS");

            wgpu::RenderPipelineDescriptor pipelineDesc;

            wgpu::VertexAttribute vertexAttributes[2] = {
                {nullptr, wgpu::VertexFormat::Float32x3, 0, 0},
                {nullptr, wgpu::VertexFormat::Uint32, 3 * sizeof(float), 1},
            };

            wgpu::VertexBufferLayout vertexBufferLayout{};
            vertexBufferLayout.attributeCount = 2;
            vertexBufferLayout.attributes = vertexAttributes;
            vertexBufferLayout.arrayStride = sizeof(Point);
            vertexBufferLayout.stepMode = wgpu::VertexStepMode::Instance;

            // Primitive state
            
            pipelineDesc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
            pipelineDesc.primitive.stripIndexFormat = wgpu::IndexFormat::Undefined;
            pipelineDesc.primitive.frontFace = wgpu::FrontFace::CCW;
            pipelineDesc.primitive.cullMode = wgpu::CullMode::None;

            // Depth stencil state
            wgpu::DepthStencilState depthStencilState{};
            depthStencilState.format = wgpu::TextureFormat::Depth32Float;
            depthStencilState.depthCompare = wgpu::CompareFunction::Less;
            depthStencilState.depthWriteEnabled = true;
            depthStencilState.stencilReadMask = 0;
            depthStencilState.stencilWriteMask = 0;
            depthStencilState.format = wgpu::TextureFormat::Depth32Float;

            pipelineDesc.depthStencil = nullptr; // Link depth stencil
     
            // Blend state
            wgpu::BlendState blendState{};

            blendState.color.srcFactor = wgpu::BlendFactor::SrcAlpha;
            blendState.color.dstFactor = wgpu::BlendFactor::OneMinusSrcAlpha;
            blendState.color.operation = wgpu::BlendOperation::Add;
            blendState.alpha.srcFactor = wgpu::BlendFactor::Zero;
            blendState.alpha.dstFactor = wgpu::BlendFactor::One;
            blendState.alpha.operation = wgpu::BlendOperation::Add;

            // Color target state
            wgpu::ColorTargetState colorTarget;
            colorTarget.format = wgpu::TextureFormat::BGRA8Unorm;
            colorTarget.writeMask = wgpu::ColorWriteMask::All;

            colorTarget.blend = &blendState; // Link blend state

            // Vertex shader
            pipelineDesc.vertex.module = vs;
            pipelineDesc.vertex.entryPoint = "vs_main";
            pipelineDesc.vertex.constantCount = 0;
            pipelineDesc.vertex.constants = nullptr;
            pipelineDesc.vertex.bufferCount = 1;
            pipelineDesc.vertex.buffers = &vertexBufferLayout; // Link vertex buffer layout

            // Fragment shader
            wgpu::FragmentState fragmentState;
            fragmentState.module = fs;
            fragmentState.entryPoint = "fs_main";
            fragmentState.constantCount = 0;
            fragmentState.constants = nullptr;
            fragmentState.targetCount = 1;
            fragmentState.targets = &colorTarget; // Link the target state

            pipelineDesc.fragment = &fragmentState;

            //// Bind group entry
            //wgpu::BindGroupLayoutEntry bindingLayoutEntry{};
            //bindingLayoutEntry.binding = 0;
            //bindingLayoutEntry.visibility = wgpu::ShaderStage::Vertex;
            //bindingLayoutEntry.buffer.type = wgpu::BufferBindingType::Uniform;
            //bindingLayoutEntry.buffer.minBindingSize = sizeof(Uniforms::FrameUniforms);

            //// Bind group layout
            //wgpu::BindGroupLayoutDescriptor bindGroupLayoutDesc{};
            //bindGroupLayoutDesc.entryCount = 1;
            //bindGroupLayoutDesc.entries = &bindingLayoutEntry;

            //m_bindGroupLayout = m_deviceManager.getDevice().CreateBindGroupLayout(&bindGroupLayoutDesc);

            //// Pipeline layout
            //wgpu::PipelineLayoutDescriptor layoutDesc{};
            //layoutDesc.bindGroupLayoutCount = 1;
            //layoutDesc.bindGroupLayouts = &m_bindGroupLayout;

            //wgpu::PipelineLayout pipelineLayout = gpuDevice_.device().CreatePipelineLayout(&layoutDesc);

            //pipelineDesc.layout = pipelineLayout;

            pipeline_ = gpuDevice_.handle().CreateRenderPipeline(&pipelineDesc);

        }

        void render(std::vector<Point> points, RenderTarget& renderTarget) const
        {

            RenderTarget::TargetViews targetViews = renderTarget.acquire();

            const uint64_t bytes = points.size() * sizeof(Point);

            // Upload points to a GPU buffer each frame (for the demo, not optimal)   
            GpuBuffer buffer = allocator_.createBuffer(bytes, wgpu::BufferUsage::Vertex | wgpu::BufferUsage::CopyDst);
            allocator_.writeBuffer(buffer, points.data(), bytes);

            wgpu::CommandEncoder encoder = gpuDevice_.handle().CreateCommandEncoder();

            wgpu::RenderPassColorAttachment ca{};
            ca.view = targetViews.color;
            ca.loadOp = wgpu::LoadOp::Clear;
            ca.storeOp = wgpu::StoreOp::Store;
            ca.clearValue = { 0.1f, 0.1f, 0.15f, 1.0f };

            wgpu::RenderPassDescriptor rp{};
            rp.colorAttachmentCount = 1;
            rp.colorAttachments = &ca;

            wgpu::RenderPassEncoder pass = encoder.BeginRenderPass(&rp);

            pass.SetPipeline(pipeline_);
            pass.SetVertexBuffer(0, buffer.handle());
            pass.Draw(6, points.size(), 0, 0); // 6 indices per quad, one quad per point

            pass.End();

            wgpu::CommandBuffer cmd = encoder.Finish();
            gpuDevice_.queue().Submit(1, &cmd);

            renderTarget.present();
        }

    private:
        GpuDevice& gpuDevice_;
        GpuAllocator& allocator_;
        wgpu::RenderPipeline pipeline_;

    };
}