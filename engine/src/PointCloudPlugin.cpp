#include "engine/PointCloudPlugin.hpp"

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

#include "core/Assets.hpp"
#include "graphics/Device.hpp"
#include "graphics/GpuProfiler.hpp"
#include "graphics/PipelineCache.hpp"
#include "graphics/ValueBuffer.hpp"
#include "engine/Engine.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/ViewPlugin.hpp"
#include "engine/ObjectPlugin.hpp"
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

struct RenderSettingsGpu
{
	float kernelSize = 0.05f;
	float kernelDistanceSizeGrowth = 0.05f;
	float depthThreshold = 0.01f;
	float falloff = 5.0f;
};
static_assert(sizeof(RenderSettingsGpu) % 16 == 0);

struct RenderSettingsBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = "point_cloud_render_settings",
		.entries = {
			wgpu::BindGroupLayoutEntry{
				.binding = 0,
				.visibility =
					wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment,
				.buffer = wgpu::BufferBindingLayout{
					.type = wgpu::BufferBindingType::Uniform,
					.minBindingSize = sizeof(RenderSettingsGpu),
				},
			},
		},
	};

	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
};

struct AccumulateTarget
{
	static constexpr wgpu::TextureFormat FORMAT =
		wgpu::TextureFormat::RGBA16Float;

	graphics::CachedTexture cachedTexture;
};

struct AccumulateBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = "point_cloud_accumulate",
		.entries = {
			wgpu::BindGroupLayoutEntry{
				.binding = 0,
				.visibility = wgpu::ShaderStage::Fragment,
				.texture = wgpu::TextureBindingLayout{
					.sampleType = wgpu::TextureSampleType::Depth,
					.viewDimension = wgpu::TextureViewDimension::e2D,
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

void prepare_render_settings(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	for (auto [entity, settings] :
		registry.view<PointCloudRenderSettings>().each())
	{
		auto& valueBuffer = registry.get_or_emplace<
			graphics::ValueBuffer<RenderSettingsGpu>>(entity,
				graphics::ValueBufferDescriptor{
					.label = "point_cloud_render_settings"
				});

		RenderSettingsGpu renderSettingsGpu{
			.kernelSize = settings.kernel.size,
			.kernelDistanceSizeGrowth = settings.kernel.distanceSizeGrowth,
		};
		if (settings.interpolation.has_value())
		{
			renderSettingsGpu.depthThreshold =
				settings.interpolation->depthThreshold;
			renderSettingsGpu.falloff = settings.interpolation->falloff;
		}

		valueBuffer.set(renderSettingsGpu);

		if (valueBuffer.flush(device))
		{
			registry.emplace_or_replace<RenderSettingsBindGroup>(entity,
				device.createBindGroup(graphics::BindGroupDescriptor{
					.label = "point_cloud_render_settings",
					.layout =
						*pipelineCache.load(RenderSettingsBindGroup::LAYOUT),
					.entries = std::array{
						wgpu::BindGroupEntry{
							.binding = 0,
							.buffer = static_cast<wgpu::Buffer>(valueBuffer),
							.offset = 0,
							.size = sizeof(RenderSettingsGpu),
						},
					},
				}));
		}
	}
}

// Prepare textures and bind groups needed for interpolated rendering.
void prepare_interpolated(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();
	auto& textureCache = registry.ctx().get<graphics::TextureCache>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	for (auto [entity, view, settings, depth] :
		registry.view<View, PointCloudRenderSettings, ViewDepthTarget>().each())
	{
		if (view.viewport.isEmpty() || !settings.interpolation.has_value())
		{
			continue;
		}

		const auto& accumulate = registry.emplace_or_replace<AccumulateTarget>(
			entity, AccumulateTarget{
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

		const auto* accumulateBindGroup =
			registry.try_get<AccumulateBindGroup>(entity);
		if (!accumulateBindGroup ||
			accumulateBindGroup->currentCachedTextureId !=
				depth.cachedTexture.id)
		{
			registry.emplace_or_replace<AccumulateBindGroup>(entity,
				depth.cachedTexture.id,
				device.createBindGroup(graphics::BindGroupDescriptor{
					.label = "point_cloud_accumulate",
					.layout = *pipelineCache.load(AccumulateBindGroup::LAYOUT),
					.entries = std::array{
						wgpu::BindGroupEntry{
							.binding = 0,
							.textureView = depth.cachedTexture.view,
						},
					},
				}));
		}

		const auto* normalizeBindGroup =
			registry.try_get<NormalizeBindGroup>(entity);
		if (!normalizeBindGroup ||
			normalizeBindGroup->currentCachedTextureId !=
				accumulate.cachedTexture.id)
		{
			registry.emplace_or_replace<NormalizeBindGroup>(entity,
				accumulate.cachedTexture.id,
				device.createBindGroup(graphics::BindGroupDescriptor{
					.label = "point_cloud_normalize",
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
}

std::unordered_set<std::string> kernel_defines(const PointKernel& kernel)
{
	std::unordered_set<std::string> defines;

	switch (kernel.shape)
	{
	case PointKernelShape::Square:
		defines.insert("KERNEL_SQUARE");
		break;
	case PointKernelShape::Disk:
		defines.insert("KERNEL_DISK");
		break;
	}

	return defines;
}

const graphics::VertexBufferLayout VERTEX_BUFFER_LAYOUT{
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
};

graphics::RenderPipelineKeyDescriptor specialize_nearest_pipeline(
	entt::registry& registry, const PointKernel& kernel)
{
	const graphics::ShaderModuleKey shader{
		.shader = registry.ctx().get<core::Assets<graphics::ShaderLoader>>()
			.loadPersistent("engine://shaders/point_cloud/nearest.wgsl"),
		.defines = kernel_defines(kernel) };

	return graphics::RenderPipelineKeyDescriptor{
		.label = "point_cloud_nearest",
		.layout = {
			ViewBindGroup::LAYOUT,
			ObjectBindGroup::LAYOUT,
			RenderSettingsBindGroup::LAYOUT
		},
		.vertex = {
			.shader = shader,
			.entryPoint = "vertex",
			.buffers = { VERTEX_BUFFER_LAYOUT },
		},
		.fragment = graphics::FragmentState{
			.shader = shader,
			.entryPoint = "fragment",
			.colorTargets = {
				{ ViewColorTargets::FORMAT }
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
	entt::registry& registry, const PointKernel& kernel)
{
	const graphics::ShaderModuleKey shader{
		.shader = registry.ctx().get<core::Assets<graphics::ShaderLoader>>()
			.loadPersistent("engine://shaders/point_cloud/interpolated/depth.wgsl"),
		.defines = kernel_defines(kernel) };

	return graphics::RenderPipelineKeyDescriptor{
		.label = "point_cloud_depth",
		.layout = { ViewBindGroup::LAYOUT, ObjectBindGroup::LAYOUT,
			RenderSettingsBindGroup::LAYOUT },
		.vertex = {
			.shader = shader,
			.entryPoint = "vertex",
			// Depth pre-pass reads only position (no colour).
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
	entt::registry& registry, const PointKernel& kernel)
{
	const graphics::ShaderModuleKey shader{
		.shader = registry.ctx().get<core::Assets<graphics::ShaderLoader>>()
			.loadPersistent(
				"engine://shaders/point_cloud/interpolated/accumulate.wgsl"),
		.defines = kernel_defines(kernel) };

	return graphics::RenderPipelineKeyDescriptor{
		.label = "point_cloud_accumulate",
		.layout = { ViewBindGroup::LAYOUT, ObjectBindGroup::LAYOUT,
			RenderSettingsBindGroup::LAYOUT, AccumulateBindGroup::LAYOUT },
		.vertex = {
			.shader = shader,
			.entryPoint = "vertex",
			.buffers = { VERTEX_BUFFER_LAYOUT },
		},
		.fragment = graphics::FragmentState{
			.shader = shader,
			.entryPoint = "fragment",
			.colorTargets = {
				graphics::ColorTargetState{
					.format = AccumulateTarget::FORMAT,
					// Additive: sum weighted colours and weights across splats.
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
			.loadPersistent(
				"engine://shaders/point_cloud/interpolated/normalize.wgsl") };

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

// Helper that draws every visible point cloud
// as instanced quads into the given render pass encoder.
void draw_points(entt::registry& registry,
	const wgpu::RenderPassEncoder& passEncoder,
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

void draw_nearest(entt::registry& registry)
{
	auto& encoder = registry.ctx().get<DrawContext>().encoder;
	auto* profiler = registry.ctx().find<graphics::GpuProfiler>();

	for (auto [entity, viewBindGroup, colorTargets, depthTarget,
		renderSettings, renderSettingsBindGroup, visibleEntities] :
		registry.view<ViewBindGroup, ViewColorTargets, ViewDepthTarget,
		PointCloudRenderSettings, RenderSettingsBindGroup,
		RenderVisibleEntities>().each())
	{
		if (renderSettings.interpolation.has_value())
		{
			continue;
		}

		wgpu::RenderPassEncoder passEncoder = encoder.beginRenderPass({
			.label = "point_cloud_nearest",
			.colorAttachments = {
				wgpu::RenderPassColorAttachment{
					.view = colorTargets.current().view,
					.loadOp = wgpu::LoadOp::Clear,
					.storeOp = wgpu::StoreOp::Store,
					.clearValue = { 0.0, 0.0, 0.0, 1.0 },
				},
			},
			.depthAttachment = wgpu::RenderPassDepthStencilAttachment{
				.view = depthTarget.cachedTexture.view,
				.depthLoadOp = wgpu::LoadOp::Clear,
				.depthStoreOp = wgpu::StoreOp::Store,
				.depthClearValue = ViewDepthTarget::CLEAR_VALUE,
			},
			.timestampWrites = profiler
				? profiler->trackPass("point_cloud_nearest")
				: std::nullopt,
		});

		// TODO: could be stored, not specialized each frame.
		passEncoder.SetPipeline(*registry.ctx().get<graphics::PipelineCache>()
			.load(specialize_nearest_pipeline(registry,
				renderSettings.kernel)));

		passEncoder.SetBindGroup(0, viewBindGroup);
		passEncoder.SetBindGroup(2, renderSettingsBindGroup);

		draw_points(registry, passEncoder, visibleEntities);

		passEncoder.End();
	}
}

void draw_interpolated(entt::registry& registry)
{
	auto& encoder = registry.ctx().get<DrawContext>().encoder;
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();
	auto* profiler = registry.ctx().find<graphics::GpuProfiler>();

	for (auto [entity, viewBindGroup, color, depth, settings, settingsBindGroup,
		accumulate, accumulateBindGroup, normalizeBindGroup, visibleEntities] :
		registry.view<ViewBindGroup, ViewColorTargets, ViewDepthTarget,
		PointCloudRenderSettings, RenderSettingsBindGroup,
		AccumulateTarget, AccumulateBindGroup, NormalizeBindGroup,
		RenderVisibleEntities>().each())
	{
		// Depth pass.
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
			specialize_depth_pipeline(registry, settings.kernel)));
		depthPassEncoder.SetBindGroup(0, viewBindGroup);
		depthPassEncoder.SetBindGroup(2, settingsBindGroup);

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
			specialize_accumulate_pipeline(registry, settings.kernel)));
		accumulatePassEncoder.SetBindGroup(0, viewBindGroup);
		accumulatePassEncoder.SetBindGroup(2, settingsBindGroup);
		accumulatePassEncoder.SetBindGroup(3, accumulateBindGroup);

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
			.timestampWrites = profiler
				? profiler->trackPass("point_cloud_normalize")
				: std::nullopt,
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
	OP_REQUIRE_PLUGIN(PointCloudPlugin, VisibilityPlugin);
}

void PointCloudPlugin::build(Engine& engine)
{
	engine.addSystem<Render, Extract>(systems::extract_move<Points>);
	engine.addSystem<Render, Extract>(
		systems::extract_copy<PointCloudRenderSettings>);

	engine.addSystem<Render, Prepare>(upload_points);
	engine.addSystem<Render, Prepare>(prepare_render_settings);
	engine.addSystem<Render, Prepare>(prepare_interpolated);

	engine.addSystem<Render, Draw>(draw_nearest);
	engine.addSystem<Render, Draw>(draw_interpolated);
}

} // namespace engine