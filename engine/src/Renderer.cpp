#include "engine/Renderer.hpp"

#include <span>

#include "renderer/Device.hpp"
#include "renderer/PipelineLayout.hpp"
#include "core/Utils.hpp"
#include "engine/DrawList.hpp"
#include "engine/View.hpp"
#include "engine/RenderTarget.hpp"
#include "engine/ViewUniforms.hpp"
#include "engine/PointCloudUniforms.hpp"

namespace engine
{

// Frame data passed to render graph callbacks.
struct RenderFrameData
{
	const View& view;
	const DrawList* draws = nullptr;
};

Renderer::Renderer(renderer::Device& device, const RendererConfig& config)
	: device_(&device)
	, graph_(device)
	, depthTexture_(device, {
		.format = config.depthFormat,
		.usage = renderer::TextureUsage::DepthStencil,
		.label = "DepthTexture"
	})
	, intermediateTexture_(device, {
		.format = config.colorFormat,
		.usage = renderer::TextureUsage::RenderTarget,  // Already includes TextureBinding
		.label = "IntermediateColor"
	})
	, perViewBuffer_(device.createBuffer({
		.size = sizeof(ViewUniforms),
		.usage = renderer::BufferUsage::Uniform,
		.label = "PerViewBuffer"
		}))
	, perViewGroupSet_(device, {
		.entries = {
			renderer::bgl::uniform(0, wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment,
				sizeof(ViewUniforms), false)
		},
		.label = "PerViewLayout"
		})
	, perDrawBuffer_(device, {
		.usage = renderer::BufferUsage::Uniform,
		.label = "PerDrawBuffer"
		})
	, perDrawGroupSet_(device, {
		.entries = {
			renderer::bgl::uniform(0, wgpu::ShaderStage::Vertex,
				sizeof(PointCloudUniforms), true)  // hasDynamicOffset = true
		},
		.label = "PerDrawLayout"
		})
	, linearSampler_(device.createSampler(renderer::sam::linear_clamp()))
	, nearestSampler_(device.createSampler(renderer::sam::nearest_clamp()))
{
	// Build bind group with the uniform buffer.
	perViewGroupSet_.build({
		.entries = {
			renderer::bg::buffer(0, perViewBuffer_, 0, sizeof(ViewUniforms))
		},
		.label = "PerViewGroup"
	});

	// Create point cloud shader and pipeline.
	auto shaderSource = renderer::shader::load(core::asset("shaders/passes/point_simple.wgsl"));
	pointCloudShader_ = device.createShaderModule({ shaderSource, "PointCloudShader" });

	auto pipelineLayout = device.createPipelineLayout({
		.bindGroupLayouts = { perViewGroupSet_.layout().handle(), perDrawGroupSet_.layout().handle() },
		.label = "PointCloudPipelineLayout"
	});

	pointCloudPipeline_ = device.createRenderPipeline({
		.vertex = {
			.module = &pointCloudShader_,
			.entryPoint = "vs_main",
			.buffers = {
				// Slot 0: Point data (per-instance)
				// Quad corners are hardcoded in shader using vertex_index.
				{
					.stride = sizeof(float) * 3 + sizeof(uint32_t),
					.stepMode = wgpu::VertexStepMode::Instance,
					.attributes = {
						renderer::VertexAttribute{ 0, wgpu::VertexFormat::Float32x3, 0 },
						{ 1, wgpu::VertexFormat::Uint32, sizeof(float) * 3 }
					}
				}
			}
		},
		.fragment = renderer::FragmentState{
			.module = &pointCloudShader_,
			.entryPoint = "fs_main",
			.targets = {{ config.colorFormat }}
		},
		.depthStencil = renderer::DepthStencilState{
			.format = config.depthFormat,
			.depthWriteEnabled = true,
			.depthCompare = wgpu::CompareFunction::Less
		},
		.label = "PointCloudPipeline"
	}, &pipelineLayout);

	// Create sky/atmosphere shader and pipeline.
	auto skySource = renderer::shader::load(core::asset("shaders/passes/atmosphere.wgsl"));
	skyShader_ = device.createShaderModule({ skySource, "SkyShader" });

	// Sky bind group layout: uniform + depth texture + sampler + color texture + sampler
	skyBindGroupLayout_ = device.createBindGroupLayout({
		.entries = {
			renderer::bgl::uniform(0, wgpu::ShaderStage::Fragment, sizeof(ViewUniforms)),
			renderer::bgl::texture_2D(1, wgpu::ShaderStage::Fragment, wgpu::TextureSampleType::Depth),
			renderer::bgl::sampler(2, wgpu::ShaderStage::Fragment, wgpu::SamplerBindingType::NonFiltering),
			renderer::bgl::texture_2D(3, wgpu::ShaderStage::Fragment, wgpu::TextureSampleType::Float),
			renderer::bgl::sampler(4, wgpu::ShaderStage::Fragment, wgpu::SamplerBindingType::Filtering),
		},
		.label = "SkyBindGroupLayout"
	});

	auto skyPipelineLayout = device.createPipelineLayout({
		.bindGroupLayouts = { skyBindGroupLayout_.handle() },
		.label = "SkyPipelineLayout"
	});

	skyPipeline_ = device.createRenderPipeline({
		.vertex = {
			.module = &skyShader_,
			.entryPoint = "vs_main",
			.buffers = {}  // Fullscreen triangle - no vertex buffers
		},
		.fragment = renderer::FragmentState{
			.module = &skyShader_,
			.entryPoint = "fs_main",
			.targets = {{ config.colorFormat }}
		},
		// No depth test/write - sky composites over everything
		.label = "SkyPipeline"
	}, &skyPipelineLayout);

	setupGraph();
}

Renderer::~Renderer() = default;

void Renderer::setupGraph()
{
	backbufferHandle_ = graph_.importTexture("backbuffer");
	intermediateHandle_ = graph_.importTexture("intermediate");
	depthHandle_ = graph_.importTexture("depth");

	// Pass 1: Render point clouds to intermediate texture.
	graph_.addRenderPass({
		.name = "point_clouds",
		.colorAttachments = {{
			.texture = intermediateHandle_,
			.loadOp = wgpu::LoadOp::Clear,
			.storeOp = wgpu::StoreOp::Store,
			.clearValue = { 0.0, 0.0, 0.0, 1.0 }  // Black - sky will fill background
		}},
		.depthAttachment = renderer::DepthAttachment{
			.texture = depthHandle_,
			.loadOp = wgpu::LoadOp::Clear,
			.storeOp = wgpu::StoreOp::Store,  // Keep depth for sky pass
			.clearValue = 1.0f
		}
	},
		[this](renderer::RenderPassContext& ctx)
		{
			const auto& draws = ctx.frame<RenderFrameData>().draws;

			perViewGroupSet_.bind(ctx.encoder, 0);
			ctx.encoder.SetPipeline(pointCloudPipeline_.handle());

			for (size_t i = 0; i < draws->pointCloudItems.size(); ++i)
			{
				const auto& item = draws->pointCloudItems[i];
				if (!item.vertexBuffer || item.count == 0)
				{
					continue;
				}

				uint32_t offset = perDrawBuffer_.offset(i);
				perDrawGroupSet_.bind(ctx.encoder, 1, std::span{ &offset, 1 });

				ctx.encoder.SetVertexBuffer(0, item.vertexBuffer->handle());
				ctx.encoder.Draw(6, item.count);
			}
		}
	);

	// Pass 2: Sky/atmosphere composites over geometry to backbuffer.
	graph_.addRenderPass({
		.name = "sky",
		.colorAttachments = {{
			.texture = backbufferHandle_,
			.loadOp = wgpu::LoadOp::Clear,
			.storeOp = wgpu::StoreOp::Store,
			.clearValue = { 0.0, 0.0, 0.0, 1.0 }
		}}
	},
		[this](renderer::RenderPassContext& ctx)
		{
			ctx.encoder.SetPipeline(skyPipeline_.handle());
			ctx.encoder.SetBindGroup(0, skyBindGroup_.handle());
			ctx.encoder.Draw(3);  // Fullscreen triangle
		}
	);
}

void Renderer::rebuildSkyBindGroup()
{
	skyBindGroup_ = device_->createBindGroup(skyBindGroupLayout_, {
		.entries = {
			renderer::bg::buffer(0, perViewBuffer_, 0, sizeof(ViewUniforms)),
			renderer::bg::texture(1, depthTexture_.texture().createView()),
			renderer::bg::sampler(2, nearestSampler_),
			renderer::bg::texture(3, intermediateTexture_.texture().createView()),
			renderer::bg::sampler(4, linearSampler_),
		},
		.label = "SkyBindGroup"
	});
}

void Renderer::render(const View& view, const DrawList& drawList,
                      const RenderTarget& target, bool clear)
{
	bool depthResized = depthTexture_.resize(target.width, target.height);
	bool intermediateResized = intermediateTexture_.resize(target.width, target.height);

	// Rebuild sky bind group if textures changed.
	if (depthResized || intermediateResized || !skyBindGroup_)
	{
		rebuildSkyBindGroup();
	}

	// Upload per-view uniform.
	// viewMatrix: transforms world to view space (inverse of camera's world transform)
	// For camera-relative rendering, this is just the inverse rotation (no translation).
	glm::mat4 viewMatrix = glm::mat4(glm::transpose(view.rotation));
	glm::mat4 inverseViewMatrix = glm::mat4(view.rotation); // Camera's world rotation
	glm::mat4 inverseProjectionMatrix = glm::inverse(view.projection);

	ViewUniforms perViewData{
		.viewMatrix = viewMatrix,
		.projectionMatrix = view.projection,
		.viewProjectionMatrix = view.projection * viewMatrix,
		.inverseViewMatrix = inverseViewMatrix,
		.inverseProjectionMatrix = inverseProjectionMatrix,
		.position = glm::vec3(view.position), // Actual ECEF position (for sky shader)
		._pad0 = 0.0f,
		.forward = -glm::vec3(view.rotation[2]), // -Z axis of rotation
		._pad1 = 0.0f,
		.up = glm::vec3(view.rotation[1]), // Y axis of rotation
		._pad2 = 0.0f,
		.near = view.near,
		.far = view.far,
		._pad3 = 0.0f,
		._pad4 = 0.0f,
		.width = target.width,
		.height = target.height,
		._pad5 = 0,
		._pad6 = 0,
	};
	device_->writeBuffer(perViewBuffer_, 0,
		std::as_bytes(std::span{ &perViewData, 1 }));

	// Upload all per-draw uniforms before rendering.
	// WebGPU queue.writeBuffer schedules writes - if we write to the same
	// location multiple times, only the last value is seen by draws.
	// Solution: write each draw's data at a different offset, use dynamic binding.
	if (!drawList.pointCloudItems.empty())
	{
		bool reallocated = perDrawBuffer_.reserve(drawList.pointCloudItems.size());
		if (reallocated)
		{
			// Buffer changed, rebuild bind group
			perDrawGroupSet_.build({
				.entries = {
					renderer::bg::buffer(0, perDrawBuffer_.buffer(), 0, sizeof(PointCloudUniforms))
				},
				.label = "PerDrawGroup"
			});
		}

		for (size_t i = 0; i < drawList.pointCloudItems.size(); ++i)
		{
			const auto& item = drawList.pointCloudItems[i];
			PointCloudUniforms drawData{
				.worldMatrix = item.worldMatrix.data,
				.pointSpacingMeters = item.pointSpacingMeters,
			};
			perDrawBuffer_.write(i, drawData);
		}
	}

	// Set textures for this frame.
	graph_.setTexture(backbufferHandle_, target.color);
	graph_.setTexture(intermediateHandle_, intermediateTexture_.texture().createView());
	graph_.setTexture(depthHandle_, depthTexture_.texture().createView());

	RenderFrameData frameData{ view, &drawList };

	// Execute with viewport and load op overrides.
	renderer::ExecuteOptions options;
	options.viewport = renderer::Viewport{
		static_cast<float>(view.viewport.x),
		static_cast<float>(view.viewport.y),
		static_cast<float>(view.viewport.width),
		static_cast<float>(view.viewport.height)
	};

	if (!clear)
	{
		options.colorLoadOverride = wgpu::LoadOp::Load;
		options.depthLoadOverride = wgpu::LoadOp::Load;
	}

	graph_.execute(frameData, options);
}

} // namespace engine
