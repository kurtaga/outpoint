#include "engine/Renderer.hpp"

#include <span>

#include "renderer/Device.hpp"
#include "renderer/PipelineLayout.hpp"
#include "core/Utils.hpp"
#include "engine/DrawList.hpp"
#include "engine/View.hpp"
#include "engine/RenderTarget.hpp"
#include "engine/PerFrameData.hpp"
#include "engine/PerDrawData.hpp"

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
		.usage = renderer::TextureUsage::RenderTarget,
		.label = "DepthTexture"
	})
	, perFrameBuffer_(device.createBuffer({
		.size = sizeof(PerFrameData),
		.usage = renderer::BufferUsage::Uniform,
		.label = "PerFrameBuffer"
		}))
	, perFrameGroupSet_(device, {
		.entries = {
			renderer::bgl::uniform(0, wgpu::ShaderStage::Vertex,
				sizeof(PerFrameData), false)
		},
		.label = "PerFrameLayout"
		})
	, perDrawBuffer_(device.createBuffer({
		.size = sizeof(PerDrawData),
		.usage = renderer::BufferUsage::Uniform,
		.label = "PerDrawBuffer"
		}))
	, perDrawGroupSet_(device, {
		.entries = {
			renderer::bgl::uniform(0, wgpu::ShaderStage::Vertex,
				sizeof(PerDrawData), false)
		},
		.label = "PerDrawLayout"
		})
{
	// Build bind group with the uniform buffer.
	perFrameGroupSet_.build({
		.entries = {
			renderer::bg::buffer(0, perFrameBuffer_, 0, sizeof(PerFrameData))
		},
		.label = "PerFrameGroup"
	});

	perDrawGroupSet_.build({
		.entries = {
			renderer::bg::buffer(0, perDrawBuffer_, 0, sizeof(PerDrawData))
		},
		.label = "PerDrawGroup"
		});

	// Create shared quad vertex buffer for billboard instancing.
	// 6 vertices forming two triangles.
	const glm::vec2 quadVertices[] = {
		{ -1.0f, -1.0f },
		{  1.0f, -1.0f },
		{ -1.0f,  1.0f },
		{  1.0f, -1.0f },
		{  1.0f,  1.0f },
		{ -1.0f,  1.0f },
	};
	quadVertexBuffer_ = device.createBuffer({
		.size = sizeof(quadVertices),
		.usage = renderer::BufferUsage::Vertex,
		.label = "QuadVertexBuffer"
	});
	device.writeBuffer(quadVertexBuffer_, 0, std::as_bytes(std::span{ quadVertices }));

	// Create point cloud shader and pipeline.
	auto shaderSource = renderer::shader::load(core::asset("shaders/passes/point_simple.wgsl"));
	pointCloudShader_ = device.createShaderModule({ shaderSource, "PointCloudShader" });

	auto pipelineLayout = device.createPipelineLayout({
		.bindGroupLayouts = { perFrameGroupSet_.layout().handle(), perDrawGroupSet_.layout().handle() },
		.label = "PointCloudPipelineLayout"
	});

	pointCloudPipeline_ = device.createRenderPipeline({
		.vertex = {
			.module = &pointCloudShader_,
			.entryPoint = "vs_main",
			.buffers = {
				// Slot 0: Quad corners (per-vertex)
				{
					.stride = sizeof(glm::vec2),
					.stepMode = wgpu::VertexStepMode::Vertex,
					.attributes = {
						renderer::VertexAttribute{ 0, wgpu::VertexFormat::Float32x2, 0 }
					}
				},
				// Slot 1: Point data (per-instance)
				{
					.stride = sizeof(float) * 3 + sizeof(uint32_t),
					.stepMode = wgpu::VertexStepMode::Instance,
					.attributes = {
						{ 1, wgpu::VertexFormat::Float32x3, 0 },
						{ 2, wgpu::VertexFormat::Uint32, sizeof(float) * 3 }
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

	setupGraph();
}

Renderer::~Renderer() = default;

void Renderer::setupGraph()
{
	backbufferHandle_ = graph_.importTexture("backbuffer");
	depthHandle_ = graph_.importTexture("depth");

	graph_.addRenderPass({
		.name = "point_clouds",
		.colorAttachments = {{
			.texture = backbufferHandle_,
			.loadOp = wgpu::LoadOp::Clear,
			.storeOp = wgpu::StoreOp::Store,
			.clearValue = { 0.1, 0.1, 0.15, 1.0 }
		}},
		.depthAttachment = renderer::DepthAttachment{
			.texture = depthHandle_,
			.loadOp = wgpu::LoadOp::Clear,
			.storeOp = wgpu::StoreOp::Discard,
			.clearValue = 1.0f
		}
	},
		[this](renderer::RenderPassContext& ctx)
		{
			// Viewport/scissor auto-set by RenderGraph from ExecuteOptions.
			const auto& draws = ctx.frame<RenderFrameData>().draws;
			const auto& view = ctx.frame<RenderFrameData>().view;

			// Bind view uniforms.
			perFrameGroupSet_.bind(ctx.encoder, 0);
			perDrawGroupSet_.bind(ctx.encoder, 1);

			// Draw point clouds.
			ctx.encoder.SetPipeline(pointCloudPipeline_.handle());

			// Bind shared quad buffer (slot 0)
			ctx.encoder.SetVertexBuffer(0, quadVertexBuffer_.handle());

			for (const auto& item : draws->pointCloudItems)
			{
				if (!item.vertexBuffer || item.count == 0)
				{
					continue;
				}

				// Upload per-draw uniform.
				PerDrawData drawData{
					.modelMatrix = item.worldMatrix.data,
				};
				device_->writeBuffer(perDrawBuffer_, 0,
					std::as_bytes(std::span{ &drawData, 1 }));

				// Bind instance buffer (slot 1) and draw instanced
				ctx.encoder.SetVertexBuffer(1, item.vertexBuffer->handle());
				ctx.encoder.Draw(6, item.count);  // 6 vertices per quad, N instances
			}
		}
	);
}

void Renderer::render(const View& view, const DrawList& drawList,
                      const RenderTarget& target, bool clear)
{
	depthTexture_.resize(target.width, target.height);

	// Upload per-frame uniform.
	// Camera position is (0,0,0) for rendering because objects are camera-relative.
	// (view.position contains ECEF coords for Tileset LOD but not for rendering)
	glm::mat4 viewMatrix = glm::mat4(glm::transpose(view.rotation)); // inverse of rotation
	PerFrameData perFrameData{
		.viewMatrix = viewMatrix,
		.projectionMatrix = view.projection,
		.viewProjectionMatrix = view.projection * viewMatrix,
		.cameraPosition = glm::vec3(0.0f)
	};
	device_->writeBuffer(perFrameBuffer_, 0,
		std::as_bytes(std::span{ &perFrameData, 1 }));

	// Set textures for this frame.
	graph_.setTexture(backbufferHandle_, target.color);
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
