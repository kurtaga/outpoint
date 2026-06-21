#include "engine/ExtractPlugin.hpp"

#include <vector>

#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/RenderPlugin.hpp"

namespace engine
{

namespace // anonymous
{

void sync_entities(entt::registry& renderRegistry)
{
	entt::registry& mainRegistry = renderRegistry.ctx().get<MainRegistry>();

	// Create render entities whose main has SyncToRender component
	// and no RenderEntity component (has not been synced yet).
	for (const entt::entity mainEntity :
		mainRegistry.view<SyncToRender>(entt::exclude<RenderEntity>))
	{
		const entt::entity renderEntity = renderRegistry.create();

		renderRegistry.emplace<MainEntity>(renderEntity, mainEntity);
		mainRegistry.emplace<RenderEntity>(mainEntity, renderEntity);
	}

	// Drop render entities whose main counterpart was destroyed.
	std::vector<entt::entity> dead;
	for (auto [renderEntity, link] : renderRegistry.view<MainEntity>().each())
	{
		if (!mainRegistry.valid(link.entity))
		{
			dead.push_back(renderEntity);
		}
	}

	renderRegistry.destroy(dead.begin(), dead.end());
}

} // anonymous namespace

void ExtractPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(ExtractPlugin, RenderPlugin);
}

void ExtractPlugin::build(Engine& engine)
{
	// Inject the main registry into the render world's context once.
	engine.registry<Render>().ctx()
		.emplace<MainRegistry>(&engine.registry<Main>());

	engine.addSystem<Render, Extract>(sync_entities);
}

} // namespace engine