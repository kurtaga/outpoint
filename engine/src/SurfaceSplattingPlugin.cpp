#include "engine/SurfaceSplattingPlugin.hpp"

#include <cstdint>

#include "engine/Engine.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/ObjectPlugin.hpp"
#include "engine/PointCloudPlugin.hpp"
#include "engine/PointSplattingPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/ViewPlugin.hpp"
#include "engine/VisibilityPlugin.hpp"
#include "graphics/BindGroup.hpp"
#include "graphics/Device.hpp"
#include "graphics/PipelineCache.hpp"
#include "graphics/ValueBuffer.hpp"

namespace engine
{

namespace // anonymous
{

struct SurfaceSplattingParametersGpu
{
	float minSize = 0.5f;
	float distanceSizeGrowthFactor = 0.002f;
	float depthThreshold = 0.01f;
	float falloff = 10.0f;
};
static_assert(sizeof(SurfaceSplattingParametersGpu) % 16 == 0);

struct AttributeTarget
{
	static constexpr wgpu::TextureFormat FORMAT =
		wgpu::TextureFormat::RGBA16Float;

	graphics::CachedTexture cachedTexture;
};

const graphics::BindGroupLayoutDescriptor SURFACE_SPLATTING_VIEW_DEPTH_LAYOUT =
	{
		.label = "surface_splatting_view_depth",
		.entries =
			{
				graphics::layout_entry::uniform(0,
					wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment,
					sizeof(ViewGpu)),
				graphics::layout_entry::uniform(1,
					wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment,
					sizeof(SurfaceSplattingParametersGpu)),
			},
};

const graphics::BindGroupLayoutDescriptor
	SURFACE_SPLATTING_VIEW_ATTRIBUTE_LAYOUT = {
		.label = "surface_splatting_view_attribute",
		.entries =
			{
				graphics::layout_entry::uniform(0,
					wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment,
					sizeof(ViewGpu)),
				graphics::layout_entry::uniform(1,
					wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment,
					sizeof(SurfaceSplattingParametersGpu)),
				graphics::layout_entry::texture(2, wgpu::ShaderStage::Fragment,
					wgpu::TextureSampleType::Depth),
			},
};

const graphics::BindGroupLayoutDescriptor
	SURFACE_SPLATTING_VIEW_NORMALIZATION_LAYOUT = {
		.label = "surface_splatting_view_normalization",
		.entries =
			{
				graphics::layout_entry::texture(0, wgpu::ShaderStage::Fragment,
					wgpu::TextureSampleType::Float),
			},
};

struct SurfaceSplattingViewBindGroups
{
	graphics::BindGroup depth;
	graphics::BindGroup attribute;
	graphics::BindGroup normalization;
};

void prepare_buffers_and_textures(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();
	auto& textureCache = registry.ctx().get<graphics::TextureCache>();

	for (auto [entity, view, parameters] :
		registry.view<View, SurfaceSplattingParameters>().each())
	{
		auto& valueBuffer = registry.get_or_emplace<
			graphics::ValueBuffer<SurfaceSplattingParametersGpu>>(entity,
			graphics::ValueBufferDescriptor{
				.label = "surface_splatting_parameters",
			});

		valueBuffer.set(SurfaceSplattingParametersGpu{
			.minSize = parameters.minSize,
			.distanceSizeGrowthFactor = parameters.distanceSizeGrowthFactor,
			.depthThreshold = parameters.depthThreshold,
			.falloff = parameters.falloff,
		});
		valueBuffer.flush(device);

		registry.emplace_or_replace<AttributeTarget>(entity,
			AttributeTarget{
				.cachedTexture = textureCache.acquire({
					.label = "surface_splatting_attribute_target",
					.usage = wgpu::TextureUsage::RenderAttachment |
						wgpu::TextureUsage::TextureBinding,
					.width = view.pixelViewport.width,
					.height = view.pixelViewport.height,
					.depthOrArrayLayers = 1,
					.format = AttributeTarget::FORMAT,
				}),
			});
	}
}

void prepare_bind_groups(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	for (auto [entity, view, parameters, depth, attribute] : registry
			 .view<graphics::ValueBuffer<ViewGpu>,
				 graphics::ValueBuffer<SurfaceSplattingParametersGpu>,
				 ViewDepthTarget, AttributeTarget>()
			 .each())
	{
		auto& viewBindGroups =
			registry.get_or_emplace<SurfaceSplattingViewBindGroups>(entity);
		viewBindGroups.depth.build(device, pipelineCache,
			SURFACE_SPLATTING_VIEW_DEPTH_LAYOUT,
			{
				{0, view.buffer()},
				{1, parameters.buffer()},
			});
		viewBindGroups.attribute.build(device, pipelineCache,
			SURFACE_SPLATTING_VIEW_ATTRIBUTE_LAYOUT,
			{
				{0, view.buffer()},
				{1, parameters.buffer()},
				{2, depth.cachedTexture.view},
			});
		viewBindGroups.normalization.build(device, pipelineCache,
			SURFACE_SPLATTING_VIEW_NORMALIZATION_LAYOUT,
			{
				{0, attribute.cachedTexture.view},
			});
	}
}

graphics::RenderPipelineKeyDescriptor specialize_depth_pipeline()
{
	const graphics::ShaderModuleKey shader{
		.uri = "engine://shaders/surface_splatting/depth.wgsl",
	};

	return graphics::RenderPipelineKeyDescriptor{
		.label = "surface_splatting_depth",
		.layout =
			{
				SURFACE_SPLATTING_VIEW_DEPTH_LAYOUT,
				OBJECT_SINGLE_LAYOUT,
				POINT_SPLATTING_CLOUD_COMMON_LAYOUT,
			},
		.vertex =
			{
				.shader = shader,
				.entryPoint = "vertex",
			},
		.fragment =
			graphics::FragmentState{
				.shader = shader,
				.entryPoint = "fragment",
			},
		.depthStencilState =
			wgpu::DepthStencilState{
				.format = ViewDepthTarget::FORMAT,
				.depthWriteEnabled = true,
				.depthCompare = ViewDepthTarget::COMPARE,
			},
	};
}

graphics::RenderPipelineKeyDescriptor specialize_attribute_pipeline()
{
	const graphics::ShaderModuleKey shader{
		.uri = "engine://shaders/surface_splatting/attribute.wgsl",
	};

	return graphics::RenderPipelineKeyDescriptor{
		.label = "surface_splatting_attribute",
		.layout =
			{
				SURFACE_SPLATTING_VIEW_ATTRIBUTE_LAYOUT,
				OBJECT_SINGLE_LAYOUT,
				POINT_SPLATTING_CLOUD_COMMON_LAYOUT,
			},
		.vertex =
			{
				.shader = shader,
				.entryPoint = "vertex",
			},
		.fragment =
			graphics::FragmentState{
				.shader = shader,
				.entryPoint = "fragment",
				.colorTargets =
					{
						graphics::ColorTargetState{
							.format = AttributeTarget::FORMAT,
							.blend =
								wgpu::BlendState{
									.color =
										{
											.operation =
												wgpu::BlendOperation::Add,
											.srcFactor = wgpu::BlendFactor::One,
											.dstFactor = wgpu::BlendFactor::One,
										},
									.alpha =
										{
											.operation =
												wgpu::BlendOperation::Add,
											.srcFactor = wgpu::BlendFactor::One,
											.dstFactor = wgpu::BlendFactor::One,
										},
								},
						},
					},
			},
	};
}

graphics::RenderPipelineKeyDescriptor specialize_normalization_pipeline()
{
	const graphics::ShaderModuleKey shader{
		.uri = "engine://shaders/surface_splatting/normalization.wgsl",
	};

	return graphics::RenderPipelineKeyDescriptor{
		.label = "surface_splatting_normalization",
		.layout = {SURFACE_SPLATTING_VIEW_NORMALIZATION_LAYOUT},
		.vertex =
			{
				.shader = shader,
				.entryPoint = "vertex",
			},
		.fragment =
			graphics::FragmentState{
				.shader = shader,
				.entryPoint = "fragment",
				.colorTargets =
					{
						graphics::ColorTargetState{
							.format = ViewColorTargets::FORMAT},
					},
			},
	};
}

void draw(entt::registry& registry)
{
	auto& encoder = registry.ctx().get<graphics::CommandEncoder>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	for (auto [entity, parameters, viewBindGroups, colorTargets, depthTarget,
			 attribute, visibleEntities] : registry
			 .view<SurfaceSplattingParameters, SurfaceSplattingViewBindGroups,
				 ViewColorTargets, ViewDepthTarget, AttributeTarget,
				 ViewVisibleEntities>()
			 .each())
	{
		// Depth pass.
		graphics::RenderPass depthPass = encoder.beginRenderPass({
			.label = "surface_splatting_depth",
			.depthAttachment = depthTarget.depthAttachment(),
		});

		depthPass.encoder.SetPipeline(
			*pipelineCache.load(specialize_depth_pipeline()));
		depthPass.encoder.SetBindGroup(0, viewBindGroups.depth);

		draw_points(registry, depthPass.encoder, visibleEntities);

		depthPass.encoder.End();

		// Attribute pass.
		graphics::RenderPass attributePass = encoder.beginRenderPass({
			.label = "surface_splatting_attribute",
			.colorAttachments =
				{
					wgpu::RenderPassColorAttachment{
						.view = attribute.cachedTexture.view,
						.loadOp = wgpu::LoadOp::Clear,
						.storeOp = wgpu::StoreOp::Store,
						.clearValue = {0.0, 0.0, 0.0, 0.0},
					},
				},
		});

		attributePass.encoder.SetPipeline(
			*pipelineCache.load(specialize_attribute_pipeline()));
		attributePass.encoder.SetBindGroup(0, viewBindGroups.attribute);

		draw_points(registry, attributePass.encoder, visibleEntities);

		attributePass.encoder.End();

		// Normalization pass.
		graphics::RenderPass normalizationPass = encoder.beginRenderPass({
			.label = "surface_splatting_normalization",
			.colorAttachments =
				{
					colorTargets.colorAttachment(),
				},
		});

		normalizationPass.encoder.SetPipeline(
			*pipelineCache.load(specialize_normalization_pipeline()));
		normalizationPass.encoder.SetBindGroup(0, viewBindGroups.normalization);

		normalizationPass.encoder.Draw(3);

		normalizationPass.encoder.End();
	}
}

} // anonymous namespace

void SurfaceSplattingPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(SurfaceSplattingPlugin, PointCloudPlugin);
	OP_REQUIRE_PLUGIN(SurfaceSplattingPlugin, PointSplattingPlugin);
}

void SurfaceSplattingPlugin::build(Engine& engine)
{
	entt::registry& mainRegistry = engine.registry<Main>();
	shader_source::load(
		mainRegistry, "engine://shaders/surface_splatting/depth.wgsl");
	shader_source::load(
		mainRegistry, "engine://shaders/surface_splatting/attribute.wgsl");
	shader_source::load(
		mainRegistry, "engine://shaders/surface_splatting/normalization.wgsl");

	OP_ADD_SYSTEM(Render, Extract, extract::clear<SurfaceSplattingParameters>);
	OP_ADD_SYSTEM(Render, Extract, extract::copy<SurfaceSplattingParameters>);

	OP_ADD_SYSTEM(Render, Prepare, prepare_buffers_and_textures);
	OP_ADD_SYSTEM(Render, Prepare, prepare_bind_groups);

	OP_ADD_SYSTEM(Render, Draw, draw);
}

} // namespace engine
