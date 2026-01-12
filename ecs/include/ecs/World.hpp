#pragma once

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <queue>
#include <vector>

#include <entt/entt.hpp>

#include "ecs/Entity.hpp"

namespace ecs
{

// Parent and Children implement a simple scene graph on top of ECS.
// Children lists are owned/maintained by World (do not edit them externally).
struct Parent
{
    Entity entity{};
};

struct Children
{
    std::vector<Entity> entities{};
};

// Helper tag for exclusion in queries.
// Example:
// world.each<Pos, Vel>(Exclude<Disabled>{}, [](Entity e, Pos& p, Vel& v) { ... });
template<typename... Ts>
struct Exclude {};

// ECS container that handles entities + components + resources.
// World owns an EnTT registry and provides a (typed) facade.
class World
{
public:
    World()
    {
        root_ = Entity{ registry_.create() };
        // Root is its own hierarchy root: it has no Parent, but it may have Children.
        emplace<Children>(root_);
    }

    // Non-copyable.
    World(const World& other) = delete;
    World& operator=(const World& other) = delete;

    // Moveable
    World(World&& other) noexcept = default;
    World& operator=(World&& other) noexcept = default;

    // Entities

    // Creates a new entity and attaches it under parent (defaults to root()).
    // The returned handle is always non-null.
    [[nodiscard]] Entity create(Entity parent = NullEntity)
    {
        if (!parent)
        {
            parent = root_;
        }

        const Entity entity{ registry_.create() };

        // Maintain hierarchy links.
        emplace<Parent>(entity, parent);
        if (!has<Children>(parent))
        {
            emplace<Children>(parent);
        }
        get<Children>(parent).entities.push_back(entity);

        return entity;
    }

    // Destroys an entity and its descendants (depth-first).
    void destroy(Entity entity)
    {
        // Safe to call on null or already-dead entities (no-op).
        if (!entity || !isAlive(entity))
        {
            return;
        }

        // Recursively destroy children first (copy list to allow mutation).
        if (has<Children>(entity))
        {
            const auto children = get<Children>(entity).entities;
            for (Entity child : children)
            {
                destroy(child);
            }
        }

        // Unlink from parent.
        if (has<Parent>(entity))
        {
            const Entity parent = get<Parent>(entity).entity;

            if (parent && has<Children>(parent))
            {
                auto& siblings = get<Children>(parent).entities;
                siblings.erase(
                    std::remove(siblings.begin(), siblings.end(), entity),
                    siblings.end()
                );
            }
        }

        registry_.destroy(entity.handle());
    }

    // Returns true if the entity handle refers to a live entity in this world.
    [[nodiscard]] bool isAlive(Entity entity) const noexcept
    {
        return entity && registry_.valid(entity.handle());
    }

    // Components

    // Adds the component if missing, otherwise replaces the existing.
    // Returns a reference to the stored component.
    template<typename T, typename... Args>
    decltype(auto) emplace(Entity entity, Args&&... args)
    {
        assert(isAlive(entity) && "Entity must be alive.");

        return registry_.emplace_or_replace<T>(entity.handle(), std::forward<Args>(args)...);

        //if constexpr (std::is_empty_v<T>)
        //{
        //    registry_.emplace<T>(entity, std::forward<Args>(args)...);
        //    // Don't return anything, or return void
        //}
        //else
        //{
        //    return registry_.emplace<T>(entity, std::forward<Args>(args)...);
        //}
    }

    template<typename T>
    [[nodiscard]] T& get(Entity entity)
    {
        return registry_.get<T>(entity.handle());
    }

    template<typename T>
    [[nodiscard]] const T& get(Entity entity) const
    {
        return registry_.get<T>(entity.handle());
    }

    template<typename T>
    [[nodiscard]] T* tryGet(Entity entity) noexcept
    {
        return registry_.try_get<T>(entity.handle());
    }

    template<typename T>
    [[nodiscard]] const T* tryGet(Entity entity) const noexcept
    {
        return registry_.try_get<T>(entity.handle());
    }

    template<typename T>
    [[nodiscard]] bool has(Entity entity) const noexcept
    {
        return registry_.all_of<T>(entity.handle());
    }

    template<typename... Ts>
    [[nodiscard]] bool hasAll(Entity entity) const noexcept
    {
        return registry_.all_of<Ts...>(entity.handle());
    }

    template<typename... Ts>
    [[nodiscard]] bool hasAny(Entity entity) const noexcept
    {
        return registry_.any_of<Ts...>(entity.handle());
    }

    template<typename T>
    void remove(Entity entity)
    {
        if (has<T>(entity))
        {
            registry_.remove<T>(entity.handle());
        }
    }

    // Iteration

    // Iterates entities that have all specified components.
    // Callback signature: void(Entity, Components&...)
    template<typename... Components, typename Func>
    void each(Func&& func)
    {
        auto view = registry_.view<Components...>();

        for (auto enttEntity : view)
        {
            func(Entity{ enttEntity }, view.template get<Components>(enttEntity)...);
        }
    }

    // Iterates with an exclusion filter.
    template<typename... Components, typename... Excluded, typename Func>
    void each(Exclude<Excluded...>, Func&& func)
    {
        auto view = registry_.view<Components...>(entt::exclude<Excluded...>);

        for (auto enttEntity : view)
        {
            func(Entity{ enttEntity }, view.template get<Components>(enttEntity)...);
        }
    }

    // Depth-first traversal starting at "start" entity subtree.
    // Callback must return false to skip the current node's subtree.
    template<typename Func>
    void traverseDfs(Entity start, Func&& fn)
    {
        if (!start || !isAlive(start))
        {
            return;
        }

        std::vector<Entity> stack;
        stack.push_back(start);

        while (!stack.empty())
        {
            const Entity entity = stack.back();
            stack.pop_back();

            if (!fn(entity))
            {
                continue;
            }

            if (has<Children>(entity))
            {
                const auto& children = get<Children>(entity).entities;
                for (auto it = children.rbegin(); it != children.rend(); it++)
                {
                    stack.push_back(*it);
                }
            }
        }
    }

    // Breadth-first traversal starting at `start`.
    // Callback must return false to skip enqueuing the current node's children.
    template<typename Func>
    void traverseBfs(Entity start, Func&& fn)
    {
        if (!start || !isAlive(start))
        {
            return;
        }

        std::queue<Entity> queue;
        queue.push(start);

        while (!queue.empty())
        {
            const Entity entity = queue.front();
            queue.pop();

            if (!fn(entity))
            {
                continue;
            }

            if (has<Children>(entity))
            {
                for (Entity child : get<Children>(entity).entities)
                {
                    queue.push(child);
                }
            }
        }
    }

    // Resources
   
    template<typename T, typename... Args>
    T& addResource(Args&&... args)
    {
        return registry_.ctx().emplace<T>(std::forward<Args>(args)...);
    }

    template<typename T>
    [[nodiscard]] T& resource()
    {
        return registry_.ctx().get<T>();
    }

    template<typename T>
    [[nodiscard]] const T& resource() const
    {
        return registry_.ctx().get<T>();
    }

    template<typename T>
    [[nodiscard]] T* tryResource() noexcept
    {
        return registry_.ctx().find<T>();
    }

    template<typename T>
    [[nodiscard]] const T* tryResource() const noexcept
    {
        return registry_.ctx().find<T>();
    }

    template<typename T>
    [[nodiscard]] bool hasResource() const noexcept
    {
        return registry_.ctx().contains<T>();
    }

    template<typename T>
    void removeResource()
    {
        registry_.ctx().erase<T>();
    }

    // Getters
    [[nodiscard]] Entity root() const noexcept { return root_; }
    // Escape hatch for advanced EnTT usage.
    [[nodiscard]] entt::registry& registry() noexcept { return registry_; }
    [[nodiscard]] const entt::registry& registry() const noexcept { return registry_; }


private:
    Entity root_{};
    entt::registry registry_{};
};

} // namespace ecs