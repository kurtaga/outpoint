#include "engine/DepthPickingPlugin.hpp"

#include <array>
#include <cstring>
#include <optional>
#include <span>

#include "core/Log.hpp"
#include "graphics/PipelineCache.hpp"
#include "graphics/Readbacks.hpp"
#include "graphics/ValueBuffer.hpp"
#include "graphics/ShaderSourcePreprocessor.hpp"
#include "engine/Engine.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/PickingPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/ViewPlugin.hpp"

namespace engine
{

namespace // anonymous
{

struct PickDepthParamsGpu
{
	glm::uvec2 pixel{ 0 };
	std::uint32_t kernelSize = 0u;
	float _pad0 = 0;
};
static_assert(sizeof(PickDepthParamsGpu) % 16 == 0);

struct PickDepthBuffer
{
	std::uint32_t currentKernelSampleCount = 0;
	wgpu::Buffer depths;
};

struct PickDepthBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = "pick_depth",
		.entries = {
			graphics::layout_entry::texture(0, wgpu::ShaderStage::Compute,
				wgpu::TextureSampleType::Depth),
			graphics::layout_entry::uniform(1, wgpu::ShaderStage::Compute,
				sizeof(PickDepthParamsGpu)),
			graphics::layout_entry::storage(2, wgpu::ShaderStage::Compute),
		}
	};


	std::size_t currentCachedTextureId = 0;
	// TODO: would be nice if we have ids for buffers.
	std::uint32_t currentKernelSampleCount = 0;
	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
};

// NOTE: PickDepthHit is a few frames old due to readback,
// however we compute t based on this frame's ray origin.
void pick_depth_target(entt::registry& registry)
{
	for (auto [entity, pickDepthHit, pickPosition, pickRay] :
		registry.view<PickDepthHit, PickPosition, PickRay>().each())
	{
		registry.get_or_emplace<PickHits>(entity).hits.emplace_back(PickHit{
			.kind = type::id<ViewDepthTarget>(),
			.entity = entt::null, // the depth buffer records no identity
			.t = glm::length(pickDepthHit.point - pickRay.ray.origin),
			.point = pickDepthHit.point,
		});
	}
}

glm::uvec2 to_pixel(const PickPosition& position)
{
	return glm::uvec2{ static_cast<std::uint32_t>(position.x),
		static_cast<std::uint32_t>(position.y) };
}

void prepare_buffers(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();

	for (auto [entity, view, depthTarget, settings, pickPosition] :
		registry.view<View, ViewDepthTarget, PickDepthSettings,
		PickPosition>().each())
	{
		auto& paramsBuffer =
			registry.get_or_emplace<graphics::ValueBuffer<PickDepthParamsGpu>>(
				entity,
				graphics::ValueBufferDescriptor{
					.label = "pick_depth_params"
				});

		paramsBuffer.set(PickDepthParamsGpu{
			.pixel = to_pixel(pickPosition),
			.kernelSize = settings.kernelSize(),
		});

		paramsBuffer.flush(device);

		const std::uint32_t kernelSampleCount =
			settings.kernelSize() * settings.kernelSize();
		auto& buffer = registry.get_or_emplace<PickDepthBuffer>(entity);
		if (!buffer.depths ||
			kernelSampleCount != buffer.currentKernelSampleCount)
		{
			buffer.depths = device.createBuffer({
				.label = "pick_depth",
				.usage = wgpu::BufferUsage::Storage |
					wgpu::BufferUsage::CopySrc,
				.size = kernelSampleCount * sizeof(float),
			});
			buffer.currentKernelSampleCount = kernelSampleCount;
		}
	}
}

void prepare_bind_groups(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	for (auto [entity, depthTarget, settings, paramsBuffer, buffer] :
		registry.view<ViewDepthTarget, PickDepthSettings,
			graphics::ValueBuffer<PickDepthParamsGpu>, PickDepthBuffer>()
				.each())
	{
		const std::uint32_t kernelSampleCount =
			settings.kernelSize() * settings.kernelSize();

		auto* existing = registry.try_get<PickDepthBindGroup>(entity);
		if (existing &&
			existing->currentCachedTextureId == depthTarget.cachedTexture.id &&
			existing->currentKernelSampleCount == kernelSampleCount)
		{
			// Depth texture exists and is unchanged, thus reuse bind group.
			continue;
		}

		registry.emplace_or_replace<PickDepthBindGroup>(entity,
			depthTarget.cachedTexture.id, kernelSampleCount,
			device.createBindGroup(graphics::BindGroupDescriptor{
				.label = type::label<PickDepthBindGroup>(),
				.layout = *pipelineCache.load(PickDepthBindGroup::LAYOUT),
				.entries = std::array{
					wgpu::BindGroupEntry{
						.binding = 0,
						.textureView = depthTarget.cachedTexture.view,
					},
					wgpu::BindGroupEntry{
						.binding = 1,
						.buffer = static_cast<wgpu::Buffer>(paramsBuffer),
						.offset = 0,
						.size = sizeof(PickDepthParamsGpu),
					},
					wgpu::BindGroupEntry{
						.binding = 2,
						.buffer = buffer.depths,
						.offset = 0,
						.size = kernelSampleCount * sizeof(float),
					},
				},
			}));
	}
}

graphics::ComputePipelineKeyDescriptor specialize_pick_depth_pipeline()
{
	return graphics::ComputePipelineKeyDescriptor{
		.label = "pick_depth",
		.layout = { PickDepthBindGroup::LAYOUT },
		.shader = graphics::ShaderModuleKey{
			.uri = "engine://shaders/picking/pick_depth.wgsl",
		},
		.entryPoint = "main",
	};
}

// The shader writes row major, so the index carries the offset.
glm::ivec2 sample_offset(std::size_t index, std::uint32_t kernelSize)
{
	const std::int32_t radius = static_cast<std::int32_t>(kernelSize / 2);

	return glm::ivec2{
		static_cast<std::int32_t>(index % kernelSize) - radius,
		static_cast<std::int32_t>(index / kernelSize) - radius,
	};
}

float sample_depth(std::span<const std::byte> data, std::size_t index)
{
	float reciprocalDepth = 0.0f;
	std::memcpy(&reciprocalDepth, data.data() + index * sizeof(float),
		sizeof(reciprocalDepth));

	return reciprocalDepth;
}

std::optional<std::size_t> nearest_sample(std::span<const std::byte> data,
	std::uint32_t kernelSize)
{
	const auto distanceSq = [kernelSize](std::size_t index)
	{
		const glm::ivec2 offset = sample_offset(index, kernelSize);

		return offset.x * offset.x + offset.y * offset.y;
	};

	std::optional<std::size_t> nearest;

	const std::size_t count = data.size() / sizeof(float);
	for (std::size_t index = 0; index < count; index++)
	{
		if (sample_depth(data, index) <= 0.0f)
		{
			continue; // the clear value: nothing drawn at this pixel
		}

		if (nearest && distanceSq(*nearest) <= distanceSq(index))
		{
			continue;
		}

		nearest = index;
	}

	return nearest;
}

glm::dvec3 unproject_pick_depth(const glm::uvec2& pixel, float reciprocalDepth,
	const math::Rectangle<std::uint32_t>& viewport,
	const glm::dmat4& clipToView, const glm::dmat4& viewToWorld)
{
	const glm::dvec2 ndc = picking::pixel_to_ndc(pixel, viewport);

	// View space first, rebased into world only at the end, so the ~6.4e6
	// metre magnitudes never meet the projection.
	const glm::dvec3 viewPosition = picking::ndc_to_view(
		glm::dvec3{ ndc, reciprocalDepth }, clipToView);

	return glm::dvec3{ viewToWorld * glm::dvec4{ viewPosition, 1.0 } };
}

void reverse_extract_pick_depth_hit(entt::registry& renderRegistry)
{
	entt::registry& mainRegistry = renderRegistry.ctx().get<MainRegistry>();

	mainRegistry.clear<PickDepthHit>();

	for (auto [renderEntity, pickDepthHit, mainEntity] :
		renderRegistry.view<PickDepthHit, MainEntity>().each())
	{
		if (!mainRegistry.valid(mainEntity))
		{
			continue; // camera went away
		}

		mainRegistry.emplace<PickDepthHit>(mainEntity, pickDepthHit);
	}
}

void dispatch_pick_depth(entt::registry& registry)
{
	auto& encoder = registry.ctx().get<graphics::CommandEncoder>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();
	auto& readbacks = registry.ctx().get<graphics::Readbacks>();

	for (auto [entity, view, settings, pickPosition, bindGroup, buffer] :
		registry.view<View, PickDepthSettings, PickPosition, PickDepthBindGroup,
			PickDepthBuffer>().each())
	{
		// Fixed now, because by the time the depth returns View describes a
		// different frame. The ndc cannot be, as it depends on which sample
		// of the kernel turns out to have anything drawn.
		const glm::uvec2 pixel = to_pixel(pickPosition);
		const math::Rectangle<std::uint32_t> viewport = view.pixelViewport;
		const std::uint32_t kernelSize = settings.kernelSize();

		const glm::dmat4 clipToView =
			glm::inverse(glm::dmat4{ view.viewToClip });

		glm::dmat4 viewToWorld{ glm::dmat3{ view.viewRotationToWorld } };
		viewToWorld[3] = glm::dvec4{ view.position, 1.0 };

		graphics::ComputePass pass = encoder.beginComputePass({
			.label = "pick_depth",
		});

		pass.encoder.SetPipeline(*pipelineCache.load(
			specialize_pick_depth_pipeline()));
		pass.encoder.SetBindGroup(0, bindGroup);

		const std::uint32_t workgroups = (settings.kernelSize() + 15) / 16;
		pass.encoder.DispatchWorkgroups(workgroups, workgroups, 1);

		pass.encoder.End();

		readbacks.request(encoder, buffer.depths, 0,
			buffer.currentKernelSampleCount * sizeof(float),
			[pixel, viewport, kernelSize, clipToView, viewToWorld, &registry,
				entity](std::span<const std::byte> data)
			{
				if (!registry.valid(entity))
				{
					return;
				}

				const std::optional<std::size_t> index =
					nearest_sample(data, kernelSize);

				if (!index)
				{
					registry.remove<PickDepthHit>(entity);
					return;
				}

				registry.emplace_or_replace<PickDepthHit>(entity,
					unproject_pick_depth(
						glm::uvec2{ glm::ivec2{ pixel } +
							sample_offset(*index, kernelSize) },
						sample_depth(data, *index), viewport, clipToView,
						viewToWorld));
			});
	}
}

} // anonymous namespace


void DepthPickingPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(DepthPickingPlugin, PickingPlugin);
	OP_REQUIRE_PLUGIN(DepthPickingPlugin, ViewPlugin);
}

void DepthPickingPlugin::build(Engine& engine)
{
	shader_source::load(engine.registry<Main>(),
		"engine://shaders/picking/pick_depth.wgsl");

	OP_ADD_SYSTEM(Main, PreUpdate, pick_depth_target).in<PickingSet>();

	OP_ADD_SYSTEM(Render, Extract, extract::copy<PickDepthSettings>);
	OP_ADD_SYSTEM(Render, Extract, reverse_extract_pick_depth_hit);
	OP_ADD_SYSTEM(Render, Prepare, prepare_buffers);
	OP_ADD_SYSTEM(Render, Prepare, prepare_bind_groups);
	OP_ADD_SYSTEM(Render, Draw, dispatch_pick_depth);
}

} // namespace engine