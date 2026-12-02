#include "engine/EdlPlugin.hpp"

#include <array>
#include <optional>

#include <entt/entt.hpp>
#include <webgpu/webgpu_cpp.h>

#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/ViewPlugin.hpp"
#include "engine/CameraPlugin.hpp"
#include "engine/ViewPlugin.hpp"
#include "graphics/Device.hpp"
#include "graphics/ValueBuffer.hpp"
#include "graphics/PipelineCache.hpp"

namespace engine
{

namespace // anonymous
{

struct EdlParametersGpu
{
	float strength = 100.0f;
	float radiusPixels = 1.0f;
	float _pad[2] = { 0.0f, 0.0f };
};
static_assert(sizeof(EdlParametersGpu) % 16 == 0);

struct EdlViewBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = "edl",
		.entries = {
			ViewBindGroupEntry::LAYOUT,
			wgpu::BindGroupLayoutEntry{
				.binding = 1,
				.visibility = wgpu::ShaderStage::Fragment,
				.buffer = wgpu::BufferBindingLayout{
					.type = wgpu::BufferBindingType::Uniform,
					.minBindingSize = sizeof(EdlParametersGpu),
				},
			},
			graphics::layout_entry::texture(2, wgpu::ShaderStage::Fragment,
				wgpu::TextureSampleType::Depth),
		},
	};

	std::uint64_t currentCachedTextureId = 0;
	wgpu::BindGroup bindGroup;
};

void prepare_buffers(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();

	for (auto [entity, parameters] : registry.view<EdlParameters>().each())
	{
		auto& parametersBuffer =
			registry.get_or_emplace<graphics::ValueBuffer<EdlParametersGpu>>(
				entity, graphics::ValueBufferDescriptor{
					.label = "edl_parameters"
				});

		parametersBuffer.set(EdlParametersGpu{
			.strength = parameters.strength,
			.radiusPixels = parameters.radiusPixels,
		});
		
		parametersBuffer.flush(device);
	}
}

void prepare_bind_groups(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	for (auto [entity, parametersBuffer, viewEntry, depth] :
		registry.view<graphics::ValueBuffer<EdlParametersGpu>,
			ViewBindGroupEntry, ViewDepthTarget>().each())
	{
		auto* existing = registry.try_get<EdlViewBindGroup>(entity);
		if (existing &&
			existing->currentCachedTextureId == depth.cachedTexture.id())
		{
			// Depth texture exists and is unchanged, thus reuse bind group.
			continue;
		}

		registry.emplace_or_replace<EdlViewBindGroup>(entity,
			depth.cachedTexture.id(),
			device.createBindGroup(graphics::BindGroupDescriptor{
				.label = type::label<EdlViewBindGroup>(),
				.layout = *pipelineCache.load(EdlViewBindGroup::LAYOUT),
				.entries = std::array{
					static_cast<wgpu::BindGroupEntry>(viewEntry),
					wgpu::BindGroupEntry{
						.binding = 1,
						.buffer = static_cast<wgpu::Buffer>(parametersBuffer),
						.offset = 0,
						.size = sizeof(EdlParametersGpu),
					},
					wgpu::BindGroupEntry{
						.binding = 2,
						.textureView = depth.cachedTexture.view,
					},
				},
			}));
	}
}

graphics::RenderPipelineKeyDescriptor specialize_edl_pipeline(
	entt::registry& registry)
{
	const graphics::ShaderModuleKey shader{
		.uri = "engine://shaders/post_process/edl.wgsl" };

	return graphics::RenderPipelineKeyDescriptor{
		.label = "edl",
		.layout = { EdlViewBindGroup::LAYOUT },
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

void draw(entt::registry& registry)
{
	auto& encoder = registry.ctx().get<graphics::CommandEncoder>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	for (auto [entity, parameters, colorTargets, edlViewBindGroup] :
		registry.view<EdlParameters, ViewColorTargets,
			EdlViewBindGroup>().each())
	{
		graphics::RenderPass pass = encoder.beginRenderPass({
			.label = "edl",
			.colorAttachments = {
				wgpu::RenderPassColorAttachment{
					.view = colorTargets.current().view,
					.loadOp = wgpu::LoadOp::Load, // not clear
					.storeOp = wgpu::StoreOp::Store,
				},
			},
		});

		// TODO: can be stored, not specialized each frame.
		const wgpu::RenderPipeline pipeline =
			*pipelineCache.load(specialize_edl_pipeline(registry));

		pass.encoder.SetPipeline(pipeline);

		pass.encoder.SetBindGroup(0, edlViewBindGroup.bindGroup);

		pass.encoder.Draw(3);

		pass.encoder.End();
	}
}

} // anonymous namespace

void EdlPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(EdlPlugin, CameraPlugin);
}

void EdlPlugin::build(Engine& engine)
{
	shader_source::load(engine.registry<Main>(),
		"engine://shaders/post_process/edl.wgsl");

	OP_ADD_SYSTEM(Render, Extract, extract::clear<EdlParameters>);
	OP_ADD_SYSTEM(Render, Extract, extract::copy<EdlParameters>);
	OP_ADD_SYSTEM(Render, Prepare, prepare_buffers);
	OP_ADD_SYSTEM(Render, Prepare, prepare_bind_groups);

	OP_ADD_SYSTEM(Render, Draw, draw).in<PostProcessSet>();
}

} // namespace engine