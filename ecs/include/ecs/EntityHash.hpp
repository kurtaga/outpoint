#pragma once

#include <functional>

#include "ecs/Entity.hpp"

// Hash specialization for ecs::Entity.
// Include this header only where you need Entity in unordered containers.
namespace std
{

template<>
struct hash<ecs::Entity>
{
    size_t operator()(const ecs::Entity& e) const noexcept
    {
        return std::hash<entt::entity>{}(e.handle());
    }
};

} // namespace std
