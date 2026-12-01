#include "engine/PointSplattingPlugin.hpp"

#include <array>
#include <cstdint>

#include "graphics/Device.hpp"
#include "graphics/PipelineCache.hpp"
#include "graphics/ValueBuffer.hpp"
#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/ViewPlugin.hpp"
#include "engine/ObjectPlugin.hpp"
#include "engine/VisibilityPlugin.hpp"
#include "engine/PointCloudPlugin.hpp"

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

struct PointSplattingViewBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = type::label<PointSplattingViewBindGroup>(),
		.entries = {
			ViewBindGroupEntry::LAYOUT,
			wgpu::BindGroupLayoutEntry{
				.binding = 1,
				.visibility = wgpu::ShaderStage::Vertex,
				.buffer = wgpu::BufferBindingLayout{
					.type = wgpu::BufferBindingType::Uniform,
					.minBindingSize = sizeof(PointSplattingParametersGpu),
				},
			},
		},
	};

	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
};

void prepare_parameters(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();

	for (auto [entity, parameters] :
		registry.view<PointSplattingParameters>().each())
	{
		auto& valueBuffer = registry.get_or_emplace<
			graphics::ValueBuffer<PointSplattingParametersGpu>>(entity,
				graphics::ValueBufferDescriptor{
					.label = "point_splatting_parameters"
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

	for (auto [entity, viewEntry, parametersBuffer] :
		registry.view<ViewBindGroupEntry,
			graphics::ValueBuffer<PointSplattingParametersGpu>>().each())
	{
		if (registry.all_of<PointSplattingViewBindGroup>(entity))
		{
			continue;
		}

		registry.emplace<PointSplattingViewBindGroup>(entity,
			device.createBindGroup(graphics::BindGroupDescriptor{
				.label = type::label<PointSplattingViewBindGroup>(),
				.layout = *pipelineCache.load(
					PointSplattingViewBindGroup::LAYOUT),
				.entries = std::array{
					static_cast<wgpu::BindGroupEntry>(viewEntry),
					wgpu::BindGroupEntry{
						.binding = 1,
						.buffer = static_cast<wgpu::Buffer>(parametersBuffer),
						.offset = 0,
						.size = sizeof(PointSplattingParametersGpu),
					},
				},
			}));
	}

	for (auto [entity, points] : registry.view<PointsBuffer>().each())
	{
		const auto* pointsBindGroup = registry.try_get<PointsBindGroup>(entity);
		if (pointsBindGroup && pointsBindGroup->buffer.Get() ==
			points.buffer.Get())
		{
			continue;
		}

		registry.emplace_or_replace<PointsBindGroup>(entity, points.buffer,
			device.createBindGroup(graphics::BindGroupDescriptor{
				.label = type::label<PointsBindGroup>(),
				.layout = *pipelineCache.load(PointsBindGroup::LAYOUT),
				.entries = std::array{
					wgpu::BindGroupEntry{
						.binding = 0,
						.buffer = points.buffer,
						.offset = 0,
						.size = points.count * sizeof(PointGpu),
					},
				},
			}));
	}
}

graphics::RenderPipelineKeyDescriptor specialize_pipeline()
{
	const graphics::ShaderModuleKey shader{
		.uri = "engine://shaders/point_splatting/standard.wgsl" };

	return graphics::RenderPipelineKeyDescriptor{
		.label = "point_splatting",
		.layout = {
			PointSplattingViewBindGroup::LAYOUT,
			ObjectBindGroup::LAYOUT,
			PointsBindGroup::LAYOUT,
		},
		.vertex = {
			.shader = shader,
			.entryPoint = "vertex",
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

void draw(entt::registry& registry)
{
	auto& encoder = registry.ctx().get<graphics::CommandEncoder>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	for (auto [entity, viewBindGroup, colorTargets, depthTarget,
		visibleEntities] :
		registry.view<PointSplattingViewBindGroup, ViewColorTargets,
			ViewDepthTarget, ViewVisibleEntities>().each())
	{
		graphics::RenderPass pass = encoder.beginRenderPass({
			.label = "point_splatting",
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
		pass.encoder.SetPipeline(*pipelineCache.load(specialize_pipeline()));
		pass.encoder.SetBindGroup(0, viewBindGroup);

		draw_points(registry, pass.encoder, visibleEntities);

		pass.encoder.End();
	}
}

} // anonymous namespace

void draw_points(entt::registry& registry,
	const wgpu::RenderPassEncoder& passEncoder,
	ViewVisibleEntities& visibleEntities)
{
	for (const entt::entity visibleEntity :
		visibleEntities[entt::type_hash<PointCloud>::value()])
	{
		const auto* points = registry.try_get<PointsBuffer>(visibleEntity);
		const auto* pointsBindGroup =
			registry.try_get<PointsBindGroup>(visibleEntity);
		const auto* objectIndex = registry.try_get<ObjectIndex>(visibleEntity);
		if (!points || !pointsBindGroup || !objectIndex)
		{
			continue;
		}

		const std::uint32_t objectOffset = objectIndex->offset();
		passEncoder.SetBindGroup(1, registry.ctx().get<ObjectBindGroup>(),
			1, &objectOffset);
		passEncoder.SetBindGroup(2, *pointsBindGroup);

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

	OP_ADD_SYSTEM(Render, Extract,
		extract::copy<PointSplattingParameters>);

	OP_ADD_SYSTEM(Render, Prepare, prepare_parameters);
	OP_ADD_SYSTEM(Render, Prepare, prepare_bind_groups);

	OP_ADD_SYSTEM(Render, Draw, draw);
}

} // namespace engine