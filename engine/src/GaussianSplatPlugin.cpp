#include "engine/GaussianSplatPlugin.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

#include <entt/entt.hpp>
#include <glm/glm.hpp>
#include <webgpu/webgpu_cpp.h>

#include "engine/Type.hpp"
#include "engine/Engine.hpp"
#include "engine/Assets.hpp"
#include "engine/ObjectPlugin.hpp"
#include "engine/CameraPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/ViewPlugin.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/VisibilityPlugin.hpp"
#include "engine/RadixSort.hpp"
#include "graphics/Device.hpp"
#include "graphics/PipelineCache.hpp"
#include "graphics/Descriptors.hpp"
#include "graphics/IndirectArgs.hpp"
#include "graphics/UninitBuffer.hpp"
#include "graphics/ValueBuffer.hpp"

namespace engine
{
void GaussianSplat::on_construct(entt::registry &registry,
	const entt::entity entity)
{
	registry.emplace<Object>(entity);
	registry.emplace<VisibilityClass>(entity,
		VisibilityClass{ entt::type_hash<GaussianSplat>::value() });
}

namespace // anonymous
{

struct GaussiansBuffer
{
	wgpu::Buffer buffer;
	uint32_t count = 0;
};

struct GaussiansBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = type::label<GaussiansBindGroup>(),
		.entries = {
			graphics::layout_entry::storage(0,
				wgpu::ShaderStage::Compute, /*isReadOnly=*/true),
		},
	};

	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
};

using ProjectedGaussiansBuffer = graphics::UninitBuffer<ProjectedGaussianGpu>;

// Distinct element types so the two u32 buffers are distinct ECS components.
struct DepthKey { uint32_t value; };
struct SplatOrder { uint32_t value; };
using DepthKeysBuffer = graphics::UninitBuffer<DepthKey>;
using OrderBuffer = graphics::UninitBuffer<SplatOrder>;

using DrawArgsBuffer = graphics::ValueBuffer<graphics::DrawIndirectArgs>;

// Per-view splat total (every slot the project pass fills) — the sort's count.
struct GaussianSortCount
{
	uint32_t value = 0;
};

struct UnsortedProjectedGaussiansBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = type::label<UnsortedProjectedGaussiansBindGroup>(),
		.entries = {
			graphics::layout_entry::storage(0, wgpu::ShaderStage::Compute),
			graphics::layout_entry::storage(1, wgpu::ShaderStage::Compute),
			graphics::layout_entry::storage(2, wgpu::ShaderStage::Compute),
			graphics::layout_entry::storage(3, wgpu::ShaderStage::Compute),
		},
	};

	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
};

struct SortedProjectedGaussiansBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = type::label<SortedProjectedGaussiansBindGroup>(),
		.entries = {
			graphics::layout_entry::storage(0,
				wgpu::ShaderStage::Vertex, /*isReadOnly=*/true),
			graphics::layout_entry::storage(1,
				wgpu::ShaderStage::Vertex, /*isReadOnly=*/true),
		},
	};

	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
};

void upload_gaussians(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	for (auto [entity, gaussians] : registry.view<Gaussians>().each())
	{
		const auto count = static_cast<uint32_t>(gaussians.data.size());
		if (count == 0)
		{
			continue;
		}

		wgpu::Buffer buffer = device.createBuffer(wgpu::BufferDescriptor{
			.label = "gaussian_splat",
			.usage = wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopyDst,
			.size = count * sizeof(GaussianGpu),
		});
		device.writeBuffer(buffer, 0,
			std::as_bytes(std::span{ gaussians.data }));

		wgpu::BindGroup bindGroup = device.createBindGroup(
			graphics::BindGroupDescriptor{
				.label = "gaussian_splats",
				.layout = *pipelineCache.load(GaussiansBindGroup::LAYOUT),
				.entries = std::array{
					graphics::entry::buffer(0, buffer),
				},
			});

		registry.emplace_or_replace<GaussiansBuffer>(entity,
			std::move(buffer), count);
		registry.emplace_or_replace<GaussiansBindGroup>(entity,
			std::move(bindGroup));
	}

	registry.clear<Gaussians>();
}

inline constexpr uint32_t PROJECT_WORKGROUP_SIZE = 256;

graphics::ComputePipelineKeyDescriptor specialize_project_pipeline(
	entt::registry& registry)
{
	const Asset<graphics::ShaderModuleKey> shader =
		registry.ctx().get<Assets<ShaderModuleKeyLoader>>()
			.loadPersistent("assets/shaders/gaussian_splat/project.wgsl");

	return graphics::ComputePipelineKeyDescriptor{
		.label = "gaussian_splat_project",
		.layout = {
			ViewBindGroup::LAYOUT,
			ObjectBindGroup::LAYOUT,
			GaussiansBindGroup::LAYOUT,
			UnsortedProjectedGaussiansBindGroup::LAYOUT,
		},
		.shader = *shader,
		.entryPoint = "compute",
		.constants = {
			{ .key = "workgroup_size_x", .value = PROJECT_WORKGROUP_SIZE },
		},
	};
}

void prepare_gaussian_views(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	for (auto [viewEntity, visible] :
		registry.view<RenderVisibleEntities>().each())
	{
		const auto& splats =
			visible.entities[entt::type_hash<GaussianSplat>::value()];

		uint32_t splatCount = 0;
		for (const entt::entity splat : splats)
		{
			if (const auto* buffer = registry.try_get<GaussiansBuffer>(splat))
			{
				splatCount += buffer->count;
			}
		}
		if (splatCount == 0)
		{
			continue;
		}

		auto& projected = registry.get_or_emplace<ProjectedGaussiansBuffer>(
			viewEntity,
			graphics::UninitBufferDescriptor{ .label = "gaussian_projected" });
		auto& depthKeys = registry.get_or_emplace<DepthKeysBuffer>(viewEntity,
			graphics::UninitBufferDescriptor{ .label = "gaussian_depth_keys" });
		auto& order = registry.get_or_emplace<OrderBuffer>(viewEntity,
			graphics::UninitBufferDescriptor{ .label = "gaussian_order" });
		auto& drawArgs = registry.get_or_emplace<DrawArgsBuffer>(viewEntity,
			graphics::ValueBufferDescriptor{
				.label = "gaussian_draw_args",
				.usage = wgpu::BufferUsage::Storage | wgpu::BufferUsage::Indirect
					| wgpu::BufferUsage::CopyDst });
		projected.reserve(device, splatCount);
		depthKeys.reserve(device, splatCount);
		order.reserve(device, splatCount);

		auto& sortBuffers =
			registry.get_or_emplace<RadixSort::Buffers>(viewEntity);
		registry.ctx().get<RadixSort>().reserve(device, sortBuffers, splatCount);
		registry.emplace_or_replace<GaussianSortCount>(viewEntity,
			GaussianSortCount{ splatCount });

		drawArgs.set(graphics::DrawIndirectArgs{ .vertexCount = 6 });
		drawArgs.flush(device);

		registry.emplace_or_replace<UnsortedProjectedGaussiansBindGroup>(
			viewEntity,
			device.createBindGroup(graphics::BindGroupDescriptor{
				.label = "gaussian_projection",
				.layout = *pipelineCache.load(
					UnsortedProjectedGaussiansBindGroup::LAYOUT),
				.entries = std::array{
					graphics::entry::buffer(0,
						static_cast<wgpu::Buffer>(projected)),
					graphics::entry::buffer(1,
						static_cast<wgpu::Buffer>(depthKeys)),
					graphics::entry::buffer(2,
						static_cast<wgpu::Buffer>(drawArgs)),
					graphics::entry::buffer(3,
						static_cast<wgpu::Buffer>(order)),
				},
			}));
		registry.emplace_or_replace<SortedProjectedGaussiansBindGroup>(viewEntity,
			device.createBindGroup(graphics::BindGroupDescriptor{
				.label = "gaussian_projected_splats",
				.layout = *pipelineCache.load(
					SortedProjectedGaussiansBindGroup::LAYOUT),
				.entries = std::array{
					graphics::entry::buffer(0,
						static_cast<wgpu::Buffer>(projected)),
					graphics::entry::buffer(1,
						static_cast<wgpu::Buffer>(order)),
				},
			}));
	}
}

void project_gaussians(entt::registry& registry)
{
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();
	auto& objectBindGroup = registry.ctx().get<ObjectBindGroup>();
	auto& encoder = registry.ctx().get<DrawContext>().encoder;

	const wgpu::ComputePipeline pipeline =
		*pipelineCache.load(specialize_project_pipeline(registry));

	for (auto [viewEntity, viewBindGroup, visibleEntities, outputBindGroup] :
		registry.view<ViewBindGroup, RenderVisibleEntities,
			UnsortedProjectedGaussiansBindGroup>().each())
	{

		wgpu::ComputePassEncoder pass = encoder.beginComputePass({
			.label = "gaussian_splat_project",
		});
		pass.SetPipeline(pipeline);
		pass.SetBindGroup(0, viewBindGroup);
		pass.SetBindGroup(3, outputBindGroup);

		for (const entt::entity visibleEntity :
			visibleEntities[entt::type_hash<GaussianSplat>::value()])
		{
			const auto* buffer =
				registry.try_get<GaussiansBuffer>(visibleEntity);
			if (!buffer)
			{
				continue;
			}

			const uint32_t objectOffset =
				registry.get<ObjectIndex>(visibleEntity).offset();

			pass.SetBindGroup(1, objectBindGroup, 1, &objectOffset);
			pass.SetBindGroup(2,
				registry.get<GaussiansBindGroup>(visibleEntity));

			pass.DispatchWorkgroups(
				(buffer->count + PROJECT_WORKGROUP_SIZE - 1)
					/ PROJECT_WORKGROUP_SIZE);
		}

		pass.End();
	}
}

void sort_gaussians(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();
	auto& encoder = registry.ctx().get<DrawContext>().encoder;
	auto& sorter = registry.ctx().get<RadixSort>();

	for (auto [viewEntity, depthKeys, order, sortBuffers, count] :
		registry.view<DepthKeysBuffer, OrderBuffer, RadixSort::Buffers,
			GaussianSortCount>().each())
	{
		sorter.encode(device, pipelineCache, encoder, sortBuffers,
			static_cast<wgpu::Buffer>(depthKeys),
			static_cast<wgpu::Buffer>(order), count.value);
	}
}

graphics::RenderPipelineKeyDescriptor specialize_render_pipeline(
	entt::registry& registry)
{
	const Asset<graphics::ShaderModuleKey> shader =
		registry.ctx().get<Assets<ShaderModuleKeyLoader>>()
			.loadPersistent("assets/shaders/gaussian_splat/render.wgsl");

	return graphics::RenderPipelineKeyDescriptor{
		.label = "gaussian_splat",
		.layout = {
			ViewBindGroup::LAYOUT,
			SortedProjectedGaussiansBindGroup::LAYOUT
		},
		.vertexShader = *shader,
		.vertexEntryPoint = "vertex",
		.fragmentShader = *shader,
		.fragmentEntryPoint = "fragment",
		.colorTargetStates = {
			graphics::ColorTargetState{
				.format = ViewColorTargets::FORMAT,
				// Premultiplied alpha, back-to-front blend.
				.blend = wgpu::BlendState{
					.color = {
						.operation = wgpu::BlendOperation::Add,
						.srcFactor = wgpu::BlendFactor::One,
						.dstFactor = wgpu::BlendFactor::OneMinusSrcAlpha,
					},
					.alpha = {
						.operation = wgpu::BlendOperation::Add,
						.srcFactor = wgpu::BlendFactor::One,
						.dstFactor = wgpu::BlendFactor::OneMinusSrcAlpha,
					},
				},
			},
		},
	};
}

void draw_gaussians(entt::registry& registry)
{
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();
	auto& encoder = registry.ctx().get<DrawContext>().encoder;

	const wgpu::RenderPipeline pipeline =
		*pipelineCache.load(specialize_render_pipeline(registry));

	for (auto [viewEntity, viewBindGroup, color, drawArgs, renderBindGroup] :
		registry.view<ViewBindGroup, ViewColorTargets, DrawArgsBuffer,
			SortedProjectedGaussiansBindGroup>().each())
	{
		wgpu::RenderPassEncoder pass = encoder.beginRenderPass({
			.label = "gaussian_splat",
			.colorAttachments = {
				wgpu::RenderPassColorAttachment{
					.view = color.current(),
					.loadOp = wgpu::LoadOp::Clear,
					.storeOp = wgpu::StoreOp::Store,
					.clearValue = { 0.0, 0.0, 0.0, 1.0 },
				},
			},
		});

		pass.SetPipeline(pipeline);
		pass.SetBindGroup(0, viewBindGroup);
		pass.SetBindGroup(1, renderBindGroup);
		pass.DrawIndirect(static_cast<wgpu::Buffer>(drawArgs), 0);

		pass.End();
	}
}

} // namespace anonymous

void GaussianSplatPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(GaussianSplatPlugin, ObjectPlugin);
	OP_REQUIRE_PLUGIN(GaussianSplatPlugin, CameraPlugin);
	OP_REQUIRE_PLUGIN(GaussianSplatPlugin, VisibilityPlugin);
	OP_REQUIRE_PLUGIN(GaussianSplatPlugin, ExtractPlugin);
	OP_REQUIRE_PLUGIN(GaussianSplatPlugin, RadixSortPlugin);
}

void GaussianSplatPlugin::build(Engine& engine)
{
	engine.addSystem<Render, Extract>(systems::extract_move<Gaussians>);
	engine.addSystem<Render, Prepare>(upload_gaussians);
	engine.addSystem<Render, Prepare>(prepare_gaussian_views);
	engine.addSystem<Render, PreDraw>(project_gaussians);
	engine.addSystem<Render, PreDraw>(sort_gaussians);
	engine.addSystem<Render, Draw>(draw_gaussians);
}

} // namespace engine