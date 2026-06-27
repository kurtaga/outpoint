#include "engine/GaussianSplatPlugin.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>

#include <webgpu/webgpu_cpp.h>

#include "core/Log.hpp"
#include "graphics/Device.hpp"
#include "graphics/SlabBuffer.hpp"
#include "graphics/PipelineCache.hpp"
#include "engine/Engine.hpp"
#include "engine/Type.hpp"
#include "engine/Assets.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/CameraPlugin.hpp"
#include "engine/ViewPlugin.hpp"
#include "engine/ObjectPlugin.hpp"
#include "engine/VisibilityPlugin.hpp"

namespace engine
{

namespace // anonymous
{

// All clouds' splats live in one pool so a single global sort can order across
// them (the reason gaussians pool, unlike per-cloud point clouds).
using GaussianPool = graphics::SlabBuffer<Gaussian>;

// A cloud's allocation in the pool, kept so it can be freed when the cloud
// unloads.
struct GaussianSlice
{
	graphics::SlabAllocation allocation;
};

// group(2): the whole splat pool, read by preprocess.
struct GaussianPoolBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = type::label<GaussianPoolBindGroup>(),
		.entries = {
			wgpu::BindGroupLayoutEntry{
				.binding = 0,
				.visibility = wgpu::ShaderStage::Compute,
				.buffer = wgpu::BufferBindingLayout{
					.type = wgpu::BufferBindingType::ReadOnlyStorage,
				},
			},
		},
	};

	wgpu::BindGroup bindGroup;
};

// group(3): per-view sort keys (depths), written by preprocess.
struct GaussianDepthsBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = type::label<GaussianDepthsBindGroup>(),
		.entries = {
			wgpu::BindGroupLayoutEntry{
				.binding = 0,
				.visibility = wgpu::ShaderStage::Compute,
				.buffer = wgpu::BufferBindingLayout{
					.type = wgpu::BufferBindingType::Storage,
				},
			},
		},
	};
};

// Per-view depth buffer + its bind group, sized to the pool.
struct GaussianDepths
{
	wgpu::Buffer buffer;
	wgpu::BindGroup bindGroup;
};

void on_gaussian_splat_construct(entt::registry& registry, entt::entity entity)
{
	registry.emplace<Object>(entity);
	registry.emplace<VisibilityClass>(entity,
		VisibilityClass{ entt::type_hash<GaussianSplat>::value() });
}

void on_gaussian_slice_destroy(entt::registry& registry, entt::entity entity)
{
	registry.ctx().get<GaussianPool>().free(
		registry.get<GaussianSlice>(entity).allocation);
}

graphics::ComputePipelineKeyDescriptor specialize_preprocess_pipeline(
	entt::registry& registry)
{
	const Asset<graphics::ShaderModuleKey> shader =
		registry.ctx().get<Assets<ShaderModuleKeyLoader>>()
			.loadPersistent("assets/shaders/gaussian_splat/preprocess.wgsl");

	return graphics::ComputePipelineKeyDescriptor{
		.label = "gaussian_preprocess",
		.layout = {
			ViewBindGroup::LAYOUT,
			ObjectsBindGroup::LAYOUT,
			GaussianPoolBindGroup::LAYOUT,
			GaussianDepthsBindGroup::LAYOUT,
		},
		.computeShader = *shader,
		.entryPoint = "cs_main",
	};
}

void upload_gaussians(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();
	auto& pool = registry.ctx().get<GaussianPool>();

	for (auto [entity, gaussians] : registry.view<Gaussians>().each())
	{
		const auto n = static_cast<uint32_t>(gaussians.data.size());
		if (n == 0)
		{
			continue;
		}

		const uint32_t objectIndex = registry.get<ObjectIndex>(entity).index;
		for (Gaussian& gaussian : gaussians.data)
		{
			gaussian.objectIndex = objectIndex;
		}

		const std::optional<graphics::SlabAllocation> allocation =
			pool.allocate(device, n);
		if (!allocation)
		{
			OP_LOG_WARN("gaussian pool full, dropping {} splats", n);
			continue;
		}

		pool.write(device, *allocation,
			std::span<const Gaussian>{ gaussians.data });
		registry.emplace<GaussianSlice>(entity, GaussianSlice{ *allocation });
	}

	registry.clear<Gaussians>();
}

// Build the pool bind group and per-view depth buffers.
void prepare_gaussian_resources(entt::registry& registry)
{
	auto& pool = registry.ctx().get<GaussianPool>();
	if (pool.capacity() == 0)
	{
		return; // nothing uploaded yet
	}

	auto& device = registry.ctx().get<graphics::Device>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	// The pool bind group is cheap, so it's rebuilt every frame against the
	// pool's current buffer handle (which changes whenever the pool grows).
	const wgpu::Buffer poolBuffer = static_cast<wgpu::Buffer>(pool);
	registry.ctx().insert_or_assign<GaussianPoolBindGroup>(
		GaussianPoolBindGroup{
			.bindGroup = device.createBindGroup(graphics::BindGroupDescriptor{
				.label = type::label<GaussianPoolBindGroup>(),
				.layout = *pipelineCache.load(GaussianPoolBindGroup::LAYOUT),
				.entries = std::array{
					wgpu::BindGroupEntry{
						.binding = 0,
						.buffer = poolBuffer,
						.offset = 0,
						.size = poolBuffer.GetSize(),
					},
				},
			}),
		});

	// The depth buffer is large (capacity * f32), so it's only (re)created when
	// a view is new or the pool has outgrown the existing buffer — detected by
	// size rather than rebuilt every frame.
	const uint64_t depthsSize =
		static_cast<uint64_t>(pool.capacity()) * sizeof(float);

	for (const entt::entity view : registry.view<ViewBindGroup>())
	{
		if (auto* existing = registry.try_get<GaussianDepths>(view);
			existing && existing->buffer.GetSize() >= depthsSize)
		{
			continue; // existing depth buffer is large enough
		}

		wgpu::Buffer depths = device.createBuffer(wgpu::BufferDescriptor{
			.label = "gaussian_depths",
			.usage = wgpu::BufferUsage::Storage,
			.size = depthsSize,
		});

		wgpu::BindGroup bindGroup = device.createBindGroup(
			graphics::BindGroupDescriptor{
				.label = type::label<GaussianDepthsBindGroup>(),
				.layout = *pipelineCache.load(GaussianDepthsBindGroup::LAYOUT),
				.entries = std::array{
					wgpu::BindGroupEntry{
						.binding = 0,
						.buffer = depths,
						.offset = 0,
						.size = depths.GetSize(),
					},
				},
			});

		registry.emplace_or_replace<GaussianDepths>(view,
			std::move(depths), std::move(bindGroup));
	}
}

// Per view: one dispatch over the whole pool, writing each splat's view-space
// depth (the sort key) into the view's depth buffer. Allocations are scattered
// across the pool, so the dispatch covers the physical capacity (holes are
// inert until the sort, which references only live splats).
void preprocess_gaussians(entt::registry& registry)
{
	auto& pool = registry.ctx().get<GaussianPool>();
	if (pool.capacity() == 0)
	{
		return;
	}

	auto* objects = registry.ctx().find<ObjectsBindGroup>();
	auto* poolBindGroup = registry.ctx().find<GaussianPoolBindGroup>();
	if (!objects || !poolBindGroup)
	{
		return;
	}

	auto& encoder = registry.ctx().get<DrawContext>().encoder;
	const wgpu::ComputePipeline pipeline =
		*registry.ctx().get<graphics::PipelineCache>().load(
			specialize_preprocess_pipeline(registry));

	const uint32_t workgroups = (pool.capacity() + 255) / 256;

	for (auto [view, viewBindGroup, depths] :
		registry.view<ViewBindGroup, GaussianDepths>().each())
	{
		wgpu::ComputePassEncoder pass = encoder.beginComputePass({
			.label = "gaussian_preprocess",
		});

		pass.SetPipeline(pipeline);
		pass.SetBindGroup(0, viewBindGroup);
		pass.SetBindGroup(1, *objects);
		pass.SetBindGroup(2, poolBindGroup->bindGroup);
		pass.SetBindGroup(3, depths.bindGroup);
		pass.DispatchWorkgroups(workgroups);

		pass.End();
	}
}

} // anonymous namespace

void GaussianSplatPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(GaussianSplatPlugin, ObjectPlugin);
	OP_REQUIRE_PLUGIN(GaussianSplatPlugin, CameraPlugin);
	OP_REQUIRE_PLUGIN(GaussianSplatPlugin, VisibilityPlugin);
}

void GaussianSplatPlugin::build(Engine& engine)
{
	engine.registry<Main>().on_construct<GaussianSplat>()
		.connect<&on_gaussian_splat_construct>();

	entt::registry& registry = engine.registry<Render>();

	registry.ctx().emplace<GaussianPool>(
		graphics::SlabBufferDescriptor{
			.label = "gaussian_pool",
			.maxCapacity = capacity,
		});

	registry.on_destroy<GaussianSlice>().connect<&on_gaussian_slice_destroy>();

	engine.addSystem<Render, Extract>(systems::extract_move<Gaussians>);
	engine.addSystem<Render, Prepare>(upload_gaussians);
	engine.addSystem<Render, Prepare>(prepare_gaussian_resources);
	engine.addSystem<Render, Draw>(preprocess_gaussians);
}

} // namespace engine
