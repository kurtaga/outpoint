#include "engine/VisibilityPlugin.hpp"

#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/CameraPlugin.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/RenderLayers.hpp"

namespace engine
{

namespace // anonymous
{

RenderLayers layers_of(entt::registry& registry, entt::entity entity)
{
	const auto* layers = registry.try_get<RenderLayers>(entity);

	return layers ? *layers : RenderLayers{};
}

void reset_visibility(entt::registry& registry)
{
	for (auto [entity, visible] : registry.view<VisibleEntities>().each())
	{
		visible.entities.clear();
	}
}

void check_visibility(entt::registry& registry)
{
	for (const entt::entity cameraEntity :
		registry.view<Camera, ActiveCamera>())
	{
		const RenderLayers cameraLayers = layers_of(registry, cameraEntity);

		auto& visible = registry.get_or_emplace<VisibleEntities>(cameraEntity);

		for (auto [entity, visibilityClass] :
			registry.view<VisibilityClass>().each())
		{
			if (cameraLayers.anyOf(layers_of(registry, entity)))
			{
				// TODO: frustum culling.
				visible.entities[visibilityClass.id].push_back(entity);
			}
		}
	}
}

void reset_render_visibility(entt::registry& renderRegistry)
{
	for (auto [entity, visible] :
		renderRegistry.view<RenderVisibleEntities>().each())
	{
		visible.entities.clear();
	}
}

void extract_visibility(entt::registry& renderRegistry)
{
	entt::registry& mainRegistry = renderRegistry.ctx().get<MainRegistry>();

	for (auto [mainCamera, visible, renderEntity] :
		mainRegistry.view<VisibleEntities, RenderEntity>().each())
	{
		auto& renderVisible =
			renderRegistry.get_or_emplace<RenderVisibleEntities>(renderEntity.entity);

		for (auto [classId, mainEntities] : visible.entities)
		{
			auto& renderEntities = renderVisible.entities[classId];

			for (const entt::entity mainEntity : mainEntities)
			{
				if (const auto* re = mainRegistry.try_get<RenderEntity>(mainEntity))
				{
					renderEntities.push_back(re->entity);
				}
			}
		}
	}
}

} // anonymous namespace

void VisibilityPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(VisibilityPlugin, CameraPlugin);
}

void VisibilityPlugin::build(Engine& engine)
{
	engine.addSystem<Main, PostUpdate>(reset_visibility);
	engine.addSystem<Main, PostUpdate>(check_visibility);

	engine.addSystem<Render, Extract>(reset_render_visibility);
	engine.addSystem<Render, Extract>(extract_visibility);
}

} // namespace engine
