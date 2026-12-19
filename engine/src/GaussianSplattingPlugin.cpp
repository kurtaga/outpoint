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

namespace // anonymous
{

constexpr std::uint32_t PROJECT_WORKGROUP_SIZE_X = 256u;
constexpr float SPLAT_MAX_SIGMA_PIXELS = 1024.0f;
constexpr float SPLAT_DILATION = 0.3f;

struct GaussianSplattingParametersGpu
{
	float splatScale = 1.0f;
	// "splatCutoffSigmas" and "maxSphericalHarmonicsDegree" are not passed in
	// the uniform, but rather set as override constants at shader compile-time.
	float _pad0[3] = { 0.0f, 0.0f, 0.0f };
};
static_assert(sizeof(GaussianSplattingParametersGpu) % 16 == 0);

struct GaussianSplattingViewBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = type::label<GaussianSplattingViewBindGroup>(),
		.entries = {
			ViewBindGroupEntry::LAYOUT,
			graphics::layout_entry::uniform(1, wgpu::ShaderStage::Compute,
				sizeof(GaussianSplattingParametersGpu)),
		},
	};

	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
};

struct GaussianCloudBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = type::label<GaussianCloudBindGroup>(),
		.entries = {
			graphics::layout_entry::storage(0, wgpu::ShaderStage::Compute,
				/*isReadOnly=*/true),
		},
	};

	static inline const graphics::BindGroupLayoutDescriptor
	SPHERICAL_HARMONICS_LAYOUT = {
		.label = type::label<GaussianCloudBindGroup>(),
		.entries = {
			graphics::layout_entry::storage(0, wgpu::ShaderStage::Compute,
				/*isReadOnly=*/true),
			graphics::layout_entry::storage(1, wgpu::ShaderStage::Compute,
				/*isReadOnly=*/true),
		},
	};

	graphics::ResourceId gaussiansId;
	graphics::ResourceId sphericalHarmonicsId;
	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
};

// TODO: explain exactly why tightly packed is so important here.
// Tightly packed.
struct SplatGpu
{
	std::uint32_t packedMean;
	std::uint32_t packedAxis1;
	std::uint32_t packedAxis2;
	std::uint32_t packedColor;
	float ndcDepth;
};

struct SplatCountGpu
{
	std::uint32_t count = 0;
};

struct GaussianSplattingProjectBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = type::label<GaussianSplattingProjectBindGroup>(),
		.entries = {
			graphics::layout_entry::storage(0, wgpu::ShaderStage::Compute),
			graphics::layout_entry::storage(1, wgpu::ShaderStage::Compute),
			graphics::layout_entry::storage(2, wgpu::ShaderStage::Compute),
		},
	};

	graphics::ResourceId splatsId;
	graphics::ResourceId splatCountId;
	graphics::ResourceId keysId;
	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
};

struct GaussianSplattingWriteIndirectArgsBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = type::label<GaussianSplattingWriteIndirectArgsBindGroup>(),
		.entries = {
			graphics::layout_entry::storage(0, wgpu::ShaderStage::Compute,
				/*isReadOnly=*/true),
			graphics::layout_entry::storage(1, wgpu::ShaderStage::Compute),
		},
	};

	graphics::ResourceId splatCountId;
	graphics::ResourceId drawArgsId;
	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
};

struct GaussianSplattingRenderBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = type::label<GaussianSplattingRenderBindGroup>(),
		.entries = {
			graphics::layout_entry::storage(0, wgpu::ShaderStage::Vertex,
				/*isReadOnly=*/true),
			graphics::layout_entry::storage(1, wgpu::ShaderStage::Vertex,
				/*isReadOnly=*/true),
		},
	};

	graphics::ResourceId splatsId;
	graphics::ResourceId valuesId;
	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
};

void prepare_parameters_buffers(entt::registry& registry)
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
}

std::uint32_t count_visible_gaussians(entt::registry& registry,
	ViewVisibleEntities& visibleEntities)
{
	std::uint32_t count = 0;
	for (const entt::entity visibleEntity :
		visibleEntities[entt::type_hash<GaussianCloud>::value()])
	{
		if (const auto* gaussians =
			registry.try_get<GaussiansBuffer>(visibleEntity))
		{
			count += gaussians->count;
		}
	}
	return count;
}

void prepare_project_buffers(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();

	for (auto [entity, view, parameters, visibleEntities] :
		registry.view<View, GaussianSplattingParameters, ViewVisibleEntities>()
			.each())
	{
		// The most splats this view can write this frame: projection runs only
		// over its visible splats (those with uploaded gaussians, as in
		// draw), and culling only removes.
		const std::uint32_t visibleGaussianCount =
			count_visible_gaussians(registry, visibleEntities);

		const bool hasBuffers =
			registry.all_of<graphics::UninitBuffer<SplatGpu>>(entity);
		// Keep going once buffers exist: the splat count must still reset to
		// zero when nothing is visible.
		if (visibleGaussianCount == 0 && !hasBuffers)
		{
			continue; // no splats seen yet
		}

		auto& splats = registry.get_or_emplace<
			graphics::UninitBuffer<SplatGpu>>(entity,
				graphics::UninitBufferDescriptor{
					.label = "gaussian_splatting_splats" });
		splats.reserve(device, visibleGaussianCount);

		// The CPU write runs before this frame's commands, so project.wgsl
		// starts counting from zero every frame.
		auto& splatCount = registry.get_or_emplace<
			graphics::ValueBuffer<SplatCountGpu>>(entity,
				graphics::ValueBufferDescriptor{
					.label = "gaussian_splatting_splat_count",
					.usage = wgpu::BufferUsage::Storage |
						wgpu::BufferUsage::CopySrc });
		splatCount.set(SplatCountGpu{});
		splatCount.flush(device);

		// Written only on the GPU, by write_indirect_args.wgsl.
		auto& drawArgs = registry.get_or_emplace<
			graphics::UninitBuffer<graphics::DrawIndirectArgsGpu>>(entity,
				graphics::UninitBufferDescriptor{
					.label = "gaussian_splatting_draw_args",
					.usage = wgpu::BufferUsage::Storage |
						wgpu::BufferUsage::Indirect });
		drawArgs.reserve(device, 1);

		radix::prepare(device, registry.ctx().get<graphics::PipelineCache>(),
			registry.get_or_emplace<RadixSortResources>(entity), splats.capacity());
	}
}

void prepare_bind_groups(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();
	
	for (auto [entity, viewEntry, parametersBuffer, splats, splatCount,
		drawArgs, sort] :
		registry.view<ViewBindGroupEntry,
			graphics::ValueBuffer<GaussianSplattingParametersGpu>,
			graphics::UninitBuffer<SplatGpu>,
			graphics::ValueBuffer<SplatCountGpu>,
			graphics::UninitBuffer<graphics::DrawIndirectArgsGpu>,
			RadixSortResources>().each())
	{
		const auto splatsBuffer = static_cast<wgpu::Buffer>(splats);
		const auto splatCountBuffer = static_cast<wgpu::Buffer>(splatCount);
		const auto keysBuffer = static_cast<wgpu::Buffer>(sort.keys);
		const auto valuesBuffer = static_cast<wgpu::Buffer>(sort.values);
		const auto drawArgsBuffer = static_cast<wgpu::Buffer>(drawArgs);

		if (!registry.all_of<GaussianSplattingViewBindGroup>(entity))
		{
			registry.emplace<GaussianSplattingViewBindGroup>(entity,
				device.createBindGroup(graphics::BindGroupDescriptor{
					.label = type::label<GaussianSplattingViewBindGroup>(),
					.layout = *pipelineCache.load(
						GaussianSplattingViewBindGroup::LAYOUT),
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

		const auto* projectBindGroup =
			registry.try_get<GaussianSplattingProjectBindGroup>(entity);
		if (!projectBindGroup ||
			projectBindGroup->splatsId != splats.id() ||
			projectBindGroup->splatCountId != splatCount.id() ||
			projectBindGroup->keysId != sort.keys.id())
		{
			registry.emplace_or_replace<GaussianSplattingProjectBindGroup>(
				entity, splats.id(), splatCount.id(), sort.keys.id(),
				device.createBindGroup(graphics::BindGroupDescriptor{
					.label = type::label<GaussianSplattingProjectBindGroup>(),
					.layout = *pipelineCache.load(
						GaussianSplattingProjectBindGroup::LAYOUT),
					.entries = std::array{
						graphics::entry::buffer(0, splatsBuffer),
						graphics::entry::buffer(1, splatCountBuffer),
						graphics::entry::buffer(2, keysBuffer),
					},
				}));
		}

		const auto* writeIndirectArgsBindGroup = registry.try_get<
			GaussianSplattingWriteIndirectArgsBindGroup>(entity);
		if (!writeIndirectArgsBindGroup ||
			writeIndirectArgsBindGroup->splatCountId != splatCount.id() ||
			writeIndirectArgsBindGroup->drawArgsId != drawArgs.id())
		{
			registry.emplace_or_replace<
				GaussianSplattingWriteIndirectArgsBindGroup>(
				entity, splatCount.id(), drawArgs.id(),
				device.createBindGroup(graphics::BindGroupDescriptor{
					.label = type::label<
						GaussianSplattingWriteIndirectArgsBindGroup>(),
					.layout = *pipelineCache.load(
						GaussianSplattingWriteIndirectArgsBindGroup::LAYOUT),
					.entries = std::array{
						graphics::entry::buffer(0, splatCountBuffer),
						graphics::entry::buffer(1, drawArgsBuffer),
					},
				}));
		}

		const auto* renderBindGroup =
			registry.try_get<GaussianSplattingRenderBindGroup>(entity);
		if (!renderBindGroup ||
			renderBindGroup->splatsId != splats.id() ||
			renderBindGroup->valuesId != sort.values.id())
		{
			registry.emplace_or_replace<GaussianSplattingRenderBindGroup>(
				entity, splats.id(), sort.values.id(),
				device.createBindGroup(graphics::BindGroupDescriptor{
					.label = type::label<GaussianSplattingRenderBindGroup>(),
					.layout = *pipelineCache.load(
						GaussianSplattingRenderBindGroup::LAYOUT),
					.entries = std::array{
						graphics::entry::buffer(0, splatsBuffer),
						graphics::entry::buffer(1, valuesBuffer),
					},
				}));
		}
	}

	for (auto [entity, gaussians] : registry.view<GaussiansBuffer>().each())
	{
		const auto* sphericalHarmonics =
			registry.try_get<SphericalHarmonicsBuffer>(entity);
		// An empty id means the cloud has no spherical harmonics.
		const graphics::ResourceId sphericalHarmonicsId = sphericalHarmonics
			? sphericalHarmonics->buffer.id()
			: graphics::ResourceId{};

		const auto* cloudBindGroup =
			registry.try_get<GaussianCloudBindGroup>(entity);
		if (cloudBindGroup &&
			cloudBindGroup->gaussiansId == gaussians.buffer.id() &&
			cloudBindGroup->sphericalHarmonicsId == sphericalHarmonicsId)
		{
			continue;
		}

		wgpu::BindGroup bindGroup;
		if (sphericalHarmonics)
		{
			bindGroup = device.createBindGroup(graphics::BindGroupDescriptor{
				.label = type::label<GaussianCloudBindGroup>(),
				.layout = *pipelineCache.load(
					GaussianCloudBindGroup::SPHERICAL_HARMONICS_LAYOUT),
				.entries = std::array{
					graphics::entry::buffer(0, gaussians.buffer),
					graphics::entry::buffer(1, sphericalHarmonics->buffer),
				},
			});
		}
		else
		{
			bindGroup = device.createBindGroup(graphics::BindGroupDescriptor{
				.label = type::label<GaussianCloudBindGroup>(),
				.layout = *pipelineCache.load(GaussianCloudBindGroup::LAYOUT),
				.entries = std::array{
					graphics::entry::buffer(0, gaussians.buffer),
				},
			});
		}

		registry.emplace_or_replace<GaussianCloudBindGroup>(entity,
			gaussians.buffer.id(), sphericalHarmonicsId, std::move(bindGroup));
	}
}

// nullptr means the Gaussian cloud genuinely has no spherical harmonics.
// This distinction is important as GaussianCloudBindGroup has 2 layouts,
// one for when spherical harmonics genuinely are/aren't present.
// With them, the buffer's (stored) degree sets each splat's stride, while
// the evaluated degree is clamped by maxSphericalHarmonicsDegree.
graphics::ComputePipelineKeyDescriptor specialize_project_pipeline(
	const SphericalHarmonicsBuffer* sphericalHarmonics,
	const GaussianSplattingParameters& parameters)
{
	const bool hasSphericalHarmonics = sphericalHarmonics != nullptr;

	graphics::ComputePipelineKeyDescriptor descriptor{
		.label = "gaussian_splatting_project",
		.layout = {
			GaussianSplattingViewBindGroup::LAYOUT,
			ObjectBindGroup::LAYOUT,
			hasSphericalHarmonics
				? GaussianCloudBindGroup::SPHERICAL_HARMONICS_LAYOUT
				: GaussianCloudBindGroup::LAYOUT,
			GaussianSplattingProjectBindGroup::LAYOUT,
		},
		.shader = graphics::ShaderModuleKey{
			.uri = "engine://shaders/gaussian_splatting/project.wgsl",
			.defines = hasSphericalHarmonics
				? std::unordered_set<std::string>{ "HAS_SPHERICAL_HARMONICS" }
				: std::unordered_set<std::string>{},
		},
		.entryPoint = "project",
		.constants = {
			wgpu::ConstantEntry{
				.key = "WORKGROUP_SIZE_X",
				.value = PROJECT_WORKGROUP_SIZE_X,
			},
			wgpu::ConstantEntry{
				.key = "SPLAT_CUTOFF_SIGMAS",
				.value = parameters.splatCutoffSigmas,
			},
			wgpu::ConstantEntry{
				.key = "SPLAT_MAX_SIGMA_PIXELS",
				.value = SPLAT_MAX_SIGMA_PIXELS,
			},
			wgpu::ConstantEntry{
				.key = "SPLAT_DILATION",
				.value = SPLAT_DILATION,
			},
		},
	};

	if (hasSphericalHarmonics)
	{
		descriptor.constants.push_back(wgpu::ConstantEntry{
			.key = "SPHERICAL_HARMONICS_EVALUATED_DEGREE",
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

graphics::ComputePipelineKeyDescriptor specialize_write_indirect_args_pipeline()
{
	return graphics::ComputePipelineKeyDescriptor{
		.label = "gaussian_splatting_write_indirect_args",
		.layout = { GaussianSplattingWriteIndirectArgsBindGroup::LAYOUT },
		.shader = graphics::ShaderModuleKey{
			.uri =
				"engine://shaders/gaussian_splatting/write_indirect_args.wgsl",
		},
		.entryPoint = "writeIndirectArgs",
	};
}

graphics::RenderPipelineKeyDescriptor specialize_render_pipeline(
	const GaussianSplattingParameters& parameters)
{
	const graphics::ShaderModuleKey shaderModule{
		.uri = "engine://shaders/gaussian_splatting/render.wgsl" };

	return graphics::RenderPipelineKeyDescriptor{
		.label = "gaussian_splatting_render",
		.layout = { GaussianSplattingRenderBindGroup::LAYOUT },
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
					.key = "SPLAT_CUTOFF_SIGMAS",
					.value = parameters.splatCutoffSigmas,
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

void draw(entt::registry& registry)
{
	auto& encoder = registry.ctx().get<graphics::CommandEncoder>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	for (auto [entity, parameters, viewBindGroup, projectBindGroup,
		writeIndirectArgsBindGroup, renderBindGroup, splatCount, drawArgs, sort,
		visibleEntities, colorTargets, depthTarget] :
		registry.view<GaussianSplattingParameters,
			GaussianSplattingViewBindGroup, GaussianSplattingProjectBindGroup,
			GaussianSplattingWriteIndirectArgsBindGroup,
			GaussianSplattingRenderBindGroup,
			graphics::ValueBuffer<SplatCountGpu>,
			graphics::UninitBuffer<graphics::DrawIndirectArgsGpu>,
			RadixSortResources, ViewVisibleEntities, ViewColorTargets,
			ViewDepthTarget>().each())
	{
		graphics::ComputePass projectPass =
			encoder.beginComputePass({
				.label = "gaussian_splatting_project",
			});

		projectPass.encoder.SetBindGroup(0, viewBindGroup);

		for (const entt::entity visibleEntity :
			visibleEntities[entt::type_hash<GaussianCloud>::value()])
		{
			const auto* gaussians =
				registry.try_get<GaussiansBuffer>(visibleEntity);
			const auto* cloudBindGroup =
				registry.try_get<GaussianCloudBindGroup>(visibleEntity);
			const auto* objectIndex =
				registry.try_get<ObjectIndex>(visibleEntity);
			if (!gaussians || !cloudBindGroup || !objectIndex)
			{
				continue;
			}

			// nullptr when the asset has no SH buffer (plain variant),
			// mirroring the bind group so the pipeline layout matches.
			const auto* sphericalHarmonics =
				registry.try_get<SphericalHarmonicsBuffer>(visibleEntity);

			projectPass.encoder.SetPipeline(*pipelineCache.load(
				specialize_project_pipeline(sphericalHarmonics, parameters)));

			const std::uint32_t objectOffset = objectIndex->offset();

			projectPass.encoder.SetBindGroup(1,
				registry.ctx().get<ObjectBindGroup>(), 1, &objectOffset);
			projectPass.encoder.SetBindGroup(2, *cloudBindGroup);
			projectPass.encoder.SetBindGroup(3, projectBindGroup);

			const std::uint32_t workgroups =
				(gaussians->count + PROJECT_WORKGROUP_SIZE_X - 1) /
					PROJECT_WORKGROUP_SIZE_X;
			projectPass.encoder.DispatchWorkgroups(workgroups, 1, 1);
		}

		// Runs after every cloud's projection in this pass, so the splat
		// count is final when it is turned into draw args.
		projectPass.encoder.SetPipeline(*pipelineCache.load(
			specialize_write_indirect_args_pipeline()));
		projectPass.encoder.SetBindGroup(0, writeIndirectArgsBindGroup);
		projectPass.encoder.DispatchWorkgroups(1, 1, 1);

		projectPass.encoder.End();

		// TODO: 16-bit depth keys in project.wgsl
		// would turn this into 4 passes.
		radix::copy_key_count(encoder, sort,
			static_cast<wgpu::Buffer>(splatCount),
			offsetof(SplatCountGpu, count));
		radix::sort(encoder, pipelineCache, sort);

		graphics::RenderPass renderPass =
			encoder.beginRenderPass({
				.label = "gaussian_splatting_render",
				.colorAttachments = {
					colorTargets.colorAttachment(),
				},
				.depthAttachment = depthTarget.depthAttachment(),
			});

		renderPass.encoder.SetPipeline(*pipelineCache.load(
			specialize_render_pipeline(parameters)));
		renderPass.encoder.SetBindGroup(0, renderBindGroup);

		// Not instanced, because GPUs run millions of tiny instances poorly.
		// The draw args hold 6 vertices per surviving splat and one instance.
		renderPass.encoder.DrawIndirect(static_cast<wgpu::Buffer>(drawArgs), 0);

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
		"engine://shaders/gaussian_splatting/write_indirect_args.wgsl");
	shader_source::load(mainRegistry,
		"engine://shaders/gaussian_splatting/render.wgsl");

	OP_ADD_SYSTEM(Render, Extract, extract::clear<GaussianSplattingParameters>);
	OP_ADD_SYSTEM(Render, Extract,
		extract::copy<GaussianSplattingParameters>);

	OP_ADD_SYSTEM(Render, Prepare, prepare_parameters_buffers);
	OP_ADD_SYSTEM(Render, Prepare, prepare_project_buffers);
	OP_ADD_SYSTEM(Render, Prepare, prepare_bind_groups);

	OP_ADD_SYSTEM(Render, Draw, draw);
}

} // namespace engine