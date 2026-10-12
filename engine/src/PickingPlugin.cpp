#include "engine/PickingPlugin.hpp"

#include <iostream>
#include <glm/glm.hpp>

#include "engine/CameraPlugin.hpp"
#include "math/Ray.hpp"
#include "math/Rectangle.hpp"
#include "engine/Engine.hpp"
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

glm::dvec3 ndc_to_view(const glm::dvec3& ndc, const glm::dmat4& clipToView)
{
	const glm::dvec4 view = clipToView * glm::dvec4(ndc, 1.0);

	return glm::dvec3(view) / view.w; // homogeneous divide!
}

math::Ray pixel_to_view_ray(float px, float py,
	const math::Rectangle<std::uint32_t> viewport, const glm::mat4 viewToClip)
{
	const glm::dmat4 clipToView = glm::inverse(glm::dmat4(viewToClip));

	const glm::vec2 normalizedPixel{
		(px - static_cast<float>(viewport.x)) /
			static_cast<float>(viewport.width),
		(py - static_cast<float>(viewport.y)) /
			static_cast<float>(viewport.height),
	};

	// NDC range is always [-1, 1] for x and y coordinates.
	const glm::dvec2 ndc2d{ 2.0 * normalizedPixel.x - 1.0,
		1.0 - 2.0 * normalizedPixel.y };

	// Two points on the ray.
	// NOTE: accounting for reverse-Z.
	// 0.5 is just some finite depth past the near plane, which is at 1.
	// (avoid the far plane, depth 0, due to division in ndc_to_view).
	const glm::dvec3 nearPoint =
		 ndc_to_view(glm::dvec3{ ndc2d, 1.0 }, clipToView);

	// We can just do this?
	return math::Ray{ nearPoint, glm::normalize(nearPoint) };
}

void make_pick_rays(entt::registry& registry)
{
	PickRays& pickRays = registry.ctx().get<PickRays>();
	pickRays.byCamera.clear();
	registry.ctx().get<PickHits>().byCamera.clear();

	MouseMotion mouseMotion = registry.ctx().get<MouseMotion>();

	for (auto [entity, camera, perspective, worldTransform] :
		registry.view<ActiveCamera, Camera, PerspectiveProjection,
		WorldTransform>().each())
	{
		if (!camera.pixelViewport.contains(mouseMotion.x, mouseMotion.y))
		{
			continue;
		}

		const float aspectRatio = *camera.pixelViewport.aspectRatio();

		pickRays.byCamera[entity] = pixel_to_view_ray(mouseMotion.x,
			mouseMotion.y, camera.pixelViewport,
			perspective.toMatrix(aspectRatio))
				.transform(worldTransform.localToWorld);
	}
}

void pick_world_bounds(entt::registry& registry)
{
	auto& pickRays = registry.ctx().get<PickRays>();
	auto& pickHits = registry.ctx().get<PickHits>();

	for (auto&& [cameraEntity, pickRay] : pickRays.byCamera)
	{
		// TODO: currently querying objects (renderables) only.
		for (auto&& [entity, worldBounds] :
			registry.view<WorldBounds, Object>().each())
		{
			const std::optional<double> t =
				worldBounds.obb.intersect(pickRay);

			if (!t.has_value())
			{
				continue;
			}

			pickHits.byCamera[cameraEntity].emplace_back(PickHit{ entity,
				*t, pickRay.pointAt(*t) });
		}
	}
}

void pick_ellipsoid(entt::registry& registry)
{
	auto& pickRays = registry.ctx().get<PickRays>();
	auto& pickHits = registry.ctx().get<PickHits>();

	for (auto&& [cameraEntity, pickRay] : pickRays.byCamera)
	{
		for (auto&& [entity, ellipsoid] :
			registry.view<math::Ellipsoid>().each())
		{
			const std::optional<double> t =
				ellipsoid.intersect(pickRay);

			if (!t.has_value())
			{
				continue;
			}
			//
			// pickHits.byCamera[cameraEntity].emplace_back(PickHit{ entity,
			// 	*t, pickRay.pointAt(*t) });
		}
	}
}

void resolve_picks(entt::registry& registry)
{
	auto& pickHits = registry.ctx().get<PickHits>();

	for (auto& cameraHits: pickHits.byCamera | std::views::values)
	{
		std::ranges::sort(cameraHits, std::less{}, &PickHit::t);
	}
}

} // anonymous namespace

void PickingPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(PickingPlugin, InputPlugin);
	OP_REQUIRE_PLUGIN(PickingPlugin, CameraPlugin);
}

void PickingPlugin::build(Engine& engine)
{
	engine.registry<Main>().ctx().emplace<PickRays>();
	engine.registry<Main>().ctx().emplace<PickHits>();

	OP_ADD_SYSTEM(Main, PreUpdate, make_pick_rays).before<PickingSet>();
	OP_ADD_SYSTEM(Main, PreUpdate, resolve_picks).after<PickingSet>();

	OP_ADD_SYSTEM(Main, PreUpdate, pick_world_bounds).in<PickingSet>();
	OP_ADD_SYSTEM(Main, PreUpdate, pick_ellipsoid).in<PickingSet>();
}

} // namespace engine