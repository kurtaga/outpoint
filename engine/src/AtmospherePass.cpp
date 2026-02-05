#include "engine/AtmospherePass.hpp"

#include "renderer/Device.hpp"
#include "renderer/PipelineLayout.hpp"
#include "core/Utils.hpp"
#include "engine/PerView.hpp"
#include "engine/Renderer.hpp"

namespace engine
{

AtmospherePass::AtmospherePass(renderer::Device& device, const RendererSharedResources& shared)
	: RenderPass(device, shared, "AtmospherePass")
{
}

void AtmospherePass::init(const RendererConfig& config)
{
	auto source = renderer::shader::load(core::asset("shaders/atmosphere/render.wgsl"));
	auto shader = device().createShaderModule({ source, "AtmosphereShader" });

	bindGroupLayout_ = device().createBindGroupLayout({
		.entries = {
			renderer::bgl::uniform(0, wgpu::ShaderStage::Fragment, sizeof(PerView)),
			renderer::bgl::texture_2D(1, wgpu::ShaderStage::Fragment, wgpu::TextureSampleType::Depth),
			renderer::bgl::sampler(2, wgpu::ShaderStage::Fragment, wgpu::SamplerBindingType::NonFiltering),
			renderer::bgl::texture_2D(3, wgpu::ShaderStage::Fragment, wgpu::TextureSampleType::Float),
			renderer::bgl::sampler(4, wgpu::ShaderStage::Fragment, wgpu::SamplerBindingType::Filtering),
		},
		.label = "AtmosphereBindGroupLayout"
	});

	auto pipelineLayout = device().createPipelineLayout({
		.bindGroupLayouts = { bindGroupLayout_.handle() },
		.label = "AtmospherePipelineLayout"
	});

	renderer::RenderPipeline pipeline = device().createRenderPipeline({
		.vertex = {
			.module = &shader,
			.entryPoint = "vs_main",
			.buffers = {}
		},
		.fragment = renderer::FragmentState{
			.module = &shader,
			.entryPoint = "fs_main",
			.targets = {{ config.colorFormat }}
		},
		.label = "AtmospherePipeline"
	}, &pipelineLayout);

	setPipeline(std::move(pipeline));
}

void AtmospherePass::setTextureHandles(
	renderer::ResourceHandle depthHandle,
	renderer::ResourceHandle colorHandle)
{
	depthHandle_ = depthHandle;
	colorHandle_ = colorHandle;
}

void AtmospherePass::execute(renderer::RenderPassContext& context)
{
	auto bindGroup = device().createBindGroup(bindGroupLayout_, {
		.entries = {
			renderer::bg::buffer(0, shared().perViewBuffer, 0, sizeof(PerView)),
			renderer::bg::texture(1, context.textureView(depthHandle_)),
			renderer::bg::sampler(2, shared().nearestSampler),
			renderer::bg::texture(3, context.textureView(colorHandle_)),
			renderer::bg::sampler(4, shared().linearSampler),
		},
		.label = "AtmosphereBindGroup"
	});

	context.encoder.SetPipeline(pipeline().handle());
	context.encoder.SetBindGroup(0, bindGroup.handle());
	context.encoder.Draw(3);
}

} // namespace engine
