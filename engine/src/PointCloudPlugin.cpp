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
#include "engine/Assets.hpp"
#include "graphics/Device.hpp"
#include "graphics/GpuProfiler.hpp"
#include "graphics/PipelineCache.hpp"
#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/Relation.hpp"
#include "engine/ViewPlugin.hpp"
#include "engine/ObjectPlugin.hpp"
#include "engine/CameraPlugin.hpp"
#include "engine/SurfacePlugin.hpp"
#include "engine/VisibilityPlugin.hpp"

namespace engine
{

namespace // anonymous
{

struct PointsBuffer
{
	wgpu::Buffer buffer;
	uint32_t count = 0;
};

void setup_point_cloud(entt::registry& registry, entt::entity entity)
{
	registry.emplace<Object>(entity);
	registry.emplace<VisibilityClass>(entity,
		VisibilityClass{ entt::type_hash<PointCloud>::value() });
}

graphics::RenderPipelineKeyDescriptor specialize_point_cloud_pipeline(
	entt::registry& registry, wgpu::TextureFormat colorFormat)
{
	const Asset<graphics::ShaderModuleKey> shader =
		registry.ctx().get<Assets<ShaderModuleKeyLoader>>()
			.loadPersistent("assets/shaders/point_cloud/render.wgsl");

	return graphics::RenderPipelineKeyDescriptor{
		.label = "point_cloud",
		.layout = { VIEW_LAYOUT_DESC, OBJECT_LAYOUT_DESC },
		.vertexShader = *shader,
		.vertexEntryPoint = "vertex",
		.vertexStepMode = wgpu::VertexStepMode::Instance,
		.vertexBufferStride = sizeof(Point),
		.vertexAttributes = {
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
		.fragmentShader = *shader,
		.fragmentEntryPoint = "fragment",
		.colorTargetStates = {
			wgpu::ColorTargetState{ .format = colorFormat },
		},
		.depthStencilState = wgpu::DepthStencilState{
			.format = DEPTH_FORMAT,
			.depthWriteEnabled = true,
			.depthCompare = wgpu::CompareFunction::Less,
		},
	};
}

void extract_point_clouds(entt::registry& render)
{
	entt::registry& main = render.ctx().get<MainRegistry>();

	for (auto [mainEntity, points, renderEntity] :
		main.view<Points, RenderEntity>().each())
	{
		render.emplace_or_replace<Points>(renderEntity.entity,
			std::move(points.data));

		main.remove<Points>(mainEntity);
	}
}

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

		device.writeBuffer(
			graphics::BufferSpan{ buffer, 0, buffer.GetSize() },
			0,
			std::as_bytes(std::span{ points.data }));

		registry.emplace_or_replace<PointsBuffer>(entity, std::move(buffer),
			static_cast<uint32_t>(points.data.size()));
	}

	registry.clear<Points>();
}

void draw_point_clouds(entt::registry& registry)
{
	auto& encoder = registry.ctx().get<DrawContext>().encoder;

	// Profiling is optional: only timed when GpuMetricsPlugin put a profiler here.
	auto* profiler = registry.ctx().find<graphics::GpuProfiler>();

	for (auto [camera, viewBindGroup, visible, windowEntity] :
		registry.view<ViewBindGroup, RenderVisibleEntities,
		Relation<RendersTo>>().each())
	{
		const auto& target = registry.get<SwapchainTarget>(windowEntity);
		const auto& depth = registry.get<DepthTarget>(windowEntity);

		wgpu::RenderPassEncoder pass = encoder.beginRenderPass({
			.label = "point_cloud",
			.colorAttachments = {
				wgpu::RenderPassColorAttachment{
					.view = target.view,
					.loadOp = wgpu::LoadOp::Clear,
					.storeOp = wgpu::StoreOp::Store,
					.clearValue = { 0.0, 0.0, 0.0, 1.0 },
				},
			},
			.depthAttachment = wgpu::RenderPassDepthStencilAttachment{
				.view = depth.view,
				.depthLoadOp = wgpu::LoadOp::Clear,
				.depthStoreOp = wgpu::StoreOp::Store,
				.depthClearValue = 1.0f,
			},
			.timestampWrites =
				profiler ? profiler->trackPass("point_cloud") : std::nullopt,
		});

		const wgpu::RenderPipeline pipeline =
			*registry.ctx().get<graphics::PipelineCache>().load(
				specialize_point_cloud_pipeline(
					registry,
					target.texture.GetFormat())
					);

		pass.SetPipeline(pipeline);

		pass.SetBindGroup(0, viewBindGroup);

		for (const entt::entity cloud :
			visible.entities[entt::type_hash<PointCloud>::value()])
		{
			const auto& buffer = registry.get<PointsBuffer>(cloud);
			const auto& offset = registry.get<ObjectOffset>(cloud);

			pass.SetVertexBuffer(0, buffer.buffer, 0,
				buffer.count * sizeof(Point));

			pass.SetBindGroup(1, registry.ctx().get<ObjectBindGroup>(),
				1, &offset.value);

			pass.Draw(6, buffer.count);
		}

		pass.End();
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
	engine.registry<Main>().on_construct<PointCloud>()
		.connect<&setup_point_cloud>();

	engine.addSystem<Render, Extract>(extract_point_clouds);
	engine.addSystem<Render, Prepare>(upload_points);
	engine.addSystem<Render, Draw>(draw_point_clouds);
}

} // namespace engine