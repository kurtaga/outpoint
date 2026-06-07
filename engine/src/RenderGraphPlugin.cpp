#include "engine/RenderGraphPlugin.hpp"

#include "core/Assert.hpp"
#include "engine/Engine.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/RenderCaches.hpp"

namespace engine
{
namespace // anonymous
{

void begin_render_graph(entt::registry& registry,
	entt::view<entt::get_t<const FinalTarget>> view)
{
	// NOTE: can not have render graph as context variable,
	// as organizer default constructs it when we call addSystem().
	// But RenderGraph is not default constructible.
	auto& renderGraph = registry.ctx().get<renderer::RenderGraph>();

	renderGraph.reset();

	for (auto [entity, finalTarget] : view.each())
	{
		renderer::RenderGraphResource finalResource =
			renderGraph.resources().import(
					renderer::RenderGraphTexture{
						.desc = {
							.format = finalTarget.format
						},
						.view = finalTarget.view
					});
		registry.emplace_or_replace<RenderGraphFinalTarget>(entity,
			finalResource);
	}
}

void execute_render_graph(entt::registry& render)
{
	auto& renderGraph = render.ctx().get<renderer::RenderGraph>();

	renderGraph.compile();

	renderGraph.execute();
}

} // anonymous namespace
 
void RenderGraphPlugin::require(Engine& engine)
{
	OP_CHECK(engine.hasPlugin<RenderPlugin>() &&
		"RenderGraphPlugin requires RenderPlugin");
}

void RenderGraphPlugin::build(Engine& engine)
{
	engine.addSystem<Render, PreDraw, &begin_render_graph>();
	engine.addSystem<Render, PostDraw, &execute_render_graph>();
}

void RenderGraphPlugin::finish(Engine& engine)
{
	auto& device =
		engine.registry<Render>().ctx().get<renderer::Device>();

	engine.registry<Render>().ctx()
		.emplace<renderer::RenderGraph>(renderer::RenderGraph{ device });
}

} // namespace engine