#include "engine/GaussianSplatPlugin.hpp"

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "core/Assets.hpp"
#include "core/Log.hpp"
#include "engine/DrawContext.hpp"
#include "graphics/Device.hpp"
#include "graphics/GpuProfiler.hpp"
#include "graphics/IndirectArgs.hpp"
#include "graphics/PipelineCache.hpp"
#include "graphics/UninitBuffer.hpp"
#include "graphics/ValueBuffer.hpp"
#include "engine/Engine.hpp"
#include "engine/RadixSort.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/ViewPlugin.hpp"
#include "engine/ObjectPlugin.hpp"
#include "engine/VisibilityPlugin.hpp"

namespace engine
{

// TODO: rework this whole file and its shaders.

namespace // anonymous
{

constexpr uint32_t PROJECT_WORKGROUP_SIZE = 256;
constexpr float SPLAT_CUTOFF = 3.0f;
constexpr float MAX_SPLAT_PIXEL_SIZE = 1024.0f;

struct GaussianSplatSettingsGpu
{
	float splatScale = 1.0f;
	float _pad0[3] = { 0.0f, 0.0f, 0.0f };
};
static_assert(sizeof(GaussianSplatSettingsGpu) % 16 == 0);

struct GaussianSplatViewBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = type::label<GaussianSplatViewBindGroup>(),
		.entries = {
			ViewBindGroupEntry::LAYOUT,
			graphics::layout_entry::uniform(1, wgpu::ShaderStage::Compute,
				sizeof(GaussianSplatSettingsGpu)),
		},
	};

	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
};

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
			graphics::layout_entry::storage(0, wgpu::ShaderStage::Compute,
				/*isReadOnly=*/true),
		},
	};

	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
};

// TODO: explain exactly why tightly packed is so important here.
// Tightly packed.
struct SplatGpu
{
	uint32_t mean;
	uint32_t v1;
	uint32_t v2;
	uint32_t rgba;
};

// Base slot in the shared splat/key buffers for one tile's splats. Padded to
// 256 bytes so consecutive entries meet the dynamic storage-offset alignment
// (minStorageBufferOffsetAlignment is 256).
struct alignas(256) SplatBaseGpu
{
	uint32_t base = 0;
};
static_assert(sizeof(SplatBaseGpu) == 256);

// Upper bound on visible splat tiles per view. The per-tile base offsets live in
// one dynamic-offset buffer of this many 256-byte slots, sized once (rather than
// per frame) so it can be baked into SplatsBindGroup at bind-group creation.
constexpr uint32_t MAX_SPLAT_TILES = 4096;

struct SplatsBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = type::label<SplatsBindGroup>(),
		.entries = {
			graphics::layout_entry::storage(0, wgpu::ShaderStage::Compute),
			graphics::layout_entry::storage(1, wgpu::ShaderStage::Compute),
			graphics::layout_entry::storage(2, wgpu::ShaderStage::Compute),
			// binding 3: per-tile base offset, dynamic (rebound per tile).
			wgpu::BindGroupLayoutEntry{
				.binding = 3,
				.visibility = wgpu::ShaderStage::Compute,
				.buffer = wgpu::BufferBindingLayout{
					.type = wgpu::BufferBindingType::ReadOnlyStorage,
					.hasDynamicOffset = true,
					.minBindingSize = sizeof(SplatBaseGpu),
				},
			},
		},
	};

	uint32_t currentCapacity = 0;
	// Per-tile base offsets, indexed by a dynamic offset at draw time.
	wgpu::Buffer splatBaseBuffer;
	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
};

struct RenderBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = type::label<RenderBindGroup>(),
		.entries = {
			graphics::layout_entry::storage(0, wgpu::ShaderStage::Vertex,
				/*isReadOnly=*/true),
			graphics::layout_entry::storage(1, wgpu::ShaderStage::Vertex,
				/*isReadOnly=*/true),
		},
	};

	uint32_t currentCapacity = 0;
	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
};

void upload_gaussians(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	for (auto [entity, gaussians] : registry.view<Gaussians>().each())
	{
		if (gaussians.data.empty())
		{
			continue;
		}

		wgpu::Buffer buffer = device.createBuffer(wgpu::BufferDescriptor{
			.label = "gaussians",
			.usage = wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopyDst,
			.size = gaussians.data.size() * sizeof(GaussianGpu),
		});

		device.writeBuffer(buffer, 0,
			std::as_bytes(std::span{ gaussians.data }));

		wgpu::BindGroup bindGroup = device.createBindGroup(
			graphics::BindGroupDescriptor{
				.label = "gaussians",
				.layout = *pipelineCache.load(GaussiansBindGroup::LAYOUT),
				.entries = std::array{
					graphics::entry::buffer(0, buffer),
				},
			});

		registry.emplace_or_replace<GaussiansBuffer>(entity, std::move(buffer),
			static_cast<uint32_t>(gaussians.data.size()));
		registry.emplace_or_replace<GaussiansBindGroup>(entity,
			std::move(bindGroup));
	}

	registry.clear<Gaussians>();
}

void prepare_buffers(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();

	for (auto [entity, settings] :
		registry.view<GaussianSplatSettings>().each())
	{
		auto& valueBuffer = registry.get_or_emplace<
			graphics::ValueBuffer<GaussianSplatSettingsGpu>>(entity,
				graphics::ValueBufferDescriptor{
					.label = "gaussian_splat_settings" });

		valueBuffer.set(GaussianSplatSettingsGpu{
			.splatScale = settings.splatScale,
		});
		valueBuffer.flush(device);
	}

	uint32_t total = 0;
	for (auto [entity, gaussians] : registry.view<GaussiansBuffer>().each())
	{
		total += gaussians.count;
	}

	if (total == 0)
	{
		return;
	}

	for (const entt::entity entity :
		registry.view<View, GaussianSplatSettings>())
	{
		auto& splats = registry.get_or_emplace<
			graphics::UninitBuffer<SplatGpu>>(entity,
				graphics::UninitBufferDescriptor{
					.label = "gaussian_splats" });
		splats.reserve(device, total);

		auto& drawArgs = registry.get_or_emplace<
			graphics::ValueBuffer<graphics::DrawIndirectArgs>>(entity,
				graphics::ValueBufferDescriptor{
					.label = "gaussian_draw_args",
					.usage = wgpu::BufferUsage::Storage |
						wgpu::BufferUsage::Indirect |
						wgpu::BufferUsage::CopySrc });

		drawArgs.set(graphics::DrawIndirectArgs{ .vertexCount = 6 });
		drawArgs.flush(device);

		radix::prepare_buffers(device,
			registry.get_or_emplace<RadixSortResources>(entity), total);
	}
}

void prepare_bind_groups(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();
	
	for (auto [entity, viewEntry, settingsBuffer, splats, drawArgs, sort] :
		registry.view<ViewBindGroupEntry,
			graphics::ValueBuffer<GaussianSplatSettingsGpu>,
			graphics::UninitBuffer<SplatGpu>,
			graphics::ValueBuffer<graphics::DrawIndirectArgs>,
			RadixSortResources>().each())
	{
		radix::prepare_bind_groups(device, pipelineCache, sort);

		const uint32_t capacity = splats.capacity();

		if (!registry.all_of<GaussianSplatViewBindGroup>(entity))
		{
			registry.emplace<GaussianSplatViewBindGroup>(entity,
				device.createBindGroup(graphics::BindGroupDescriptor{
					.label = type::label<GaussianSplatViewBindGroup>(),
					.layout = *pipelineCache.load(
						GaussianSplatViewBindGroup::LAYOUT),
					.entries = std::array{
						static_cast<wgpu::BindGroupEntry>(viewEntry),
						wgpu::BindGroupEntry{
							.binding = 1,
							.buffer = static_cast<wgpu::Buffer>(settingsBuffer),
							.offset = 0,
							.size = sizeof(GaussianSplatSettingsGpu),
						},
					},
				}));
		}

		const auto* splatsBindGroup = registry.try_get<SplatsBindGroup>(entity);
		if (!splatsBindGroup || splatsBindGroup->currentCapacity != capacity)
		{
			// Per-tile base offsets: one dynamic-offset slot per visible tile.
			// Written each frame, read by binding 3 of the project pass.
			const wgpu::Buffer splatBaseBuffer = device.createBuffer(
				wgpu::BufferDescriptor{
					.label = "gaussian_splat_base_offsets",
					.usage = wgpu::BufferUsage::Storage |
						wgpu::BufferUsage::CopyDst,
					.size = static_cast<uint64_t>(MAX_SPLAT_TILES) *
						sizeof(SplatBaseGpu),
				});

			registry.emplace_or_replace<SplatsBindGroup>(entity, capacity,
				splatBaseBuffer,
				device.createBindGroup(graphics::BindGroupDescriptor{
					.label = type::label<SplatsBindGroup>(),
					.layout = *pipelineCache.load(SplatsBindGroup::LAYOUT),
					.entries = std::array{
						graphics::entry::buffer(0,
							static_cast<wgpu::Buffer>(splats)),
						graphics::entry::buffer(1, static_cast<wgpu::Buffer>(
							sort.keys)),
						graphics::entry::buffer(2,
							static_cast<wgpu::Buffer>(drawArgs)),
						graphics::entry::buffer(3, splatBaseBuffer,
							sizeof(SplatBaseGpu)),
					},
				}));
		}

		const auto* renderBindGroup =
			registry.try_get<RenderBindGroup>(entity);
		if (!renderBindGroup || renderBindGroup->currentCapacity != capacity)
		{
			registry.emplace_or_replace<RenderBindGroup>(entity,
				capacity,
				device.createBindGroup(graphics::BindGroupDescriptor{
					.label = type::label<RenderBindGroup>(),
					.layout = *pipelineCache.load(
						RenderBindGroup::LAYOUT),
					.entries = std::array{
						graphics::entry::buffer(0,
							static_cast<wgpu::Buffer>(splats)),
						graphics::entry::buffer(1, static_cast<wgpu::Buffer>(
							sort.values)),
					},
				}));
		}
	}
}

graphics::ComputePipelineKeyDescriptor specialize_project_pipeline(
	entt::registry& registry)
{
	return graphics::ComputePipelineKeyDescriptor{
		.label = "gaussian_splat_project",
		.layout = {
			GaussianSplatViewBindGroup::LAYOUT,
			ObjectBindGroup::LAYOUT,
			GaussiansBindGroup::LAYOUT,
			SplatsBindGroup::LAYOUT,
		},
		.shader = graphics::ShaderModuleKey{
			.shader = registry.ctx().get<core::Assets<graphics::ShaderLoader>>()
				.loadPersistent("engine://shaders/gaussian_splat/project.wgsl"),
		},
		.entryPoint = "compute",
		.constants = {
			wgpu::ConstantEntry{
				.key = "WORKGROUP_SIZE_X",
				.value = static_cast<double>(PROJECT_WORKGROUP_SIZE),
			},
			wgpu::ConstantEntry{
				.key = "SPLAT_CUTOFF",
				.value = SPLAT_CUTOFF,
			},
			wgpu::ConstantEntry{
				.key = "MAX_SPLAT_PIXEL_SIZE",
				.value = MAX_SPLAT_PIXEL_SIZE,
			},
		},
	};
}

graphics::RenderPipelineKeyDescriptor specialize_render_pipeline(
	entt::registry& registry)
{
	const graphics::ShaderModuleKey shaderModule{
		.shader = registry.ctx().get<core::Assets<graphics::ShaderLoader>>()
			.loadPersistent("engine://shaders/gaussian_splat/render.wgsl") };

	return graphics::RenderPipelineKeyDescriptor{
		.label = "gaussian_splat_render",
		.layout = { RenderBindGroup::LAYOUT },
		.vertex = {
			.shader = shaderModule,
			.entryPoint = "vertex",
		},
		.fragment = graphics::FragmentState{
			.shader = shaderModule,
			.entryPoint = "fragment",
			.colorTargets = {
				graphics::ColorTargetState{
					.format = ViewColorTargets::FORMAT,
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
			.constants = {
				wgpu::ConstantEntry{
					.key = "SPLAT_CUTOFF",
					.value = SPLAT_CUTOFF,
				},
			},
		},
	};
}

// Number of sorted entries the self-test reads back and logs.
constexpr uint32_t SORT_SELFTEST_LOG_COUNT = 16;

// One-shot GPU radix-sort self-test. Sorts a known reversed key array in
// isolation and logs the result. With ascending keys [N-1..0] and identity
// values, a correct sort yields values [N-1, N-2, ...] (descending). If the log
// shows identity [0, 1, 2, ...] the sort didn't reorder at all; anything else is
// garbage. Run it in Chrome and native to see where the GPU sort diverges.
void sort_self_test(entt::registry& registry)
{
	static bool done = false;
	if (done)
	{
		return;
	}
	done = true;

	auto& device = registry.ctx().get<graphics::Device>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();
	auto& shaders =
		registry.ctx().get<core::Assets<graphics::ShaderLoader>>();

	constexpr uint32_t N = 1024;

	// Persist across frames until the async readback completes.
	static RadixSortResources resources;
	static wgpu::Buffer readback = device.createBuffer(wgpu::BufferDescriptor{
		.label = "sort_selftest_readback",
		.usage = wgpu::BufferUsage::MapRead | wgpu::BufferUsage::CopyDst,
		.size = SORT_SELFTEST_LOG_COUNT * sizeof(uint32_t),
	});

	radix::prepare_buffers(device, resources, N);
	resources.areBindGroupsDirty = true;
	radix::prepare_bind_groups(device, pipelineCache, resources);

	std::vector<uint32_t> keys(N);
	for (uint32_t i = 0; i < N; i++)
	{
		keys[i] = N - 1 - i; // reversed
	}
	device.writeBuffer(static_cast<wgpu::Buffer>(resources.keys), 0,
		std::as_bytes(std::span{ keys }));
	const uint32_t count = N;
	device.writeBuffer(static_cast<wgpu::Buffer>(resources.elementCount), 0,
		std::as_bytes(std::span{ &count, 1 }));

	DrawContext draw{
		.encoder = device.createCommandEncoder({ .label = "sort_selftest" }),
		.profiler = nullptr,
		.frameIndex = 0,
	};
	radix::sort(draw, pipelineCache, shaders, resources, /*bitCount=*/32);
	// Read back the sorted KEYS (disambiguates a broken sort from a failed key
	// write): input is reversed [N-1..0], so a correct sort gives keys
	// [0, 1, 2, ...]; unchanged reversed [N-1, N-2, ...] means the sort ran but
	// didn't reorder; all-equal (0 0 0 ...) means the key write never landed.
	draw.encoder.copyBuffer(static_cast<wgpu::Buffer>(resources.keys), 0,
		readback, 0, SORT_SELFTEST_LOG_COUNT * sizeof(uint32_t));
	wgpu::CommandBuffer commands =
		draw.encoder.finish({ .label = "sort_selftest" });
	device.queue().Submit(1, &commands);

	readback.MapAsync(wgpu::MapMode::Read, 0,
		SORT_SELFTEST_LOG_COUNT * sizeof(uint32_t),
		wgpu::CallbackMode::AllowProcessEvents,
		[](wgpu::MapAsyncStatus status, wgpu::StringView)
		{
			if (status != wgpu::MapAsyncStatus::Success)
			{
				OP_LOG_WARN("SORT SELF-TEST: readback map failed");
				return;
			}
			const auto* values = static_cast<const uint32_t*>(
				readback.GetConstMappedRange(0,
					SORT_SELFTEST_LOG_COUNT * sizeof(uint32_t)));
			std::string result;
			for (uint32_t i = 0; i < SORT_SELFTEST_LOG_COUNT; i++)
			{
				result += std::to_string(values[i]) + " ";
			}
			OP_LOG_INFO("SORT SELF-TEST sorted keys = {} "
				"(correct -> 0 1 2 3 ...; reversed 1023 1022 ... = sort ran but "
				"didn't reorder; all 0 = key write never landed)", result);
			readback.Unmap();
		});
}

void draw_splats(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();
	auto& draw = registry.ctx().get<DrawContext>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();
	auto& shaders =
		registry.ctx().get<core::Assets<graphics::ShaderLoader>>();

	for (auto [entity, viewBindGroup, splatsBindGroup, renderBindGroup, splats,
		drawArgs, sort, visibleEntities, colorTargets] :
		registry.view<GaussianSplatViewBindGroup, SplatsBindGroup,
			RenderBindGroup, graphics::UninitBuffer<SplatGpu>,
			graphics::ValueBuffer<graphics::DrawIndirectArgs>,
			RadixSortResources, RenderVisibleEntities,
			ViewColorTargets>().each())
	{
		if (splats.capacity() == 0)
		{
			continue;
		}

		auto& visibleGaussians =
			visibleEntities[entt::type_hash<GaussianSplat>::value()];

		wgpu::ComputePassEncoder projectPassEncoder =
			draw.beginProfiledComputePass({
				.label = "gaussian_splat_project",
			});

		projectPassEncoder.SetPipeline(*pipelineCache.load(
			specialize_project_pipeline(registry)));
		projectPassEncoder.SetBindGroup(0, viewBindGroup);

		// Deterministic slot assignment: tile i's splats occupy
		// [baseOffset, baseOffset + count). Each tile's base is written to its
		// slot in the base-offset buffer and bound via a dynamic offset on
		// group 3, so placement no longer depends on a non-deterministic atomic.
		// Queue writes run before the submitted commands, so values are in time.
		uint32_t baseOffset = 0;
		uint32_t tileIndex = 0;
		for (const entt::entity visibleEntity : visibleGaussians)
		{
			const auto* gaussians =
				registry.try_get<GaussiansBuffer>(visibleEntity);
			if (!gaussians)
			{
				continue;
			}

			// Backstop: the base-offset buffer has MAX_SPLAT_TILES slots. In
			// practice a view never approaches this, but never index past it.
			if (tileIndex >= MAX_SPLAT_TILES)
			{
				break;
			}

			const uint32_t dynamicOffset =
				tileIndex * static_cast<uint32_t>(sizeof(SplatBaseGpu));
			device.writeBuffer(splatsBindGroup.splatBaseBuffer, dynamicOffset,
				std::as_bytes(std::span{ &baseOffset, 1 }));

			const uint32_t objectOffset =
				registry.get<ObjectIndex>(visibleEntity).offset();

			projectPassEncoder.SetBindGroup(1,
				registry.ctx().get<ObjectBindGroup>(), 1, &objectOffset);
			projectPassEncoder.SetBindGroup(2,
				registry.get<GaussiansBindGroup>(visibleEntity));
			// Group 3 carries splats/keys/drawArgs plus the per-tile base at
			// binding 3 (dynamic), so rebind it per tile with the base offset.
			projectPassEncoder.SetBindGroup(3, splatsBindGroup,
				1, &dynamicOffset);

			const uint32_t workgroups =
				(gaussians->count + PROJECT_WORKGROUP_SIZE - 1) /
					PROJECT_WORKGROUP_SIZE;
			projectPassEncoder.DispatchWorkgroups(workgroups, 1, 1);

			baseOffset += gaussians->count;
			tileIndex++;
		}

		projectPassEncoder.End();

		// Sort the whole written range (all visible tiles' splats). Culled
		// splats carry a sentinel max key and sort to the back, past the
		// survivor count (drawArgs.instanceCount) that drives the indirect draw.
		device.writeBuffer(static_cast<wgpu::Buffer>(sort.elementCount), 0,
			std::as_bytes(std::span{ &baseOffset, 1 }));

		// Depth-sort the written range. Survivors sort to the front by depth;
		// culled splats carry a sentinel key and sort to the back. The sort is
		// correct on every backend — the browser bug was the indirect draw
		// below, not this.
		radix::sort(draw, pipelineCache, shaders,
			sort, /*bitCount=*/32);

		wgpu::RenderPassEncoder renderPassEncoder =
			draw.beginProfiledRenderPass({
				.label = "gaussian_splat_render",
				.colorAttachments = {
					colorTargets.colorAttachment(),
				},
			});

		renderPassEncoder.SetPipeline(*pipelineCache.load(
			specialize_render_pipeline(registry)));
		renderPassEncoder.SetBindGroup(0, renderBindGroup);

		// Draw the whole written range with a CPU-known instance count and a
		// plain Draw. A GPU-driven DrawIndirect fed by the compute atomic count
		// is unreliable on Chrome's Dawn (same-encoder compute->indirect hazard,
		// gpuweb #2189) — confirmed by testing: enabling indirect-first-instance
		// did NOT help, since firstInstance was already 0. Culled splats are
		// degenerate and sorted to the back, so drawing the full range renders
		// only the survivors, in depth order. Mirrors PlayCanvas, which draws a
		// CPU-known count rather than a GPU indirect count.
		renderPassEncoder.Draw(/*vertexCount=*/6, /*instanceCount=*/baseOffset,
			/*firstVertex=*/0, /*firstInstance=*/0);

		renderPassEncoder.End();
	}
}

} // anonymous namespace

void GaussianSplat::on_construct(entt::registry& registry, entt::entity entity)
{
	registry.emplace<Object>(entity);
	registry.emplace<VisibilityClass>(entity,
		VisibilityClass{ entt::type_hash<GaussianSplat>::value() });
}

void GaussianSplatPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(GaussianSplatPlugin, ObjectPlugin);
	OP_REQUIRE_PLUGIN(GaussianSplatPlugin, VisibilityPlugin);
}

void GaussianSplatPlugin::build(Engine& engine)
{
	OP_ADD_SYSTEM(Render, Extract, extract::move<Gaussians>);
	OP_ADD_SYSTEM(Render, Extract,
		extract::copy<GaussianSplatSettings>);

	OP_ADD_SYSTEM(Render, Prepare, upload_gaussians);
	OP_ADD_SYSTEM(Render, Prepare, prepare_buffers);
	OP_ADD_SYSTEM(Render, Prepare, prepare_bind_groups);

	// TEMP: one-shot GPU radix-sort self-test (logs to console once).
	OP_ADD_SYSTEM(Render, Prepare, sort_self_test);

	OP_ADD_SYSTEM(Render, Draw, draw_splats);
}

} // namespace engine