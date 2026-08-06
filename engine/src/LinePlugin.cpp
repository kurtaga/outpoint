#include "engine/LinePlugin.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

#include <entt/entt.hpp>
#include <webgpu/webgpu_cpp.h>

#include "core/Assets.hpp"
#include "math/DoubleFloat.hpp"
#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/CameraPlugin.hpp"
#include "engine/ViewPlugin.hpp"
#include "engine/Type.hpp"
#include "graphics/Device.hpp"
#include "graphics/PipelineCache.hpp"
#include "graphics/ShaderLoader.hpp"
#include "graphics/ValueBuffer.hpp"
#include "graphics/VectorBuffer.hpp"

namespace engine
{

namespace // anonymous
{

struct LineSettingsGpu
{
	float opacity = 1.0f;
	float _pad[3] = { 0.0f, 0.0f, 0.0f };
};
static_assert(sizeof(LineSettingsGpu) % 16 == 0);

struct LineGpu
{
	glm::vec3 startHigh;
	glm::vec3 startLow;
	glm::vec3 endHigh;
	glm::vec3 endLow;

	std::uint32_t packedColor;
	// Per line rather than a uniform, so one batch can mix widths.
	float width;
};

struct LineViewBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = type::label<LineViewBindGroup>(),
		.entries = {
			ViewBindGroupEntry::LAYOUT,
			wgpu::BindGroupLayoutEntry{
				.binding = 1,
				// Opacity is applied to the vertex color, not in the fragment.
				.visibility = wgpu::ShaderStage::Vertex,
				.buffer = wgpu::BufferBindingLayout{
					.type = wgpu::BufferBindingType::Uniform,
					.minBindingSize = sizeof(LineSettingsGpu),
				},
			},
		},
	};

	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
};

const graphics::VertexBufferLayout LINE_VERTEX_BUFFER_LAYOUT{
	.stepMode = wgpu::VertexStepMode::Instance,
	.arrayStride = sizeof(LineGpu),
	.attributes = {
		wgpu::VertexAttribute{
			.format = wgpu::VertexFormat::Float32x3,
			.offset = offsetof(LineGpu, startHigh),
			.shaderLocation = 0,
		},
		wgpu::VertexAttribute{
			.format = wgpu::VertexFormat::Float32x3,
			.offset = offsetof(LineGpu, startLow),
			.shaderLocation = 1,
		},
		wgpu::VertexAttribute{
			.format = wgpu::VertexFormat::Float32x3,
			.offset = offsetof(LineGpu, endHigh),
			.shaderLocation = 2,
		},
		wgpu::VertexAttribute{
			.format = wgpu::VertexFormat::Float32x3,
			.offset = offsetof(LineGpu, endLow),
			.shaderLocation = 3,
		},
		wgpu::VertexAttribute{
			.format = wgpu::VertexFormat::Uint32,
			.offset = offsetof(LineGpu, packedColor),
			.shaderLocation = 4,
		},
		wgpu::VertexAttribute{
			.format = wgpu::VertexFormat::Float32,
			.offset = offsetof(LineGpu, width),
			.shaderLocation = 5,
		},
	},
};

// Immediate mode.
void clear_lines(entt::registry& registry)
{
	registry.ctx().get<Lines>().data.clear();
}

void extract_lines(entt::registry& renderRegistry)
{
	entt::registry& mainRegistry = renderRegistry.ctx().get<MainRegistry>();

	auto& lineBuffer =
		renderRegistry.ctx().get<graphics::VectorBuffer<LineGpu>>();

	lineBuffer.clear();

	for (const Line& line : mainRegistry.ctx().get<Lines>().data)
	{
		const math::DoubleFloat<3> start{ line.start };
		const math::DoubleFloat<3> end{ line.end };

		lineBuffer.push(LineGpu{
			.startHigh = start.high,
			.startLow = start.low,
			.endHigh = end.high,
			.endLow = end.low,
			.packedColor = line.color.pack(),
			.width = line.width,
		});
	}

	renderRegistry.ctx().get<graphics::ValueBuffer<LineSettingsGpu>>().set(
		LineSettingsGpu{
			.opacity = mainRegistry.ctx().get<LineSettings>().opacity,
		});
}

void prepare_line_buffers(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();

	registry.ctx().get<graphics::ValueBuffer<LineSettingsGpu>>().flush(device);
	registry.ctx().get<graphics::VectorBuffer<LineGpu>>().flush(device);
}

void prepare_line_bind_groups(entt::registry& registry)
{
	const wgpu::Buffer settingsBuffer = static_cast<wgpu::Buffer>(
		registry.ctx().get<graphics::ValueBuffer<LineSettingsGpu>>());
	if (!settingsBuffer)
	{
		return; // settings not flushed yet, so there is nothing to bind
	}

	auto& device = registry.ctx().get<graphics::Device>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	for (auto [entity, viewEntry] : registry.view<ViewBindGroupEntry>().each())
	{
		if (registry.all_of<LineViewBindGroup>(entity))
		{
			continue;
		}

		registry.emplace<LineViewBindGroup>(entity,
			device.createBindGroup(graphics::BindGroupDescriptor{
				.label = type::label<LineViewBindGroup>(),
				.layout = *pipelineCache.load(LineViewBindGroup::LAYOUT),
				.entries = std::array{
					static_cast<wgpu::BindGroupEntry>(viewEntry),
					wgpu::BindGroupEntry{
						.binding = 1,
						.buffer = settingsBuffer,
						.offset = 0,
						.size = sizeof(LineSettingsGpu),
					},
				},
			}));
	}
}

graphics::RenderPipelineKeyDescriptor specialize_line_pipeline(
	entt::registry& registry)
{
	const graphics::ShaderModuleKey shader{
		.shader = registry.ctx().get<core::Assets<graphics::ShaderLoader>>()
			.loadPersistent("engine://shaders/lines/render.wgsl") };

	return graphics::RenderPipelineKeyDescriptor{
		.label = "lines",
		.layout = { LineViewBindGroup::LAYOUT },
		.vertex = {
			.shader = shader,
			.entryPoint = "vertex",
			.buffers = { LINE_VERTEX_BUFFER_LAYOUT },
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
							.srcFactor = wgpu::BlendFactor::SrcAlpha,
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
		},
		// NOTE: no depth state on purpose. A gizmo describes geometry, so it
		// has to stay visible through it.
	};
}

void draw_lines(entt::registry& registry)
{
	auto& lineBuffer =
		registry.ctx().get<graphics::VectorBuffer<LineGpu>>();

	const std::uint32_t lineCount = lineBuffer.size();
	if (lineCount == 0)
	{
		return;
	}

	auto& draw = registry.ctx().get<DrawContext>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	for (auto [entity, colorTargets, linesViewBindGroup] :
		registry.view<ViewColorTargets, LineViewBindGroup>().each())
	{
		wgpu::RenderPassEncoder passEncoder = draw.beginProfiledRenderPass({
			.label = "lines",
			.colorAttachments = {
				wgpu::RenderPassColorAttachment{
					.view = colorTargets.current().view,
					.loadOp = wgpu::LoadOp::Load, // an overlay, never clears
					.storeOp = wgpu::StoreOp::Store,
				},
			},
		});

		// TODO: could be stored, not specialized each frame.
		passEncoder.SetPipeline(
			*pipelineCache.load(specialize_line_pipeline(registry)));

		passEncoder.SetBindGroup(0, linesViewBindGroup);
		passEncoder.SetVertexBuffer(0, static_cast<wgpu::Buffer>(lineBuffer), 0,
			static_cast<std::uint64_t>(lineCount) * sizeof(LineGpu));

		// Six vertices expand each segment into a screen-space quad.
		passEncoder.Draw(6, lineCount);

		passEncoder.End();
	}
}

} // anonymous namespace

void LinePlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(LinePlugin, CameraPlugin);
}

void LinePlugin::build(Engine& engine)
{
	entt::registry& mainRegistry = engine.registry<Main>();

	mainRegistry.ctx().emplace<Lines>();
	mainRegistry.ctx().emplace<LineSettings>();

	entt::registry& renderRegistry = engine.registry<Render>();

	renderRegistry.ctx().emplace<graphics::VectorBuffer<LineGpu>>(
		graphics::VectorBufferDescriptor{
			.label = "lines",
			.usage = wgpu::BufferUsage::Vertex,
		});
	renderRegistry.ctx().emplace<graphics::ValueBuffer<LineSettingsGpu>>(
		graphics::ValueBufferDescriptor{ .label = "line_settings" });

	OP_ADD_SYSTEM(Main, PreUpdate, clear_lines);

	OP_ADD_SYSTEM(Render, Extract, extract_lines);
	OP_ADD_SYSTEM(Render, Prepare, prepare_line_buffers);
	OP_ADD_SYSTEM(Render, Prepare, prepare_line_bind_groups);
	OP_ADD_SYSTEM(Render, Draw, draw_lines);
}

} // namespace engine