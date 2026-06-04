#pragma once

#include <span>

#include "core/Assert.hpp"
#include "engine/RenderLayers.hpp"
#include "engine/Relation.hpp"
#include "engine/Engine.hpp"
#include "engine/CameraPlugin.hpp"
#include "engine/ExtractPlugin.hpp"

namespace engine
{

// Relation tag.
struct InViewGroup
{
};

template<>
struct RelationTraits<InViewGroup>
{
	static constexpr bool multi_source = true;
};

// Component tag.
struct ViewGroup
{
};

// Visible to at least one view.
// Used to gate extraction (don't extract entities no camera sees)
struct Visibility
{
	bool visible = false;
};

struct VisibilityClass
{
	entt::id_type id;
};

// Do not use relations here.
// Relations are for structural, stable links between entities.
// While visibility is a transient state that can change every frame.
// We do not really need backlinks from entities to view groups,
// so why pay for it?
struct VisibleEntities
{
	// Ids that reference entities in main world.
	entt::dense_map<entt::id_type, std::vector<entt::entity>> entities;
};

struct RenderVisibleEntities
{
	// Ids that reference entities in render world.
	entt::dense_map<entt::id_type, std::vector<entt::entity>> entities;
};

namespace // anonymous
{

void reset_visibility(entt::registry& registry,
	entt::view<entt::get_t<Visibility>> visibilityView,
	entt::view<entt::get_t<VisibleEntities>> visibleView)
{
	for (auto [entity, visibility] : visibilityView.each())
	{
		visibility.visible = false;
	}

	for (auto [entity, visible] : visibleView.each())
	{
		visible.entities.clear();
	}
}

void check_visibility(entt::registry& registry,
	entt::view<entt::get_t<const ActiveCamera,
	const Camera, VisibleEntities>> camerasView,
	entt::view<entt::get_t<Visibility, VisibilityClass>> visibilityView)
{
	// For each active camera, check which entities it can see.
	for (auto [cameraEntity, camera, visibleEntities] : camerasView.each())
	{
		auto* cameraLayersPtr = registry.try_get<RenderLayers>(cameraEntity);
		RenderLayers cameraLayers = cameraLayersPtr
			? *cameraLayersPtr
			: RenderLayers{};

		for (auto [entity, visibility, visibilityClass] : visibilityView.each())
		{
			auto* entityLayersPtr = registry.try_get<RenderLayers>(entity);
			RenderLayers entityLayers = entityLayersPtr
				? *entityLayersPtr
				: RenderLayers{};

			if (cameraLayers.anyOf(entityLayers))
			{
				// TODO: frustum culling.

				visibility.visible = true;

				visibleEntities.entities[visibilityClass.id]
					.push_back(entity);
			}
		}
	}
}

void reset_render_visibility(entt::registry& registry,
	entt::view<entt::get_t<RenderVisibleEntities>> visibleView)
{
	for (auto [entity, renderVisible] : visibleView.each())
	{
		renderVisible.entities.clear();
	}
}

void extract_visibility(entt::registry& renderRegistry,
	entt::registry*& mainRegistry)
{
	for (auto&& [mainCamera, visible, synced] :
		mainRegistry->view<VisibleEntities, SyncedTo<Render>>().each())
	{
		entt::entity renderCamera = synced;

		auto& renderVisible =
			renderRegistry.get_or_emplace<RenderVisibleEntities>(renderCamera);

		for (auto&& [classId, mainEntities] : visible.entities)
		{
			auto& renderEntities = renderVisible.entities[classId];

			for (auto mainEntity : mainEntities)
			{
				auto* renderEntity =
					mainRegistry->try_get<SyncedTo<Render>>(mainEntity);

				if (renderEntity)
				{
					renderEntities.push_back(*renderEntity);
				}
			}
		}
	}
}

} // anonymous namespace

struct VisibilityPlugin
{
	void require(Engine& engine)
	{
		OP_CHECK(engine.hasPlugin<CameraPlugin>() &&
			"VisibilityPlugin requires CameraPlugin");
	}

	void build(Engine& engine)
	{
		engine.addSystem<Main, PostUpdate, &reset_visibility>();
		engine.addSystem<Main, PostUpdate, &check_visibility>();
		engine.addSystem<Render, Extract, &reset_render_visibility>();
		engine.addSystem<Render, Extract, &extract_visibility>();
	}
};

} // namespace engine
