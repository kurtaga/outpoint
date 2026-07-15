#include "engine/EdlPlugin.hpp"

#include <array>
#include <optional>

#include <entt/entt.hpp>
#include <webgpu/webgpu_cpp.h>

#include "engine/Engine.hpp"
#include "core/Assets.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/CameraPlugin.hpp"
#include "engine/ViewPlugin.hpp"
#include "graphics/Device.hpp"
#include "graphics/ValueBuffer.hpp"
#include "graphics/GpuProfiler.hpp"
#include "graphics/PipelineCache.hpp"

namespace engine
{

namespace // anonymous
{

struct EdlGpu
{
	float strength = 100.0f;
	float radiusPixels = 1.0f;
	float _pad[2] = { 0.0f, 0.0f };
};
static_assert(sizeof(EdlGpu) % 16 == 0);

struct EdlBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = "edl",
		.entries = {
			wgpu::BindGroupLayoutEntry{
				.binding = 0,
				.visibility = wgpu::ShaderStage::Fragment,
				.texture = wgpu::TextureBindingLayout{
					.sampleType = wgpu::TextureSampleType::Depth,
					.viewDimension = wgpu::TextureViewDimension::e2D,
				},
			},
			wgpu::BindGroupLayoutEntry{
				.binding = 1,
				.visibility = wgpu::ShaderStage::Fragment,
				.buffer = wgpu::BufferBindingLayout{
					.type = wgpu::BufferBindingType::Uniform,
					.minBindingSize = sizeof(EdlGpu),
				},
			},
		},
	};

	size_t currentCachedTextureId = 0;
	wgpu::BindGroup bindGroup;
};

graphics::RenderPipelineKeyDescriptor specialize_edl_pipeline(
	entt::registry& registry)
{
	const graphics::ShaderModuleKey shader{
		.shader = registry.ctx().get<core::Assets<graphics::ShaderLoader>>()
			.loadPersistent("engine://shaders/post_process/edl.wgsl") };

	return graphics::RenderPipelineKeyDescriptor{
		.label = "edl",
		.layout = { EdlBindGroup::LAYOUT, ViewBindGroup::LAYOUT },
		.vertex = {
			.shader = shader,
			.entryPoint = "vertex",
		},
		.fragment = graphics::FragmentState{
			.shader = shader,
			.entryPoint = "fragment",
			.colorTargets = {
				graphics::ColorTargetState{
					.format = ViewColorTargets::FORMAT,
					.blend = wgpu::BlendState{
						.color = {
							.operation = wgpu::BlendOperation::Add,
							.srcFactor = wgpu::BlendFactor::Dst,
							.dstFactor = wgpu::BlendFactor::Zero,
						},
						.alpha = {
							.operation = wgpu::BlendOperation::Add,
							.srcFactor = wgpu::BlendFactor::Zero,
							.dstFactor = wgpu::BlendFactor::One,
						},
					},
				},
			},
		},
	};
}

void extract_edl(entt::registry& renderRegistry)
{
	entt::registry& main = renderRegistry.ctx().get<MainRegistry>();

	for (auto [mainEntity, edl, renderEntity] :
		main.view<Edl, RenderEntity>().each())
	{
		renderRegistry.emplace_or_replace<Edl>(renderEntity, edl);
	}
}

void prepare_edl_buffers(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();

	for (auto [entity, edl] : registry.view<Edl>().each())
	{
		auto& valueBufer =
			registry.get_or_emplace<graphics::ValueBuffer<EdlGpu>>(
				entity, graphics::ValueBufferDescriptor{ .label = "edl" });

		valueBufer.set(EdlGpu{
			.strength = edl.strength,
			.radiusPixels = edl.radiusPixels,
		});
		
		valueBufer.flush(device);
	}
}

void prepare_edl_bind_groups(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	for (auto [entity, valueBufer, depth] :
		registry.view<graphics::ValueBuffer<EdlGpu>, ViewDepthTarget>().each())
	{
		auto* existing = registry.try_get<EdlBindGroup>(entity);
		if (existing &&
			existing->currentCachedTextureId == depth.cachedTexture.id)
		{
			// Depth texture exists and is unchanged, thus reuse bind group.
			continue;
		}

		registry.emplace_or_replace<EdlBindGroup>(entity,
			depth.cachedTexture.id,
			device.createBindGroup(graphics::BindGroupDescriptor{
				.label = type::label<EdlBindGroup>(),
				.layout = *pipelineCache.load(EdlBindGroup::LAYOUT),
				.entries = std::array{
					wgpu::BindGroupEntry{
						.binding = 0,
						.textureView = depth.cachedTexture.view,
					},
					wgpu::BindGroupEntry{
						.binding = 1,
						.buffer = static_cast<wgpu::Buffer>(valueBufer),
						.offset = 0,
						.size = sizeof(EdlGpu),
					},
				},
			}));
	}
}

void post_process_edl(entt::registry& registry)
{
	auto& encoder = registry.ctx().get<DrawContext>().encoder;
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	auto* profiler = registry.ctx().find<graphics::GpuProfiler>();

	for (auto [entity, colorTargets, edlBindGroup, viewBindGroup] :
		registry.view<ViewColorTargets, EdlBindGroup, ViewBindGroup>().each())
	{
		wgpu::RenderPassEncoder pass = encoder.beginRenderPass({
			.label = "edl",
			.colorAttachments = {
				wgpu::RenderPassColorAttachment{
					.view = colorTargets.current().view,
					.loadOp = wgpu::LoadOp::Load, // not clear
					.storeOp = wgpu::StoreOp::Store,
				},
			},
			.timestampWrites = profiler ?
				profiler->trackPass("edl") :
				std::nullopt,
		});

		// TODO: can be stored, not specialized each frame.
		const wgpu::RenderPipeline pipeline =
			*pipelineCache.load(specialize_edl_pipeline(registry));

		pass.SetPipeline(pipeline);

		pass.SetBindGroup(0, edlBindGroup.bindGroup);

		pass.SetBindGroup(1, viewBindGroup);

		pass.Draw(3);

		pass.End();
	}
}

} // anonymous namespace

void EdlPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(EdlPlugin, CameraPlugin);
	OP_REQUIRE_PLUGIN(EdlPlugin, ViewPlugin);
}

void EdlPlugin::build(Engine& engine)
{
	engine.addSystem<Render, Extract>(extract_edl);
	engine.addSystem<Render, Prepare>(prepare_edl_buffers);
	engine.addSystem<Render, Prepare>(prepare_edl_bind_groups);

	engine.addSystem<Render, Draw>(post_process_edl);
}

} // namespace engine