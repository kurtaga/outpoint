#include "engine/PointCloudPlugin.hpp"

#include <array>
#include <cstddef>
#include <span>
#include <unordered_map>
#include <utility>

#include "graphics/Device.hpp"
#include "graphics/Wgsl.hpp"
#include "graphics/PipelineCache.hpp"
#include "engine/Engine.hpp"
#include "engine/Assets.hpp"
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

// No need for "static" keyword as anonymous namespace
// already gives it internal linkage.
struct PointsBuffer
{
	wgpu::Buffer buffer;
	uint32_t count = 0;
};

graphics::RenderPipelineKey point_cloud_pipeline(entt::registry& registry,
	wgpu::TextureFormat colorFormat)
{
	const graphics::ShaderSourceDescriptor& shader =
		*registry.ctx().get<Assets<graphics::ShaderSourceDescriptor>>()
			.loadPersistent("assets/shaders/point_cloud/render.wgsl");

	return graphics::RenderPipelineKey{
		.label = "point_cloud",
		.bindGroupLayouts = { VIEW_LAYOUT_DESC, OBJECT_LAYOUT_DESC },
		.vertexShaderSource = shader,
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
		.fragmentShaderSource = shader,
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

void setup_point_cloud(entt::registry& registry, entt::entity entity)
{
	registry.emplace<Object>(entity);
	registry.emplace<VisibilityClass>(entity,
		VisibilityClass{ entt::type_hash<PointCloud>::value() });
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
	auto& device = registry.ctx().get<graphics::Device>();
	auto& pipelines = registry.ctx().get<graphics::PipelineCache>();
	const wgpu::BindGroup& objectGroup = registry.ctx()
		.get<ObjectBindGroup>().group;

	wgpu::CommandEncoder encoder = device.createCommandEncoder("point_cloud");

	for (auto [camera, visible, rendersTo] :
		registry.view<RenderVisibleEntities, Relation<RendersTo>>().each())
	{
		const auto* target = registry.try_get<SwapchainTarget>(rendersTo.target);
		const auto* depth = registry.try_get<DepthTarget>(rendersTo.target);
		const auto* view = registry.try_get<ViewBindGroup>(camera);
		if (!target || !depth || !view)
		{
			continue;
		}

		wgpu::RenderPassColorAttachment color{
			.view = target->view,
			.loadOp = wgpu::LoadOp::Clear,
			.storeOp = wgpu::StoreOp::Store,
			.clearValue = { 0.0, 0.0, 0.0, 1.0 },
		};
		wgpu::RenderPassDepthStencilAttachment depthAttachment{
			.view = depth->view,
			.depthLoadOp = wgpu::LoadOp::Clear,
			.depthStoreOp = wgpu::StoreOp::Store,
			.depthClearValue = 1.0f,
		};
		wgpu::RenderPassDescriptor desc{
			.colorAttachmentCount = 1,
			.colorAttachments = &color,
			.depthStencilAttachment = &depthAttachment,
		};

		wgpu::RenderPassEncoder pass = encoder.BeginRenderPass(&desc);

		const graphics::CachedRenderPipelineId pipelineId = pipelines.load(
			point_cloud_pipeline(registry, target->texture.GetFormat()));
		pass.SetPipeline(pipelines[pipelineId]);

		pass.SetBindGroup(0, view->group);

		for (const entt::entity cloud :
			visible.entities[entt::type_hash<PointCloud>::value()])
		{
			const auto* buffer = registry.try_get<PointsBuffer>(cloud);
			const auto* offset = registry.try_get<ObjectOffset>(cloud);
			if (!buffer || !offset)
			{
				continue;
			}

			pass.SetVertexBuffer(0, buffer->buffer, 0,
				buffer->count * sizeof(Point));

			pass.SetBindGroup(1, objectGroup, 1, &offset->value);

			pass.Draw(6, buffer->count);
		}

		pass.End();
	}

	wgpu::CommandBuffer commands = encoder.Finish();
	device.submit({ &commands, 1 });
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