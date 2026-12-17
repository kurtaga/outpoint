#include "engine/GaussianSplattingPlugin.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

#include <tracy/Tracy.hpp>

#include "core/Assets.hpp"
#include "graphics/Device.hpp"
#include "graphics/IndirectArgs.hpp"
#include "graphics/PipelineCache.hpp"
#include "graphics/UninitBuffer.hpp"
#include "graphics/ValueBuffer.hpp"
#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/RadixSortPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/GaussianCloudPlugin.hpp"
#include "engine/ViewPlugin.hpp"
#include "engine/ObjectPlugin.hpp"
#include "engine/VisibilityPlugin.hpp"

namespace engine
{

// TODO: rework this whole file and its shaders.

namespace // anonymous
{

constexpr std::uint32_t PROJECT_WORKGROUP_SIZE = 256;
constexpr float MAX_SPLAT_PIXEL_SIZE = 1024.0f;

struct GaussianSplattingParametersGpu
{
	float splatScale = 1.0f;
	// "maxSphericalHarmonicsDegree" is not passed in the uniform,
	// bur rather utilized in override constants at shader compile-time.
	float _pad0[3] = { 0.0f, 0.0f, 0.0f };
};
static_assert(sizeof(GaussianSplattingParametersGpu) % 16 == 0);

struct GaussianSplatViewBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = type::label<GaussianSplatViewBindGroup>(),
		.entries = {
			ViewBindGroupEntry::LAYOUT,
			graphics::layout_entry::uniform(1, wgpu::ShaderStage::Compute,
				sizeof(GaussianSplattingParametersGpu)),
		},
	};

	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
};

struct GaussianSplatBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = type::label<GaussianSplatBindGroup>(),
		.entries = {
			graphics::layout_entry::storage(0, wgpu::ShaderStage::Compute,
				/*isReadOnly=*/true),
		},
	};

	static inline const graphics::BindGroupLayoutDescriptor
		SPHERICAL_HARMONICS_LAYOUT = {
		.label = type::label<GaussianSplatBindGroup>(),
		.entries = {
			graphics::layout_entry::storage(0, wgpu::ShaderStage::Compute,
				/*isReadOnly=*/true),
			graphics::layout_entry::storage(1, wgpu::ShaderStage::Compute,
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
	float depth;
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
			// Indirect draw args.
			graphics::layout_entry::storage(2, wgpu::ShaderStage::Vertex,
				/*isReadOnly=*/true),
		},
	};

	std::uint32_t currentCapacity = 0;
	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
};

void create_gaussian_splat_bind_groups(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	for (auto [entity, gaussians] : registry.view<GaussiansBuffer>(
		entt::exclude<GaussianSplatBindGroup>).each())
	{
		const auto* sphericalHarmonics =
			registry.try_get<SphericalHarmonicsBuffer>(entity);

		wgpu::BindGroup bindGroup;
		if (sphericalHarmonics)
		{
			bindGroup = device.createBindGroup(graphics::BindGroupDescriptor{
				.label = "gaussian_splat",
				.layout = *pipelineCache.load(
					GaussianSplatBindGroup::SPHERICAL_HARMONICS_LAYOUT),
				.entries = std::array{
					graphics::entry::buffer(0, gaussians.buffer),
					graphics::entry::buffer(1, sphericalHarmonics->buffer),
				},
			});
		}
		else
		{
			bindGroup = device.createBindGroup(graphics::BindGroupDescriptor{
				.label = "gaussian_splat",
				.layout = *pipelineCache.load(GaussianSplatBindGroup::LAYOUT),
				.entries = std::array{
					graphics::entry::buffer(0, gaussians.buffer),
				},
			});
		}

		registry.emplace<GaussianSplatBindGroup>(entity, std::move(bindGroup));
	}
}

void prepare_buffers(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();

	for (auto [entity, parameters] :
		registry.view<GaussianSplattingParameters>().each())
	{
		auto& valueBuffer = registry.get_or_emplace<
			graphics::ValueBuffer<GaussianSplattingParametersGpu>>(entity,
				graphics::ValueBufferDescriptor{
					.label = "gaussian_splatting_parameters" });

		valueBuffer.set(GaussianSplattingParametersGpu{
			.splatScale = parameters.splatScale,
		});
		valueBuffer.flush(device);
	}

	for (auto [entity, view, parameters, visibleEntities] :
		registry.view<View, GaussianSplattingParameters, ViewVisibleEntities>()
			.each())
	{
		// The most splats this view can write this frame: projection runs only
		// over its visible splats (those with uploaded gaussians, as in
		// draw_splats), and culling only removes.
		std::uint32_t visibleTotal = 0;
		for (const entt::entity visibleEntity :
			visibleEntities[entt::type_hash<GaussianCloud>::value()])
		{
			if (const auto* gaussians =
				registry.try_get<GaussiansBuffer>(visibleEntity))
			{
				visibleTotal += gaussians->count;
			}
		}

		const bool hasBuffers =
			registry.all_of<graphics::UninitBuffer<SplatGpu>>(entity);
		if (visibleTotal == 0 && !hasBuffers)
		{
			continue; // no splats seen yet
		}

		// Nonzero, as the sort requires; draw args below still reset to zero
		// instances when nothing is visible.
		const std::uint32_t capacity = std::max(visibleTotal, 1u);

		auto& splats = registry.get_or_emplace<
			graphics::UninitBuffer<SplatGpu>>(entity,
				graphics::UninitBufferDescriptor{
					.label = "gaussian_splats" });
		splats.reserve(device, capacity);

		auto& drawArgs = registry.get_or_emplace<
			graphics::ValueBuffer<graphics::DrawIndirectArgsGpu>>(entity,
				graphics::ValueBufferDescriptor{
					.label = "gaussian_draw_args",
					.usage = wgpu::BufferUsage::Storage |
						wgpu::BufferUsage::Indirect |
						wgpu::BufferUsage::CopySrc });

		drawArgs.set(graphics::DrawIndirectArgsGpu{ .vertexCount = 6 });
		drawArgs.flush(device);

		// Follow the splats' capacity, so the bind groups that rebuild on it
		// also pick up recreated sort buffers.
		radix::prepare(device, registry.ctx().get<graphics::PipelineCache>(),
			registry.get_or_emplace<RadixSortResources>(entity), splats.capacity());
	}
}

void prepare_bind_groups(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();
	
	for (auto [entity, viewEntry, parametersBuffer, splats, drawArgs, sort] :
		registry.view<ViewBindGroupEntry,
			graphics::ValueBuffer<GaussianSplattingParametersGpu>,
			graphics::UninitBuffer<SplatGpu>,
			graphics::ValueBuffer<graphics::DrawIndirectArgsGpu>,
			RadixSortResources>().each())
	{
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
							.buffer = static_cast<wgpu::Buffer>(parametersBuffer),
							.offset = 0,
							.size = sizeof(GaussianSplattingParametersGpu),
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
						graphics::entry::buffer(1,
							static_cast<wgpu::Buffer>(sort.keys)),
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
						graphics::entry::buffer(1,
							static_cast<wgpu::Buffer>(sort.values)),
						graphics::entry::buffer(2,
							static_cast<wgpu::Buffer>(drawArgs)),
					},
				}));
		}
	}
}

// nullptr means the Gaussian Splat genuinely has no spherical harmonics.
// This distinction is important as GaussianSplatBindGroup has 2 layouts,
// one for when spherical harmonics genuinely are/aren't present.
// With them, the buffer's (stored) degree sets each splat's stride, while
// the evaluated degree is clamped by maxSphericalHarmonicsDegree.
graphics::ComputePipelineKeyDescriptor specialize_project_pipeline(
	const SphericalHarmonicsBuffer* sphericalHarmonics,
	const GaussianSplattingParameters& parameters)
{
	const bool hasSphericalHarmonics = sphericalHarmonics != nullptr;

	graphics::ComputePipelineKeyDescriptor descriptor{
		.label = "gaussian_splat_project",
		.layout = {
			GaussianSplatViewBindGroup::LAYOUT,
			ObjectBindGroup::LAYOUT,
			hasSphericalHarmonics
				? GaussianSplatBindGroup::SPHERICAL_HARMONICS_LAYOUT
				: GaussianSplatBindGroup::LAYOUT,
			SplatsBindGroup::LAYOUT,
		},
		.shader = graphics::ShaderModuleKey{
			.uri = "engine://shaders/gaussian_splatting/project.wgsl",
			.defines = hasSphericalHarmonics
				? std::unordered_set<std::string>{ "HAS_SPHERICAL_HARMONICS" }
				: std::unordered_set<std::string>{},
		},
		.entryPoint = "compute",
		.constants = {
			wgpu::ConstantEntry{
				.key = "WORKGROUP_SIZE_X",
				.value = static_cast<double>(PROJECT_WORKGROUP_SIZE),
			},
			wgpu::ConstantEntry{
				.key = "SPLAT_CUTOFF",
				.value = parameters.cutoff,
			},
			wgpu::ConstantEntry{
				.key = "MAX_SPLAT_PIXEL_SIZE",
				.value = MAX_SPLAT_PIXEL_SIZE,
			},
		},
	};

	if (hasSphericalHarmonics)
	{
		descriptor.constants.push_back(wgpu::ConstantEntry{
			.key = "SPHERICAL_HARMONICS_DEGREE",
			.value = static_cast<double>(std::min(sphericalHarmonics->degree,
				parameters.maxSphericalHarmonicsDegree)),
		});
		descriptor.constants.push_back(wgpu::ConstantEntry{
			.key = "SPHERICAL_HARMONICS_STORED_DEGREE",
			.value = static_cast<double>(sphericalHarmonics->degree),
		});
	}

	return descriptor;
}

graphics::RenderPipelineKeyDescriptor specialize_render_pipeline(
	const GaussianSplattingParameters& parameters)
{
	const graphics::ShaderModuleKey shaderModule{
		.uri = "engine://shaders/gaussian_splatting/render.wgsl" };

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
					.value = parameters.cutoff,
				},
			},
		},
		// Drawn exactly far to near (the sort key is the full float depth) and
		// every quad sits at its centre's depth, so writing depth changes
		// nothing on screen: it ends up as the front-most splat's, for depth
		// picking. Or equal, so splats at the same depth all draw.
		.depthStencilState = wgpu::DepthStencilState{
			.format = ViewDepthTarget::FORMAT,
			.depthWriteEnabled = true,
			.depthCompare = wgpu::CompareFunction::GreaterEqual,
		}
	};
}

void draw_splats(entt::registry& registry)
{
	auto& encoder = registry.ctx().get<graphics::CommandEncoder>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	for (auto [entity, parameters, viewBindGroup, splatsBindGroup,
		renderBindGroup, splats, drawArgs, sort, visibleEntities,
		colorTargets, depthTarget] :
		registry.view<GaussianSplattingParameters, GaussianSplatViewBindGroup,
			SplatsBindGroup, RenderBindGroup, graphics::UninitBuffer<SplatGpu>,
			graphics::ValueBuffer<graphics::DrawIndirectArgsGpu>,
			RadixSortResources, ViewVisibleEntities,
			ViewColorTargets, ViewDepthTarget>().each())
	{
		if (splats.capacity() == 0)
		{
			continue;
		}

		graphics::ComputePass projectPass =
			encoder.beginComputePass({
				.label = "gaussian_splat_project",
			});

		projectPass.encoder.SetBindGroup(0, viewBindGroup);

		// Gaussians of the visible splats: the most that can survive projection.
		std::uint32_t projectedCount = 0;

		for (const entt::entity visibleEntity :
			visibleEntities[entt::type_hash<GaussianCloud>::value()])
		{
			const auto* gaussians =
				registry.try_get<GaussiansBuffer>(visibleEntity);
			const auto* objectIndex =
				registry.try_get<ObjectIndex>(visibleEntity);
			if (!gaussians || !objectIndex)
			{
				continue;
			}
			projectedCount += gaussians->count;

			// nullptr when the asset has no SH buffer (plain variant),
			// mirroring the bind group so the pipeline layout matches.
			const auto* sphericalHarmonics =
				registry.try_get<SphericalHarmonicsBuffer>(visibleEntity);

			projectPass.encoder.SetPipeline(*pipelineCache.load(
				specialize_project_pipeline(sphericalHarmonics, parameters)));

			const std::uint32_t objectOffset = objectIndex->offset();

			projectPass.encoder.SetBindGroup(1,
				registry.ctx().get<ObjectBindGroup>(), 1, &objectOffset);
			projectPass.encoder.SetBindGroup(2,
				registry.get<GaussianSplatBindGroup>(visibleEntity));
			projectPass.encoder.SetBindGroup(3, splatsBindGroup);

			const std::uint32_t workgroups =
				(gaussians->count + PROJECT_WORKGROUP_SIZE - 1) /
					PROJECT_WORKGROUP_SIZE;
			projectPass.encoder.DispatchWorkgroups(workgroups, 1, 1);
		}

		projectPass.encoder.End();

		// TODO: 16-bit depth keys in project.wgsl
		// would turn this into 4 passes.
		radix::copy_key_count(encoder, sort,
			static_cast<wgpu::Buffer>(drawArgs),
			offsetof(graphics::DrawIndirectArgsGpu, instanceCount));
		radix::sort(encoder, pipelineCache, sort);

		graphics::RenderPass renderPass =
			encoder.beginRenderPass({
				.label = "gaussian_splat_render",
				.colorAttachments = {
					colorTargets.colorAttachment(),
				},
				.depthAttachment = depthTarget.depthAttachment(),
			});

		renderPass.encoder.SetPipeline(*pipelineCache.load(
			specialize_render_pipeline(parameters)));
		renderPass.encoder.SetBindGroup(0, renderBindGroup);

		// Not DrawIndirect with one 6-vertex instance per splat: GPUs run
		// millions of tiny instances poorly. One plain draw of 6 vertices per
		// splat that could have survived projection; render.wgsl collapses
		// the slots past the real count (drawArgs.instanceCount).
		renderPass.encoder.Draw(6 * projectedCount);

		renderPass.encoder.End();
	}
}

} // anonymous namespace

void GaussianSplattingPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(GaussianSplattingPlugin, GaussianCloudPlugin);
	OP_REQUIRE_PLUGIN(GaussianSplattingPlugin, RadixSortPlugin);
}

void GaussianSplattingPlugin::build(Engine& engine)
{
	entt::registry& mainRegistry = engine.registry<Main>();
	shader_source::load(mainRegistry,
		"engine://shaders/gaussian_splatting/project.wgsl");
	shader_source::load(mainRegistry,
		"engine://shaders/gaussian_splatting/render.wgsl");

	OP_ADD_SYSTEM(Render, Extract, extract::clear<GaussianSplattingParameters>);
	OP_ADD_SYSTEM(Render, Extract,
		extract::copy<GaussianSplattingParameters>);

	OP_ADD_SYSTEM(Render, Prepare, create_gaussian_splat_bind_groups);
	OP_ADD_SYSTEM(Render, Prepare, prepare_buffers);
	OP_ADD_SYSTEM(Render, Prepare, prepare_bind_groups);

	OP_ADD_SYSTEM(Render, Draw, draw_splats);
}

} // namespace engine