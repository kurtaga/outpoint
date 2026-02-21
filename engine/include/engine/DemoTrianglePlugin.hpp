#pragma once

#include <cassert>
#include <cmath>
#include <cstring>

#include <entt/entt.hpp>

#include "core/Timer.hpp"
#include "math/Color.hpp"
#include "engine/Engine.hpp"
#include "engine/PipelineCacheKey.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/RenderCaches.hpp"
#include "engine/SyncPlugin.hpp"
#include "engine/WindowPlugin.hpp"

namespace engine
{

struct DemoTriangle
{
	math::Color clearColor;
	math::Color triangleColor = { 1.0f, 1.0f, 1.0f };
	std::array<float, 2> offset = {};
	float elapsed = 0.0f;
};

struct ExtractedDemoTriangle
{
	math::Color clearColor;
	math::Color triangleColor;
	std::array<float, 2> offset;
};

struct DemoTriangleGpu
{
	static constexpr bool in_place_delete = true;

	renderer::Buffer uniformBuffer;
	renderer::BindGroup bindGroup;
};

struct DemoTriangleUniforms
{
	float color[4];
	float offset[4];
};

namespace // anonymous
{

using namespace entt::literals;

const char* kDemoTriangleWgsl = R"(
struct Uniforms { color: vec4f, offset: vec4f };
@group(0) @binding(0) var<uniform> u: Uniforms;

@vertex fn vs_main(@builtin(vertex_index) i : u32) -> @builtin(position) vec4f {
    var pos = array<vec2f, 3>(
        vec2f( 0.0,  0.5),
        vec2f(-0.5, -0.5),
        vec2f( 0.5, -0.5)
    );
    return vec4f(pos[i] + u.offset.xy, 0.0, 1.0);
}

@fragment fn fs_main() -> @location(0) vec4f {
    return u.color;
}
)";

void update_demo_triangles(World& main)
{
	auto& timer = main.registry().ctx().get<core::Timer>();
	float dt = static_cast<float>(timer.dtSec());

	for (auto [entity, tri] : main.registry().view<DemoTriangle>().each())
	{
		tri.elapsed += dt;
		tri.offset[0] = std::sin(tri.elapsed) * 0.3f;
		tri.offset[1] = std::cos(tri.elapsed) * 0.3f;
	}
}

void extract_demo_triangles(World& main, World& render)
{
	for (auto [entity, w, demo] : main.registry().view<Window, DemoTriangle>().each())
	{
		auto* re = main.registry().try_get<RenderEntity>(entity);
		if (!re) continue;

		render.registry().emplace_or_replace<ExtractedDemoTriangle>(re->target,
			ExtractedDemoTriangle{
				.clearColor = demo.clearColor,
				.triangleColor = demo.triangleColor,
				.offset = demo.offset
			});
	}
}

void prepare_demo_triangles(World& render)
{
	auto* device = render.registry().ctx().find<renderer::Device>();
	if (!device) return;

	auto& shaders = render.registry().ctx().get<ShaderCache>();
	auto& bglCache = render.registry().ctx().get<BindGroupLayoutCache>();
	auto& layouts = render.registry().ctx().get<PipelineLayoutCache>();
	auto& pipelines = render.registry().ctx().get<RenderPipelineCache>();

	for (auto [entity, edt, rs] :
		render.registry().view<ExtractedDemoTriangle, RenderSurface>(
			entt::exclude<DemoTriangleGpu>).each())
	{
		if (!rs.instance.isConfigured()) continue;

		// Ensure shader and layout are cached (idempotent)
		constexpr auto kShader = "demo_triangle"_hs;
		constexpr auto kLayout = "demo_triangle"_hs;

		wgpu::BindGroupLayoutEntry bglEntry = renderer::bgl::uniform(0,
			wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment,
			sizeof(DemoTriangleUniforms));

		auto [bi, _0] = bglCache.load("demo_triangle"_hs,
			*device, renderer::BindGroupLayoutDesc{
				.entries = { &bglEntry, 1 },
				.label = "demo_triangle"
			});

		wgpu::BindGroupLayout bglHandle = bi->second->handle();
		auto [li, _2] = layouts.load(kLayout,
			*device, renderer::PipelineLayoutDesc{
				.bindGroupLayouts = { &bglHandle, 1 },
				.label = "demo_triangle"
			});

		auto [si, _1] = shaders.load(kShader,
			*device, renderer::ShaderModuleDesc{
				.source = kDemoTriangleWgsl, .label = "demo_triangle" });

		// Pipeline (keyed by shader + layout + surface format)
		auto pipelineKey = pipeline::key(RenderPipelineVariant{
			.shaderKey = kShader, .layoutKey = kLayout,
			.format = rs.instance.format() });

		if (!pipelines.contains(pipelineKey))
		{
			renderer::ColorTargetState colorTarget{ .format = rs.instance.format() };

			pipelines.load(pipelineKey, *device,
				renderer::RenderPipelineDesc{
					.vertex = { .module = &(*si->second), .entryPoint = "vs_main" },
					.fragment = renderer::FragmentState{
						.module = &(*si->second),
						.entryPoint = "fs_main",
						.targets = { &colorTarget, 1 }
					},
					.label = "demo_triangle"
				}, *li->second);
		}

		// Per-entity GPU resources
		auto uniformBuffer = device->createBuffer(renderer::BufferDesc{
			.size = sizeof(DemoTriangleUniforms),
			.usage = renderer::BufferUsage::Uniform,
			.label = "demo_triangle_uniforms"
		});

		auto& bgl = *bglCache["demo_triangle"_hs];
		wgpu::BindGroupEntry bgEntry = renderer::bg::buffer(0, uniformBuffer);
		auto bindGroup = device->createBindGroup(bgl,
			renderer::BindGroupDesc{
				.entries = { &bgEntry, 1 },
				.label = "demo_triangle"
			});

		render.registry().emplace<DemoTriangleGpu>(entity,
			DemoTriangleGpu{
				.uniformBuffer = std::move(uniformBuffer),
				.bindGroup = std::move(bindGroup)
			});
	}

	// Per-frame uniform writes
	for (auto [entity, edt, gpu] :
		render.registry().view<ExtractedDemoTriangle, DemoTriangleGpu>().each())
	{
		DemoTriangleUniforms uniforms{
			.color = { edt.triangleColor.r, edt.triangleColor.g, edt.triangleColor.b, edt.triangleColor.a },
			.offset = { edt.offset[0], edt.offset[1], 0.0f, 0.0f }
		};

		device->writeBuffer(gpu.uniformBuffer, 0,
			std::as_bytes(std::span(&uniforms, 1)));
	}
}

void draw_demo_triangles(World& render)
{
	auto* device = render.registry().ctx().find<renderer::Device>();
	if (!device) return;

	auto& pipelines = render.registry().ctx().get<RenderPipelineCache>();

	for (auto [entity, edt, gpu, rs] :
		render.registry().view<ExtractedDemoTriangle, DemoTriangleGpu, RenderSurface>().each())
	{
		auto key = pipeline::key(RenderPipelineVariant{
			.shaderKey = "demo_triangle"_hs, .layoutKey = "demo_triangle"_hs,
			.format = rs.instance.format() });
		if (!pipelines.contains(key)) continue;

		auto target = rs.instance.acquireTarget();
		auto encoder = device->createCommandEncoder("demo_triangle");

		wgpu::RenderPassColorAttachment color{
			.view = target.view,
			.loadOp = wgpu::LoadOp::Clear,
			.storeOp = wgpu::StoreOp::Store,
			.clearValue = { edt.clearColor.r, edt.clearColor.g, edt.clearColor.b, edt.clearColor.a }
		};

		wgpu::RenderPassDescriptor passDesc{
			.colorAttachmentCount = 1,
			.colorAttachments = &color
		};

		auto pipeline = pipelines[key];
		auto pass = encoder.BeginRenderPass(&passDesc);
		pass.SetPipeline(pipeline->handle());
		pass.SetBindGroup(0, gpu.bindGroup.handle());
		pass.Draw(3);
		pass.End();

		wgpu::CommandBuffer cmd = encoder.Finish();
		device->submit({ &cmd, 1 });
		rs.instance.present();
	}
}

} // anonymous namespace

struct DemoTrianglePlugin
{
	void require(Engine& engine)
	{
		assert(engine.hasPlugin<RenderPlugin>() &&
			"DemoTrianglePlugin requires RenderPlugin");
	}

	void build(Engine& engine)
	{
		engine.scheduler().addSystem<Stage::Update>([&engine]()
			{
				update_demo_triangles(engine.main());
			});

		engine.scheduler().addSystem<Stage::Extract>([&engine]()
			{
				extract_demo_triangles(engine.main(), engine.render());
			});

		engine.scheduler().addSystem<Stage::Prepare>([&engine]()
			{
				prepare_demo_triangles(engine.render());
			});

		engine.scheduler().addSystem<Stage::Draw>([&engine]()
			{
				draw_demo_triangles(engine.render());
			});
	}
};

} // namespace engine
