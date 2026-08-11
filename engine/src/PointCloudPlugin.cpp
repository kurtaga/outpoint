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
#include "engine/MainPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/ViewPlugin.hpp"
#include "engine/ObjectPlugin.hpp"
#include "engine/VisibilityPlugin.hpp"
#include "engine/VisibleObjectPlugin.hpp"

namespace engine
{

namespace // anonymous
{

struct PointCloudSettingsGpu
{
	float kernelSize = 0.05f;
	float kernelDistanceSizeGrowth = 0.05f;
	float interpolationDepthThreshold = 0.01f;
	float interpolationFalloff = 5.0f;
};
static_assert(sizeof(PointCloudSettingsGpu) % 16 == 0);

struct PointCloudViewBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = type::label<PointCloudViewBindGroup>(),
		.entries = {
			ViewBindGroupEntry::LAYOUT,
			wgpu::BindGroupLayoutEntry{
				.binding = 1,
				.visibility =
					wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment,
				.buffer = wgpu::BufferBindingLayout{
					.type = wgpu::BufferBindingType::Uniform,
					.minBindingSize = sizeof(PointCloudSettingsGpu),
				},
			},
		},
	};

	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
};

struct PointsBuffer
{
	wgpu::Buffer buffer;
	std::uint32_t count = 0;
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
		.label = type::label<AccumulateBindGroup>(),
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

	std::size_t currentCachedTextureId = 0;
	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
};

struct NormalizeBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = type::label<NormalizeBindGroup>(),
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

	std::size_t currentCachedTextureId = 0;
	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
};

// TODO: counts the visible point count of all CPU cullum frusted point clouds
// that go into the draw call. It is not the final point count
// that is rendered on the screen. Research and think if this is the right call
// and terminology.
void count_visible_points(entt::registry& registry)
{
	for (auto [cameraEntity, visible] :
		registry.view<VisibleEntities>().each())
	{
		std::uint32_t total = 0;
		for (const entt::entity visibleEntity :
			visible[entt::type_hash<PointCloud>::value()])
		{
			total += registry.get<PointCloud>(visibleEntity).count;
		}

		registry.emplace_or_replace<VisiblePointCount>(cameraEntity, total);
	}
}

void upload_points(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();

	for (auto [entity, points] : registry.view<Points>().each())
	{
		if (points.data.empty())
		{
			continue;
		}

		wgpu::Buffer buffer = device.createBuffer(wgpu::BufferDescriptor{
			.label = "points",
			.usage = wgpu::BufferUsage::Vertex | wgpu::BufferUsage::CopyDst,
			.size = points.data.size() * sizeof(PointGpu),
		});

		device.writeBuffer(buffer, 0,
			std::as_bytes(std::span{ points.data }));

		registry.emplace_or_replace<PointsBuffer>(entity, std::move(buffer),
			static_cast<std::uint32_t>(points.data.size()));
	}

	registry.clear<Points>();
}

void prepare_buffers_and_textures(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();
	auto& textureCache = registry.ctx().get<graphics::TextureCache>();

	for (auto [entity, settings] :
		registry.view<PointCloudSettings>().each())
	{
		auto& valueBuffer = registry.get_or_emplace<
			graphics::ValueBuffer<PointCloudSettingsGpu>>(entity,
				graphics::ValueBufferDescriptor{
					.label = "point_cloud_settings"
				});

		PointCloudSettingsGpu settingsGpu{
			.kernelSize = settings.kernel.size,
			.kernelDistanceSizeGrowth = settings.kernel.distanceSizeGrowth,
		};
		if (settings.interpolation.has_value())
		{
			settingsGpu.interpolationDepthThreshold =
				settings.interpolation->depthThreshold;
			settingsGpu.interpolationFalloff = settings.interpolation->falloff;
		}

		valueBuffer.set(settingsGpu);
		valueBuffer.flush(device);
	}

	for (auto [entity, view, settings] :
		registry.view<View, PointCloudSettings>().each())
	{
		if (!settings.interpolation.has_value())
		{
			continue;
		}

		registry.emplace_or_replace<AccumulateTarget>(entity, AccumulateTarget{
			.cachedTexture = textureCache.acquire({
				.label = "point_cloud_accumulate_target",
				.usage = wgpu::TextureUsage::RenderAttachment |
					wgpu::TextureUsage::TextureBinding,
				.width = view.pixelViewport.width,
				.height = view.pixelViewport.height,
				.depthOrArrayLayers = 1,
				.format = AccumulateTarget::FORMAT,
			}),
		});
	}
}

void prepare_bind_groups(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	for (auto [entity, viewEntry, settingsBuffer] :
		registry.view<ViewBindGroupEntry,
			graphics::ValueBuffer<PointCloudSettingsGpu>>().each())
	{
		if (registry.all_of<PointCloudViewBindGroup>(entity))
		{
			continue;
		}

		registry.emplace<PointCloudViewBindGroup>(entity,
			device.createBindGroup(graphics::BindGroupDescriptor{
				.label = type::label<PointCloudViewBindGroup>(),
				.layout = *pipelineCache.load(PointCloudViewBindGroup::LAYOUT),
				.entries = std::array{
					static_cast<wgpu::BindGroupEntry>(viewEntry),
					wgpu::BindGroupEntry{
						.binding = 1,
						.buffer = static_cast<wgpu::Buffer>(settingsBuffer),
						.offset = 0,
						.size = sizeof(PointCloudSettingsGpu),
					},
				},
			}));
	}

	for (auto [entity, depth, accumulate] :
		registry.view<ViewDepthTarget, AccumulateTarget>().each())
	{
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
	.arrayStride = sizeof(PointGpu),
	.attributes = {
		wgpu::VertexAttribute{
			.format = wgpu::VertexFormat::Float32x3,
			.offset = offsetof(PointGpu, position),
			.shaderLocation = 0,
		},
		wgpu::VertexAttribute{
			.format = wgpu::VertexFormat::Uint32,
			.offset = offsetof(PointGpu, packedColor),
			.shaderLocation = 1,
		},
	},
};

graphics::RenderPipelineKeyDescriptor specialize_nearest_pipeline(
	entt::registry& registry, const PointKernel& kernel)
{
	const graphics::ShaderModuleKey shader{
		.uri = "engine://shaders/point_cloud/nearest.wgsl",
		.defines = kernel_defines(kernel) };

	return graphics::RenderPipelineKeyDescriptor{
		.label = "point_cloud_nearest",
		.layout = {
			PointCloudViewBindGroup::LAYOUT,
			VisibleObjectBindGroup::LAYOUT,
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
		.uri = "engine://shaders/point_cloud/interpolated/depth.wgsl",
		.defines = kernel_defines(kernel) };

	return graphics::RenderPipelineKeyDescriptor{
		.label = "point_cloud_depth",
		.layout = { PointCloudViewBindGroup::LAYOUT, ObjectBindGroup::LAYOUT },
		.vertex = {
			.shader = shader,
			.entryPoint = "vertex",
			.buffers = {
				graphics::VertexBufferLayout{
					.stepMode = wgpu::VertexStepMode::Instance,
					.arrayStride = sizeof(PointGpu),
					.attributes = {
						wgpu::VertexAttribute{
							.format = wgpu::VertexFormat::Float32x3,
							.offset = offsetof(PointGpu, position),
							.shaderLocation = 0,
						},
						// Depth pre-pass reads only position (no color).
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
		.uri = "engine://shaders/point_cloud/interpolated/accumulate.wgsl",
		.defines = kernel_defines(kernel) };

	return graphics::RenderPipelineKeyDescriptor{
		.label = "point_cloud_accumulate",
		.layout = { PointCloudViewBindGroup::LAYOUT, ObjectBindGroup::LAYOUT,
			AccumulateBindGroup::LAYOUT },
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
		.uri = "engine://shaders/point_cloud/interpolated/normalize.wgsl" };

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
		const auto* points = registry.try_get<PointsBuffer>(visibleEntity);
		const auto* objectIndex = registry.try_get<ObjectIndex>(visibleEntity);
		if (!points || !objectIndex)
		{
			continue;
		}

		const std::uint32_t objectOffset = objectIndex->offset();

		passEncoder.SetVertexBuffer(0, points->buffer, 0,
			points->count * sizeof(PointGpu));
		passEncoder.SetBindGroup(1, registry.ctx().get<ObjectBindGroup>(),
			1, &objectOffset);

		passEncoder.Draw(6, points->count);
	}
}

void draw_nearest(entt::registry& registry)
{
	auto& draw = registry.ctx().get<DrawContext>();

	const auto* visibleObjectBindGroup =
		registry.ctx().find<VisibleObjectBindGroup>();
	if (!visibleObjectBindGroup)
	{
		return; // nothing packed into the visible-object buffer yet
	}

	for (auto [entity, pointCloudViewBindGroup, colorTargets, depthTarget,
		settings, visibleEntities, visibleObjects] :
		registry.view<PointCloudViewBindGroup, ViewColorTargets,
		ViewDepthTarget, PointCloudSettings,
		RenderVisibleEntities, RenderVisibleObjects>().each())
	{
		if (settings.interpolation.has_value())
		{
			continue;
		}

		wgpu::RenderPassEncoder passEncoder = draw.beginProfiledRenderPass({
			.label = "point_cloud_nearest",
			.colorAttachments = {
				colorTargets.colorAttachment(),
			},
			.depthAttachment = wgpu::RenderPassDepthStencilAttachment{
				.view = depthTarget.cachedTexture.view,
				.depthLoadOp = wgpu::LoadOp::Clear,
				.depthStoreOp = wgpu::StoreOp::Store,
				.depthClearValue = ViewDepthTarget::CLEAR_VALUE,
			},
		});

		// TODO: could be stored, not specialized each frame.
		passEncoder.SetPipeline(*registry.ctx().get<graphics::PipelineCache>()
			.load(specialize_nearest_pipeline(registry,
				settings.kernel)));

		passEncoder.SetBindGroup(0, pointCloudViewBindGroup);

		// Bind the combined object + visible-object group per draw, addressing
		// each object's slot in both buffers via dynamic offsets:
		// binding 0 = ObjectGpu (ObjectIndex), binding 2 = VisibleObjectGpu.
		for (const entt::entity visibleEntity :
			visibleEntities[entt::type_hash<PointCloud>::value()])
		{
			const auto* points = registry.try_get<PointsBuffer>(visibleEntity);
			const auto* objectIndex =
				registry.try_get<ObjectIndex>(visibleEntity);
			if (!points || !objectIndex)
			{
				continue;
			}

			const auto offsetIt = visibleObjects.offset.find(visibleEntity);
			if (offsetIt == visibleObjects.offset.end())
			{
				continue; // no VisibleObjectGpu slot for this (view, object)
			}

			const std::array<std::uint32_t, 2> offsets = {
				objectIndex->offset(), offsetIt->second };

			passEncoder.SetVertexBuffer(0, points->buffer, 0,
				points->count * sizeof(PointGpu));
			passEncoder.SetBindGroup(1, *visibleObjectBindGroup,
				static_cast<std::uint32_t>(offsets.size()), offsets.data());

			passEncoder.Draw(6, points->count);
		}

		passEncoder.End();
	}
}

void draw_interpolated(entt::registry& registry)
{
	auto& draw = registry.ctx().get<DrawContext>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	for (auto [entity, pointCloudViewBindGroup, color, depth, settings,
		accumulate, accumulateBindGroup, normalizeBindGroup, visibleEntities] :
		registry.view<PointCloudViewBindGroup, ViewColorTargets,
		ViewDepthTarget, PointCloudSettings,
		AccumulateTarget, AccumulateBindGroup, NormalizeBindGroup,
		RenderVisibleEntities>().each())
	{
		if (!settings.interpolation.has_value())
		{
			continue;
		}

		// Depth pass.
		wgpu::RenderPassEncoder depthPassEncoder = draw.beginProfiledRenderPass({
			.label = "point_cloud_depth",
			.depthAttachment = wgpu::RenderPassDepthStencilAttachment{
				.view = depth.cachedTexture.view,
				.depthLoadOp = wgpu::LoadOp::Clear,
				.depthStoreOp = wgpu::StoreOp::Store,
				.depthClearValue = ViewDepthTarget::CLEAR_VALUE,
			},
		});

		depthPassEncoder.SetPipeline(*pipelineCache.load(
			specialize_depth_pipeline(registry, settings.kernel)));
		depthPassEncoder.SetBindGroup(0, pointCloudViewBindGroup);

		draw_points(registry, depthPassEncoder, visibleEntities);

		depthPassEncoder.End();

		// Accumulate pass.
		wgpu::RenderPassEncoder accumulatePassEncoder =
			draw.beginProfiledRenderPass({
				.label = "point_cloud_accumulate",
				.colorAttachments = {
					wgpu::RenderPassColorAttachment{
						.view = accumulate.cachedTexture.view,
						.loadOp = wgpu::LoadOp::Clear,
						.storeOp = wgpu::StoreOp::Store,
						.clearValue = { 0.0, 0.0, 0.0, 0.0 },
					},
				},
			});

		accumulatePassEncoder.SetPipeline(*pipelineCache.load(
			specialize_accumulate_pipeline(registry, settings.kernel)));
		accumulatePassEncoder.SetBindGroup(0, pointCloudViewBindGroup);
		accumulatePassEncoder.SetBindGroup(2, accumulateBindGroup);

		draw_points(registry, accumulatePassEncoder, visibleEntities);

		accumulatePassEncoder.End();

		// Normalize pass.
		wgpu::RenderPassEncoder normalizePassEncoder =
			draw.beginProfiledRenderPass({
				.label = "point_cloud_normalize",
				.colorAttachments = {
					color.colorAttachment(),
				},
			});

		normalizePassEncoder.SetPipeline(*pipelineCache.load(
			specialize_normalize_pipeline(registry)));
		normalizePassEncoder.SetBindGroup(0, normalizeBindGroup);

		normalizePassEncoder.Draw(3);

		normalizePassEncoder.End();
	}
}

} // anonymous namespace

void PointCloud::on_construct(entt::registry& registry, entt::entity entity)
{
	registry.emplace<Object>(entity);
	registry.emplace<VisibilityClass>(entity,
		VisibilityClass{ entt::type_hash<PointCloud>::value() });
}

void PointCloudPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(PointCloudPlugin, ObjectPlugin);
	OP_REQUIRE_PLUGIN(PointCloudPlugin, VisibilityPlugin);
}

void PointCloudPlugin::build(Engine& engine)
{
	entt::registry& mainRegistry = engine.registry<Main>();
	shader_source::load(mainRegistry,
		"engine://shaders/point_cloud/nearest.wgsl");
	shader_source::load(mainRegistry,
		"engine://shaders/point_cloud/interpolated/depth.wgsl");
	shader_source::load(mainRegistry,
		"engine://shaders/point_cloud/interpolated/accumulate.wgsl");
	shader_source::load(mainRegistry,
		"engine://shaders/point_cloud/interpolated/normalize.wgsl");

	OP_ADD_SYSTEM(Main, PostUpdate, count_visible_points)
		.after<VisibilitySet>();

	OP_ADD_SYSTEM(Render, Extract, extract::move<Points>);
	OP_ADD_SYSTEM(Render, Extract, extract::copy<PointCloudSettings>);

	OP_ADD_SYSTEM(Render, Prepare, upload_points);
	OP_ADD_SYSTEM(Render, Prepare, prepare_buffers_and_textures);
	OP_ADD_SYSTEM(Render, Prepare, prepare_bind_groups);

	OP_ADD_SYSTEM(Render, Draw, draw_nearest);
	OP_ADD_SYSTEM(Render, Draw, draw_interpolated);
}

} // namespace engine