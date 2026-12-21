#include "engine/PointSplattingPlugin.hpp"

#include <cstdint>

#include "engine/Engine.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/ObjectPlugin.hpp"
#include "engine/PointCloudPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/ViewPlugin.hpp"
#include "engine/VisibilityPlugin.hpp"
#include "graphics/BindGroup.hpp"
#include "graphics/Device.hpp"
#include "graphics/PipelineCache.hpp"
#include "graphics/ValueBuffer.hpp"

namespace engine
{

namespace // anonymous
{

struct PointSplattingParametersGpu
{
	float minSize = 0.5f;
	float distanceSizeGrowthFactor = 0.002f;
	float _pad0[2] = {};
};
static_assert(sizeof(PointSplattingParametersGpu) % 16 == 0);

const graphics::BindGroupLayoutDescriptor POINT_SPLATTING_VIEW_STANDARD_LAYOUT =
	{
		.label = "point_splatting_view_standard",
		.entries =
			{
				graphics::layout_entry::uniform(
					0, wgpu::ShaderStage::Vertex, sizeof(ViewGpu)),
				graphics::layout_entry::uniform(1, wgpu::ShaderStage::Vertex,
					sizeof(PointSplattingParametersGpu)),
			},
};

struct PointSplattingViewBindGroups
{
	graphics::BindGroup standard;
};

void prepare_parameters_buffers(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();

	for (auto [entity, parameters] :
		registry.view<PointSplattingParameters>().each())
	{
		auto& valueBuffer = registry.get_or_emplace<
			graphics::ValueBuffer<PointSplattingParametersGpu>>(entity,
			graphics::ValueBufferDescriptor{
				.label = "point_splatting_parameters",
			});

		valueBuffer.set(PointSplattingParametersGpu{
			.minSize = parameters.minSize,
			.distanceSizeGrowthFactor = parameters.distanceSizeGrowthFactor,
		});
		valueBuffer.flush(device);
	}
}

void prepare_bind_groups(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	for (auto [entity, view, parameters] : registry
			 .view<graphics::ValueBuffer<ViewGpu>,
				 graphics::ValueBuffer<PointSplattingParametersGpu>>()
			 .each())
	{
		auto& viewBindGroups =
			registry.get_or_emplace<PointSplattingViewBindGroups>(entity);
		viewBindGroups.standard.build(device, pipelineCache,
			POINT_SPLATTING_VIEW_STANDARD_LAYOUT,
			{
				{0, view.buffer()},
				{1, parameters.buffer()},
			});
	}

	for (auto [entity, points] : registry.view<PointsBuffer>().each())
	{
		auto& cloudBindGroups =
			registry.get_or_emplace<PointSplattingCloudBindGroups>(entity);
		cloudBindGroups.common.build(device, pipelineCache,
			POINT_SPLATTING_CLOUD_COMMON_LAYOUT,
			{
				{0, points.buffer},
			});
	}
}

graphics::RenderPipelineKeyDescriptor specialize_pipeline()
{
	const graphics::ShaderModuleKey shader{
		.uri = "engine://shaders/point_splatting/standard.wgsl",
	};

	return graphics::RenderPipelineKeyDescriptor{
		.label = "point_splatting",
		.layout =
			{
				POINT_SPLATTING_VIEW_STANDARD_LAYOUT,
				OBJECT_SINGLE_LAYOUT,
				POINT_SPLATTING_CLOUD_COMMON_LAYOUT,
			},
		.vertex =
			{
				.shader = shader,
				.entryPoint = "vertex",
			},
		.fragment =
			graphics::FragmentState{
				.shader = shader,
				.entryPoint = "fragment",
				.colorTargets =
					{
						{ViewColorTargets::FORMAT},
					},
			},
		.depthStencilState =
			wgpu::DepthStencilState{
				.format = ViewDepthTarget::FORMAT,
				.depthWriteEnabled = true,
				.depthCompare = ViewDepthTarget::COMPARE,
			},
	};
}

void draw(entt::registry& registry)
{
	auto& encoder = registry.ctx().get<graphics::CommandEncoder>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	for (auto [entity, parameters, viewBindGroups, colorTargets, depthTarget,
			 visibleEntities] : registry
			 .view<PointSplattingParameters, PointSplattingViewBindGroups,
				 ViewColorTargets, ViewDepthTarget, ViewVisibleEntities>()
			 .each())
	{
		graphics::RenderPass pass = encoder.beginRenderPass({
			.label = "point_splatting",
			.colorAttachments =
				{
					colorTargets.colorAttachment(),
				},
			.depthAttachment = depthTarget.depthAttachment(),
		});

		// TODO: could be stored, not specialized each frame.
		pass.encoder.SetPipeline(*pipelineCache.load(specialize_pipeline()));
		pass.encoder.SetBindGroup(0, viewBindGroups.standard);

		draw_points(registry, pass.encoder, visibleEntities);

		pass.encoder.End();
	}
}

} // anonymous namespace

void draw_points(entt::registry& registry,
	const wgpu::RenderPassEncoder& passEncoder,
	ViewVisibleEntities& visibleEntities)
{
	const auto& objectBindGroups = registry.ctx().get<ObjectBindGroups>();

	for (const entt::entity visibleEntity :
		visibleEntities[entt::type_hash<PointCloud>::value()])
	{
		const auto* points = registry.try_get<PointsBuffer>(visibleEntity);
		const auto* objectIndex = registry.try_get<ObjectIndex>(visibleEntity);
		const auto* cloudBindGroups =
			registry.try_get<PointSplattingCloudBindGroups>(visibleEntity);
		if (!points || !objectIndex || !cloudBindGroups)
		{
			continue;
		}

		const std::uint32_t objectOffset = objectIndex->offset();
		passEncoder.SetBindGroup(1, objectBindGroups.single, 1, &objectOffset);
		passEncoder.SetBindGroup(2, cloudBindGroups->common);

		// Not instanced, because modern GPUs run millions of tiny
		// geometry (such as a single quad) instances poorly.
		// https://docs.unity.com/en-us/engine/6000.6/manual/analysis/graphics-performance-profiling/reduce-draw-calls/gpuinstancing/gpu-instancing-troubleshoot
		// TODO: research instancing many quads at once (for example 128).
		// TODO: index buffer, to reduce from the count from 6x to 4x.
		passEncoder.Draw(6 * points->count);
	}
}

void PointSplattingPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(PointSplattingPlugin, PointCloudPlugin);
}

void PointSplattingPlugin::build(Engine& engine)
{
	shader_source::load(engine.registry<Main>(),
		"engine://shaders/point_splatting/standard.wgsl");

	OP_ADD_SYSTEM(Render, Extract, extract::clear<PointSplattingParameters>);
	OP_ADD_SYSTEM(Render, Extract, extract::copy<PointSplattingParameters>);

	OP_ADD_SYSTEM(Render, Prepare, prepare_parameters_buffers);
	OP_ADD_SYSTEM(Render, Prepare, prepare_bind_groups);

	OP_ADD_SYSTEM(Render, Draw, draw);
}

} // namespace engine
