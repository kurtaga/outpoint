#pragma once

#include <entt/entt.hpp>
#include <glm/glm.hpp>

#include "ecs/Entity.hpp"
#include "rrc/Registry.hpp"

namespace ecs
{
    class Scene
    {
    public:
        Scene() = default;

        /// Create a new entity in this scene
        Entity createEntity()
        {
            return Entity(ecs_.create());
        }

        // Destroy an entity from this scene
        void destroyEntity(Entity entity)
        {
            ecs_.destroy(static_cast<entt::entity>(entity));
        }

        // Add a component to an entity
        template<typename T, typename... Args>
        void addComponent(Entity entity, Args&&... args)
        {
            ecs_.emplace<T>(
                static_cast<entt::entity>(entity),
                std::forward<Args>(args)...
            );
        }

        // Get a component from an entity
        template<typename T>
        T& getComponent(Entity entity)
        {
            return ecs_.get<T>(static_cast<entt::entity>(entity));
        }

        // Check if an entity has a component
        template<typename T>
        bool hasComponent(Entity entity) const
        {
            return ecs_.all_of<T>(static_cast<entt::entity>(entity));
        }

        // Remove a component from an entity
        template<typename T>
        void removeComponent(Entity entity)
        {
            ecs_.remove<T>(static_cast<entt::entity>(entity));
        }

        template<typename... Components, typename Func>
        void forEach(Func&& func)
        {
            auto view = ecs_.view<Components...>();
            for (auto entity : view)
            {
                func(Entity{ entity }, view.get<Components>(entity)...);
            }
        }

        // Direct access to the registry (for advanced usage)
        entt::registry& ecs() { return ecs_; }
        const entt::registry& ecs() const { return ecs_; }

    private:
        entt::registry ecs_;
    };
}
