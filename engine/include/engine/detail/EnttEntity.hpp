#pragma once

#include <entt/entt.hpp>

namespace engine::detail
{

// Wraps entt::entity to avoid entt::storage<entt::entity>
// entity specialization.
// Used by entt::reactive_mixin storages that need to associate an
// entity value.
struct EnttEntity
{
	entt::entity entity = entt::null;

	EnttEntity() = default;

	EnttEntity(entt::entity entity_)
		: entity(entity_)
	{
	}

	operator entt::entity() const { return entity; }
};

} // namespace engine::detail
