#pragma once

#include "core/Assert.hpp"
#include "engine/RenderLayers.hpp"
#include "engine/Relation.hpp"
#include "engine/Engine.hpp"
#include "engine/CameraPlugin.hpp"

namespace engine
{

// Do not use relations here.
// Relations are for structural, stable links between entities.
// While visibility is a transient state that can change every frame.
// We do not really need backlinks from entities to cameras, 
// so why pay for it?
struct ViewVisibility
{
	bool visible = false;
};

struct VisibleEntities
{
	std::vector<entt::entity> entities;
};

namespace // anonymous
{

void check_visibility(entt::view<entt::get_t<ViewVisibility>> entities,
	entt::view<entt::get_t<const ActiveCamera, const Camera,
	VisibleEntities>> cameras, entt::registry& registry)
{
	// Reset all.
	for (auto [entity, visibility] : entities.each())
	{
		visibility.visible = false;
	}

	// For each active camera, check which entities it can see.
	for (auto [cameraEntity, camera, visibleEntities] : cameras.each())
	{
		visibleEntities.entities.clear();

		auto* cameraLayersPtr = registry.try_get<RenderLayers>(cameraEntity);
		RenderLayers cameraLayers = cameraLayersPtr
			? *cameraLayersPtr
			: RenderLayers{};

		for (auto [entity, visibility] : entities.each())
		{
			auto* entityLayersPtr = registry.try_get<RenderLayers>(entity);
			RenderLayers entityLayers = entityLayersPtr
				? *entityLayersPtr
				: RenderLayers{};

			if (cameraLayers.anyOf(entityLayers))
			{
				visibility.visible = true;
				visibleEntities.entities.push_back(entity);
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
			"VisibilityPlugin requires HierarchyPlugin");
	}

	void build(Engine& engine)
	{
		engine.addSystem<Main, PostUpdate, &check_visibility>();
	}
};

} // namespace engine
