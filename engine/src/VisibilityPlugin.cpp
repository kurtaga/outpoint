#include "engine/VisibilityPlugin.hpp"

#include <variant>

#include <entt/entt.hpp>

#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/CameraPlugin.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/RenderLayers.hpp"
#include "engine/HierarchyPlugin.hpp"
#include "engine/TransformPlugin.hpp"

namespace engine
{

namespace // anonymous
{

using namespace  entt::literals;

constexpr entt::id_type LOCAL_BOUNDS_CHANGED = "local_bounds_changed"_hs;

void compute_world_bounds(entt::registry& registry)
{
	const auto compute = [&registry](const entt::entity entity)
	{
		const auto* localBounds = registry.try_get<LocalBounds>(entity);
		const auto* worldTransform = registry.try_get<WorldTransform>(entity);
		if (!localBounds || !worldTransform)
		{
			return;
		}
		
		const auto& volume = localBounds->volume;
		const math::Obb<double> localObb =
			std::holds_alternative<math::Aabb<float>>(volume)
				? math::Obb<double>::fromAabb(
					std::get<math::Aabb<float>>(volume))
				: std::get<math::Obb<double>>(volume);

		registry.emplace_or_replace<WorldBounds>(entity,
			WorldBounds{
				.volume = localObb.transform(worldTransform->localToWorld) });
	};

	for (const entt::entity entity :
		registry.storage<entt::reactive>(WORLD_TRANSFORM_CHANGED))
	{
		compute(entity);
	}

	auto& localBoundsChanged =
		registry.storage<entt::reactive>(LOCAL_BOUNDS_CHANGED);
	for (const entt::entity entity : localBoundsChanged)
	{
		compute(entity);
	}

	// worldTransformChanged cleared in TransformPlugin.
	localBoundsChanged.clear();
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
	for (const entt::entity groupEntity : registry.view<VisibilityGroup>())
	{
		const RenderLayers groupLayers =
			visibility::layers_of(registry, groupEntity);

		auto& visible = registry.get_or_emplace<VisibleEntities>(groupEntity);

		for (auto [entity, visibilityClass] :
			registry.view<VisibilityClass>
				(entt::exclude<HasCustomVisibilityCheck>).each())
		{
			if (groupLayers.anyOf(visibility::layers_of(registry, entity)))
			{
				// TODO: frustum culling against the group's camera frustums.
				// Currently just making all entities without
				// HasCustomVisibilityCheck visible.
				visible.entities[visibilityClass.id].push_back(entity);
			}
		}
	}
}

void reset_view_visibility(entt::registry& renderRegistry)
{
	for (auto [entity, visible] :
		renderRegistry.view<ViewVisibleEntities>().each())
	{
		visible.entities.clear();
	}
}

void extract_visibility(entt::registry& renderRegistry)
{
	entt::registry& mainRegistry = renderRegistry.ctx().get<MainRegistry>();

	for (auto [mainCamera, renderEntity, inGroup] :
		mainRegistry.view<ActiveCamera, RenderEntity,
			Relation<InVisibilityGroup>>().each())
	{
		const auto* mainVisible =
			mainRegistry.try_get<VisibleEntities>(inGroup.target);
		if (!mainVisible)
		{
			continue; // visibility group has no visible entities yet
		}

		auto& viewVisible =
			renderRegistry.get_or_emplace<ViewVisibleEntities>(renderEntity);

		for (auto [classId, mainEntities] : mainVisible->entities)
		{
			for (const entt::entity mainEntity : mainEntities)
			{
				if (visibility::is_hidden(mainRegistry, mainEntity))
				{
					continue;
				}

				if (const auto* visibleRenderEntity =
					mainRegistry.try_get<RenderEntity>(mainEntity))
				{
					viewVisible.entities[classId]
						.push_back(*visibleRenderEntity);
				}
			}
		}
	}
}

} // anonymous namespace

namespace visibility
{

RenderLayers layers_of(entt::registry& registry, entt::entity entity)
{
	const auto* layers = registry.try_get<RenderLayers>(entity);

	return layers ? *layers : RenderLayers{};
}

bool is_hidden(entt::registry& registry, entt::entity entity)
{
	for (entt::entity current = entity; current != entt::null; )
	{
		if (registry.all_of<IsHidden>(current))
		{
			return true;
		}

		const auto* parent = registry.try_get<Relation<ChildOf>>(current);
		current = parent ? parent->target : entt::null;
	}

	return false;
}

} // namespace visibility

void VisibilityPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(VisibilityPlugin, CameraPlugin);
}

void VisibilityPlugin::build(Engine& engine)
{
	engine.registry<Main>().storage<entt::reactive>(LOCAL_BOUNDS_CHANGED)
		.on_construct<LocalBounds>()
		.on_update<LocalBounds>();

	OP_ADD_SYSTEM(Main, PostUpdate, compute_world_bounds);
	OP_ADD_SYSTEM(Main, PostUpdate, reset_visibility).before<VisibilitySet>();
	OP_ADD_SYSTEM(Main, PostUpdate, check_visibility).in<VisibilitySet>();

	OP_ADD_SYSTEM(Render, Extract, reset_view_visibility);
	OP_ADD_SYSTEM(Render, Extract, extract_visibility);
}

} // namespace engine