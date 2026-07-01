#include "engine/GaussianSplatPlugin.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <numeric>
#include <optional>
#include <span>
#include <vector>

#include <webgpu/webgpu_cpp.h>

#include "core/Log.hpp"
#include "graphics/Device.hpp"
#include "graphics/AllocatorBuffer.hpp"
#include "graphics/GpuProfiler.hpp"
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
using GaussianPool = graphics::AllocatorBuffer<GaussianGpu>;

// A cloud's allocation in the pool, kept so it can be freed when the cloud
// unloads.
struct GaussianSlice
{
	graphics::BufferAllocation allocation;
};

// group(2) of preprocess: the whole splat pool, read by the compute pass.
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

// group(3) of preprocess: per-view sort keys + the indirect draw args counter.
static inline const graphics::BindGroupLayoutDescriptor PREPROCESS_OUT_LAYOUT = {
	.label = "gaussian_preprocess_out",
	.entries = {
		wgpu::BindGroupLayoutEntry{
			.binding = 0,
			.visibility = wgpu::ShaderStage::Compute,
			.buffer = wgpu::BufferBindingLayout{
				.type = wgpu::BufferBindingType::Storage,
			},
		},
		wgpu::BindGroupLayoutEntry{
			.binding = 1,
			.visibility = wgpu::ShaderStage::Compute,
			.buffer = wgpu::BufferBindingLayout{
				.type = wgpu::BufferBindingType::Storage,
			},
		},
	},
};

// bitonic group(0): keys (read) + the permutation (read_write).
static inline const graphics::BindGroupLayoutDescriptor SORT_DATA_LAYOUT = {
	.label = "gaussian_sort_data",
	.entries = {
		wgpu::BindGroupLayoutEntry{
			.binding = 0,
			.visibility = wgpu::ShaderStage::Compute,
			.buffer = wgpu::BufferBindingLayout{
				.type = wgpu::BufferBindingType::ReadOnlyStorage,
			},
		},
		wgpu::BindGroupLayoutEntry{
			.binding = 1,
			.visibility = wgpu::ShaderStage::Compute,
			.buffer = wgpu::BufferBindingLayout{
				.type = wgpu::BufferBindingType::Storage,
			},
		},
	},
};

// bitonic group(1): the per-stage params, addressed by dynamic offset so one
// buffer holds every stage and each dispatch sees its own (k, j).
static inline const graphics::BindGroupLayoutDescriptor SORT_PARAMS_LAYOUT = {
	.label = "gaussian_sort_params",
	.entries = {
		wgpu::BindGroupLayoutEntry{
			.binding = 0,
			.visibility = wgpu::ShaderStage::Compute,
			.buffer = wgpu::BufferBindingLayout{
				.type = wgpu::BufferBindingType::Uniform,
				.hasDynamicOffset = true,
			},
		},
	},
};

// draw group(1): the splat pool + the depth-sorted permutation, read in the VS.
static inline const graphics::BindGroupLayoutDescriptor DRAW_DATA_LAYOUT = {
	.label = "gaussian_draw_data",
	.entries = {
		wgpu::BindGroupLayoutEntry{
			.binding = 0,
			.visibility = wgpu::ShaderStage::Vertex,
			.buffer = wgpu::BufferBindingLayout{
				.type = wgpu::BufferBindingType::ReadOnlyStorage,
			},
		},
		wgpu::BindGroupLayoutEntry{
			.binding = 1,
			.visibility = wgpu::ShaderStage::Vertex,
			.buffer = wgpu::BufferBindingLayout{
				.type = wgpu::BufferBindingType::ReadOnlyStorage,
			},
		},
	},
};

struct SortParams
{
	uint32_t n = 0;
	uint32_t k = 0;
	uint32_t j = 0;
	uint32_t dir = 0; // 0 = descending (farthest first), for back-to-front draw
};

// Dynamic uniform offsets must satisfy minUniformBufferOffsetAlignment (<=256),
// so each stage's params occupy a 256-byte slot.
constexpr uint32_t SORT_PARAMS_STRIDE = 256;

// The shared bitonic schedule, sized to the padded pool capacity.
struct GaussianSort
{
	uint32_t paddedCount = 0;
	uint32_t stageCount = 0;
	wgpu::Buffer params;
	wgpu::BindGroup paramsBindGroup;
};

// Per-view sort + draw resources, sized to the padded pool capacity.
struct GaussianView
{
	uint32_t paddedCount = 0;
	wgpu::Buffer keys;     // f32[paddedCount] depth keys (bitonic values)
	wgpu::Buffer order;    // u32[paddedCount] permutation (bitonic indices)
	wgpu::Buffer drawArgs; // {vertexCount, instanceCount, firstVertex, firstInstance}

	wgpu::BindGroup preprocessOut; // keys(rw) + drawArgs(rw)
	wgpu::BindGroup sortData;      // keys(ro) + order(rw)
	wgpu::BindGroup drawData;      // pool(ro) + order(ro)
};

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
			PREPROCESS_OUT_LAYOUT,
		},
		.shader = *shader,
		.entryPoint = "cs_main",
	};
}

graphics::ComputePipelineKeyDescriptor specialize_sort_pipeline(
	entt::registry& registry)
{
	const Asset<graphics::ShaderModuleKey> shader =
		registry.ctx().get<Assets<ShaderModuleKeyLoader>>()
			.loadPersistent("assets/shaders/gaussian_splat/bitonic_sort.wgsl");

	return graphics::ComputePipelineKeyDescriptor{
		.label = "gaussian_sort",
		.layout = { SORT_DATA_LAYOUT, SORT_PARAMS_LAYOUT },
		.shader = *shader,
		.entryPoint = "cs_main",
	};
}

graphics::RenderPipelineKeyDescriptor specialize_draw_pipeline(
	entt::registry& registry)
{
	const Asset<graphics::ShaderModuleKey> shader =
		registry.ctx().get<Assets<ShaderModuleKeyLoader>>()
			.loadPersistent("assets/shaders/gaussian_splat/renderOld.wgsl");

	return graphics::RenderPipelineKeyDescriptor{
		.label = "gaussian_splat",
		.layout = {
			ViewBindGroup::LAYOUT,
			DRAW_DATA_LAYOUT,
			ObjectsBindGroup::LAYOUT,
		},
		.vertexShader = *shader,
		.vertexEntryPoint = "vs_main",
		.fragmentShader = *shader,
		.fragmentEntryPoint = "fs_main",
		.colorTargetStates = {
			graphics::ColorTargetState{
				.format = ViewColorTargets::FORMAT,
				// Premultiplied "over", composited back-to-front.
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
		.depthStencilState = wgpu::DepthStencilState{
			.format = ViewDepthTarget::FORMAT,
			.depthWriteEnabled = wgpu::OptionalBool::False,
			.depthCompare = wgpu::CompareFunction::Less,
		},
	};
}

// Pool each cloud's splats into the shared buffer, baking the cloud's
// objectIndex into every splat so the draw can fetch its transform.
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
		for (GaussianGpu& gaussian : gaussians.data)
		{
			// gaussian.objectIndex = objectIndex;
		}

		const std::optional<graphics::BufferAllocation> allocation =
			pool.allocate(device, n);
		if (!allocation)
		{
			OP_LOG_WARN("gaussian pool full, dropping {} splats", n);
			continue;
		}

		pool.write(device, *allocation,
			std::span<const GaussianGpu>{ gaussians.data });
		registry.emplace<GaussianSlice>(entity, GaussianSlice{ *allocation });
	}

	registry.clear<Gaussians>();
}

void rebuild_sort_schedule(graphics::Device& device,
	graphics::PipelineCache& pipelineCache, GaussianSort& sort,
	uint32_t paddedCount)
{
	// One comparison-exchange stage per (k, j); the host issues each as its own
	// dispatch (a separate pass — see sort_gaussians).
	std::vector<SortParams> stages;
	for (uint32_t k = 2; k <= paddedCount; k <<= 1)
	{
		for (uint32_t j = k >> 1; j >= 1; j >>= 1)
		{
			stages.push_back(SortParams{ .n = paddedCount, .k = k, .j = j });
		}
	}

	const auto stageCount = static_cast<uint32_t>(stages.size());

	std::vector<std::byte> bytes(
		std::max<std::size_t>(stageCount, 1) * SORT_PARAMS_STRIDE,
		std::byte{ 0 });
	for (std::size_t s = 0; s < stages.size(); ++s)
	{
		std::memcpy(bytes.data() + s * SORT_PARAMS_STRIDE, &stages[s],
			sizeof(SortParams));
	}

	sort.params = device.createBuffer(wgpu::BufferDescriptor{
		.label = "gaussian_sort_params",
		.usage = wgpu::BufferUsage::Uniform | wgpu::BufferUsage::CopyDst,
		.size = bytes.size(),
	});
	device.writeBuffer(sort.params, 0, std::span<const std::byte>(bytes));

	sort.paramsBindGroup = device.createBindGroup(graphics::BindGroupDescriptor{
		.label = "gaussian_sort_params",
		.layout = *pipelineCache.load(SORT_PARAMS_LAYOUT),
		.entries = std::array{
			wgpu::BindGroupEntry{
				.binding = 0,
				.buffer = sort.params,
				.offset = 0,
				.size = sizeof(SortParams),
			},
		},
	});

	sort.paddedCount = paddedCount;
	sort.stageCount = stageCount;
}

// (Re)create per-view sort/draw buffers on pool growth and the shared bitonic
// schedule; rebuild the cheap bind groups every frame against the live handles.
void prepare_gaussian_resources(entt::registry& registry)
{
	auto& pool = registry.ctx().get<GaussianPool>();
	if (pool.capacity() == 0)
	{
		return; // nothing uploaded yet
	}

	auto& device = registry.ctx().get<graphics::Device>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	// Bitonic needs a power-of-two range; pad and let preprocess fill the tail
	// with sentinel keys.
	const uint32_t paddedCount = std::bit_ceil(pool.capacity());
	const wgpu::Buffer poolBuffer = static_cast<wgpu::Buffer>(pool);
	const uint64_t keysSize = static_cast<uint64_t>(paddedCount) * sizeof(float);
	const uint64_t orderSize =
		static_cast<uint64_t>(paddedCount) * sizeof(uint32_t);

	registry.ctx().insert_or_assign<GaussianPoolBindGroup>(GaussianPoolBindGroup{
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

	auto& sort = registry.ctx().contains<GaussianSort>()
		? registry.ctx().get<GaussianSort>()
		: registry.ctx().emplace<GaussianSort>();
	if (sort.paddedCount != paddedCount)
	{
		rebuild_sort_schedule(device, pipelineCache, sort, paddedCount);
	}

	for (const entt::entity viewEntity : registry.view<ViewBindGroup>())
	{
		auto& gv = registry.get_or_emplace<GaussianView>(viewEntity);

		if (gv.paddedCount != paddedCount)
		{
			gv.keys = device.createBuffer(wgpu::BufferDescriptor{
				.label = "gaussian_keys",
				.usage = wgpu::BufferUsage::Storage,
				.size = keysSize,
			});
			gv.order = device.createBuffer(wgpu::BufferDescriptor{
				.label = "gaussian_order",
				.usage = wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopyDst,
				.size = orderSize,
			});

			// Seed identity; the bitonic network keeps `order` a valid
			// permutation across frames, so it's only set on (re)create.
			std::vector<uint32_t> identity(paddedCount);
			std::iota(identity.begin(), identity.end(), 0u);
			device.writeBuffer(gv.order, 0,
				std::as_bytes(std::span<const uint32_t>(identity)));

			gv.drawArgs = device.createBuffer(wgpu::BufferDescriptor{
				.label = "gaussian_draw_args",
				.usage = wgpu::BufferUsage::Indirect |
					wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopyDst,
				.size = 4 * sizeof(uint32_t),
			});

			gv.paddedCount = paddedCount;
		}

		gv.preprocessOut = device.createBindGroup(graphics::BindGroupDescriptor{
			.label = "gaussian_preprocess_out",
			.layout = *pipelineCache.load(PREPROCESS_OUT_LAYOUT),
			.entries = std::array{
				wgpu::BindGroupEntry{
					.binding = 0, .buffer = gv.keys,
					.offset = 0, .size = keysSize },
				wgpu::BindGroupEntry{
					.binding = 1, .buffer = gv.drawArgs,
					.offset = 0, .size = 4 * sizeof(uint32_t) },
			},
		});

		gv.sortData = device.createBindGroup(graphics::BindGroupDescriptor{
			.label = "gaussian_sort_data",
			.layout = *pipelineCache.load(SORT_DATA_LAYOUT),
			.entries = std::array{
				wgpu::BindGroupEntry{
					.binding = 0, .buffer = gv.keys,
					.offset = 0, .size = keysSize },
				wgpu::BindGroupEntry{
					.binding = 1, .buffer = gv.order,
					.offset = 0, .size = orderSize },
			},
		});

		gv.drawData = device.createBindGroup(graphics::BindGroupDescriptor{
			.label = "gaussian_draw_data",
			.layout = *pipelineCache.load(DRAW_DATA_LAYOUT),
			.entries = std::array{
				wgpu::BindGroupEntry{
					.binding = 0, .buffer = poolBuffer,
					.offset = 0, .size = poolBuffer.GetSize() },
				wgpu::BindGroupEntry{
					.binding = 1, .buffer = gv.order,
					.offset = 0, .size = orderSize },
			},
		});
	}
}

// Per view: project every splat, cull, write its depth key, and count survivors
// into the indirect draw args. Dispatches over the padded extent so the sort's
// tail gets sentinel keys (holes are inert until the sort).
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

	auto& device = registry.ctx().get<graphics::Device>();
	auto& encoder = registry.ctx().get<DrawContext>().encoder;
	const wgpu::ComputePipeline pipeline =
		*registry.ctx().get<graphics::PipelineCache>().load(
			specialize_preprocess_pipeline(registry));

	// {vertexCount = 6, instanceCount = 0, firstVertex = 0, firstInstance = 0}
	static constexpr std::array<uint32_t, 4> resetArgs{ 6u, 0u, 0u, 0u };

	for (auto [entity, viewBindGroup, gv] :
		registry.view<ViewBindGroup, GaussianView>().each())
	{
		// Reset the instance counter before the pass counts into it.
		device.writeBuffer(gv.drawArgs, 0,
			std::as_bytes(std::span<const uint32_t>(resetArgs)));

		const uint32_t workgroups = (gv.paddedCount + 255u) / 256u;

		wgpu::ComputePassEncoder pass = encoder.beginComputePass({
			.label = "gaussian_preprocess",
		});
		pass.SetPipeline(pipeline);
		pass.SetBindGroup(0, viewBindGroup);
		pass.SetBindGroup(1, *objects);
		pass.SetBindGroup(2, poolBindGroup->bindGroup);
		pass.SetBindGroup(3, gv.preprocessOut);
		pass.DispatchWorkgroups(workgroups);
		pass.End();
	}
}

// Per view: run the bitonic network over the depth keys, permuting `order`.
void sort_gaussians(entt::registry& registry)
{
	auto& pool = registry.ctx().get<GaussianPool>();
	if (pool.capacity() == 0)
	{
		return;
	}

	auto* sort = registry.ctx().find<GaussianSort>();
	if (!sort || sort->stageCount == 0)
	{
		return;
	}

	auto& encoder = registry.ctx().get<DrawContext>().encoder;
	const wgpu::ComputePipeline pipeline =
		*registry.ctx().get<graphics::PipelineCache>().load(
			specialize_sort_pipeline(registry));

	const uint32_t workgroups = (sort->paddedCount + 255u) / 256u;

	for (auto [entity, gv] : registry.view<GaussianView>().each())
	{
		// Each stage is its own pass so its writes are visible to the next
		// (dispatches within one pass have no ordering guarantee).
		for (uint32_t stage = 0; stage < sort->stageCount; ++stage)
		{
			const uint32_t dynamicOffset = stage * SORT_PARAMS_STRIDE;

			wgpu::ComputePassEncoder pass = encoder.beginComputePass({
				.label = "gaussian_sort",
			});
			pass.SetPipeline(pipeline);
			pass.SetBindGroup(0, gv.sortData);
			pass.SetBindGroup(1, sort->paramsBindGroup, 1, &dynamicOffset);
			pass.DispatchWorkgroups(workgroups);
			pass.End();
		}
	}
}

// Per view: draw the depth-sorted splats as instanced quads, blended over the
// existing color/depth (loaded, depth-tested but not written).
void draw_gaussians(entt::registry& registry)
{
	auto& pool = registry.ctx().get<GaussianPool>();
	if (pool.capacity() == 0)
	{
		return;
	}

	auto* objects = registry.ctx().find<ObjectsBindGroup>();
	if (!objects)
	{
		return;
	}

	auto& encoder = registry.ctx().get<DrawContext>().encoder;
	auto* profiler = registry.ctx().find<graphics::GpuProfiler>();
	const wgpu::RenderPipeline pipeline =
		*registry.ctx().get<graphics::PipelineCache>().load(
			specialize_draw_pipeline(registry));

	for (auto [entity, viewBindGroup, color, depth, gv] :
		registry.view<ViewBindGroup, ViewColorTargets, ViewDepthTarget,
			GaussianView>().each())
	{
		wgpu::RenderPassEncoder pass = encoder.beginRenderPass({
			.label = "gaussian_splat",
			.colorAttachments = {
				wgpu::RenderPassColorAttachment{
					.view = color.current(),
					.loadOp = wgpu::LoadOp::Load,
					.storeOp = wgpu::StoreOp::Store,
				},
			},
			.depthAttachment = wgpu::RenderPassDepthStencilAttachment{
				.view = depth.view,
				.depthLoadOp = wgpu::LoadOp::Load,
				.depthStoreOp = wgpu::StoreOp::Store,
			},
			.timestampWrites = profiler ?
				profiler->trackPass("gaussian_splat") :
				std::nullopt,
		});

		pass.SetPipeline(pipeline);
		pass.SetBindGroup(0, viewBindGroup);
		pass.SetBindGroup(1, gv.drawData);
		pass.SetBindGroup(2, *objects);
		pass.DrawIndirect(gv.drawArgs, 0);
		pass.End();
	}
}

} // anonymous namespace

void GaussianSplatPluginOld::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(GaussianSplatPluginOld, ObjectPlugin);
	OP_REQUIRE_PLUGIN(GaussianSplatPluginOld, CameraPlugin);
	OP_REQUIRE_PLUGIN(GaussianSplatPluginOld, VisibilityPlugin);
}

void GaussianSplatPluginOld::build(Engine& engine)
{
	// GaussianSplat::on_construct (Object + VisibilityClass) is auto-bound by
	// EnTT, so no manual on_construct wiring here.
	entt::registry& registry = engine.registry<Render>();

	registry.ctx().emplace<GaussianPool>(
		graphics::AllocatorBufferDescriptor{
			.label = "gaussian_pool",
			.maxSize = capacity,
		});

	registry.on_destroy<GaussianSlice>().connect<&on_gaussian_slice_destroy>();

	engine.addSystem<Render, Extract>(systems::extract_move<Gaussians>);
	engine.addSystem<Render, Prepare>(upload_gaussians);
	engine.addSystem<Render, Prepare>(prepare_gaussian_resources);
	engine.addSystem<Render, Draw>(preprocess_gaussians);
	engine.addSystem<Render, Draw>(sort_gaussians);
	engine.addSystem<Render, Draw>(draw_gaussians);
}

} // namespace engine