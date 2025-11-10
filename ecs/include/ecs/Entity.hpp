#pragma once

#include <entt/entt.hpp>

namespace ecs
{
    class Entity
    {
    public:
        friend class Scene;

        Entity() = default;

        explicit Entity(entt::entity handle)
            : handle_(handle)
        {
        }

        operator bool() const { return handle_ != entt::null; }
        operator entt::entity() const { return handle_; }

        // Accessors
        bool isValid() const { return handle_ != entt::null; }

        // Getters
        const entt::entity handle() const { return handle_; }

    private:
        entt::entity handle_{ entt::null };
    };
}
