#pragma once

#include <optional>
#include <span>
#include <vector>

#include <entt/entt.hpp>

#include "math/Ray.hpp"

namespace engine
{

class Engine;


struct PickingSet
{
};

struct PickRays
{
	// NOTE: in practice you can for now only really click in one viewport
	// per time, however by using map we are future proofing for things like
	// multi touch.
	entt::dense_map<entt::entity, math::Ray> byCamera;

	// Empty when the pointer is over no viewport.
	[[nodiscard]] std::optional<math::Ray> forCamera(entt::entity camera) const
	{
		const auto ray = byCamera.find(camera);

		return ray != byCamera.end()
			? std::optional{ ray->second }
			: std::nullopt;
	}
};

struct PickHit
{
	entt::entity entity;

	double t = 0.0;
	glm::dvec3 point{ 0.0 }; // not sure if necessary, you can get it from t?
};

struct PickHits
{
	entt::dense_map<entt::entity, std::vector<PickHit>> byCamera;

	[[nodiscard]] std::span<const PickHit> forCamera(entt::entity camera) const
	{
		const auto hits = byCamera.find(camera);

		return hits != byCamera.end()
			? std::span<const PickHit>{ hits->second }
			: std::span<const PickHit>{};
	}
};

struct PickingPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine