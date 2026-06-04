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
	entt::view<entt::get_t<const ColorTarget>> view)
{
	// NOTE: can not have render graph as context variable,
	// as organizer default constructs it when we call addSystem().
	// But RenderGraph is not default constructible.
	auto& renderGraph = registry.ctx().get<renderer::RenderGraph>();

	renderGraph.reset();

	for (auto [entity, colorTarget] : view.each())
	{
		registry.emplace_or_replace<RenderGraphColorTarget>(entity,
			RenderGraphColorTarget{
				.resource = renderGraph.resources().import(
					renderer::RenderGraphTexture{
						.desc = { .format = colorTarget.format },
						.view = colorTarget.view })
			});

		if (auto* depth = registry.try_get<DepthTarget>(entity))
		{
			registry.emplace_or_replace<RenderGraphDepthTarget>(entity,
				RenderGraphDepthTarget{
					.resource = renderGraph.resources().import(
						renderer::RenderGraphTexture{
							.desc = { .format = depth->texture.format() },
							.view = depth->texture.createView()
						})
				});
		}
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