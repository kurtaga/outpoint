#include "engine/GaussianSplatPlugin.hpp"

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "core/Assets.hpp"
#include "graphics/Device.hpp"
#include "graphics/GpuProfiler.hpp"
#include "graphics/IndirectArgs.hpp"
#include "graphics/PipelineCache.hpp"
#include "graphics/UninitBuffer.hpp"
#include "graphics/ValueBuffer.hpp"
#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"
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

constexpr std::uint32_t PROJECT_WORKGROUP_SIZE = 256;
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
	std::uint32_t count = 0;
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
	std::uint32_t packedMean;
	std::uint32_t packedV1;
	std::uint32_t packedV2;
	std::uint32_t packedColor;
};

struct SplatsBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = type::label<SplatsBindGroup>(),
		.entries = {
			graphics::layout_entry::storage(0, wgpu::ShaderStage::Compute),
			graphics::layout_entry::storage(1, wgpu::ShaderStage::Compute),
			graphics::layout_entry::storage(2, wgpu::ShaderStage::Compute),
		},
	};

	std::uint32_t currentCapacity = 0;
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

	std::uint32_t currentCapacity = 0;
	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
};

void count_visible_gaussians(entt::registry& registry)
{
	for (auto [cameraEntity, visible] :
		registry.view<VisibleEntities>().each())
	{
		std::uint32_t total = 0;
		for (const entt::entity visibleEntity :
			visible[entt::type_hash<GaussianSplat>::value()])
		{
			total += registry.get<GaussianSplat>(visibleEntity).count;
		}

		registry.emplace_or_replace<VisibleGaussianCount>(cameraEntity, total);
	}
}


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
			static_cast<std::uint32_t>(gaussians.data.size()));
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

	std::uint32_t total = 0;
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

		const std::uint32_t capacity = splats.capacity();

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
			registry.emplace_or_replace<SplatsBindGroup>(entity, capacity,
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
			.uri = "engine://shaders/gaussian_splat/project.wgsl",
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
		.uri = "engine://shaders/gaussian_splat/render.wgsl" };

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

void draw_splats(entt::registry& registry)
{
	auto& draw = registry.ctx().get<DrawContext>();
	auto& encoder = draw.encoder;
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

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

		wgpu::ComputePassEncoder projectPassEncoder =
			draw.beginProfiledComputePass({
				.label = "gaussian_splat_project",
			});

		projectPassEncoder.SetPipeline(*pipelineCache.load(
			specialize_project_pipeline(registry)));
		projectPassEncoder.SetBindGroup(0, viewBindGroup);
		projectPassEncoder.SetBindGroup(3, splatsBindGroup);

		for (const entt::entity visibleEntity :
			visibleEntities[entt::type_hash<GaussianSplat>::value()])
		{
			const auto* gaussians =
				registry.try_get<GaussiansBuffer>(visibleEntity);
			const auto* objectIndex =
				registry.try_get<ObjectIndex>(visibleEntity);
			if (!gaussians || !objectIndex)
			{
				continue;
			}

			const std::uint32_t objectOffset = objectIndex->offset();

			projectPassEncoder.SetBindGroup(1,
				registry.ctx().get<ObjectBindGroup>(), 1, &objectOffset);
			projectPassEncoder.SetBindGroup(2,
				registry.get<GaussiansBindGroup>(visibleEntity));

			const std::uint32_t workgroups =
				(gaussians->count + PROJECT_WORKGROUP_SIZE - 1) /
					PROJECT_WORKGROUP_SIZE;
			projectPassEncoder.DispatchWorkgroups(workgroups, 1, 1);
		}

		projectPassEncoder.End();

		encoder.copyBuffer(static_cast<wgpu::Buffer>(drawArgs),
			offsetof(graphics::DrawIndirectArgs, instanceCount),
			static_cast<wgpu::Buffer>(sort.elementCount), 0,
			sizeof(std::uint32_t));

		// TODO: 16-bit depth keys in project.wgsl
		// would turn this into 4 passes.
		radix::sort(draw, pipelineCache, sort, /*bitCount=*/32);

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

		renderPassEncoder.DrawIndirect(static_cast<wgpu::Buffer>(drawArgs),
			/*indirectOffset=*/0);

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
	entt::registry& mainRegistry = engine.registry<Main>();
	shader_source::load(mainRegistry,
		"engine://shaders/gaussian_splat/project.wgsl");
	shader_source::load(mainRegistry,
		"engine://shaders/gaussian_splat/render.wgsl");
	
	// RadixSort owns its own shaders.
	radix::load_shader_sources(mainRegistry);

	OP_ADD_SYSTEM(Main, PostUpdate, count_visible_gaussians)
		.after<VisibilitySet>();

	OP_ADD_SYSTEM(Render, Extract, extract::move<Gaussians>);
	OP_ADD_SYSTEM(Render, Extract,
		extract::copy<GaussianSplatSettings>);

	OP_ADD_SYSTEM(Render, Prepare, upload_gaussians);
	OP_ADD_SYSTEM(Render, Prepare, prepare_buffers);
	OP_ADD_SYSTEM(Render, Prepare, prepare_bind_groups);

	OP_ADD_SYSTEM(Render, Draw, draw_splats);
}

} // namespace engine