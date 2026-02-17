#pragma once

#include <random>

#include <glm/glm.hpp>
#include <entt/entt.hpp>

#include "core/Utils.hpp"
#include "renderer/Device.hpp"
#include "renderer/Surface.hpp"
#include "renderer/RenderGraph.hpp"
#include "renderer/DynamicBuffer.hpp"
#include "engine/Engine.hpp"
#include "engine/RenderGraphPlugin.hpp"
#include "engine/detail/RenderCaches.hpp"
#include "engine/TransformPlugin.hpp"
#include "engine/RenderLayers.hpp"
#include "engine/CameraPlugin.hpp"
#include "engine/ViewPlugin.hpp"

namespace engine
{

// --- Components ---

struct ExtractedPointCloud
{
	renderer::BufferSpan pointsBuffer;
	uint32_t count = 0;
	float pointSpacingMeters = 1.0f;
};

// GPU uniform struct (uploaded to shared dynamic buffer).
struct PerPointCloud
{
	glm::mat4 worldMatrix{ 1.0f };
	float pointSpacingMeters = 1.0f;
	float _pad0[3] = { 0.0f };
};
static_assert(sizeof(PerPointCloud) % 16 == 0);

// GPU vertex type.
struct PointVertex
{
	glm::vec3 position;
	uint32_t rgba8;
};

// Offset into the shared PerPointCloud uniform buffer.
struct PointCloudUniformOffset
{
	uint64_t offset = 0;
};

// Draw item for a single point cloud.
struct PointCloudDrawItem
{
	renderer::BufferSpan pointsBuffer;
	uint32_t pointCount;
	uint32_t uniformOffset;
};

// Per-camera draw list for point clouds.
struct PointCloudDrawList
{
	std::vector<PointCloudDrawItem> items;
};

// Shared resources for point cloud rendering (stored in ctx).
struct PointCloudUniforms
{
	renderer::DynamicBuffer<PerPointCloud> buffer;
};

// --- Resource IDs ---

using namespace entt::literals;
constexpr auto POINT_CLOUD_SHADER_ID = "point_cloud_shader"_hs;
constexpr auto POINT_CLOUD_PIPELINE_ID = "point_cloud_pipeline"_hs;
constexpr auto PER_POINT_CLOUD_LAYOUT_ID = "per_point_cloud_layout"_hs;
constexpr auto POINT_CLOUD_PIPELINE_LAYOUT_ID = "point_cloud_pipeline_layout"_hs;

namespace system
{

// --- Extract ---

// Test data - creates a point cloud with random points around origin.
inline void extract_test_point_clouds(entt::registry& mainWorld, entt::registry& renderWorld)
{
	auto& device = renderWorld.ctx().get<renderer::Device>();

	constexpr uint32_t pointCount = 100;
	constexpr float spread = 10.0f;

	std::vector<PointVertex> points(pointCount);
	std::mt19937 rng{ 42 };
	std::uniform_real_distribution<float> posDist{ -spread, spread };
	std::uniform_int_distribution<uint32_t> colorDist{ 0, 255 };

	for (auto& p : points)
	{
		p.position = { posDist(rng), posDist(rng), posDist(rng) };
		uint8_t r = static_cast<uint8_t>(colorDist(rng));
		uint8_t g = static_cast<uint8_t>(colorDist(rng));
		uint8_t b = static_cast<uint8_t>(colorDist(rng));
		p.rgba8 = (r) | (g << 8) | (b << 16) | (255u << 24);
	}

	auto buffer = device.createBuffer({
		.size = points.size() * sizeof(PointVertex),
		.usage = renderer::BufferUsage::Vertex,
		.label = "test_point_cloud"
	});

	device.writeBuffer(buffer, 0, std::span{
		reinterpret_cast<const std::byte*>(points.data()),
		points.size() * sizeof(PointVertex)
	});

	renderWorld.ctx().insert_or_assign<renderer::Buffer>(std::move(buffer));
	auto& storedBuffer = renderWorld.ctx().get<renderer::Buffer>();

	auto entity = renderWorld.create();
	renderWorld.emplace<ExtractedTransform>(entity);
	renderWorld.emplace<ExtractedPointCloud>(entity, ExtractedPointCloud{
		.pointsBuffer = static_cast<renderer::BufferSpan>(storedBuffer),
		.count = pointCount,
		.pointSpacingMeters = spread / 10.0f
	});
	renderWorld.emplace<RenderLayers>(entity, RenderLayers::all());
}

// --- Prepare ---

inline void prepare_point_cloud_uniforms(entt::registry& renderWorld)
{
	auto& device = renderWorld.ctx().get<renderer::Device>();

	// Get or create uniforms resource.
	if (!renderWorld.ctx().contains<PointCloudUniforms>())
	{
		renderWorld.ctx().emplace<PointCloudUniforms>(PointCloudUniforms{
			.buffer = renderer::DynamicBuffer<PerPointCloud>(
				device.limits().minUniformOffsetAlignmentBytes)
		});
	}

	auto& uniforms = renderWorld.ctx().get<PointCloudUniforms>();
	uniforms.buffer.reset();

	auto pointClouds = renderWorld.view<ExtractedTransform, ExtractedPointCloud>();

	// Reserve space.
	uint32_t count = 0;
	for ([[maybe_unused]] auto e : pointClouds) ++count;
	uniforms.buffer.reserve(count);

	// Push uniform data for each point cloud.
	for (auto [entity, transform, pc] : pointClouds.each())
	{
		PerPointCloud perPC{
			.worldMatrix = transform.worldMatrix,
			.pointSpacingMeters = pc.pointSpacingMeters
		};

		uint64_t offset = uniforms.buffer.push(perPC);
		renderWorld.emplace_or_replace<PointCloudUniformOffset>(entity,
			PointCloudUniformOffset{ .offset = offset });
	}

	uniforms.buffer.flush(device);
}

inline void prepare_point_cloud_pipeline(entt::registry& renderWorld, wgpu::TextureFormat targetFormat)
{
	auto& device = renderWorld.ctx().get<renderer::Device>();
	auto& layoutCache = renderWorld.ctx().get<BindGroupLayoutCache>();
	auto& pipelineLayoutCache = renderWorld.ctx().get<PipelineLayoutCache>();
	auto& shaderCache = renderWorld.ctx().get<ShaderCache>();
	auto& pipelineCache = renderWorld.ctx().get<RenderPipelineCache>();

	// Early out if pipeline already exists.
	if (pipelineCache.contains(POINT_CLOUD_PIPELINE_ID))
	{
		return;
	}

	// Per-point-cloud layout (dynamic offset).
	wgpu::BindGroupLayoutEntry perPointCloudEntries[] = {
		renderer::bgl::uniform(0, wgpu::ShaderStage::Vertex, sizeof(PerPointCloud), true)
	};
	layoutCache.load(PER_POINT_CLOUD_LAYOUT_ID, device,
		renderer::BindGroupLayoutDesc{
			.entries = perPointCloudEntries,
			.label = "PerPointCloudLayout"
		});

	// Pipeline layout.
	wgpu::BindGroupLayout bglHandles[] = {
		layoutCache[PER_VIEW_LAYOUT_ID]->handle(),
		layoutCache[PER_POINT_CLOUD_LAYOUT_ID]->handle()
	};
	pipelineLayoutCache.load(POINT_CLOUD_PIPELINE_LAYOUT_ID, device,
		renderer::PipelineLayoutDesc{
			.bindGroupLayouts = bglHandles,
			.label = "PointCloudPipelineLayout"
		});

	// Shader.
	auto shaderSource = renderer::shader::load(core::util::asset("shaders/point_cloud/render.wgsl"));
	shaderCache.load(POINT_CLOUD_SHADER_ID, device,
		renderer::ShaderModuleDesc{
			.source = shaderSource,
			.label = "PointCloudShader"
		});

	auto& pipelineLayout = *pipelineLayoutCache[POINT_CLOUD_PIPELINE_LAYOUT_ID];
	auto& shader = *shaderCache[POINT_CLOUD_SHADER_ID];

	// Vertex layout.
	renderer::VertexAttribute vertexAttribs[] = {
		{ .shaderLocation = 0, .format = wgpu::VertexFormat::Float32x3, .offset = 0 },
		{ .shaderLocation = 1, .format = wgpu::VertexFormat::Uint32, .offset = 12 },
	};
	renderer::VertexBufferLayout vertexLayouts[] = {{
		.stride = sizeof(PointVertex),
		.stepMode = wgpu::VertexStepMode::Instance,
		.attributes = vertexAttribs
	}};

	// Color target.
	renderer::ColorTargetState colorTargets[] = {{
		.format = targetFormat,
		.blend = renderer::blend::alpha_blend()
	}};

	// Pipeline.
	pipelineCache.load(POINT_CLOUD_PIPELINE_ID, device,
		renderer::RenderPipelineDesc{
			.vertex = {
				.module = &shader,
				.entryPoint = "vs_main",
				.buffers = vertexLayouts
			},
			.fragment = renderer::FragmentState{
				.module = &shader,
				.entryPoint = "fs_main",
				.targets = colorTargets
			},
			.topology = wgpu::PrimitiveTopology::TriangleList,
			.label = "PointCloudPipeline"
		},
		pipelineLayout);
}

inline void prepare_point_cloud_bind_group(entt::registry& renderWorld)
{
	if (!renderWorld.ctx().contains<PointCloudUniforms>())
	{
		return;
	}

	auto& uniforms = renderWorld.ctx().get<PointCloudUniforms>();
	if (!uniforms.buffer.hasBuffer() || uniforms.buffer.empty())
	{
		return;
	}

	auto& device = renderWorld.ctx().get<renderer::Device>();
	auto& layoutCache = renderWorld.ctx().get<BindGroupLayoutCache>();

	if (!layoutCache.contains(PER_POINT_CLOUD_LAYOUT_ID))
	{
		return;
	}

	auto& layout = *layoutCache[PER_POINT_CLOUD_LAYOUT_ID];

	wgpu::BindGroupEntry entries[] = {
		renderer::bg::buffer(0, uniforms.buffer.buffer(), 0, sizeof(PerPointCloud))
	};

	auto bindGroup = device.createBindGroup(layout, {
		.entries = entries,
		.label = "PointCloudUniformsBindGroup"
	});

	renderWorld.ctx().insert_or_assign<renderer::BindGroup>(std::move(bindGroup));
}

// --- Queue ---

inline void queue_point_clouds(entt::registry& renderWorld)
{
	if (!renderWorld.ctx().contains<PointCloudUniforms>())
	{
		return;
	}

	auto& uniforms = renderWorld.ctx().get<PointCloudUniforms>();

	auto cameras = renderWorld.view<ExtractedCamera, ExtractedView, RenderLayers, ViewUniformOffset>();
	auto pointClouds = renderWorld.view<ExtractedPointCloud, PointCloudUniformOffset, RenderLayers>();

	for (auto [camEntity, camera, view, camLayers, viewOffset] : cameras.each())
	{
		PointCloudDrawList drawList;

		for (auto [pcEntity, pc, pcOffset, pcLayers] : pointClouds.each())
		{
			if (camLayers.sharesAny(pcLayers))
			{
				drawList.items.push_back(PointCloudDrawItem{
					.pointsBuffer = pc.pointsBuffer,
					.pointCount = pc.count,
					.uniformOffset = static_cast<uint32_t>(pcOffset.offset)
				});
			}
		}

		renderWorld.emplace_or_replace<PointCloudDrawList>(camEntity, std::move(drawList));
	}
}

// --- Render Pass (lambda for graph) ---

inline void render_point_clouds(renderer::RenderGraph& graph, renderer::RenderGraphResource backbuffer, entt::registry& renderWorld)
{
	graph.addPass("point_clouds",
		[&](renderer::RenderGraphBuilder& builder) {
			builder.write(backbuffer);
		},
		[&graph, backbuffer, &renderWorld]() {
			auto& device = renderWorld.ctx().get<renderer::Device>();
			auto& pipelineCache = renderWorld.ctx().get<RenderPipelineCache>();

			if (!pipelineCache.contains(POINT_CLOUD_PIPELINE_ID))
			{
				return;
			}
			auto& pipeline = *pipelineCache[POINT_CLOUD_PIPELINE_ID];

			if (!renderWorld.ctx().contains<ViewUniforms>())
			{
				return;
			}
			auto& viewUniforms = renderWorld.ctx().get<ViewUniforms>();

			auto* pcBindGroup = renderWorld.ctx().find<renderer::BindGroup>();
			if (!pcBindGroup)
			{
				return;
			}

			auto& backbufferTexture = graph.getResource<renderer::RenderGraphTexture>(backbuffer);

			auto encoder = device.createCommandEncoder("point_clouds");

			wgpu::RenderPassColorAttachment colorAttachment{};
			colorAttachment.view = backbufferTexture.view;
			colorAttachment.loadOp = wgpu::LoadOp::Clear;
			colorAttachment.storeOp = wgpu::StoreOp::Store;
			colorAttachment.clearValue = { 0.1, 0.1, 0.1, 1.0 };

			wgpu::RenderPassDescriptor renderPassDesc{};
			renderPassDesc.colorAttachmentCount = 1;
			renderPassDesc.colorAttachments = &colorAttachment;
			renderPassDesc.label = "point_clouds";

			auto pass = encoder.BeginRenderPass(&renderPassDesc);

			auto cameras = renderWorld.view<ExtractedCamera, ViewUniformOffset, PointCloudDrawList>();

			for (auto [entity, camera, viewOffset, drawList] : cameras.each())
			{
				if (drawList.items.empty())
				{
					continue;
				}

				pass.SetPipeline(pipeline.handle());

				uint32_t viewOffsetU32 = static_cast<uint32_t>(viewOffset.offset);
				pass.SetBindGroup(0, viewUniforms.bindGroup.handle(), 1, &viewOffsetU32);

				for (const auto& item : drawList.items)
				{
					pass.SetBindGroup(1, pcBindGroup->handle(), 1, &item.uniformOffset);
					pass.SetVertexBuffer(0, item.pointsBuffer.buffer->handle(),
						item.pointsBuffer.offsetBytes, item.pointsBuffer.sizeBytes);

					pass.Draw(6, item.pointCount, 0, 0);
				}
			}

			pass.End();

			wgpu::CommandBuffer commands = encoder.Finish();
			device.submit({ &commands, 1 });
		}
	);
}

} // namespace system

struct PointCloudPlugin
{
	void build(Engine& engine)
	{
		auto& renderWorld = engine.renderWorld;

		// Register render graph builder callback.
		renderWorld.ctx().get<RenderGraphCallbacks>().builders.push_back(
			[&renderWorld](renderer::RenderGraph& graph, renderer::RenderGraphResource backbuffer) {
				system::render_point_clouds(graph, backbuffer, renderWorld);
			}
		);

		// Get surface format for pipeline creation.
		auto& surface = renderWorld.ctx().get<renderer::Surface>();
		wgpu::TextureFormat targetFormat = surface.format();

		// Register systems.
		engine.addSystem<Stage::Extract>([&]() {
			system::extract_test_point_clouds(engine.mainWorld, renderWorld);
		});

		engine.addSystem<Stage::Prepare>([&, targetFormat]() {
			system::prepare_point_cloud_uniforms(renderWorld);
			system::prepare_point_cloud_pipeline(renderWorld, targetFormat);
			system::prepare_point_cloud_bind_group(renderWorld);
		});

		engine.addSystem<Stage::Queue>([&]() {
			system::queue_point_clouds(renderWorld);
		});
	}
};

} // namespace engine
