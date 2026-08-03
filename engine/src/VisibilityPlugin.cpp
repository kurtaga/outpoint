#include "engine/VisibilityPlugin.hpp"

#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/CameraPlugin.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/RenderLayers.hpp"
#include "engine/HierarchyPlugin.hpp"

namespace engine
{

namespace visibility
{

RenderLayers layers_of(entt::registry& registry, entt::entity entity)
{
	const auto* layers = registry.try_get<RenderLayers>(entity);

	return layers ? *layers : RenderLayers{};
}

// Hidden is inherited: an entity is hidden if it or any ancestor up the
// ChildOf chain carries the tag. Lets a Tileset/Tile hide all its content.
bool is_hidden(entt::registry& registry, entt::entity entity)
{
	for (entt::entity current = entity; current != entt::null; )
	{
		if (registry.all_of<Hidden>(current))
		{
			return true;
		}

		const auto* parent = registry.try_get<Relation<ChildOf>>(current);
		current = parent ? parent->target : entt::null;
	}

	return false;
}

} // namespace visibility

namespace // anonymous
{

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
		const RenderLayers cameraLayers =
			visibility::layers_of(registry, cameraEntity);

		auto& visible = registry.get_or_emplace<VisibleEntities>(cameraEntity);

		for (auto [entity, visibilityClass] :
			registry.view<VisibilityClass>
				(entt::exclude<CustomVisibilityCheck>).each())
		{
			if (cameraLayers.anyOf(visibility::layers_of(registry, entity)))
			{
				// TODO: frustum culling.
				// Currently just making all entities without
				// ExternalVisibility component visible.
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

	for (auto [mainCamera, mainVisible, renderEntity] :
		mainRegistry.view<VisibleEntities, RenderEntity>().each())
	{
		auto& renderVisible =
			renderRegistry.get_or_emplace<RenderVisibleEntities>(renderEntity);

		for (auto [classId, mainEntities] : mainVisible.entities)
		{
			for (const entt::entity mainEntity : mainEntities)
			{
				// Choke point for hiding: every visible entity (from
				// check_visibility or a custom culler like tiles3d) funnels
				// through here. Inherited so hiding a Tileset hides its tiles.
				if (visibility::is_hidden(mainRegistry, mainEntity))
				{
					continue;
				}

				if (const auto* visibleRenderEntity =
					mainRegistry.try_get<RenderEntity>(mainEntity))
				{
					renderVisible.entities[classId]
						.push_back(*visibleRenderEntity);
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
	OP_ADD_SYSTEM(Main, PostUpdate, reset_visibility).before<VisibilitySet>();
	OP_ADD_SYSTEM(Main, PostUpdate, check_visibility).in<VisibilitySet>();

	OP_ADD_SYSTEM(Render, Extract, reset_render_visibility);
	OP_ADD_SYSTEM(Render, Extract, extract_visibility);
}

} // namespace engine