#pragma once

#include "core/Assert.hpp"
#include "renderer/RenderGraph.hpp"
#include "engine/Engine.hpp"
#include "engine/RenderPlugin.hpp"

namespace engine
{

struct RenderGraphTarget
{
	renderer::RenderGraphResource texture;
};

namespace // anonymous
{

void begin_render_graph(entt::view<entt::get_t<const RenderTarget>> targets,
	entt::registry& render)
{
	// NOTE: can not have render graph as context variable, 
	// as organizer default constructs it when we call addSystem().
	// But RenderGraph is not default constructible.
	auto& renderGraph = render.ctx().get<renderer::RenderGraph>();

	renderGraph.reset();

	for (auto [entity, target] : targets.each())
	{
		renderer::RenderGraphResource handle =
			renderGraph.resources().import(renderer::RenderGraphTexture{
				.view = target.colorView
				});

		render.emplace_or_replace<RenderGraphTarget>(entity,
			RenderGraphTarget{ handle });
	}
}

void end_render_graph(entt::registry& render)
{
	auto& renderGraph = render.ctx().get<renderer::RenderGraph>();

	renderGraph.compile();

	renderGraph.execute();
}

} // anonymous namespace
 
struct RenderGraphPlugin
{
	void require(Engine& engine)
	{
		OP_CHECK(engine.hasPlugin<RenderPlugin>() &&
			"RenderGraphPlugin requires RenderPlugin");
	}

	void build(Engine& engine)
	{
		engine.addSystem<Render, Queue, &begin_render_graph>();
		engine.addSystem<Render, Draw, &end_render_graph>();
	}

	void finish(Engine& engine)
	{
		auto& device =
			engine.registry<Render>().ctx().get<renderer::Device>();

		engine.registry<Render>().ctx()
			.emplace<renderer::RenderGraph>(renderer::RenderGraph{ device });
	}
};

} // namespace engine