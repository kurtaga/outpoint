#include "engine/PointCloudPlugin.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <unordered_map>
#include <utility>
#include <vector>

#include "core/Log.hpp"
#include "core/Assets.hpp"
#include "graphics/Device.hpp"
#include "graphics/GpuProfiler.hpp"
#include "graphics/PipelineCache.hpp"
#include "graphics/ValueBuffer.hpp"
#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/ViewPlugin.hpp"
#include "engine/ObjectPlugin.hpp"
#include "engine/CameraPlugin.hpp"
#include "engine/VisibilityPlugin.hpp"

namespace engine
{

void PointCloud::on_construct(entt::registry& registry, entt::entity entity)
{
	registry.emplace<Object>(entity);
	registry.emplace<VisibilityClass>(entity,
		VisibilityClass{ entt::type_hash<PointCloud>::value() });
}

namespace // anonymous
{

struct PointsBuffer
{
	wgpu::Buffer buffer;
	uint32_t count = 0;
};

struct AccumulateTarget
{
	static constexpr wgpu::TextureFormat FORMAT =
		wgpu::TextureFormat::RGBA16Float;

	graphics::CachedTexture cachedTexture;
};

// Interpolation parameters uploaded for the accumulate pass (std140).
struct SurfaceInterpolationGpu
{
	float depthThreshold = 0.01f;
	float _pad[3] = { 0.0f, 0.0f, 0.0f };
};
static_assert(sizeof(SurfaceInterpolationGpu) % 16 == 0);

struct AccumulateBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = "point_cloud_depth",
		.entries = {
			wgpu::BindGroupLayoutEntry{
				.binding = 0,
				.visibility = wgpu::ShaderStage::Fragment,
				.texture = wgpu::TextureBindingLayout{
					.sampleType = wgpu::TextureSampleType::Depth,
					.viewDimension = wgpu::TextureViewDimension::e2D,
				},
			},
			wgpu::BindGroupLayoutEntry{
				.binding = 1,
				.visibility = wgpu::ShaderStage::Fragment,
				.buffer = wgpu::BufferBindingLayout{
					.type = wgpu::BufferBindingType::Uniform,
					.minBindingSize = sizeof(SurfaceInterpolationGpu),
				},
			},
		},
	};

	size_t currentCachedTextureId = 0;
	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
};

struct NormalizeBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = "point_cloud_accumulation",
		.entries = {
			wgpu::BindGroupLayoutEntry{
				.binding = 0,
				.visibility = wgpu::ShaderStage::Fragment,
				.texture = wgpu::TextureBindingLayout{
					.sampleType = wgpu::TextureSampleType::Float,
					.viewDimension = wgpu::TextureViewDimension::e2D,
				},
			},
		},
	};

	size_t currentCachedTextureId = 0;
	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
};

void upload_points(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();

	for (auto [entity, points] : registry.view<Points>().each())
	{
		wgpu::Buffer buffer = device.createBuffer(wgpu::BufferDescriptor{
			.label = "point_cloud",
			.usage = wgpu::BufferUsage::Vertex | wgpu::BufferUsage::CopyDst,
			.size = points.data.size() * sizeof(Point),
		});

		device.writeBuffer(buffer, 0,
			std::as_bytes(std::span{ points.data }));

		registry.emplace_or_replace<PointsBuffer>(entity, std::move(buffer),
			static_cast<uint32_t>(points.data.size()));
	}

	registry.clear<Points>();
}

void prepare_accumulate_targets(entt::registry& registry)
{
	auto& textureCache = registry.ctx().get<graphics::TextureCache>();

	for (auto [entity, view] : registry.view<View>().each())
	{
		if (view.viewport.isEmpty() ||
			!registry.all_of<PointCloudAppearance>(entity))
		{
			continue;
		}

		registry.emplace_or_replace<AccumulateTarget>(entity, AccumulateTarget{
			.cachedTexture = textureCache.acquire({
				.label = "point_cloud_accumulate_target",
				.usage = wgpu::TextureUsage::RenderAttachment |
					wgpu::TextureUsage::TextureBinding,
				.width = view.viewport.widthPixels(),
				.height = view.viewport.heightPixels(),
				.depthOrArrayLayers = 1,
				.format = AccumulateTarget::FORMAT,
			}),
		});
	}
}

// Upload each view's interpolation parameters to a uniform for the accumulate
// pass.
void prepare_interpolation_buffers(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();

	for (auto [entity, appearance] :
		registry.view<PointCloudAppearance>().each())
	{
		auto& valueBuffer =
			registry.get_or_emplace<graphics::ValueBuffer<SurfaceInterpolationGpu>>(
				entity, graphics::ValueBufferDescriptor{
					.label = "point_cloud_interpolation" });

		valueBuffer.set(SurfaceInterpolationGpu{
			.depthThreshold = appearance.interpolation.depthThreshold });
		valueBuffer.flush(device);
	}
}

void prepare_accumulate_bind_groups(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	for (auto [entity, interpolationBuffer, depth] :
		registry.view<graphics::ValueBuffer<SurfaceInterpolationGpu>,
		ViewDepthTarget>().each())
	{
		auto* existing = registry.try_get<AccumulateBindGroup>(entity);
		if (existing &&
			existing->currentCachedTextureId == depth.cachedTexture.id)
		{
			continue;
		}

		registry.emplace_or_replace<AccumulateBindGroup>(entity,
			depth.cachedTexture.id,
			device.createBindGroup(graphics::BindGroupDescriptor{
				.label = "point_cloud_depth",
				.layout = *pipelineCache.load(AccumulateBindGroup::LAYOUT),
				.entries = std::array{
					wgpu::BindGroupEntry{
						.binding = 0,
						.textureView = depth.cachedTexture.view,
					},
					wgpu::BindGroupEntry{
						.binding = 1,
						.buffer = static_cast<wgpu::Buffer>(interpolationBuffer),
						.offset = 0,
						.size = sizeof(SurfaceInterpolationGpu),
					},
				},
			}));
	}
}

void prepare_normalize_bind_groups(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	for (auto [entity, accumulate] : registry.view<AccumulateTarget>().each())
	{
		auto* existing = registry.try_get<NormalizeBindGroup>(entity);
		if (existing &&
			existing->currentCachedTextureId == accumulate.cachedTexture.id)
		{
			continue;
		}

		registry.emplace_or_replace<NormalizeBindGroup>(entity,
			accumulate.cachedTexture.id,
			device.createBindGroup(graphics::BindGroupDescriptor{
				.label = "point_cloud_accumulation",
				.layout = *pipelineCache.load(NormalizeBindGroup::LAYOUT),
				.entries = std::array{
					wgpu::BindGroupEntry{
						.binding = 0,
						.textureView = accumulate.cachedTexture.view,
					},
				},
			}));
	}
}

graphics::RenderPipelineKeyDescriptor specialize_simple_pipeline(
	entt::registry& registry)
{
	const graphics::ShaderModuleKey shader{
		.shader = registry.ctx().get<core::Assets<graphics::ShaderLoader>>()
			.loadPersistent("engine://shaders/point_cloud/simple.wgsl") };

	return graphics::RenderPipelineKeyDescriptor{
		.label = "point_cloud",
		.layout = { ViewBindGroup::LAYOUT, ObjectBindGroup::LAYOUT },
		.vertex = {
			.shader = shader,
			.entryPoint = "vertex",
			.buffers = {
				graphics::VertexBufferLayout{
					.stepMode = wgpu::VertexStepMode::Instance,
					.arrayStride = sizeof(Point),
					.attributes = {
						wgpu::VertexAttribute{
							.format = wgpu::VertexFormat::Float32x3,
							.offset = offsetof(Point, position),
							.shaderLocation = 0,
						},
						wgpu::VertexAttribute{
							.format = wgpu::VertexFormat::Uint32,
							.offset = offsetof(Point, rgba8),
							.shaderLocation = 1,
						},
					},
				},
			},
		},
		.fragment = graphics::FragmentState{
			.shader = shader,
			.entryPoint = "fragment",
			.colorTargets = {
				graphics::ColorTargetState{
					.format = ViewColorTargets::FORMAT
				},
			},
		},
		.depthStencilState = wgpu::DepthStencilState{
			.format = ViewDepthTarget::FORMAT,
			.depthWriteEnabled = true,
			.depthCompare = ViewDepthTarget::COMPARE,
		},
	};
}

graphics::RenderPipelineKeyDescriptor specialize_depth_pipeline(
	entt::registry& registry)
{
	const graphics::ShaderModuleKey shader{
		.shader = registry.ctx().get<core::Assets<graphics::ShaderLoader>>()
			.loadPersistent("engine://shaders/point_cloud/depth.wgsl") };

	return graphics::RenderPipelineKeyDescriptor{
		.label = "point_cloud_depth",
		.layout = { ViewBindGroup::LAYOUT, ObjectBindGroup::LAYOUT },
		.vertex = {
			.shader = shader,
			.entryPoint = "vertex",
			.buffers = {
				graphics::VertexBufferLayout{
					.stepMode = wgpu::VertexStepMode::Instance,
					.arrayStride = sizeof(Point),
					.attributes = {
						wgpu::VertexAttribute{
							.format = wgpu::VertexFormat::Float32x3,
							.offset = offsetof(Point, position),
							.shaderLocation = 0,
						},
					},
				},
			},
		},
		// Depth-only, but a fragment is needed to discard the round splat's
		// corners; no color targets.
		.fragment = graphics::FragmentState{
			.shader = shader,
			.entryPoint = "fragment",
		},
		.depthStencilState = wgpu::DepthStencilState{
			.format = ViewDepthTarget::FORMAT,
			.depthWriteEnabled = true,
			.depthCompare = ViewDepthTarget::COMPARE,
		},
	};
}

graphics::RenderPipelineKeyDescriptor specialize_accumulate_pipeline(
	entt::registry& registry)
{
	const graphics::ShaderModuleKey shader{
		.shader = registry.ctx().get<core::Assets<graphics::ShaderLoader>>()
			.loadPersistent("engine://shaders/point_cloud/accumulate.wgsl") };

	return graphics::RenderPipelineKeyDescriptor{
		.label = "point_cloud_accumulate",
		.layout = { ViewBindGroup::LAYOUT, ObjectBindGroup::LAYOUT,
			AccumulateBindGroup::LAYOUT },
		.vertex = {
			.shader = shader,
			.entryPoint = "vertex",
			.buffers = {
				graphics::VertexBufferLayout{
					.stepMode = wgpu::VertexStepMode::Instance,
					.arrayStride = sizeof(Point),
					.attributes = {
						wgpu::VertexAttribute{
							.format = wgpu::VertexFormat::Float32x3,
							.offset = offsetof(Point, position),
							.shaderLocation = 0,
						},
						wgpu::VertexAttribute{
							.format = wgpu::VertexFormat::Uint32,
							.offset = offsetof(Point, rgba8),
							.shaderLocation = 1,
						},
					},
				},
			},
		},
		.fragment = graphics::FragmentState{
			.shader = shader,
			.entryPoint = "fragment",
			.colorTargets = {
				graphics::ColorTargetState{
					.format = AccumulateTarget::FORMAT,
					.blend = wgpu::BlendState{
						.color = {
							.operation = wgpu::BlendOperation::Add,
							.srcFactor = wgpu::BlendFactor::One,
							.dstFactor = wgpu::BlendFactor::One,
						},
						.alpha = {
							.operation = wgpu::BlendOperation::Add,
							.srcFactor = wgpu::BlendFactor::One,
							.dstFactor = wgpu::BlendFactor::One,
						},
					},
				},
			},
		},
	};
}

graphics::RenderPipelineKeyDescriptor specialize_normalize_pipeline(
	entt::registry& registry)
{
	const graphics::ShaderModuleKey shader{
		.shader = registry.ctx().get<core::Assets<graphics::ShaderLoader>>()
			.loadPersistent("engine://shaders/point_cloud/normalize.wgsl") };

	return graphics::RenderPipelineKeyDescriptor{
		.label = "point_cloud_normalize",
		.layout = { NormalizeBindGroup::LAYOUT },
		.vertex = {
			.shader = shader,
			.entryPoint = "vertex",
		},
		.fragment = graphics::FragmentState{
			.shader = shader,
			.entryPoint = "fragment",
			.colorTargets = {
				graphics::ColorTargetState{ .format = ViewColorTargets::FORMAT },
			},
		},
	};
}

// Draw every visible point cloud as instanced quads into
// the given render pass encoder.
void draw_points(entt::registry& registry, wgpu::RenderPassEncoder& passEncoder,
	RenderVisibleEntities& visibleEntities)
{
	for (const entt::entity visibleEntity :
		visibleEntities[entt::type_hash<PointCloud>::value()])
	{
		const auto& buffer = registry.get<PointsBuffer>(visibleEntity);
		const uint32_t objectOffset =
			registry.get<ObjectIndex>(visibleEntity).offset();

		passEncoder.SetVertexBuffer(0, buffer.buffer, 0,
			buffer.count * sizeof(Point));
		passEncoder.SetBindGroup(1, registry.ctx().get<ObjectBindGroup>(),
			1, &objectOffset);

		passEncoder.Draw(6, buffer.count);
	}
}

void draw_low_quality(entt::registry& registry)
{
	auto& encoder = registry.ctx().get<DrawContext>().encoder;
	auto* profiler = registry.ctx().find<graphics::GpuProfiler>();

	for (auto [entity, viewBindGroup, color, depth, visibleEntities] :
		registry.view<ViewBindGroup, ViewColorTargets, ViewDepthTarget,
		RenderVisibleEntities>(entt::exclude<PointCloudAppearance>).each())
	{
		wgpu::RenderPassEncoder passEncoder = encoder.beginRenderPass({
			.label = "point_cloud_low_quality",
			.colorAttachments = {
				wgpu::RenderPassColorAttachment{
					.view = color.current().view,
					.loadOp = wgpu::LoadOp::Clear,
					.storeOp = wgpu::StoreOp::Store,
					.clearValue = { 0.0, 0.0, 0.0, 1.0 },
				},
			},
			.depthAttachment = wgpu::RenderPassDepthStencilAttachment{
				.view = depth.cachedTexture.view,
				.depthLoadOp = wgpu::LoadOp::Clear,
				.depthStoreOp = wgpu::StoreOp::Store,
				.depthClearValue = ViewDepthTarget::CLEAR_VALUE,
			},
			.timestampWrites = profiler
				? profiler->trackPass("point_cloud_low_quality")
				: std::nullopt,
		});

		// TODO: can be stored, not specialized each frame.
		const wgpu::RenderPipeline pipeline =
			*registry.ctx().get<graphics::PipelineCache>().load(
				specialize_simple_pipeline(registry));

		passEncoder.SetPipeline(pipeline);

		passEncoder.SetBindGroup(0, viewBindGroup);
		draw_points(registry, passEncoder, visibleEntities);
		passEncoder.End();
	}
}

void draw_high_quality(entt::registry& registry)
{
	auto& encoder = registry.ctx().get<DrawContext>().encoder;
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();
	auto* profiler = registry.ctx().find<graphics::GpuProfiler>();

	for (auto [entity, viewBindGroup, color, depth, accumulate,
		accumulateBindGroup, normalizeBindGroup, visibleEntities] :
		registry.view<ViewBindGroup, ViewColorTargets, ViewDepthTarget,
		AccumulateTarget, AccumulateBindGroup, NormalizeBindGroup,
		RenderVisibleEntities>().each())
	{
		// Depth only pass.
		wgpu::RenderPassEncoder depthPassEncoder = encoder.beginRenderPass({
			.label = "point_cloud_depth",
			.depthAttachment = wgpu::RenderPassDepthStencilAttachment{
				.view = depth.cachedTexture.view,
				.depthLoadOp = wgpu::LoadOp::Clear,
				.depthStoreOp = wgpu::StoreOp::Store,
				.depthClearValue = ViewDepthTarget::CLEAR_VALUE,
			},
			.timestampWrites = profiler
				? profiler->trackPass("point_cloud_depth")
				: std::nullopt,
		});

		depthPassEncoder.SetPipeline(*pipelineCache.load(
			specialize_depth_pipeline(registry)));
		depthPassEncoder.SetBindGroup(0, viewBindGroup);

		draw_points(registry, depthPassEncoder, visibleEntities);

		depthPassEncoder.End();

		// Accumulate pass.
		wgpu::RenderPassEncoder accumulatePassEncoder =
			encoder.beginRenderPass({
				.label = "point_cloud_accumulate",
				.colorAttachments = {
					wgpu::RenderPassColorAttachment{
						.view = accumulate.cachedTexture.view,
						.loadOp = wgpu::LoadOp::Clear,
						.storeOp = wgpu::StoreOp::Store,
						.clearValue = { 0.0, 0.0, 0.0, 0.0 },
					},
				},
				.timestampWrites = profiler
					? profiler->trackPass("point_cloud_accumulate")
					: std::nullopt,
			});

		accumulatePassEncoder.SetPipeline(*pipelineCache.load(
			specialize_accumulate_pipeline(registry)));
		accumulatePassEncoder.SetBindGroup(0, viewBindGroup);
		accumulatePassEncoder.SetBindGroup(2, accumulateBindGroup);

		draw_points(registry, accumulatePassEncoder, visibleEntities);

		accumulatePassEncoder.End();

		// Normalize pass.
		wgpu::RenderPassEncoder normalizePassEncoder = encoder.beginRenderPass({
			.label = "point_cloud_normalize",
			.colorAttachments = {
				wgpu::RenderPassColorAttachment{
					.view = color.current().view,
					.loadOp = wgpu::LoadOp::Clear,
					.storeOp = wgpu::StoreOp::Store,
					.clearValue = { 0.0, 0.0, 0.0, 1.0 },
				},
			},
			.timestampWrites = profiler ?
				profiler->trackPass("point_cloud_normalize") : std::nullopt,
		});

		normalizePassEncoder.SetPipeline(*pipelineCache.load(
			specialize_normalize_pipeline(registry)));
		normalizePassEncoder.SetBindGroup(0, normalizeBindGroup);

		normalizePassEncoder.Draw(3);

		normalizePassEncoder.End();
	}
}

} // anonymous namespace

void PointCloudPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(PointCloudPlugin, ObjectPlugin);
	OP_REQUIRE_PLUGIN(PointCloudPlugin, CameraPlugin);
	OP_REQUIRE_PLUGIN(PointCloudPlugin, VisibilityPlugin);
}

void PointCloudPlugin::build(Engine& engine)
{
	engine.addSystem<Render, Extract>(systems::extract_move<Points>);
	engine.addSystem<Render, Extract>(systems::extract_copy<PointCloudAppearance>);

	engine.addSystem<Render, Prepare>(upload_points);
	engine.addSystem<Render, Prepare>(prepare_accumulate_targets);
	engine.addSystem<Render, Prepare>(prepare_interpolation_buffers);
	engine.addSystem<Render, Prepare>(prepare_accumulate_bind_groups);
	engine.addSystem<Render, Prepare>(prepare_normalize_bind_groups);

	engine.addSystem<Render, Draw>(draw_low_quality);
	engine.addSystem<Render, Draw>(draw_high_quality);
}

} // namespace engine