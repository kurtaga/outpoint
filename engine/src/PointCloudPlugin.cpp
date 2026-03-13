#include "engine/PointCloudPlugin.hpp"

#include <span>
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
#include "engine/InputPlugin.hpp"

namespace engine
{

using namespace entt::literals;

constexpr entt::hashed_string MODEL_KEY = "point_cloud_model"_hs;
constexpr entt::hashed_string MATERIAL_KEY = "point_cloud_material"_hs;
constexpr entt::hashed_string DEPTH_SHADER_KEY = "point_cloud_depth_shader"_hs;
constexpr entt::hashed_string ACCUM_SHADER_KEY = "point_cloud_accum_shader"_hs;
constexpr entt::hashed_string LAYOUT_KEY = "point_cloud_layout"_hs;
constexpr entt::hashed_string EDL_SHADER_KEY = "edl_shader"_hs;
constexpr entt::hashed_string EDL_LAYOUT_KEY = "edl_layout"_hs;
constexpr entt::hashed_string EDL_BGL_KEY = "edl_bind_group_layout"_hs;
constexpr entt::hashed_string CLOD_SHADER_KEY = "clod_shader"_hs;
constexpr entt::hashed_string CLOD_LAYOUT_KEY = "clod_layout"_hs;
constexpr entt::hashed_string CLOD_BGL_KEY = "clod_bind_group_layout"_hs;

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

struct EdlUniform
{
	float strength = 1.0f;
	float radius = 1.5f;
	float pixelSizeX = 0.0f;
	float pixelSizeY = 0.0f;
	float nearPlane = 0.1f;
	float farPlane = 100000.0f;
	float _pad0 = 0.0f;
	float _pad1 = 0.0f;
};
static_assert(sizeof(EdlUniform) % 16 == 0);

struct EdlResources
{
	renderer::Buffer uniformBuffer;
	renderer::Sampler sampler;
	float strength = 1.0f;
	float radius = 1.5f;
};

struct ClodUniform
{
	glm::mat4 viewProjectionMatrix{ 1.0f };
	glm::mat4 localToCameraMatrix{ 1.0f };
	glm::vec3 forward{ 0.0f, 0.0f, -1.0f };
	float _pad0 = 0.0f;
	glm::vec3 up{ 0.0f, 1.0f, 0.0f };
	float _pad1 = 0.0f;
	float pointSpacingMeters = 1.0f;
	uint32_t pointCount = 0;
	float _pad2[2] = { 0.0f };
};
static_assert(sizeof(ClodUniform) % 16 == 0);

struct ClodBuffers
{
	renderer::Buffer outputPoints;
	renderer::Buffer indirectArgs;
	renderer::Buffer uniformBuffer;
	uint32_t capacity = 0;
};

struct EdlInput
{
	renderer::RenderGraphResource color;
	renderer::RenderGraphResource depth;
	renderer::RenderGraphResource output;
	wgpu::TextureFormat format;
	renderer::Viewport viewport;
};

struct EdlInputs
{
	std::vector<EdlInput> entries;
};

struct PointCloudDrawItem
{
	renderer::BufferSpan points;
	renderer::Buffer* indirectArgs;
	uint32_t modelOffset;
	uint32_t materialOffset;
};

struct PointCloudDrawList
{
	entt::id_type depthPipelineKey;
	entt::id_type accumPipelineKey;
	std::vector<PointCloudDrawItem> items;
};

namespace // anonymous
{

void extract_edl_toggle(entt::registry& render, entt::registry*& main)
{
	auto* keys = main->ctx().find<KeyState>();
	if (keys && keys->isJustPressed(platform::Key::Space))
	{
		render.ctx().insert_or_assign("edl_toggle"_hs, true);
	}
	if (keys && keys->isJustPressed(platform::Key::Enter))
	{
		render.ctx().insert_or_assign("edl_radius_bump"_hs, true);
	}
}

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

void prepare_edl_uniforms(entt::registry& registry,
	EdlResources& edlResources)
{
	auto& device = registry.ctx().get<renderer::Device>();

	// Increase EDL strength with Space.
	auto* toggle = registry.ctx().find<bool>("edl_toggle"_hs);
	if (toggle && *toggle)
	{
		edlResources.strength += 0.1f;
		OP_LOG_INFO("EDL strength = {:.1f}", edlResources.strength);
		*toggle = false;
	}

	// Increase EDL radius with Enter.
	auto* radiusBump = registry.ctx().find<bool>("edl_radius_bump"_hs);
	if (radiusBump && *radiusBump)
	{
		edlResources.radius += 0.5f;
		OP_LOG_INFO("EDL radius = {:.1f}", edlResources.radius);
		*radiusBump = false;
	}

	for (auto [entity, target] : registry.view<ColorTarget>().each())
	{
		EdlUniform uniform{
			.strength = edlResources.strength,
			.radius = edlResources.radius,
			.pixelSizeX = 1.0f / static_cast<float>(target.width),
			.pixelSizeY = 1.0f / static_cast<float>(target.height),
			.nearPlane = 0.1f,
			.farPlane = 100000.0f,
		};

		device.writeBuffer(edlResources.uniformBuffer, 0,
			std::as_bytes(std::span(&uniform, 1)));
		break;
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

void prepare_clod_buffers(entt::registry& registry)
{
	auto& device = registry.ctx().get<renderer::Device>();

	for (auto [entity, ex] : registry.view<ExtractedPointCloud>().each())
	{
		auto* clod = registry.try_get<ClodBuffers>(entity);
		if (clod && clod->capacity >= ex.count)
		{
			continue;
		}

		auto outputPoints = device.createBuffer({
			.size = static_cast<uint64_t>(ex.count) * sizeof(Point),
			.usage = renderer::BufferUsage::Vertex,
			.label = "clod_output_points"
		});

		auto indirectArgs = device.createBuffer({
			.size = 16,
			.usage = renderer::BufferUsage::Indirect,
			.label = "clod_indirect_args"
		});

		auto uniformBuffer = device.createBuffer({
			.size = sizeof(ClodUniform),
			.usage = renderer::BufferUsage::Uniform,
			.label = "clod_uniform"
		});

		ClodBuffers buffers;
		buffers.outputPoints = std::move(outputPoints);
		buffers.indirectArgs = std::move(indirectArgs);
		buffers.uniformBuffer = std::move(uniformBuffer);
		buffers.capacity = ex.count;

		registry.emplace_or_replace<ClodBuffers>(entity, std::move(buffers));
	}
}

void dispatch_clod_compute(entt::registry& render, entt::entity viewEntity)
{
	auto& device = render.ctx().get<renderer::Device>();
	auto& computePipelines = render.ctx().get<ComputePipelineCache>();
	auto& bglCache = render.ctx().get<BindGroupLayoutCache>();

	auto clodPipelineKey = pipeline::key(ComputePipelineVariant{
		.shaderKey = CLOD_SHADER_KEY,
		.layoutKey = CLOD_LAYOUT_KEY,
	});

	if (!computePipelines.contains(clodPipelineKey)) return;

	auto& renderView = render.get<View>(viewEntity);
	auto* visible = render.try_get<RenderVisibleEntities>(viewEntity);
	if (!visible) return;

	auto it = visible->entities.find(PointCloudClass);
	if (it == visible->entities.end()) return;

	// Compute view-projection matrix (camera-relative, camera at origin).
	glm::mat4 worldToViewMatrix = glm::mat4(
		glm::transpose(renderView.rotationMatrix));
	worldToViewMatrix[3] = glm::vec4(0.0f, 0.0f, 0.0f, 1.0f);
	glm::mat4 worldToClipMatrix =
		renderView.viewToClipMatrix * worldToViewMatrix;
	glm::vec3 forward = renderView.rotationMatrix[2] * -1.0f;
	glm::vec3 up = renderView.rotationMatrix[1];

	// Write uniforms and reset indirect args for all point clouds.
	for (auto pcEntity : it->second)
	{
		auto& ex = render.get<ExtractedPointCloud>(pcEntity);
		auto* clod = render.try_get<ClodBuffers>(pcEntity);
		if (!clod) continue;

		glm::dmat4 cameraRelative = ex.localToWorldMatrix;
		cameraRelative[3] -= glm::dvec4(renderView.position, 0.0);

		ClodUniform uniform{
			.viewProjectionMatrix = worldToClipMatrix,
			.localToCameraMatrix = glm::mat4(cameraRelative),
			.forward = forward,
			.up = up,
			.pointSpacingMeters = ex.pointSpacingMeters,
			.pointCount = ex.count,
		};

		device.writeBuffer(clod->uniformBuffer, 0,
			std::as_bytes(std::span(&uniform, 1)));

		uint32_t indirectData[4] = { 6, 0, 0, 0 };
		device.writeBuffer(clod->indirectArgs, 0,
			std::as_bytes(std::span(indirectData)));
	}

	// Dispatch compute for all point clouds.
	auto encoder = device.createCommandEncoder("clod_compute");

	for (auto pcEntity : it->second)
	{
		auto& ex = render.get<ExtractedPointCloud>(pcEntity);
		auto* clod = render.try_get<ClodBuffers>(pcEntity);
		if (!clod) continue;

		auto bindGroup = device.createBindGroup(
			*bglCache[CLOD_BGL_KEY],
			renderer::BindGroupDesc{
				.entries = std::array<wgpu::BindGroupEntry, 4>{
					renderer::bg::buffer(0, clod->uniformBuffer),
					renderer::bg::buffer(1, *ex.points.buffer,
						ex.points.offsetBytes, ex.points.sizeBytes),
					renderer::bg::buffer(2, clod->outputPoints),
					renderer::bg::buffer(3, clod->indirectArgs),
				},
				.label = "clod_bind_group"
			});

		auto pass = encoder.BeginComputePass();
		pass.SetPipeline(computePipelines[clodPipelineKey]->handle());
		pass.SetBindGroup(0, bindGroup.handle());

		uint32_t workgroupCount = (ex.count + 255) / 256;
		pass.DispatchWorkgroups(workgroupCount);
		pass.End();
	}

	wgpu::CommandBuffer cmd = encoder.Finish();
	device.submit({ &cmd, 1 });
}

void prepare_point_cloud_pipelines(entt::registry& registry,
	ShaderCache& shaders, PipelineLayoutCache& layouts,
	RenderPipelineCache& pipelines)
{
	auto& device = registry.ctx().get<renderer::Device>();

	renderer::VertexAttribute attrs[] = {
		{ 0, wgpu::VertexFormat::Float32x3, 0 },
		{ 1, wgpu::VertexFormat::Uint32, 12 },
	};

	renderer::VertexBufferLayout vertexLayout{
		.stride = sizeof(Point),
		.stepMode = wgpu::VertexStepMode::Instance,
		.attributes = attrs
	};

	auto& layout = *layouts[LAYOUT_KEY];

	for (auto [entity, target] :
		registry.view<ColorTarget>().each())
	{
		auto* depth = registry.try_get<DepthTarget>(entity);
		wgpu::TextureFormat depthFormat = depth
			? depth->texture.format()
			: wgpu::TextureFormat::Undefined;

		if (depthFormat == wgpu::TextureFormat::Undefined) continue;

		// Depth pre-pass pipeline: depth write ON, no color attachment.
		auto depthKey = pipeline::key(RenderPipelineVariant{
			.shaderKey = DEPTH_SHADER_KEY,
			.layoutKey = LAYOUT_KEY,
			.colorFormat = wgpu::TextureFormat::Undefined,
			.depthFormat = depthFormat });

		if (!pipelines.contains(depthKey))
		{
			auto& depthShader = *shaders[DEPTH_SHADER_KEY];

			pipelines.load(depthKey, device,
				renderer::RenderPipelineDesc{
					.vertex = {
						.module = &depthShader,
						.entryPoint = "vs_main",
						.buffers = { &vertexLayout, 1 }
					},
					.fragment = renderer::FragmentState{
						.module = &depthShader,
						.entryPoint = "fs_main"
					},
					.depthStencil = renderer::DepthStencilState{
						.format = depthFormat,
						.depthWriteEnabled = true,
						.depthCompare = wgpu::CompareFunction::Less
					},
					.label = "point_cloud_depth_pipeline"
				}, layout);
		}

		// Accumulate pipeline: additive blend to RGBA16Float, depth read-only.
		auto accumKey = pipeline::key(RenderPipelineVariant{
			.shaderKey = ACCUM_SHADER_KEY,
			.layoutKey = LAYOUT_KEY,
			.colorFormat = wgpu::TextureFormat::RGBA16Float,
			.depthFormat = depthFormat });

		if (!pipelines.contains(accumKey))
		{
			auto& accumShader = *shaders[ACCUM_SHADER_KEY];

			renderer::ColorTargetState accumColorTarget{
				.format = wgpu::TextureFormat::RGBA16Float,
				.blend = renderer::blend::additive()
			};

			pipelines.load(accumKey, device,
				renderer::RenderPipelineDesc{
					.vertex = {
						.module = &accumShader,
						.entryPoint = "vs_main",
						.buffers = { &vertexLayout, 1 }
					},
					.fragment = renderer::FragmentState{
						.module = &accumShader,
						.entryPoint = "fs_main",
						.targets = { &accumColorTarget, 1 }
					},
					.depthStencil = renderer::DepthStencilState{
						.format = depthFormat,
						.depthWriteEnabled = false,
						.depthCompare = wgpu::CompareFunction::LessEqual
					},
					.label = "point_cloud_accumulate_pipeline"
				}, layout);
		}
	}

	// EDL pipeline (fullscreen triangle, no depth, no vertex buffers).
	for (auto [entity, target] :
		registry.view<ColorTarget>().each())
	{
		auto edlPipelineKey = pipeline::key(RenderPipelineVariant{
			.shaderKey = EDL_SHADER_KEY,
			.layoutKey = EDL_LAYOUT_KEY,
			.colorFormat = target.format });

		if (pipelines.contains(edlPipelineKey))
		{
			continue;
		}

		auto& edlShader = *shaders[EDL_SHADER_KEY];
		auto& edlLayout = *layouts[EDL_LAYOUT_KEY];

		renderer::ColorTargetState edlColorTarget{
			.format = target.format };

		pipelines.load(edlPipelineKey, device,
			renderer::RenderPipelineDesc{
				.vertex = {
					.module = &edlShader,
					.entryPoint = "vs_main",
				},
				.fragment = renderer::FragmentState{
					.module = &edlShader,
					.entryPoint = "fs_main",
					.targets = { &edlColorTarget, 1 }
				},
				.label = "edl_pipeline"
			}, edlLayout);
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

		if (depthFormat == wgpu::TextureFormat::Undefined) continue;

		auto depthPipelineKey = pipeline::key(RenderPipelineVariant{
			.shaderKey = DEPTH_SHADER_KEY,
			.layoutKey = LAYOUT_KEY,
			.colorFormat = wgpu::TextureFormat::Undefined,
			.depthFormat = depthFormat });

		auto accumPipelineKey = pipeline::key(RenderPipelineVariant{
			.shaderKey = ACCUM_SHADER_KEY,
			.layoutKey = LAYOUT_KEY,
			.colorFormat = wgpu::TextureFormat::RGBA16Float,
			.depthFormat = depthFormat });

		if (!pipelines.contains(depthPipelineKey) ||
			!pipelines.contains(accumPipelineKey)) continue;

		// Build draw list.
		PointCloudDrawList drawList;
		drawList.depthPipelineKey = depthPipelineKey;
		drawList.accumPipelineKey = accumPipelineKey;
		auto& pcEntities = it->second;

		for (uint32_t i = 0; i < pcEntities.size(); i++)
		{
			auto& ex = render.get<ExtractedPointCloud>(pcEntities[i]);
			auto* clod = render.try_get<ClodBuffers>(pcEntities[i]);

			uint32_t modelOffset = (globalModelIndex + i) *
				static_cast<uint32_t>(
					modelUniforms.dynamicBuffer.alignedSize());

			uint32_t materialOffset =
				render.get<Offset<MaterialUniform>>(pcEntities[i]).offset;

			if (!clod) continue;

			drawList.items.push_back(PointCloudDrawItem{
				.points = renderer::BufferSpan{
					&clod->outputPoints, 0,
					static_cast<uint64_t>(clod->capacity) * sizeof(Point)
				},
				.indirectArgs = &clod->indirectArgs,
				.modelOffset = modelOffset,
				.materialOffset = materialOffset,
			});
		}

		globalModelIndex += static_cast<uint32_t>(pcEntities.size());

		render.emplace_or_replace<PointCloudDrawList>(
			viewEntity, std::move(drawList));
	}
}

void draw_point_clouds(entt::registry& render, EdlInputs& edlInputs)
{
	edlInputs.entries.clear();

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
		if (!graphDepth) continue;

		auto depthHandle = graphDepth->resource;

		auto* colorTarget =
			render.try_get<ColorTarget>(rendersTo.target);
		if (!colorTarget) continue;

		auto swapchainFormat = colorTarget->format;

		auto& viewData = render.get<View>(viewEntity);
		auto vp = viewData.viewport;

		// Create transient RGBA16Float accumulation texture.
		auto accumHandle = renderGraph.resources().create(
			renderer::RenderGraphTexture{
				.desc = {
					.format = wgpu::TextureFormat::RGBA16Float,
					.usage = renderer::TextureUsage::RenderTarget,
					.width = colorTarget->width,
					.height = colorTarget->height
				}
			}, "point_cloud_accum");

		// Dispatch CLOD compute for this view before rendering.
		dispatch_clod_compute(render, viewEntity);

		// Pass 1: Depth pre-pass (conservative depth, no color).
		renderGraph.addPass("point_cloud_depth",
			[depthHandle]
			(renderer::RenderGraphBuilder& builder)
			{
				builder.write(depthHandle);
			},
			[&render, &device, depthHandle, viewEntity, vp]
			(renderer::RenderGraphResources& resources)
			{
				auto& depthTexture =
					resources.get<renderer::RenderGraphTexture>(
						depthHandle);

				auto encoder =
					device.createCommandEncoder("point_cloud_depth");

				wgpu::RenderPassDepthStencilAttachment depthAttachment{
					.view = depthTexture.view,
					.depthLoadOp = wgpu::LoadOp::Clear,
					.depthStoreOp = wgpu::StoreOp::Store,
					.depthClearValue = 1.0f
				};

				wgpu::RenderPassDescriptor passDesc{
					.depthStencilAttachment = &depthAttachment
				};

				auto pass = encoder.BeginRenderPass(&passDesc);
				pass.SetViewport(vp.x, vp.y, vp.width, vp.height, 0.0f, 1.0f);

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

				pass.SetPipeline(
					pipelines[dl.depthPipelineKey]->handle());

				pass.SetBindGroup(0, vbg.bindGroup.handle(),
					1, &vOffset.offset);

				for (auto& item : dl.items)
				{
					pass.SetBindGroup(1, modelBg.bindGroup.handle(),
						1, &item.modelOffset);

					pass.SetBindGroup(2, materialBg.bindGroup.handle(),
						1, &item.materialOffset);

					pass.SetVertexBuffer(0,
						item.points.buffer->handle(),
						item.points.offsetBytes,
						item.points.sizeBytes);

					pass.DrawIndirect(item.indirectArgs->handle(), 0);
				}

				pass.End();

				wgpu::CommandBuffer cmd = encoder.Finish();
				device.submit({ &cmd, 1 });
			});

		// Pass 2: Accumulate (additive blend to RGBA16Float, depth read-only).
		renderGraph.addPass("point_cloud_accumulate",
			[accumHandle, depthHandle]
			(renderer::RenderGraphBuilder& builder)
			{
				builder.write(accumHandle);
				builder.read(depthHandle);
			},
			[&render, &device, accumHandle, depthHandle, viewEntity, vp]
			(renderer::RenderGraphResources& resources)
			{
				auto& accumTexture =
					resources.get<renderer::RenderGraphTexture>(
						accumHandle);
				auto& depthTexture =
					resources.get<renderer::RenderGraphTexture>(
						depthHandle);

				auto encoder =
					device.createCommandEncoder("point_cloud_accum");

				wgpu::RenderPassColorAttachment color{
					.view = accumTexture.view,
					.loadOp = wgpu::LoadOp::Clear,
					.storeOp = wgpu::StoreOp::Store,
					.clearValue = { 0.0, 0.0, 0.0, 0.0 }
				};

				wgpu::RenderPassDepthStencilAttachment depthAttachment{
					.view = depthTexture.view,
					.depthLoadOp = wgpu::LoadOp::Load,
					.depthStoreOp = wgpu::StoreOp::Store,
				};

				wgpu::RenderPassDescriptor passDesc{
					.colorAttachmentCount = 1,
					.colorAttachments = &color,
					.depthStencilAttachment = &depthAttachment
				};

				auto pass = encoder.BeginRenderPass(&passDesc);
				pass.SetViewport(vp.x, vp.y, vp.width, vp.height, 0.0f, 1.0f);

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

				pass.SetPipeline(
					pipelines[dl.accumPipelineKey]->handle());

				pass.SetBindGroup(0, vbg.bindGroup.handle(),
					1, &vOffset.offset);

				for (auto& item : dl.items)
				{
					pass.SetBindGroup(1, modelBg.bindGroup.handle(),
						1, &item.modelOffset);

					pass.SetBindGroup(2, materialBg.bindGroup.handle(),
						1, &item.materialOffset);

					pass.SetVertexBuffer(0,
						item.points.buffer->handle(),
						item.points.offsetBytes,
						item.points.sizeBytes);

					pass.DrawIndirect(item.indirectArgs->handle(), 0);
				}

				pass.End();

				wgpu::CommandBuffer cmd = encoder.Finish();
				device.submit({ &cmd, 1 });
			});

		edlInputs.entries.push_back(EdlInput{
			.color = accumHandle,
			.depth = depthHandle,
			.output = colorHandle,
			.format = swapchainFormat,
			.viewport = vp,
		});
	}
}

void draw_edl(entt::registry& render, const EdlInputs& edlInputs)
{
	if (edlInputs.entries.empty()) return;

	auto& renderGraph = render.ctx().get<renderer::RenderGraph>();
	auto& device = render.ctx().get<renderer::Device>();

	for (auto& input : edlInputs.entries)
	{
		renderGraph.addPass("edl",
			[input](renderer::RenderGraphBuilder& builder)
			{
				builder.read(input.color);
				builder.read(input.depth);
				builder.write(input.output);
			},
			[&render, &device, input]
			(renderer::RenderGraphResources& resources)
			{
				auto& edlResources =
					render.ctx().get<EdlResources>();
				auto& pipelines =
					render.ctx().get<RenderPipelineCache>();
				auto& bglCache =
					render.ctx().get<BindGroupLayoutCache>();

				auto edlPipelineKey = pipeline::key(
					RenderPipelineVariant{
						.shaderKey = EDL_SHADER_KEY,
						.layoutKey = EDL_LAYOUT_KEY,
						.colorFormat = input.format });

				if (!pipelines.contains(edlPipelineKey)) return;

				auto& intermediateTexture =
					resources.get<renderer::RenderGraphTexture>(
						input.color);
				auto& depthTexture =
					resources.get<renderer::RenderGraphTexture>(
						input.depth);
				auto& outputTexture =
					resources.get<renderer::RenderGraphTexture>(
						input.output);

				auto edlBindGroup = device.createBindGroup(
					*bglCache[EDL_BGL_KEY],
					renderer::BindGroupDesc{
						.entries = std::array<wgpu::BindGroupEntry, 4>{
							renderer::bg::texture(0,
								intermediateTexture.view),
							renderer::bg::texture(1,
								depthTexture.view),
							renderer::bg::sampler(2,
								edlResources.sampler),
							renderer::bg::buffer(3,
								edlResources.uniformBuffer)
						},
						.label = "edl_bind_group"
					});

				auto encoder = device.createCommandEncoder("edl");

				wgpu::RenderPassColorAttachment color{
					.view = outputTexture.view,
					.loadOp = wgpu::LoadOp::Clear,
					.storeOp = wgpu::StoreOp::Store,
					.clearValue = { 5.0f/255.0f, 13.0f/255.0f, 29.0f/255.0f , 1.0 }
				};

				wgpu::RenderPassDescriptor passDesc{
					.colorAttachmentCount = 1,
					.colorAttachments = &color
				};

				auto pass = encoder.BeginRenderPass(&passDesc);
				pass.SetViewport(input.viewport.x, input.viewport.y,
					input.viewport.width, input.viewport.height, 0.0f, 1.0f);

				pass.SetPipeline(
					pipelines[edlPipelineKey]->handle());
				pass.SetBindGroup(0, edlBindGroup.handle());
				pass.Draw(3);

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
	engine.addSystem<Render, Extract, &extract_edl_toggle>();
	engine.addSystem<Render, Prepare, &prepare_clod_buffers>();
	engine.addSystem<Render, Prepare, &prepare_point_cloud_materials>();
	engine.addSystem<Render, Prepare, &prepare_point_cloud_models>();
	engine.addSystem<Render, Prepare, &prepare_point_cloud_bind_groups>();
	engine.addSystem<Render, Prepare, &prepare_point_cloud_pipelines>();
	engine.addSystem<Render, Prepare, &prepare_edl_uniforms>();
	engine.addSystem<Render, Queue, &queue_point_clouds>();
	engine.addSystem<Render, Draw, &draw_point_clouds>();
	engine.addSystem<Render, Draw, &draw_edl>();
}

void PointCloudPlugin::finish(Engine& engine)
{
	auto& registry = engine.registry<Render>();

	auto& device = registry.ctx().get<renderer::Device>();
	auto& shaderCache = registry.ctx().get<ShaderCache>();
	auto& bindGroupLayoutCache = registry.ctx().get<BindGroupLayoutCache>();
	auto& layoutCache = registry.ctx().get<PipelineLayoutCache>();

	// Load HQS shaders (resolves #include directives).
	auto depthSource = renderer::shader::load(
		"D:/projects/outpoint/assets"
		"/shaders/point_cloud/depth.wgsl");

	shaderCache.load(
		DEPTH_SHADER_KEY,
		device,
		renderer::ShaderModuleDesc{
			.source = depthSource,
			.label = "point_cloud_depth_shader"
		});

	auto accumSource = renderer::shader::load(
		"D:/projects/outpoint/assets"
		"/shaders/point_cloud/accumulate.wgsl");

	shaderCache.load(
		ACCUM_SHADER_KEY,
		device,
		renderer::ShaderModuleDesc{
			.source = accumSource,
			.label = "point_cloud_accumulate_shader"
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

	// --- EDL post-process setup ---

	auto edlSource = renderer::shader::load(
		"D:/projects/outpoint/assets"
		"/shaders/point_cloud/edl.wgsl");

	shaderCache.load(
		EDL_SHADER_KEY,
		device,
		renderer::ShaderModuleDesc{
			.source = edlSource,
			.label = "edl_shader"
		});

	bindGroupLayoutCache.load(
		EDL_BGL_KEY,
		device,
		renderer::BindGroupLayoutDesc{
			.entries = std::array<wgpu::BindGroupLayoutEntry, 4>{
				renderer::bgl::texture_2D(0,
					wgpu::ShaderStage::Fragment,
					wgpu::TextureSampleType::Float),
				renderer::bgl::texture_2D(1,
					wgpu::ShaderStage::Fragment,
					wgpu::TextureSampleType::Depth),
				renderer::bgl::sampler(2,
					wgpu::ShaderStage::Fragment,
					wgpu::SamplerBindingType::NonFiltering),
				renderer::bgl::uniform(3,
					wgpu::ShaderStage::Fragment,
					sizeof(EdlUniform))
			},
			.label = "edl_bind_group_layout"
		});

	std::array<wgpu::BindGroupLayout, 1> edlBindGroupLayouts = {
		bindGroupLayoutCache[EDL_BGL_KEY]->handle()
	};

	layoutCache.load(EDL_LAYOUT_KEY, device,
		renderer::PipelineLayoutDesc{
			.bindGroupLayouts = edlBindGroupLayouts,
			.label = "edl_layout"
		});

	registry.ctx().emplace<EdlResources>(EdlResources{
		.uniformBuffer = device.createBuffer(
			renderer::BufferDesc{
				.size = sizeof(EdlUniform),
				.usage = renderer::BufferUsage::Uniform,
				.label = "edl_uniform_buffer"
			}),
		.sampler = device.createSampler(
			renderer::sampler::nearest_clamp()),
		.strength = edlStrength,
		.radius = edlRadius,
	});

	// --- CLOD compute setup ---

	auto clodSource = renderer::shader::load(
		"D:/projects/outpoint/assets"
		"/shaders/point_cloud/clod.wgsl");

	shaderCache.load(
		CLOD_SHADER_KEY,
		device,
		renderer::ShaderModuleDesc{
			.source = clodSource,
			.label = "clod_compute_shader"
		});

	bindGroupLayoutCache.load(
		CLOD_BGL_KEY,
		device,
		renderer::BindGroupLayoutDesc{
			.entries = std::array<wgpu::BindGroupLayoutEntry, 4>{
				renderer::bgl::uniform(0,
					wgpu::ShaderStage::Compute,
					sizeof(ClodUniform)),
				renderer::bgl::storage(1,
					wgpu::ShaderStage::Compute,
					0, true),
				renderer::bgl::storage(2,
					wgpu::ShaderStage::Compute),
				renderer::bgl::storage(3,
					wgpu::ShaderStage::Compute),
			},
			.label = "clod_bind_group_layout"
		});

	std::array<wgpu::BindGroupLayout, 1> clodBindGroupLayouts = {
		bindGroupLayoutCache[CLOD_BGL_KEY]->handle()
	};

	layoutCache.load(CLOD_LAYOUT_KEY, device,
		renderer::PipelineLayoutDesc{
			.bindGroupLayouts = clodBindGroupLayouts,
			.label = "clod_layout"
		});

	auto& computePipelines = registry.ctx().get<ComputePipelineCache>();

	auto clodPipelineKey = pipeline::key(ComputePipelineVariant{
		.shaderKey = CLOD_SHADER_KEY,
		.layoutKey = CLOD_LAYOUT_KEY,
	});

	computePipelines.load(clodPipelineKey, device,
		renderer::ComputePipelineDesc{
			.module = &*shaderCache[CLOD_SHADER_KEY],
			.entryPoint = "cs_main",
			.label = "clod_compute_pipeline"
		},
		*layoutCache[CLOD_LAYOUT_KEY]);
}

} // namespace engine
