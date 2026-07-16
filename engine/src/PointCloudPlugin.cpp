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

struct PointCloudRenderSettingsGpu
{
	float kernelSize = 0.05f;
	float kernelDistanceSizeGrowth = 0.05f;
	float depthThreshold = 0.01f;
	float falloff = 5.0f;
};
static_assert(sizeof(PointCloudRenderSettingsGpu) % 16 == 0);

struct PointCloudRenderSettingsBindGroup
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
					.minBindingSize = sizeof(PointCloudRenderSettingsGpu),
				},
			},
		},
	};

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
			graphics::ValueBuffer<PointCloudRenderSettingsGpu>>(entity,
				graphics::ValueBufferDescriptor{
					.label = "point_cloud_render_settings"
				});

		PointCloudRenderSettingsGpu renderSettingsGpu{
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
			registry.emplace_or_replace<PointCloudRenderSettingsBindGroup>(entity,
				device.createBindGroup(graphics::BindGroupDescriptor{
					.label = "point_cloud_render_settings",
					.layout =
						*pipelineCache.load(PointCloudRenderSettingsBindGroup::LAYOUT),
					.entries = std::array{
						wgpu::BindGroupEntry{
							.binding = 0,
							.buffer = static_cast<wgpu::Buffer>(valueBuffer),
							.offset = 0,
							.size = sizeof(PointCloudRenderSettingsGpu),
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
			PointCloudRenderSettingsBindGroup::LAYOUT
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

void draw_nearest(entt::registry& registry)
{
	auto& encoder = registry.ctx().get<DrawContext>().encoder;
	auto* profiler = registry.ctx().find<graphics::GpuProfiler>();

	for (auto [entity, viewBindGroup, colorTargets, depthTarget,
		renderSettings, renderSettingsBindGroup, visibleEntities] :
		registry.view<ViewBindGroup, ViewColorTargets, ViewDepthTarget,
		PointCloudRenderSettings, PointCloudRenderSettingsBindGroup,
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

// TODO: refactor and inline here.
#include "detail/point_cloud_interpolated.hpp"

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
	engine.addSystem<Render, Prepare>(prepare_accumulate_targets);
	engine.addSystem<Render, Prepare>(prepare_accumulate_bind_groups);
	engine.addSystem<Render, Prepare>(prepare_normalize_bind_groups);

	engine.addSystem<Render, Draw>(draw_nearest);
	engine.addSystem<Render, Draw>(draw_interpolated);
}

} // namespace engine