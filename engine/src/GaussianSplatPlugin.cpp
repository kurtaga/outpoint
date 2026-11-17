#include "engine/GaussianSplatPlugin.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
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
	// "maxSphericalHarmonicsDegree" is not passed in the uniform,
	// bur rather utilized in override constants at shader compile-time.
	float _pad0[3] = { 0.0f, 0.0f, 0.0f };
};
static_assert(sizeof(GaussianSplatSettingsGpu) % 16 == 0);

struct GaussianSplatViewBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = type::label<GaussianSplatViewBindGroup>(),
		.entries = {
			ViewBindGroupEntry::LAYOUT,
			graphics::layout_entry::uniform(2, wgpu::ShaderStage::Compute,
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

struct SphericalHarmonicsBuffer
{
	wgpu::Buffer buffer;
	std::uint32_t degree = 0;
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
		},
	};

	std::uint32_t currentCapacity = 0;
	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
};

#if defined OP_ENABLE_TRACY
void count_visible_gaussians(entt::registry& registry)
{
	for (auto [groupEntity, visible] :
		registry.view<VisibleEntities>().each())
	{
		std::uint32_t total = 0;
		for (const entt::entity visibleEntity :
			visible[entt::type_hash<GaussianSplat>::value()])
		{
			total += registry.get<GaussianSplat>(visibleEntity).count;
		}

		registry.emplace_or_replace<VisibleGaussianCount>(groupEntity, total);
	}
}

void tracy_plot_visible_gaussians(entt::registry& registry)
{
	std::int64_t totalGaussians = 0;
	for (auto [groupEntity, count] :
		registry.view<VisibleGaussianCount>().each())
	{
		totalGaussians += count.value;
	}

	TracyPlot("Visible gaussians", totalGaussians);
}
#endif // OP_ENABLE_TRACY

void upload_spherical_harmonics(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();

	for (auto [entity, harmonics] :
		registry.view<SphericalHarmonics>().each())
	{
		if (harmonics.packedDirectionalCoefficients.empty())
		{
			continue;
		}

		wgpu::Buffer buffer = device.createBuffer(wgpu::BufferDescriptor{
			.label = "spherical_harmonics",
			.usage = wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopyDst,
			.size = harmonics.packedDirectionalCoefficients.size() *
				sizeof(std::uint32_t),
		});

		device.writeBuffer(buffer, 0, std::as_bytes(
			std::span{ harmonics.packedDirectionalCoefficients }));

		registry.emplace_or_replace<SphericalHarmonicsBuffer>(entity,
			std::move(buffer), harmonics.degree);
	}

	registry.clear<SphericalHarmonics>();
}

void upload_gaussians(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();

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

		registry.emplace_or_replace<GaussiansBuffer>(entity, std::move(buffer),
			static_cast<std::uint32_t>(gaussians.data.size()));
	}

	registry.clear<Gaussians>();
}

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
							.binding = 2,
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

// std::nullopt means the Gaussian Splat genuinely has no
// spherical harmonics and a value means it does.
// 0 means spherical harmonics are present but,
// but GaussianSplatSettings::maxSphericalHarmonicsDegree is set to 0.
// This distinction is important as GaussianSplatBindGroup has 2 layouts,
// one for when spherical harmonics genuinely are/aren't present.
graphics::ComputePipelineKeyDescriptor specialize_project_pipeline(
	const std::optional<std::uint32_t> degree)
{
	const bool hasSphericalHarmonics = degree.has_value();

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
			.uri = "engine://shaders/gaussian_splat/project.wgsl",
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
				.value = SPLAT_CUTOFF,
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
			.value = static_cast<double>(*degree),
		});
	}

	return descriptor;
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
		.depthStencilState = wgpu::DepthStencilState{
			.format = ViewDepthTarget::FORMAT,
			.depthWriteEnabled = false,
			.depthCompare = ViewDepthTarget::COMPARE
		}
	};
}

void draw_splats(entt::registry& registry)
{
	auto& encoder = registry.ctx().get<graphics::CommandEncoder>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	for (auto [entity, settings, viewBindGroup, splatsBindGroup,
		renderBindGroup, splats, drawArgs, sort, visibleEntities,
		colorTargets, depthTarget] :
		registry.view<GaussianSplatSettings, GaussianSplatViewBindGroup,
			SplatsBindGroup, RenderBindGroup, graphics::UninitBuffer<SplatGpu>,
			graphics::ValueBuffer<graphics::DrawIndirectArgs>,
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

			// nullopt when the asset has no SH buffer (plain variant); otherwise
			// the asset's degree clamped by the view's setting, mirroring the
			// bind group so the pipeline layout matches.
			const auto* sphericalHarmonics =
				registry.try_get<SphericalHarmonicsBuffer>(visibleEntity);
			const std::optional<std::uint32_t> effectiveDegree = sphericalHarmonics
				? std::optional(std::min(sphericalHarmonics->degree,
					settings.maxSphericalHarmonicsDegree))
				: std::nullopt;

			projectPass.encoder.SetPipeline(*pipelineCache.load(
				specialize_project_pipeline(effectiveDegree)));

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

		encoder.copyBuffer(static_cast<wgpu::Buffer>(drawArgs),
			offsetof(graphics::DrawIndirectArgs, instanceCount),
			static_cast<wgpu::Buffer>(sort.elementCount), 0,
			sizeof(std::uint32_t));

		// TODO: 16-bit depth keys in project.wgsl
		// would turn this into 4 passes.
		radix::sort(encoder, pipelineCache, sort, /*bitCount=*/32);

		graphics::RenderPass renderPass =
			encoder.beginRenderPass({
				.label = "gaussian_splat_render",
				.colorAttachments = {
					colorTargets.colorAttachment(),
				},
				.depthAttachment = wgpu::RenderPassDepthStencilAttachment{
					.view = depthTarget.cachedTexture.view,
					// Unused (read-only), but the default is NaN, which the
					// browser's WebGPU bindings reject.
					.depthClearValue = ViewDepthTarget::CLEAR_VALUE,
					.depthReadOnly = true
				}
			});

		renderPass.encoder.SetPipeline(*pipelineCache.load(
			specialize_render_pipeline(registry)));
		renderPass.encoder.SetBindGroup(0, renderBindGroup);

		renderPass.encoder.DrawIndirect(static_cast<wgpu::Buffer>(drawArgs),
			/*indirectOffset=*/0);

		renderPass.encoder.End();
	}
}

graphics::RenderPipelineKeyDescriptor specialize_stochastic_depth_pipeline()
{
	const graphics::ShaderModuleKey shaderModule{
		.uri = "engine://shaders/gaussian_splat/stochastic_depth.wgsl" };

	return graphics::RenderPipelineKeyDescriptor{
		.label = "gaussian_splat_stochastic_depth",
		.layout = { RenderBindGroup::LAYOUT },
		.vertex = {
			.shader = shaderModule,
			.entryPoint = "vertex",
		},
		.fragment = graphics::FragmentState{
			.shader = shaderModule,
			.entryPoint = "fragment",
			.constants = {
				wgpu::ConstantEntry{
					.key = "SPLAT_CUTOFF",
					.value = SPLAT_CUTOFF,
				},
			},
		},
		.depthStencilState = wgpu::DepthStencilState{
			.format = ViewDepthTarget::FORMAT,
			.depthWriteEnabled = true,
			.depthCompare = ViewDepthTarget::COMPARE,
		},
	};
}

void draw_stochastic_depth(entt::registry& registry)
{
	auto& encoder = registry.ctx().get<graphics::CommandEncoder>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	for (auto [entity, renderBindGroup, splats, drawArgs, depthTarget] :
		registry.view<RenderBindGroup, graphics::UninitBuffer<SplatGpu>,
			graphics::ValueBuffer<graphics::DrawIndirectArgs>,
			ViewDepthTarget>().each())
	{
		if (splats.capacity() == 0)
		{
			continue;
		}

		graphics::RenderPass depthPass =
			encoder.beginRenderPass({
				.label = "gaussian_splat_stochastic_depth",
				.depthAttachment = wgpu::RenderPassDepthStencilAttachment{
					.view = depthTarget.cachedTexture.view,
					.depthLoadOp = wgpu::LoadOp::Load,
					.depthStoreOp = wgpu::StoreOp::Store,
					// Unused (Load), but the default is NaN, which the
					// browser's WebGPU bindings reject.
					.depthClearValue = ViewDepthTarget::CLEAR_VALUE,
				},
			});

		depthPass.encoder.SetPipeline(*pipelineCache.load(
			specialize_stochastic_depth_pipeline()));

		depthPass.encoder.SetBindGroup(0, renderBindGroup);

		depthPass.encoder.DrawIndirect(static_cast<wgpu::Buffer>(drawArgs),
			/*indirectOffset=*/0);

		depthPass.encoder.End();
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
	shader_source::load(mainRegistry,
		"engine://shaders/gaussian_splat/stochastic_depth.wgsl");

	// RadixSort owns its own shaders.
	radix::load_shader_sources(mainRegistry);

#if defined OP_ENABLE_TRACY
	OP_ADD_SYSTEM(Main, PostUpdate, count_visible_gaussians)
		.after<VisibilitySet>();
	OP_ADD_SYSTEM(Main, PostUpdate, tracy_plot_visible_gaussians)
		.after<VisibilitySet>();
#endif // OP_ENABLE_TRACY

	OP_ADD_SYSTEM(Render, Extract, extract::move<Gaussians>);
	OP_ADD_SYSTEM(Render, Extract, extract::move<SphericalHarmonics>);
	OP_ADD_SYSTEM(Render, Extract,
		extract::copy<GaussianSplatSettings>);

	OP_ADD_SYSTEM(Render, Prepare, upload_spherical_harmonics);
	OP_ADD_SYSTEM(Render, Prepare, upload_gaussians);
	OP_ADD_SYSTEM(Render, Prepare, create_gaussian_splat_bind_groups);
	OP_ADD_SYSTEM(Render, Prepare, prepare_buffers);
	OP_ADD_SYSTEM(Render, Prepare, prepare_bind_groups);

	OP_ADD_SYSTEM(Render, Draw, draw_splats);
	// Stochastic splat depth must not be seen by post processing (EDL would
	// shade it), it is only there for the depth readback (picking).
	OP_ADD_SYSTEM(Render, Draw, draw_stochastic_depth).after<PostProcessSet>();
}

} // namespace engine