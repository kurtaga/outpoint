#pragma once

#include <queue>

#include <entt/entt.hpp>

#include "ecs/Entity.hpp"
#include "rrc/Registry.hpp"

namespace ecs
{
    struct Parent
    {
        ecs::Entity entity;
    };

    struct Children
    { 
        // Allocates only when the children component is added, thus fine
        std::vector<ecs::Entity> entities = {};
    };

    // TODO: snapshot?
    // struct WorldSnapshot
    // {
    //     size_t entities = 0;
    //     size_t components = 0;
    //     size_t hierarchyDepth = 0;
    // };

    // NOTE: World is the container for all entities and components.
    // It owns the ECS registry and persists for the entire lifetime
    // of the application. Scene on the other hand is a subset of those entities,
    // often loaded from external data.
    class World
    {
    public:
        World()
        {
            root_ = Entity(ecs_.create());
            
        }

        // Create a new entity in the scene
        Entity create(Entity parent = {})
        {
            Entity entity{ ecs_.create() };

            if (!parent)
            {
                // All new entities without a parent specified
                // default to root being their parent
                parent = root_;
            }

            // Add parent component to the new entity
            addComponent<Parent>(entity, parent);

            // Add child component to it's parent
            if (!hasComponent<Children>(parent))
            {
                addComponent<Children>(parent); // default-constructed vector
            }
            getComponent<Children>(parent).entities.push_back(entity);

            return entity;
        }

        // Destroy an entity from the scene
        void destroy(Entity entity)
        {
            if (hasComponent<Children>(entity))
            {
                auto& children = getComponent<Children>(entity).entities;
                for (auto child : children)
                {
                    destroy(child);
                }
            }

            ecs_.destroy(static_cast<entt::entity>(entity));
        }


        // Add a component to an entity
        template<typename T, typename... Args>
        void addComponent(Entity entity, Args&&... args)
        {
            if (hasComponent<T>(entity))
            {
                return; // already has that component
            }

            ecs_.emplace<T>(
                static_cast<entt::entity>(entity),
                std::forward<Args>(args)...
            );
        }

        // Get a component from an entity
        template<typename T>
        T& getComponent(Entity entity)
        {
            if (!hasComponent<T>(entity))
            {
                throw std::runtime_error("Entity does not have that component");
            }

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
            if (!hasComponent<T>(entity))
            {
                return; // already does not have that component
            }

            ecs_.remove<T>(static_cast<entt::entity>(entity));
        }

        template<typename... Components, typename Func>
        void forEach(Func&& func)
        {
            auto view = ecs_.view<Components...>();
            for (auto entity : view)
            {
                // TODO: understand this better
                // Build tuple of only the non-empty components
                auto args = std::tuple_cat(
                    [&]() {
                        if constexpr (std::is_empty_v<Components>)
                        {
                            return std::tuple<>(); // skip tags
                        }
                        else 
                        {
                            return std::tuple<Components&>(view.template get<Components>(entity));
                        }
                    }()...
                );

                std::apply(
                    [&](auto&... unpacked)
                    {
                        func(Entity{ entity }, unpacked...);
                    },
                    args
                );
            }
        }
        
        // Depth-first search (DFS) travelsal — processes
        // each branch fully before moving to siblings.
        // Suitable for hierarchical updates like transform propagation.
        // Implemented iteratively (using an explicit stack) to avoid potential
        // recursion depth issues on deep trees.
        template<typename Func>
        void traverseDfs(Entity root, Func&& fn)
        {
            std::vector<Entity> stack{ root };

            while (!stack.empty())
            {
                Entity entity = stack.back();
                stack.pop_back();

                // If callback returns false, skip this node’s subtree
                if (!fn(entity))
                {
                    continue;
                }

                if (hasComponent<Children>(entity))
                {
                    auto& children = getComponent<Children>(entity).entities;

                    // Reverse so traversal order matches recursive DFS
                    for (auto it = children.rbegin(); it != children.rend(); it++)
                    {
                        stack.push_back(*it);
                    }
                }
            }
        }

        // Breadth-first search (BFS) travelsal — processes
        // entities level by level. Useful for systems like LOD,
        // visibility, or streaming prioritization.
        template<typename Func>
        void traverseBfs(Entity root, Func&& fn)
        {
            std::queue<Entity> queue;
            queue.push(root);

            while (!queue.empty())
            {
                Entity entity = queue.front();
                queue.pop();

                // If callback returns false, skip its children
                if (!fn(entity))
                {
                    continue;
                }

                if (hasComponent<Children>(entity))
                {
                    for (auto child : getComponent<Children>(entity).entities)
                    {
                        queue.push(child);
                    }
                }
            }
        }

        // Getters
        Entity& root() { return root_; }; // access to world root
        entt::registry& ecs() { return ecs_; } // direct ecs access for advance usage
        const entt::registry& ecs() const { return ecs_; }

    private:
        Entity root_; // root entity, (grand) parent to all entities

        entt::registry ecs_;
    };
}
