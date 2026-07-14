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

graphics::RenderPipelineKeyDescriptor specialize_point_cloud_pipeline(
	entt::registry& registry)
{
	const Asset<graphics::ShaderModuleKey> shader =
		registry.ctx().get<Assets<ShaderModuleKeyLoader>>()
			.loadPersistent("engine://shaders/point_cloud/render.wgsl");

	return graphics::RenderPipelineKeyDescriptor{
		.label = "point_cloud",
		.layout = { ViewBindGroup::LAYOUT, ObjectBindGroup::LAYOUT },
		.vertex = {
			.shader = *shader,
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
			.shader = *shader,
			.entryPoint = "fragment",
			.colorTargets = {
				graphics::ColorTargetState{ .format = ViewColorTargets::FORMAT },
			},
		},
		.depthStencilState = wgpu::DepthStencilState{
			.format = ViewDepthTarget::FORMAT,
			.depthWriteEnabled = true,
			.depthCompare = ViewDepthTarget::COMPARE,
		},
	};
}

void draw_point_clouds(entt::registry& registry)
{
	auto& encoder = registry.ctx().get<DrawContext>().encoder;

	auto* profiler = registry.ctx().find<graphics::GpuProfiler>();

	for (auto [camera, viewBindGroup, color, depth, visibleEntities] :
		registry.view<ViewBindGroup, ViewColorTargets, ViewDepthTarget,
		RenderVisibleEntities>().each())
	{
		wgpu::RenderPassEncoder pass = encoder.beginRenderPass({
			.label = "point_cloud",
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
			.timestampWrites = profiler ?
				profiler->trackPass("point_cloud") :
				std::nullopt,
		});

		// TODO: can be stored, not specialized each frame.
		const wgpu::RenderPipeline pipeline =
			*registry.ctx().get<graphics::PipelineCache>().load(
				specialize_point_cloud_pipeline(registry));

		pass.SetPipeline(pipeline);

		pass.SetBindGroup(0, viewBindGroup);

		for (const entt::entity visibleEntity :
			visibleEntities[entt::type_hash<PointCloud>::value()])
		{
			const auto& buffer = registry.get<PointsBuffer>(visibleEntity);
			const uint32_t objectOffset =
				registry.get<ObjectIndex>(visibleEntity).offset();

			pass.SetVertexBuffer(0, buffer.buffer, 0,
				buffer.count * sizeof(Point));

			pass.SetBindGroup(1, registry.ctx().get<ObjectBindGroup>(),
				1, &objectOffset);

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
	engine.addSystem<Render, Extract>(systems::extract_move<Points>);
	engine.addSystem<Render, Prepare>(upload_points);
	engine.addSystem<Render, Draw>(draw_point_clouds);

}

} // namespace engine