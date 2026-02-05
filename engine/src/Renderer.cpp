#include "engine/Renderer.hpp"

#include <span>

#include "renderer/Device.hpp"
#include "core/Utils.hpp"
#include "engine/DrawList.hpp"
#include "engine/View.hpp"
#include "engine/RenderTarget.hpp"
#include "engine/PerView.hpp"
#include "engine/Pass.hpp"
#include "engine/PointCloudRenderPass.hpp"
#include "engine/GaussianSplatPreprocessPass.hpp"
#include "engine/GaussianSplatSortPass.hpp"
#include "engine/GaussianSplatRenderPass.hpp"
#include "engine/AtmospherePass.hpp"

namespace engine
{

namespace
{

RendererSharedResources createSharedResources(renderer::Device& device)
{
	RendererSharedResources shared;

	shared.perViewBuffer = device.createBuffer({
		.size = sizeof(PerView),
		.usage = renderer::BufferUsage::Uniform,
		.label = "PerViewBuffer"
	});

	shared.perViewBindGroupLayout = device.createBindGroupLayout({
		.entries = {
			renderer::bgl::uniform(0,
				wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment | wgpu::ShaderStage::Compute,
				sizeof(PerView), false)
		},
		.label = "PerViewBindGroupLayout"
	});

	shared.perViewBindGroup = device.createBindGroup(shared.perViewBindGroupLayout, {
		.entries = {
			renderer::bg::buffer(0, shared.perViewBuffer, 0, sizeof(PerView))
		},
		.label = "PerViewBindGroup"
	});

	shared.linearSampler = device.createSampler(renderer::sampler::linear_clamp());
	shared.nearestSampler = device.createSampler(renderer::sampler::nearest_clamp());

	return shared;
}

} // namespace

template <typename T, typename... Args>
T* Renderer::addPass(Args&&... args)
{
	auto pass = std::make_unique<T>(std::forward<Args>(args)...);
	T* ptr = pass.get();
	passes_.push_back(std::move(pass));
	return ptr;
}

Renderer::Renderer(renderer::Device& device, const RendererConfig& config)
	: device_(device)
	, graph_(device)
	, config_(config)
	, sharedResources_(createSharedResources(device))
{
	// Create passes.
	auto* pointCloudPass = addPass<PointCloudRenderPass>(device, sharedResources_);
	auto* gaussianSplatPreprocessPass = addPass<GaussianSplatPreprocessPass>(device, sharedResources_);
	auto* gaussianSplatSortPass = addPass<GaussianSplatSortPass>(device, sharedResources_);
	auto* gaussianSplatRenderPass = addPass<GaussianSplatRenderPass>(device, sharedResources_);
	auto* atmospherePass = addPass<AtmospherePass>(device, sharedResources_);

	// Initialize all passes.
	for (auto& pass : passes_)
	{
		pass->init(config);
	}

	// Setup render graph.
	backbufferHandle_ = graph_.importTexture("backbuffer");

	intermediateHandle_ = graph_.createTexture({
		.format = config_.colorFormat,
		.usage = renderer::TextureUsage::RenderTarget,
		.sizeMode = renderer::SizeMode::MatchFrame,
		.label = "IntermediateColor"
	});

	depthHandle_ = graph_.createTexture({
		.format = config_.depthFormat,
		.usage = renderer::TextureUsage::DepthStencil,
		.sizeMode = renderer::SizeMode::MatchFrame,
		.label = "Depth"
	});

	// Pass 1: Render point clouds to intermediate texture.
	graph_.addRenderPass({
		.name = "point_clouds",
		.colorAttachments = {{
			.texture = intermediateHandle_,
			.loadOp = wgpu::LoadOp::Clear,
			.storeOp = wgpu::StoreOp::Store,
			.clearValue = { 0.0, 0.0, 0.0, 1.0 }
		}},
		.depthAttachment = renderer::DepthAttachment{
			.texture = depthHandle_,
			.loadOp = wgpu::LoadOp::Clear,
			.storeOp = wgpu::StoreOp::Store,
			.clearValue = 1.0f
		}
	},
		[pointCloudPass](renderer::RenderPassContext& ctx)
		{
			pointCloudPass->execute(ctx);
		}
	);

	// Pass 2: Preprocess gaussian splats (calculate depths).
	graph_.addComputePass("gaussian_splat_preprocess",
		[gaussianSplatPreprocessPass](renderer::ComputePassContext& ctx)
		{
			gaussianSplatPreprocessPass->execute(ctx);
		}
	);

	// Pass 3: Sort gaussian splats by depth (back-to-front).
	graph_.addComputePass("gaussian_splat_sort",
		[gaussianSplatSortPass](renderer::ComputePassContext& ctx)
		{
			gaussianSplatSortPass->execute(ctx);
		}
	);

	// Pass 4: Render gaussian splats (transparent, sorted back-to-front).
	graph_.addRenderPass({
		.name = "gaussian_splats",
		.colorAttachments = {{
			.texture = intermediateHandle_,
			.loadOp = wgpu::LoadOp::Load,
			.storeOp = wgpu::StoreOp::Store,
		}},
		.depthAttachment = renderer::DepthAttachment{
			.texture = depthHandle_,
			.loadOp = wgpu::LoadOp::Load,
			.storeOp = wgpu::StoreOp::Store,
		}
	},
		[gaussianSplatRenderPass](renderer::RenderPassContext& ctx)
		{
			gaussianSplatRenderPass->execute(ctx);
		}
	);

	// Pass 5: Atmosphere composites over geometry to backbuffer.
	graph_.addRenderPass({
		.name = "atmosphere",
		.colorAttachments = {{
			.texture = backbufferHandle_,
			.loadOp = wgpu::LoadOp::Clear,
			.storeOp = wgpu::StoreOp::Store,
			.clearValue = { 0.0, 0.0, 0.0, 1.0 }
		}}
	},
		[atmospherePass](renderer::RenderPassContext& ctx)
		{
			atmospherePass->execute(ctx);
		}
	);

	// Set atmosphere texture handles after graph creates them.
	atmospherePass->setTextureHandles(depthHandle_, intermediateHandle_);
}

Renderer::~Renderer() = default;

void Renderer::render(const View& view, const DrawList& drawList,
	const RenderTarget& target, bool clear)
{
	// Upload per-view uniform.
	glm::mat4 viewMatrix = glm::mat4(glm::transpose(view.rotation));
	glm::mat4 inverseViewMatrix = glm::mat4(view.rotation);
	glm::mat4 inverseProjectionMatrix = glm::inverse(view.projection);

	float fx = view.projection[0][0] * target.width * 0.5f;
	float fy = view.projection[1][1] * target.height * 0.5f;

	PerView perView{
		.viewMatrix = viewMatrix,
		.projectionMatrix = view.projection,
		.viewProjectionMatrix = view.projection * viewMatrix,
		.inverseViewMatrix = inverseViewMatrix,
		.inverseProjectionMatrix = inverseProjectionMatrix,
		.inverseViewProjectionMatrix = glm::inverse(view.projection * viewMatrix),
		.position = glm::vec3(view.position),
		.forward = -glm::vec3(view.rotation[2]),
		.up = glm::vec3(view.rotation[1]),
		.near = view.near,
		.far = view.far,
		.width = target.width,
		.height = target.height,
		.focal = glm::vec2(fx, fy),
	};

	device_.writeBuffer(sharedResources_.perViewBuffer, 0,
		std::as_bytes(std::span{ &perView, 1 }));

	// Set imported texture for this frame.
	graph_.setTexture(backbufferHandle_, target.color);

	FrameData frameData{ drawList };

	// Execute with frame dimensions and options.
	renderer::ExecuteOptions options;
	options.frameWidth = target.width;
	options.frameHeight = target.height;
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
