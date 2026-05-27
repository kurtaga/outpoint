#include "engine/PointCloudPlugin.hpp"

#include <vector>

#include "core/Assert.hpp"
#include "renderer/DynamicBuffer.hpp"
#include "renderer/BindGroup.hpp"
#include "renderer/ShaderModule.hpp"
#include "engine/RenderCaches.hpp"
#include "engine/PipelineCacheKey.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/RenderGraphPlugin.hpp"
#include "engine/CameraPlugin.hpp"
#include "engine/VisibilityPlugin.hpp"

namespace engine
{

using namespace entt::literals;

constexpr entt::hashed_string MODEL_KEY = "point_cloud_model"_hs;
constexpr entt::hashed_string MATERIAL_KEY = "point_cloud_material"_hs;
constexpr entt::hashed_string SHADER_KEY = "point_cloud_shader"_hs;
constexpr entt::hashed_string LAYOUT_KEY = "point_cloud_layout"_hs;

struct ModelUniform
{
	glm::mat4 localToCameraMatrix{ 1.0f };
};
static_assert(sizeof(ModelUniform) % 16 == 0);

struct MaterialUniform
{
	float pointSpacingMeters = 1.0f;
	float _pad0[3] = { 0.0f };
};
static_assert(sizeof(MaterialUniform) % 16 == 0);

struct ModelUniforms
{
	renderer::DynamicBuffer<ModelUniform> dynamicBuffer;
};

struct MaterialUniforms
{
	renderer::DynamicBuffer<MaterialUniform> dynamicBuffer;
};

struct ModelBindGroup
{
	renderer::BindGroup bindGroup;
};

struct MaterialBindGroup
{
	renderer::BindGroup bindGroup;
};

struct PointCloudDrawItem
{
	entt::id_type pipelineKey;
	renderer::BufferSpan points;
	uint32_t count;
	uint32_t modelOffset;
	uint32_t materialOffset;
};

struct PointCloudDrawList
{
	std::vector<PointCloudDrawItem> items;
};

namespace // anonymous
{

void prepare_point_cloud_materials(entt::registry& registry,
	MaterialUniforms& materialUniforms)
{
	materialUniforms.dynamicBuffer.reset();

	for (auto [entity, ex] : registry.view<ExtractedPointCloud>().each())
	{
		uint32_t offset = materialUniforms.dynamicBuffer.push(MaterialUniform{
			.pointSpacingMeters = ex.pointSpacingMeters
		});

		registry.emplace_or_replace<Offset<MaterialUniform>>(entity,
			Offset<MaterialUniform>{ .offset = offset });
	}

	if (!materialUniforms.dynamicBuffer.empty())
	{
		materialUniforms.dynamicBuffer.flush();
	}
}

void prepare_point_cloud_models(entt::registry& registry,
	ModelUniforms& modelUniforms)
{
	modelUniforms.dynamicBuffer.reset();

	auto renderViews = registry.view<View, Relation<RendersTo>>();

	for (auto [viewEntity, renderView, rendersTo] : renderViews.each())
	{
		auto* visible = registry.try_get<RenderVisibleEntities>(viewEntity);
		if (!visible) continue;

		auto it = visible->entities.find(PointCloudClass);
		if (it == visible->entities.end()) continue;

		for (auto pcEntity : it->second)
		{
			auto& exPointCloud = registry.get<ExtractedPointCloud>(pcEntity);

			// Subtract camera position in double precision, then cast to float32.
			glm::dmat4 cameraRelative = exPointCloud.localToWorldMatrix;
			cameraRelative[3] -= glm::dvec4(renderView.position, 0.0);

			modelUniforms.dynamicBuffer.push(ModelUniform{
				.localToCameraMatrix = glm::mat4(cameraRelative),
			});
		}
	}

	if (!modelUniforms.dynamicBuffer.empty())
	{
		modelUniforms.dynamicBuffer.flush();
	}
}

void prepare_point_cloud_bind_groups(entt::registry& registry,
	ModelUniforms& modelUniforms, MaterialUniforms& materialUniforms,
	ModelBindGroup& modelBindGroup, MaterialBindGroup& materialBindGroup,
	BindGroupLayoutCache& bindGroupLayoutCache)
{
	auto& device = registry.ctx().get<renderer::Device>();

	if (!modelUniforms.dynamicBuffer.empty())
	{
		modelBindGroup.bindGroup = device.createBindGroup(
			bindGroupLayoutCache[MODEL_KEY],
			renderer::BindGroupDesc{
				.entries = std::array<wgpu::BindGroupEntry, 1>{
					renderer::bg::buffer(0,
						modelUniforms.dynamicBuffer.buffer(),
						0, modelUniforms.dynamicBuffer.alignedSize())
				},
				.label = "point_cloud_model_bind_group"
			});
	}

	if (!materialUniforms.dynamicBuffer.empty())
	{
		materialBindGroup.bindGroup = device.createBindGroup(
			bindGroupLayoutCache[MATERIAL_KEY],
			renderer::BindGroupDesc{
				.entries = std::array<wgpu::BindGroupEntry, 1>{
					renderer::bg::buffer(0,
						materialUniforms.dynamicBuffer.buffer(),
						0, materialUniforms.dynamicBuffer.alignedSize())
				},
				.label = "point_cloud_material_bind_group"
			});
	}
}

void prepare_point_cloud_pipelines(entt::registry& registry,
	ShaderCache& shaders, PipelineLayoutCache& layouts,
	RenderPipelineCache& pipelines)
{
	auto& device = registry.ctx().get<renderer::Device>();

	for (auto [entity, target] :
		registry.view<ColorTarget>().each())
	{
		auto* depth = registry.try_get<DepthTarget>(entity);
		wgpu::TextureFormat depthFormat = depth
			? depth->texture.format()
			: wgpu::TextureFormat::Undefined;

		auto pipelineKey = pipeline::key(RenderPipelineVariant{
			.shaderKey = SHADER_KEY,
			.layoutKey = LAYOUT_KEY,
			.colorFormat = target.format,
			.depthFormat = depthFormat });

		if (pipelines.contains(pipelineKey))
		{
			continue;
		}

		auto& shader = *shaders[SHADER_KEY];
		auto& layout = *layouts[LAYOUT_KEY];

		renderer::VertexAttribute attrs[] = {
			{ 0, wgpu::VertexFormat::Float32x3, 0 },
			{ 1, wgpu::VertexFormat::Uint32, 12 },
		};

		renderer::VertexBufferLayout vertexLayout{
			.stride = sizeof(Point),
			.stepMode = wgpu::VertexStepMode::Instance,
			.attributes = attrs
		};

		renderer::ColorTargetState colorTarget{
			.format = target.format };

		std::optional<renderer::DepthStencilState> depthStencil;
		if (depthFormat != wgpu::TextureFormat::Undefined)
		{
			depthStencil = renderer::DepthStencilState{
				.format = depthFormat,
				.depthWriteEnabled = true,
				.depthCompare = wgpu::CompareFunction::Less
			};
		}

		pipelines.load(pipelineKey, device,
			renderer::RenderPipelineDesc{
				.vertex = {
					.module = &shader,
					.entryPoint = "vs_main",
					.buffers = { &vertexLayout, 1 }
				},
				.fragment = renderer::FragmentState{
					.module = &shader,
					.entryPoint = "fs_main",
					.targets = { &colorTarget, 1 }
				},
				.depthStencil = depthStencil,
				.label = "point_cloud_pipeline"
			}, layout);
	}
}

void queue_point_clouds(entt::registry& render,
	RenderPipelineCache& pipelines, ModelUniforms& modelUniforms)
{
	if (modelUniforms.dynamicBuffer.empty())
	{
		return;
	}

	auto views = render.view<View, Relation<RendersTo>>();

	uint32_t globalModelIndex = 0;
	for (auto [viewEntity, renderView, rendersTo] : views.each())
	{
		auto* visible = render.try_get<RenderVisibleEntities>(viewEntity);
		if (!visible) continue;

		auto it = visible->entities.find(PointCloudClass);
		if (it == visible->entities.end() || it->second.empty()) continue;

		auto* target =
			render.try_get<ColorTarget>(rendersTo.target);
		if (!target) continue;

		auto* depth = render.try_get<DepthTarget>(rendersTo.target);
		wgpu::TextureFormat depthFormat = depth
			? depth->texture.format()
			: wgpu::TextureFormat::Undefined;

		auto pipelineKey = pipeline::key(RenderPipelineVariant{
			.shaderKey = SHADER_KEY,
			.layoutKey = LAYOUT_KEY,
			.colorFormat = target->format,
			.depthFormat = depthFormat });

		if (!pipelines.contains(pipelineKey)) continue;

		// Build draw list.
		PointCloudDrawList drawList;
		auto& pcEntities = it->second;

		for (uint32_t i = 0; i < pcEntities.size(); i++)
		{
			auto& ex = render.get<ExtractedPointCloud>(pcEntities[i]);

			uint32_t modelOffset = (globalModelIndex + i) *
				static_cast<uint32_t>(
					modelUniforms.dynamicBuffer.alignedSize());

			uint32_t materialOffset =
				render.get<Offset<MaterialUniform>>(pcEntities[i]).offset;

			drawList.items.push_back(PointCloudDrawItem{
				.pipelineKey = pipelineKey,
				.points = ex.points,
				.count = ex.count,
				.modelOffset = modelOffset,
				.materialOffset = materialOffset,
			});
		}

		globalModelIndex += static_cast<uint32_t>(pcEntities.size());

		render.emplace_or_replace<PointCloudDrawList>(
			viewEntity, std::move(drawList));
	}
}

void draw_point_clouds(entt::registry& render)
{
	auto& renderGraph = render.ctx().get<renderer::RenderGraph>();
	auto& device = render.ctx().get<renderer::Device>();

	auto views = render.view<PointCloudDrawList, ViewBindGroup,
		Offset<ViewUniform>, Relation<RendersTo>>();

	for (auto [viewEntity, drawList, viewBindGroup,
		viewOffset, rendersTo] : views.each())
	{
		if (drawList.items.empty()) continue;

		auto* graphColor =
			render.try_get<RenderGraphColorTarget>(rendersTo.target);
		if (!graphColor) continue;

		auto colorHandle = graphColor->resource;

		auto* graphDepth =
			render.try_get<RenderGraphDepthTarget>(rendersTo.target);
		auto depthHandle = graphDepth
			? std::optional{ graphDepth->resource }
			: std::nullopt;

		renderGraph.addPass("point_cloud",
			[colorHandle, depthHandle](renderer::RenderGraphBuilder& builder)
			{
				builder.write(colorHandle);
				if (depthHandle) builder.write(*depthHandle);
			},
			[&render, &device, colorHandle, depthHandle, viewEntity]
			(renderer::RenderGraphResources& resources)
			{
				auto& colorTexture =
					resources.get<renderer::RenderGraphTexture>(colorHandle);

				auto encoder = device.createCommandEncoder("point_cloud");

				wgpu::RenderPassColorAttachment color{
					.view = colorTexture.view,
					.loadOp = wgpu::LoadOp::Clear,
					.storeOp = wgpu::StoreOp::Store,
					.clearValue = { 0.05, 0.05, 0.05, 1.0 }
				};

				wgpu::RenderPassDepthStencilAttachment depthAttachment{};
				if (depthHandle)
				{
					auto& depthTexture =
						resources.get<renderer::RenderGraphTexture>(*depthHandle);
					depthAttachment.view = depthTexture.view;
					depthAttachment.depthLoadOp = wgpu::LoadOp::Clear;
					depthAttachment.depthStoreOp = wgpu::StoreOp::Store;
					depthAttachment.depthClearValue = 1.0f;
				}

				wgpu::RenderPassDescriptor passDesc{
					.colorAttachmentCount = 1,
					.colorAttachments = &color,
					.depthStencilAttachment =
						depthHandle ? &depthAttachment : nullptr
				};

				auto pass = encoder.BeginRenderPass(&passDesc);

				auto& dl =
					render.get<PointCloudDrawList>(viewEntity);
				auto& pipelines =
					render.ctx().get<RenderPipelineCache>();
				auto& vbg =
					render.get<ViewBindGroup>(viewEntity);
				auto& vOffset =
					render.get<Offset<ViewUniform>>(viewEntity);
				auto& modelBg =
					render.ctx().get<ModelBindGroup>();
				auto& materialBg =
					render.ctx().get<MaterialBindGroup>();

				pass.SetBindGroup(0, vbg.bindGroup.handle(),
					1, &vOffset.offset);

				for (auto& item : dl.items)
				{
					if (!pipelines.contains(item.pipelineKey)) continue;

					pass.SetPipeline(pipelines[item.pipelineKey]->handle());

					pass.SetBindGroup(1, modelBg.bindGroup.handle(),
						1, &item.modelOffset);

					pass.SetBindGroup(2, materialBg.bindGroup.handle(),
						1, &item.materialOffset);

					pass.SetVertexBuffer(0,
						item.points.buffer->handle(),
						item.points.offsetBytes,
						item.points.sizeBytes);

					pass.Draw(6, item.count);
				}

				pass.End();

				wgpu::CommandBuffer cmd = encoder.Finish();
				device.submit({ &cmd, 1 });
			});
	}
}

} // anonymous namespace


void PointCloudPlugin::require(Engine& engine)
{
	OP_CHECK(engine.hasPlugin<RenderGraphPlugin>() &&
		"PointCloudPlugin requires RenderGraphPlugin");

	OP_CHECK(engine.hasPlugin<VisibilityPlugin>() &&
		"PointCloudPlugin requires VisibilityPlugin");
}

void PointCloudPlugin::build(Engine& engine)
{
	engine.addSystem<Render, Prepare, &prepare_point_cloud_materials>();
	engine.addSystem<Render, Prepare, &prepare_point_cloud_models>();
	engine.addSystem<Render, Prepare, &prepare_point_cloud_bind_groups>();
	engine.addSystem<Render, Prepare, &prepare_point_cloud_pipelines>();
	engine.addSystem<Render, Queue, &queue_point_clouds>();
	engine.addSystem<Render, Draw, &draw_point_clouds>();
}

void PointCloudPlugin::finish(Engine& engine)
{
	auto& registry = engine.registry<Render>();

	auto& device = registry.ctx().get<renderer::Device>();
	auto& shaderCache = registry.ctx().get<ShaderCache>();
	auto& bindGroupLayoutCache = registry.ctx().get<BindGroupLayoutCache>();
	auto& layoutCache = registry.ctx().get<PipelineLayoutCache>();

	// Load shader (resolves #include directives).
	// Relative to cwd. Works whether you run from project root (uses repo assets/)
	// or from build/<preset>/app/ (uses copied assets/ next to the binary).
	auto source = renderer::shader::load(
		"assets/shaders/point_cloud/render.wgsl");

	shaderCache.load(
		SHADER_KEY,
		device,
		renderer::ShaderModuleDesc{
			.source = source,
			.label = "point_cloud_shader"
		});

	registry.ctx().emplace<ModelUniforms>(
		ModelUniforms{
			.dynamicBuffer = renderer::DynamicBuffer<ModelUniform>{
				device,
				device.limits().minUniformOffsetAlignmentBytes,
				renderer::BufferUsage::Uniform,
				"point_cloud_model_dynamic_buffer"
			}});

	registry.ctx().emplace<MaterialUniforms>(
		MaterialUniforms{
			.dynamicBuffer = renderer::DynamicBuffer<MaterialUniform>{
				device,
				device.limits().minUniformOffsetAlignmentBytes,
				renderer::BufferUsage::Uniform,
				"point_cloud_material_dynamic_buffer"
			}});

	registry.ctx().emplace<ModelBindGroup>();
	registry.ctx().emplace<MaterialBindGroup>();

	bindGroupLayoutCache.load(
		MODEL_KEY,
		device,
		renderer::BindGroupLayoutDesc{
			.entries = std::array<wgpu::BindGroupLayoutEntry, 1>{
				renderer::bgl::uniform(0,
				wgpu::ShaderStage::Vertex,
				sizeof(ModelUniform),
				true)
			},
			.label = "point_cloud_model_bind_group_layout"
		});

	bindGroupLayoutCache.load(
		MATERIAL_KEY,
		device,
		renderer::BindGroupLayoutDesc{
			.entries = std::array<wgpu::BindGroupLayoutEntry, 1>{
				renderer::bgl::uniform(0,
				wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment,
				sizeof(MaterialUniform),
				true)
			},
			.label = "point_cloud_material_bind_group_layout"
		});

	std::array<wgpu::BindGroupLayout, 3> bindGroupLayouts = {
		bindGroupLayoutCache[VIEW_KEY]->handle(),
		bindGroupLayoutCache[MODEL_KEY]->handle(),
		bindGroupLayoutCache[MATERIAL_KEY]->handle()
	};

	layoutCache.load(LAYOUT_KEY, device,
		renderer::PipelineLayoutDesc{
			.bindGroupLayouts = bindGroupLayouts,
			.label = "point_cloud_layout"
		});
}

} // namespace engine
