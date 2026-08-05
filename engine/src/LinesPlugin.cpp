#include "engine/LinesPlugin.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>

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

struct LinesSettingsGpu
{
	float lineWidthPixels = 2.0f;
	float _pad[3] = { 0.0f, 0.0f, 0.0f };
};
static_assert(sizeof(LinesSettingsGpu) % 16 == 0);

// One instance per segment. Endpoints are absolute world positions, each split
// into two floats, so the buffer does not depend on any camera and every view
// can share it.
struct LineGpu
{
	glm::vec3 startHigh;
	glm::vec3 startLow;
	glm::vec3 endHigh;
	glm::vec3 endLow;

	std::uint32_t packedColor;
};

struct LinesViewBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = type::label<LinesViewBindGroup>(),
		.entries = {
			ViewBindGroupEntry::LAYOUT,
			wgpu::BindGroupLayoutEntry{
				.binding = 1,
				// Line width is only used while expanding the quad.
				.visibility = wgpu::ShaderStage::Vertex,
				.buffer = wgpu::BufferBindingLayout{
					.type = wgpu::BufferBindingType::Uniform,
					.minBindingSize = sizeof(LinesSettingsGpu),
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
	},
};

// Immediate mode: whoever wants a gizmo re-submits it every frame, so the list
// is emptied before the frame's systems run.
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
		// Doubles stop here: the split is what carries ECEF magnitudes into
		// floats without losing the metres that matter.
		const math::DoubleFloat<3> start{ line.start };
		const math::DoubleFloat<3> end{ line.end };

		lineBuffer.push(LineGpu{
			.startHigh = start.high,
			.startLow = start.low,
			.endHigh = end.high,
			.endLow = end.low,
			.packedColor = line.color.pack(),
		});
	}

	renderRegistry.ctx().get<graphics::ValueBuffer<LinesSettingsGpu>>().set(
		LinesSettingsGpu{
			.lineWidthPixels =
				mainRegistry.ctx().get<LinesSettings>().lineWidthPixels,
		});
}

void prepare_line_buffers(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();

	registry.ctx().get<graphics::ValueBuffer<LinesSettingsGpu>>().flush(device);
	registry.ctx().get<graphics::VectorBuffer<LineGpu>>().flush(device);
}

void prepare_line_bind_groups(entt::registry& registry)
{
	const wgpu::Buffer settingsBuffer = static_cast<wgpu::Buffer>(
		registry.ctx().get<graphics::ValueBuffer<LinesSettingsGpu>>());
	if (!settingsBuffer)
	{
		return; // settings not flushed yet, so there is nothing to bind
	}

	auto& device = registry.ctx().get<graphics::Device>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	for (auto [entity, viewEntry] : registry.view<ViewBindGroupEntry>().each())
	{
		if (registry.all_of<LinesViewBindGroup>(entity))
		{
			continue;
		}

		registry.emplace<LinesViewBindGroup>(entity,
			device.createBindGroup(graphics::BindGroupDescriptor{
				.label = type::label<LinesViewBindGroup>(),
				.layout = *pipelineCache.load(LinesViewBindGroup::LAYOUT),
				.entries = std::array{
					static_cast<wgpu::BindGroupEntry>(viewEntry),
					wgpu::BindGroupEntry{
						.binding = 1,
						.buffer = settingsBuffer,
						.offset = 0,
						.size = sizeof(LinesSettingsGpu),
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
			.loadPersistent("engine://shaders/lines/line.wgsl") };

	return graphics::RenderPipelineKeyDescriptor{
		.label = "lines",
		.layout = { LinesViewBindGroup::LAYOUT },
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
		registry.view<ViewColorTargets, LinesViewBindGroup>().each())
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

namespace wireframe
{

namespace // anonymous
{

// Which side of the center a corner sits on, per axis. Corners are indexed as
// (x ? 4 : 0) | (y ? 2 : 0) | (z ? 1 : 0), a set bit picking the positive side.
// BOX_EDGES below depends on this ordering.
constexpr glm::dvec3 corner_sign(const std::size_t corner)
{
	return glm::dvec3{
		(corner & 4) ? 1.0 : -1.0,
		(corner & 2) ? 1.0 : -1.0,
		(corner & 1) ? 1.0 : -1.0,
	};
}

// The 12 edges are exactly the corner pairs differing in a single bit. Purely
// topological, so it serves any shape with a box's connectivity: a frustum is
// one, with the z bit picking the near or far plane instead of a side.
constexpr std::array<std::pair<int, int>, 12> BOX_EDGES{ {
	{ 0, 1 }, { 2, 3 }, { 4, 5 }, { 6, 7 }, // along z
	{ 0, 2 }, { 1, 3 }, { 4, 6 }, { 5, 7 }, // along y
	{ 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 }, // along x
} };

std::array<Line, 12> box_lines(const std::array<glm::dvec3, 8>& corners,
	math::Color color)
{
	std::array<Line, 12> edges{};
	for (std::size_t edge = 0; edge < BOX_EDGES.size(); edge++)
	{
		const auto [from, to] = BOX_EDGES[edge];
		edges[edge] = Line{ corners[from], corners[to], color };
	}

	return edges;
}

} // anonymous namespace

std::array<Line, 12> obb(const math::Obb<double>& box, math::Color color)
{
	// Already world space, so the corners go straight through. The half axes
	// carry direction, hence a matrix product rather than per component.
	std::array<glm::dvec3, 8> corners{};
	for (std::size_t corner = 0; corner < corners.size(); corner++)
	{
		corners[corner] = box.center + box.halfAxesBasis * corner_sign(corner);
	}

	return box_lines(corners, color);
}

std::array<Line, 12> frustum(const glm::dmat4& localToWorld,
	const double verticalFov, const double aspectRatio,
	const double nearDistance, const double farDistance, math::Color color)
{
	const double tanHalfFov = std::tan(0.5 * verticalFov);

	std::array<glm::dvec3, 8> corners{};
	for (std::size_t corner = 0; corner < corners.size(); corner++)
	{
		const glm::dvec3 sign = corner_sign(corner);

		// The z bit selects the plane rather than a side, so the two "along z"
		// edge groups connect near to far.
		const double distance = sign.z < 0.0 ? nearDistance : farDistance;

		const double halfHeight = distance * tanHalfFov;
		const double halfWidth = halfHeight * aspectRatio;

		// View space looks down -z, so the plane sits at negative distance.
		corners[corner] = glm::dvec3{ localToWorld * glm::dvec4{
			sign.x * halfWidth, sign.y * halfHeight, -distance, 1.0 } };
	}

	return box_lines(corners, color);
}

} // namespace wireframe

void LinesPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(LinesPlugin, CameraPlugin);
}

void LinesPlugin::build(Engine& engine)
{
	entt::registry& mainRegistry = engine.registry<Main>();

	mainRegistry.ctx().emplace<Lines>();
	mainRegistry.ctx().emplace<LinesSettings>();

	entt::registry& renderRegistry = engine.registry<Render>();

	renderRegistry.ctx().emplace<graphics::VectorBuffer<LineGpu>>(
		graphics::VectorBufferDescriptor{
			.label = "lines",
			.usage = wgpu::BufferUsage::Vertex,
		});
	renderRegistry.ctx().emplace<graphics::ValueBuffer<LinesSettingsGpu>>(
		graphics::ValueBufferDescriptor{ .label = "line_settings" });

	OP_ADD_SYSTEM(Main, PreUpdate, clear_lines);

	OP_ADD_SYSTEM(Render, Extract, extract_lines);
	OP_ADD_SYSTEM(Render, Prepare, prepare_line_buffers);
	OP_ADD_SYSTEM(Render, Prepare, prepare_line_bind_groups);
	OP_ADD_SYSTEM(Render, Draw, draw_lines);
}

} // namespace engine