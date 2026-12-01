#include "engine/SurfaceSplattingPlugin.hpp"

#include <array>
#include <cstdint>

#include "graphics/Device.hpp"
#include "graphics/PipelineCache.hpp"
#include "graphics/ValueBuffer.hpp"
#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/ViewPlugin.hpp"
#include "engine/ObjectPlugin.hpp"
#include "engine/VisibilityPlugin.hpp"
#include "engine/PointCloudPlugin.hpp"
#include "engine/PointSplattingPlugin.hpp"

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

// Group 0 of the depth and attribute pipelines: the view and the parameters.
struct SurfaceSplattingViewBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = type::label<SurfaceSplattingViewBindGroup>(),
		.entries = {
			ViewBindGroupEntry::LAYOUT,
			wgpu::BindGroupLayoutEntry{
				.binding = 1,
				.visibility =
					wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment,
				.buffer = wgpu::BufferBindingLayout{
					.type = wgpu::BufferBindingType::Uniform,
					.minBindingSize = sizeof(SurfaceSplattingParametersGpu),
				},
			},
		},
	};

	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
};

struct AttributeTarget
{
	static constexpr wgpu::TextureFormat FORMAT =
		wgpu::TextureFormat::RGBA16Float;

	graphics::CachedTexture cachedTexture;
};

struct AttributeBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = type::label<AttributeBindGroup>(),
		.entries = {
			wgpu::BindGroupLayoutEntry{
				.binding = 0,
				.visibility = wgpu::ShaderStage::Fragment,
				.texture = wgpu::TextureBindingLayout{
					.sampleType = wgpu::TextureSampleType::Depth,
					.viewDimension = wgpu::TextureViewDimension::e2D,
				},
			},
		},
	};

	std::uint64_t currentCachedTextureId = 0;
	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
};

struct NormalizationBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = type::label<NormalizationBindGroup>(),
		.entries = {
			wgpu::BindGroupLayoutEntry{
				.binding = 0,
				.visibility = wgpu::ShaderStage::Fragment,
				.texture = wgpu::TextureBindingLayout{
					.sampleType = wgpu::TextureSampleType::Float,
					.viewDimension = wgpu::TextureViewDimension::e2D,
				},
			},
		},
	};

	std::uint64_t currentCachedTextureId = 0;
	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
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
					.label = "surface_splatting_parameters"
				});

		valueBuffer.set(SurfaceSplattingParametersGpu{
			.minSize = parameters.minSize,
			.distanceSizeGrowthFactor = parameters.distanceSizeGrowthFactor,
			.depthThreshold = parameters.depthThreshold,
			.falloff = parameters.falloff,
		});
		valueBuffer.flush(device);

		registry.emplace_or_replace<AttributeTarget>(entity, AttributeTarget{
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

	for (auto [entity, viewEntry, parametersBuffer] :
		registry.view<ViewBindGroupEntry,
			graphics::ValueBuffer<SurfaceSplattingParametersGpu>>().each())
	{
		if (registry.all_of<SurfaceSplattingViewBindGroup>(entity))
		{
			continue;
		}

		registry.emplace<SurfaceSplattingViewBindGroup>(entity,
			device.createBindGroup(graphics::BindGroupDescriptor{
				.label = type::label<SurfaceSplattingViewBindGroup>(),
				.layout = *pipelineCache.load(
					SurfaceSplattingViewBindGroup::LAYOUT),
				.entries = std::array{
					static_cast<wgpu::BindGroupEntry>(viewEntry),
					wgpu::BindGroupEntry{
						.binding = 1,
						.buffer = static_cast<wgpu::Buffer>(parametersBuffer),
						.offset = 0,
						.size = sizeof(SurfaceSplattingParametersGpu),
					},
				},
			}));
	}

	for (auto [entity, depth, attribute] :
		registry.view<ViewDepthTarget, AttributeTarget>().each())
	{
		const auto* attributeBindGroup =
			registry.try_get<AttributeBindGroup>(entity);
		if (!attributeBindGroup ||
			attributeBindGroup->currentCachedTextureId !=
				depth.cachedTexture.id())
		{
			registry.emplace_or_replace<AttributeBindGroup>(entity,
				depth.cachedTexture.id(),
				device.createBindGroup(graphics::BindGroupDescriptor{
					.label = "surface_splatting_attribute",
					.layout = *pipelineCache.load(AttributeBindGroup::LAYOUT),
					.entries = std::array{
						wgpu::BindGroupEntry{
							.binding = 0,
							.textureView = depth.cachedTexture.view,
						},
					},
				}));
		}

		const auto* normalizationBindGroup =
			registry.try_get<NormalizationBindGroup>(entity);
		if (!normalizationBindGroup ||
			normalizationBindGroup->currentCachedTextureId !=
				attribute.cachedTexture.id())
		{
			registry.emplace_or_replace<NormalizationBindGroup>(entity,
				attribute.cachedTexture.id(),
				device.createBindGroup(graphics::BindGroupDescriptor{
					.label = "surface_splatting_normalization",
					.layout = *pipelineCache.load(NormalizationBindGroup::LAYOUT),
					.entries = std::array{
						wgpu::BindGroupEntry{
							.binding = 0,
							.textureView = attribute.cachedTexture.view,
						},
					},
				}));
		}
	}
}

graphics::RenderPipelineKeyDescriptor specialize_depth_pipeline()
{
	const graphics::ShaderModuleKey shader{
		.uri = "engine://shaders/surface_splatting/depth.wgsl" };

	return graphics::RenderPipelineKeyDescriptor{
		.label = "surface_splatting_depth",
		.layout = {
			SurfaceSplattingViewBindGroup::LAYOUT,
			ObjectBindGroup::LAYOUT,
			PointsBindGroup::LAYOUT,
		},
		.vertex = {
			.shader = shader,
			.entryPoint = "vertex",
		},
		.fragment = graphics::FragmentState{
			.shader = shader,
			.entryPoint = "fragment",
		},
		.depthStencilState = wgpu::DepthStencilState{
			.format = ViewDepthTarget::FORMAT,
			.depthWriteEnabled = true,
			.depthCompare = ViewDepthTarget::COMPARE,
		},
	};
}

graphics::RenderPipelineKeyDescriptor specialize_attribute_pipeline()
{
	const graphics::ShaderModuleKey shader{
		.uri = "engine://shaders/surface_splatting/attribute.wgsl" };

	return graphics::RenderPipelineKeyDescriptor{
		.label = "surface_splatting_attribute",
		.layout = {
			SurfaceSplattingViewBindGroup::LAYOUT,
			ObjectBindGroup::LAYOUT,
			PointsBindGroup::LAYOUT,
			AttributeBindGroup::LAYOUT,
		},
		.vertex = {
			.shader = shader,
			.entryPoint = "vertex",
		},
		.fragment = graphics::FragmentState{
			.shader = shader,
			.entryPoint = "fragment",
			.colorTargets = {
				graphics::ColorTargetState{
					.format = AttributeTarget::FORMAT,
					.blend = wgpu::BlendState{
						.color = {
							.operation = wgpu::BlendOperation::Add,
							.srcFactor = wgpu::BlendFactor::One,
							.dstFactor = wgpu::BlendFactor::One,
						},
						.alpha = {
							.operation = wgpu::BlendOperation::Add,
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
		.uri = "engine://shaders/surface_splatting/normalization.wgsl" };

	return graphics::RenderPipelineKeyDescriptor{
		.label = "surface_splatting_normalization",
		.layout = { NormalizationBindGroup::LAYOUT },
		.vertex = {
			.shader = shader,
			.entryPoint = "vertex",
		},
		.fragment = graphics::FragmentState{
			.shader = shader,
			.entryPoint = "fragment",
			.colorTargets = {
				graphics::ColorTargetState{ .format = ViewColorTargets::FORMAT },
			},
		},
	};
}

void draw(entt::registry& registry)
{
	auto& encoder = registry.ctx().get<graphics::CommandEncoder>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	for (auto [entity, viewBindGroup, color, depth, attribute,
		attributeBindGroup, normalizationBindGroup, visibleEntities] :
		registry.view<SurfaceSplattingViewBindGroup, ViewColorTargets,
			ViewDepthTarget, AttributeTarget, AttributeBindGroup,
			NormalizationBindGroup, ViewVisibleEntities>().each())
	{
		// Depth pass.
		graphics::RenderPass depthPass = encoder.beginRenderPass({
			.label = "surface_splatting_depth",
			.depthAttachment = wgpu::RenderPassDepthStencilAttachment{
				.view = depth.cachedTexture.view,
				.depthLoadOp = wgpu::LoadOp::Clear,
				.depthStoreOp = wgpu::StoreOp::Store,
				.depthClearValue = ViewDepthTarget::CLEAR_VALUE,
			},
		});

		depthPass.encoder.SetPipeline(*pipelineCache.load(
			specialize_depth_pipeline()));
		depthPass.encoder.SetBindGroup(0, viewBindGroup);

		draw_points(registry, depthPass.encoder, visibleEntities);

		depthPass.encoder.End();

		// Attribute pass.
		graphics::RenderPass attributePass =
			encoder.beginRenderPass({
				.label = "surface_splatting_attribute",
				.colorAttachments = {
					wgpu::RenderPassColorAttachment{
						.view = attribute.cachedTexture.view,
						.loadOp = wgpu::LoadOp::Clear,
						.storeOp = wgpu::StoreOp::Store,
						.clearValue = { 0.0, 0.0, 0.0, 0.0 },
					},
				},
			});

		attributePass.encoder.SetPipeline(*pipelineCache.load(
			specialize_attribute_pipeline()));
		attributePass.encoder.SetBindGroup(0, viewBindGroup);
		attributePass.encoder.SetBindGroup(3, attributeBindGroup);

		draw_points(registry, attributePass.encoder, visibleEntities);

		attributePass.encoder.End();

		// Normalization pass.
		graphics::RenderPass normalizationPass =
			encoder.beginRenderPass({
				.label = "surface_splatting_normalization",
				.colorAttachments = {
					color.colorAttachment(),
				},
			});

		normalizationPass.encoder.SetPipeline(*pipelineCache.load(
			specialize_normalization_pipeline()));
		normalizationPass.encoder.SetBindGroup(0, normalizationBindGroup);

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
	shader_source::load(mainRegistry,
		"engine://shaders/surface_splatting/depth.wgsl");
	shader_source::load(mainRegistry,
		"engine://shaders/surface_splatting/attribute.wgsl");
	shader_source::load(mainRegistry,
		"engine://shaders/surface_splatting/normalization.wgsl");

	OP_ADD_SYSTEM(Render, Extract,
		extract::copy<SurfaceSplattingParameters>);

	OP_ADD_SYSTEM(Render, Prepare, prepare_buffers_and_textures);
	OP_ADD_SYSTEM(Render, Prepare, prepare_bind_groups);

	OP_ADD_SYSTEM(Render, Draw, draw);
}

} // namespace engine
