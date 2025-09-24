#pragma once

#include <entt/entt.hpp>

namespace scene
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

        // Accessors
        bool valid() const { return handle_ != entt::null; }

        // Getters
        entt::entity handle() { return handle_; }

        operator entt::entity() const { return handle_; }

    private:
        entt::entity handle_{ entt::null };

        // Scene needs access to raw handle
    };
}
