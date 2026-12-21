#include "engine/GaussianSplattingPlugin.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <unordered_set>
#include <vector>

#include <tracy/Tracy.hpp>

#include "core/Assets.hpp"
#include "engine/Engine.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/GaussianCloudPlugin.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/ObjectPlugin.hpp"
#include "engine/RadixSortPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/ViewPlugin.hpp"
#include "engine/VisibilityPlugin.hpp"
#include "graphics/BindGroup.hpp"
#include "graphics/Device.hpp"
#include "graphics/IndirectArgs.hpp"
#include "graphics/PipelineCache.hpp"
#include "graphics/UninitBuffer.hpp"
#include "graphics/ValueBuffer.hpp"

namespace engine
{

namespace // anonymous
{

// Tunable.
constexpr std::uint32_t PROJECT_WORKGROUP_SIZE_X = 256u;
constexpr float SPLAT_MAX_SIGMA_PIXELS = 1024.0f;
constexpr float SPLAT_DILATION = 0.3f;

struct GaussianSplattingParametersGpu
{
	float splatScale = 1.0f;
	// "splatCutoffSigmas" and "maxSphericalHarmonicsDegree" are not passed in
	// the uniform, but rather set as override constants at shader compile-time.
	float _pad0[3] = {0.0f, 0.0f, 0.0f};
};
static_assert(sizeof(GaussianSplattingParametersGpu) % 16 == 0);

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

const graphics::BindGroupLayoutDescriptor
	GAUSSIAN_SPLATTING_VIEW_PROJECT_LAYOUT = {
		.label = "gaussian_splatting_view_project",
		.entries =
			{
				graphics::layout_entry::uniform(
					0, wgpu::ShaderStage::Compute, sizeof(ViewGpu)),
				graphics::layout_entry::uniform(1, wgpu::ShaderStage::Compute,
					sizeof(GaussianSplattingParametersGpu)),
				graphics::layout_entry::storage(2, wgpu::ShaderStage::Compute),
				graphics::layout_entry::storage(3, wgpu::ShaderStage::Compute),
				graphics::layout_entry::storage(4, wgpu::ShaderStage::Compute),
			},
};

const graphics::BindGroupLayoutDescriptor
	GAUSSIAN_SPLATTING_VIEW_WRITE_INDIRECT_ARGS_LAYOUT = {
		.label = "gaussian_splatting_view_write_indirect_args",
		.entries =
			{
				graphics::layout_entry::storage(0, wgpu::ShaderStage::Compute,
					/*isReadOnly=*/true),
				graphics::layout_entry::storage(1, wgpu::ShaderStage::Compute),
			},
};

const graphics::BindGroupLayoutDescriptor
	GAUSSIAN_SPLATTING_VIEW_RASTERIZE_LAYOUT = {
		.label = "gaussian_splatting_view_rasterize",
		.entries =
			{
				graphics::layout_entry::storage(0, wgpu::ShaderStage::Vertex,
					/*isReadOnly=*/true),
				graphics::layout_entry::storage(1, wgpu::ShaderStage::Vertex,
					/*isReadOnly=*/true),
			},
};

struct GaussianSplattingViewBindGroups
{
	graphics::BindGroup project;
	graphics::BindGroup writeIndirectArgs;
	graphics::BindGroup rasterize;
};

const graphics::BindGroupLayoutDescriptor
	GAUSSIAN_SPLATTING_CLOUD_PROJECT_LAYOUT = {
		.label = "gaussian_splatting_cloud_project",
		.entries =
			{
				graphics::layout_entry::storage(0, wgpu::ShaderStage::Compute,
					/*isReadOnly=*/true),
			},
};

const graphics::BindGroupLayoutDescriptor
	GAUSSIAN_SPLATTING_CLOUD_PROJECT_SPHERICAL_HARMONICS_LAYOUT = {
		.label = "gaussian_splatting_cloud_project_spherical_harmonics",
		.entries =
			{
				graphics::layout_entry::storage(0, wgpu::ShaderStage::Compute,
					/*isReadOnly=*/true),
				graphics::layout_entry::storage(1, wgpu::ShaderStage::Compute,
					/*isReadOnly=*/true),
			},
};

struct GaussianSplattingCloudBindGroups
{
	graphics::BindGroup project;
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
				.label = "gaussian_splatting_parameters",
			});

		valueBuffer.set(GaussianSplattingParametersGpu{
			.splatScale = parameters.splatScale,
		});
		valueBuffer.flush(device);
	}
}

std::uint32_t count_visible_gaussians(
	entt::registry& registry, ViewVisibleEntities& visibleEntities)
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
		// The most splats this view can write this frame.
		const std::uint32_t visibleGaussianCount =
			count_visible_gaussians(registry, visibleEntities);

		if (visibleGaussianCount == 0)
		{
			continue;
		}

		auto& splats =
			registry.get_or_emplace<graphics::UninitBuffer<SplatGpu>>(entity,
				graphics::UninitBufferDescriptor{
					.label = "gaussian_splatting_splats",
				});
		splats.reserve(device, visibleGaussianCount);

		// Draw clears the splat count each frame,
		// then project.wgsl counts the splats.
		auto& splatCount =
			registry.get_or_emplace<graphics::UninitBuffer<SplatCountGpu>>(
				entity,
				graphics::UninitBufferDescriptor{
					.label = "gaussian_splatting_splat_count",
					.usage = wgpu::BufferUsage::Storage |
						wgpu::BufferUsage::CopySrc | wgpu::BufferUsage::CopyDst,
				});
		splatCount.reserve(device, 1);

		// Written only by write_indirect_args.wgsl.
		auto& drawArgs = registry.get_or_emplace<
			graphics::UninitBuffer<graphics::DrawIndirectArgsGpu>>(entity,
			graphics::UninitBufferDescriptor{
				.label = "gaussian_splatting_draw_args",
				.usage =
					wgpu::BufferUsage::Storage | wgpu::BufferUsage::Indirect,
			});
		drawArgs.reserve(device, 1);

		radix::prepare(device, registry.ctx().get<graphics::PipelineCache>(),
			registry.get_or_emplace<RadixSortResources>(entity),
			splats.capacity());
	}
}

void prepare_bind_groups(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	for (auto [entity, view, parameters, splats, splatCount, drawArgs, sort] :
		registry
			.view<graphics::ValueBuffer<ViewGpu>,
				graphics::ValueBuffer<GaussianSplattingParametersGpu>,
				graphics::UninitBuffer<SplatGpu>,
				graphics::UninitBuffer<SplatCountGpu>,
				graphics::UninitBuffer<graphics::DrawIndirectArgsGpu>,
				RadixSortResources>()
			.each())
	{
		auto& viewBindGroups =
			registry.get_or_emplace<GaussianSplattingViewBindGroups>(entity);

		viewBindGroups.project.build(device, pipelineCache,
			GAUSSIAN_SPLATTING_VIEW_PROJECT_LAYOUT,
			{
				{0, view.buffer()},
				{1, parameters.buffer()},
				{2, splats.buffer()},
				{3, splatCount.buffer()},
				{4, sort.keys.buffer()},
			});

		viewBindGroups.writeIndirectArgs.build(device, pipelineCache,
			GAUSSIAN_SPLATTING_VIEW_WRITE_INDIRECT_ARGS_LAYOUT,
			{
				{0, splatCount.buffer()},
				{1, drawArgs.buffer()},
			});

		viewBindGroups.rasterize.build(device, pipelineCache,
			GAUSSIAN_SPLATTING_VIEW_RASTERIZE_LAYOUT,
			{
				{0, splats.buffer()},
				{1, sort.values.buffer()},
			});
	}

	for (auto [entity, gaussians] : registry.view<GaussiansBuffer>().each())
	{
		auto& cloudBindGroups =
			registry.get_or_emplace<GaussianSplattingCloudBindGroups>(entity);

		if (const auto* sphericalHarmonics =
				registry.try_get<SphericalHarmonicsBuffer>(entity))
		{
			cloudBindGroups.project.build(device, pipelineCache,
				GAUSSIAN_SPLATTING_CLOUD_PROJECT_SPHERICAL_HARMONICS_LAYOUT,
				{
					{0, gaussians.buffer},
					{1, sphericalHarmonics->buffer},
				});
		}
		else
		{
			cloudBindGroups.project.build(device, pipelineCache,
				GAUSSIAN_SPLATTING_CLOUD_PROJECT_LAYOUT,
				{
					{0, gaussians.buffer},
				});
		}
	}
}

// nullptr means the Gaussian cloud genuinely has no spherical harmonics.
// This distinction is important as the cloud bind group has 2 layouts,
// one for when spherical harmonics genuinely are/aren't present.
graphics::ComputePipelineKeyDescriptor specialize_project_pipeline(
	const SphericalHarmonicsBuffer* sphericalHarmonics,
	const GaussianSplattingParameters& parameters)
{
	const bool hasSphericalHarmonics = sphericalHarmonics != nullptr;

	graphics::ComputePipelineKeyDescriptor descriptor{
		.label = "gaussian_splatting_project",
		.layout =
			{
				GAUSSIAN_SPLATTING_VIEW_PROJECT_LAYOUT,
				OBJECT_SINGLE_LAYOUT,
				hasSphericalHarmonics
					? GAUSSIAN_SPLATTING_CLOUD_PROJECT_SPHERICAL_HARMONICS_LAYOUT
					: GAUSSIAN_SPLATTING_CLOUD_PROJECT_LAYOUT,
			},
		.shader =
			graphics::ShaderModuleKey{
				.uri = "engine://shaders/gaussian_splatting/project.wgsl",
				.defines = hasSphericalHarmonics
					? std::unordered_set<std::string>{"HAS_SPHERICAL_HARMONICS"}
					: std::unordered_set<std::string>{},
			},
		.entryPoint = "project",
		.constants =
			{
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
		.layout = {GAUSSIAN_SPLATTING_VIEW_WRITE_INDIRECT_ARGS_LAYOUT},
		.shader =
			graphics::ShaderModuleKey{
				.uri = "engine://shaders/gaussian_splatting/"
					   "write_indirect_args.wgsl",
			},
		.entryPoint = "writeIndirectArgs",
	};
}

graphics::RenderPipelineKeyDescriptor specialize_rasterize_pipeline(
	const GaussianSplattingParameters& parameters)
{
	const graphics::ShaderModuleKey shaderModule{
		.uri = "engine://shaders/gaussian_splatting/rasterize.wgsl",
	};

	return graphics::RenderPipelineKeyDescriptor{
		.label = "gaussian_splatting_rasterize",
		.layout = {GAUSSIAN_SPLATTING_VIEW_RASTERIZE_LAYOUT},
		.vertex =
			{
				.shader = shaderModule,
				.entryPoint = "vertex",
			},
		.fragment =
			graphics::FragmentState{
				.shader = shaderModule,
				.entryPoint = "fragment",
				.colorTargets =
					{
						graphics::ColorTargetState{
							.format = ViewColorTargets::FORMAT,
							.blend =
								wgpu::BlendState{
									.color =
										{
											.operation =
												wgpu::BlendOperation::Add,
											.srcFactor = wgpu::BlendFactor::One,
											.dstFactor = wgpu::BlendFactor::
												OneMinusSrcAlpha,
										},
									.alpha =
										{
											.operation =
												wgpu::BlendOperation::Add,
											.srcFactor = wgpu::BlendFactor::One,
											.dstFactor = wgpu::BlendFactor::
												OneMinusSrcAlpha,
										},
								},
						},
					},
				.constants =
					{
						wgpu::ConstantEntry{
							.key = "SPLAT_CUTOFF_SIGMAS",
							.value = parameters.splatCutoffSigmas,
						},
					},
			},
		.depthStencilState =
			wgpu::DepthStencilState{
				.format = ViewDepthTarget::FORMAT,
				.depthWriteEnabled = true,
				.depthCompare = wgpu::CompareFunction::GreaterEqual,
			},
	};
}

void draw(entt::registry& registry)
{
	auto& encoder = registry.ctx().get<graphics::CommandEncoder>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();
	const auto& objectBindGroups = registry.ctx().get<ObjectBindGroups>();

	for (auto [entity, parameters, viewBindGroups, splatCount, drawArgs, sort,
			 visibleEntities, colorTargets, depthTarget] : registry
			 .view<GaussianSplattingParameters, GaussianSplattingViewBindGroups,
				 graphics::UninitBuffer<SplatCountGpu>,
				 graphics::UninitBuffer<graphics::DrawIndirectArgsGpu>,
				 RadixSortResources, ViewVisibleEntities, ViewColorTargets,
				 ViewDepthTarget>()
			 .each())
	{
		encoder.clearBuffer(splatCount.buffer(), 0, sizeof(SplatCountGpu));

		graphics::ComputePass projectPass = encoder.beginComputePass({
			.label = "gaussian_splatting_project",
		});

		projectPass.encoder.SetBindGroup(0, viewBindGroups.project);

		for (const entt::entity visibleEntity :
			visibleEntities[entt::type_hash<GaussianCloud>::value()])
		{
			const auto* gaussians =
				registry.try_get<GaussiansBuffer>(visibleEntity);
			const auto* objectIndex =
				registry.try_get<ObjectIndex>(visibleEntity);
			const auto* cloudBindGroups =
				registry.try_get<GaussianSplattingCloudBindGroups>(
					visibleEntity);
			if (!gaussians || !objectIndex || !cloudBindGroups)
			{
				continue;
			}

			const auto* sphericalHarmonics =
				registry.try_get<SphericalHarmonicsBuffer>(visibleEntity);

			projectPass.encoder.SetPipeline(*pipelineCache.load(
				specialize_project_pipeline(sphericalHarmonics, parameters)));

			const std::uint32_t objectOffset = objectIndex->offset();
			projectPass.encoder.SetBindGroup(
				1, objectBindGroups.single, 1, &objectOffset);
			projectPass.encoder.SetBindGroup(2, cloudBindGroups->project);

			const std::uint32_t workgroups =
				(gaussians->count + PROJECT_WORKGROUP_SIZE_X - 1) /
				PROJECT_WORKGROUP_SIZE_X;
			projectPass.encoder.DispatchWorkgroups(workgroups, 1, 1);
		}

		// Write to indirect draw args to call
		// rasterize's draw call indirectly.
		projectPass.encoder.SetPipeline(
			*pipelineCache.load(specialize_write_indirect_args_pipeline()));
		projectPass.encoder.SetBindGroup(0, viewBindGroups.writeIndirectArgs);
		projectPass.encoder.DispatchWorkgroups(1, 1, 1);

		projectPass.encoder.End();

		// TODO: think about indirectly dispatching sort as well.
		// TODO: 16-bit keys in project.wgsl would turn this into 4 passes.
		radix::copy_key_count(
			encoder, sort, splatCount.buffer(), offsetof(SplatCountGpu, count));

		radix::sort(encoder, pipelineCache, sort);

		graphics::RenderPass rasterizePass = encoder.beginRenderPass({
			.label = "gaussian_splatting_rasterize",
			.colorAttachments =
				{
					colorTargets.colorAttachment(),
				},
			.depthAttachment = depthTarget.depthAttachment(),
		});

		rasterizePass.encoder.SetPipeline(
			*pipelineCache.load(specialize_rasterize_pipeline(parameters)));
		rasterizePass.encoder.SetBindGroup(0, viewBindGroups.rasterize);

		rasterizePass.encoder.DrawIndirect(drawArgs.buffer(), 0);

		rasterizePass.encoder.End();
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
	shader_source::load(
		mainRegistry, "engine://shaders/gaussian_splatting/project.wgsl");
	shader_source::load(mainRegistry,
		"engine://shaders/gaussian_splatting/write_indirect_args.wgsl");
	shader_source::load(
		mainRegistry, "engine://shaders/gaussian_splatting/rasterize.wgsl");

	OP_ADD_SYSTEM(Render, Extract, extract::clear<GaussianSplattingParameters>);
	OP_ADD_SYSTEM(Render, Extract, extract::copy<GaussianSplattingParameters>);

	OP_ADD_SYSTEM(Render, Prepare, prepare_parameters_buffers);
	OP_ADD_SYSTEM(Render, Prepare, prepare_project_buffers);
	OP_ADD_SYSTEM(Render, Prepare, prepare_bind_groups);

	OP_ADD_SYSTEM(Render, Draw, draw);
}

} // namespace engine
