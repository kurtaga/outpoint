#include "engine/EdlPlugin.hpp"

#include <array>
#include <optional>

#include <entt/entt.hpp>
#include <webgpu/webgpu_cpp.h>

#include "engine/Engine.hpp"
#include "engine/Assets.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/CameraPlugin.hpp"
#include "engine/ViewPlugin.hpp"
#include "graphics/Device.hpp"
#include "graphics/SingleBuffer.hpp"
#include "graphics/GpuProfiler.hpp"
#include "graphics/PipelineCache.hpp"

namespace engine
{

namespace // anonymous
{

struct EdlUniform
{
	float strength = 100.0f;
	float radiusPixels = 1.0f;
	float _pad[2] = { 0.0f, 0.0f };
};
static_assert(sizeof(EdlUniform) % 16 == 0);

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
					.minBindingSize = sizeof(EdlUniform),
				},
			},
		},
	};

	wgpu::TextureView currentDepth;
	wgpu::BindGroup bindGroup;
};

graphics::RenderPipelineKeyDescriptor specialize_edl_pipeline(
	entt::registry& registry)
{
	const Asset<graphics::ShaderModuleKey> shader =
		registry.ctx().get<Assets<ShaderModuleKeyLoader>>()
			.loadPersistent("assets/shaders/post_process/edl.wgsl");

	return graphics::RenderPipelineKeyDescriptor{
		.label = "edl",
		.layout = { EdlBindGroup::LAYOUT, ViewBindGroup::LAYOUT },
		.vertexShader = *shader,
		.vertexEntryPoint = "vertex",
		.fragmentShader = *shader,
		.fragmentEntryPoint = "fragment",
		.colorTargetStates = {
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
	};
}

void extract_edl(entt::registry& render)
{
	entt::registry& main = render.ctx().get<MainRegistry>();

	for (auto [mainEntity, edl, renderEntity] :
		main.view<Edl, RenderEntity>().each())
	{
		render.emplace_or_replace<Edl>(renderEntity, edl);
	}
}

void prepare_edl(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	for (auto [entity, edl, depth] :
		registry.view<Edl, ViewDepthTarget>().each())
	{
		auto& params =
			registry.get_or_emplace<graphics::SingleBuffer<EdlUniform>>(
				entity, device,
				wgpu::BufferUsage::Uniform | wgpu::BufferUsage::CopyDst);
		params.set(EdlUniform{
			.strength = edl.strength,
			.radiusPixels = edl.radiusPixels,
		});
		params.flush();

		if (auto* existing = registry.try_get<EdlBindGroup>(entity);
			existing && existing->currentDepth.Get() == depth.view.Get())
		{
			continue; // depth source unchanged, reuse bind group
		}

		registry.emplace_or_replace<EdlBindGroup>(entity, depth.view,
			device.createBindGroup(graphics::BindGroupDescriptor{
				.label = "edl",
				.layout = *pipelineCache.load(EdlBindGroup::LAYOUT),
				.entries = std::array{
					wgpu::BindGroupEntry{
						.binding = 0,
						.textureView = depth.view,
					},
					wgpu::BindGroupEntry{
						.binding = 1,
						.buffer = static_cast<wgpu::Buffer>(params),
						.offset = 0,
						.size = params.size(),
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

	for (auto [entity, color, edlBindGroup, viewBindGroup] :
		registry.view<ViewColorTargets, EdlBindGroup, ViewBindGroup>().each())
	{
		wgpu::RenderPassEncoder pass = encoder.beginRenderPass({
			.label = "edl",
			.colorAttachments = {
				wgpu::RenderPassColorAttachment{
					.view = color.current(),
					.loadOp = wgpu::LoadOp::Load, // not clear
					.storeOp = wgpu::StoreOp::Store,
				},
			},
			.timestampWrites = profiler ?
				profiler->trackPass("edl") :
				std::nullopt,
		});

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
	engine.addSystem<Render, Prepare>(prepare_edl);

	engine.addSystem<Render, Draw>(post_process_edl);
}

} // namespace engine