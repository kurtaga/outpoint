#include "engine/PickingPlugin.hpp"

#include <iostream>
#include <glm/glm.hpp>

#include "engine/CameraPlugin.hpp"
#include "math/Ray.hpp"
#include "math/Rectangle.hpp"
#include "engine/Type.hpp"
#include "engine/Engine.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/InputPlugin.hpp"
#include "engine/ObjectPlugin.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/TransformPlugin.hpp"
#include "engine/VisibilityPlugin.hpp"
#include "math/Ellipsoid.hpp"

namespace engine
{

namespace // anonymous
{

void clear_pick_hits(entt::registry& registry)
{
	registry.clear<PickHits>();
}

void get_pick_positions(entt::registry& registry)
{
	registry.clear<PickPosition>();

	MouseMotion mouseMotion = registry.ctx().get<MouseMotion>();

	for (auto [entity, camera] :
		registry.view<ActiveCamera, Camera>().each())
	{
		if (!camera.pixelViewport.contains(mouseMotion.x, mouseMotion.y))
		{
			continue;
		}

		registry.emplace<PickPosition>(entity,
			static_cast<float>(mouseMotion.x - camera.pixelViewport.x),
			static_cast<float>(mouseMotion.y - camera.pixelViewport.y));
	}
}

void make_pick_rays(entt::registry& registry)
{
	registry.clear<PickRay>();

	for (auto [entity, pickPosition, camera, perspective, worldTransform] :
		registry.view<PickPosition, Camera, PerspectiveProjection,
			WorldTransform>().each())
	{
		const float aspectRatio = *camera.pixelViewport.aspectRatio();

		const glm::dmat4 clipToView = glm::inverse(
			glm::dmat4{ perspective.toMatrix(aspectRatio) });

		registry.emplace<PickRay>(entity,
			picking::viewport_to_view_ray(
				glm::dvec2{ pickPosition.x, pickPosition.y },
				camera.pixelViewport, clipToView)
					.transform(worldTransform.localToWorld));
	}
}

// TODO: if this starts repeating create a separate extract::clear_copy?
void extract_pick_positions(entt::registry& renderRegistry)
{
	renderRegistry.clear<PickPosition>();

	extract::copy<PickPosition>(renderRegistry);
}

void pick_world_bounds(entt::registry& registry)
{
	for (auto [cameraEntity, pickRay] : registry.view<PickRay>().each())
	{
		// TODO: currently querying objects (renderables) only.
		for (auto [entity, worldBounds] :
			registry.view<WorldBounds, Object>().each())
		{
			const std::optional<double> t =
				worldBounds.obb.intersect(pickRay.ray);

			if (!t.has_value())
			{
				continue;
			}

			registry.get_or_emplace<PickHits>(cameraEntity).hits
				.emplace_back(PickHit{type::id<WorldBounds>(), entity,
					*t, pickRay.ray.pointAt(*t)
			});
		}
	}
}

void pick_ellipsoid(entt::registry& registry)
{
	for (auto [cameraEntity, pickRay] : registry.view<PickRay>().each())
	{
		for (auto [entity, ellipsoid] :
			registry.view<math::Ellipsoid>().each())
		{
			const std::optional<double> t =
				ellipsoid.intersect(pickRay.ray);

			if (!t.has_value())
			{
				continue;
			}
			registry.get_or_emplace<PickHits>(cameraEntity).hits
				.emplace_back(PickHit{ type::id<math::Ellipsoid>(), entity,
					*t, pickRay.ray.pointAt(*t) });
		}
	}
}

void resolve_picks(entt::registry& registry)
{
	for (auto [entity, pickHits] : registry.view<PickHits>().each())
	{
		std::ranges::sort(pickHits.hits, std::less{}, &PickHit::t);
	}
}

} // anonymous namespace

void PickingPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(PickingPlugin, InputPlugin);
	OP_REQUIRE_PLUGIN(PickingPlugin, CameraPlugin);
	OP_REQUIRE_PLUGIN(PickingPlugin, ExtractPlugin);
}

void PickingPlugin::build(Engine& engine)
{
	OP_ADD_SYSTEM(Main, PreUpdate, clear_pick_hits).before<PickingSet>();
	OP_ADD_SYSTEM(Main, PreUpdate, get_pick_positions).before<PickingSet>();
	OP_ADD_SYSTEM(Main, PreUpdate, make_pick_rays).before<PickingSet>();
	OP_ADD_SYSTEM(Main, PreUpdate, resolve_picks).after<PickingSet>();

	OP_ADD_SYSTEM(Main, PreUpdate, pick_world_bounds).in<PickingSet>();
	OP_ADD_SYSTEM(Main, PreUpdate, pick_ellipsoid).in<PickingSet>();

	OP_ADD_SYSTEM(Render, Extract, extract_pick_positions);
}

} // namespace engine