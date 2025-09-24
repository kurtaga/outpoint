#pragma once

#include <filesystem>

#include <entt/entt.hpp>
#include <glm/glm.hpp>

#include "scene/Entity.hpp"
#include "rrc/Registry.hpp"
#include "core/Components.hpp"
#include "core/LasReader.hpp"
#include "core/SplatReader.hpp"

namespace scene
{
    class Scene
    {
    public:
        Scene(rrc::Registry& rrc)
            : rrc_(rrc)
        {
        }

        /// Create a new entity in this scene
        Entity createEntity()
        {
            return Entity(ecs_.create());
        }

        Entity createCamera(uint32_t width, uint32_t height, glm::vec3 position = { 0,0,0 });

        template <typename T>
        Entity createRenderable(std::filesystem::path path,
            glm::vec3 position = { 0, 0, 0 },
            glm::quat rotation = glm::quat(1, 0, 0, 0),
            glm::vec3 scale = { 1, 1, 1 });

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

        // Direct access to the registry (for advanced usage)
        entt::registry& ecs() { return ecs_; }
        const entt::registry& ecs() const { return ecs_; }

        rrc::Registry& rrc() { return rrc_; }
        const rrc::Registry& rrc() const { return rrc_; }

    private:
        entt::registry ecs_;
        rrc::Registry& rrc_;
    };

    inline Entity Scene::createCamera(uint32_t width, uint32_t height, glm::vec3 position)
    {
        auto local = rrc_.load<rrc::Transform>(position, glm::quat(1, 0, 0, 0), glm::vec3(1.0f));
        auto global = rrc_.load<rrc::Transform>();

        auto camera = rrc_.load<rrc::Camera>();

        Entity entity = createEntity();
        addComponent<core::Transform>(entity, local, global);
        float aspectRatio = static_cast<float>(width) / static_cast<float>(height);
        addComponent<core::Camera>(entity, 57.3f, 0.1f, 1000.0f, glm::vec2(width, height), aspectRatio, camera);
        addComponent<core::FlyCameraController>(entity);
        addComponent<core::ActiveCamera>(entity);

        return entity;
    }

    // --- Specialization for PointCloud ---
    template <>
    inline Entity Scene::createRenderable<rrc::PointCloud>(
        std::filesystem::path path,
        glm::vec3 position,
        glm::quat rotation,
        glm::vec3 scale)
    {
        auto local = rrc_.load<rrc::Transform>(position, rotation, scale);
        auto global = rrc_.load<rrc::Transform>();

        auto resource = rrc_.load<rrc::PointCloud>(path);

        Entity entity = createEntity();
        addComponent<core::Renderable>(entity, resource);
        addComponent<core::Transform>(entity, local, global);
        addComponent<core::PointCloudComp>(entity, resource);

        // Do File -> Cpu conversion once here
        rrc_.convert<rrc::PointCloud::File, rrc::PointCloud::Cpu>(resource, core::LasReaderOptions{ true });

        return entity;
    }


    // --- Specialization for GaussianSplat ---
    template <>
    inline Entity Scene::createRenderable<rrc::GaussianSplat>(
        std::filesystem::path path,
        glm::vec3 position,
        glm::quat rotation,
        glm::vec3 scale)
    {
        auto local = rrc_.load<rrc::Transform>(position, rotation, scale);
        auto global = rrc_.load<rrc::Transform>();

        auto resource = rrc_.load<rrc::GaussianSplat>(path);

        Entity entity = createEntity();
        addComponent<core::Renderable>(entity, resource);
        addComponent<core::Transform>(entity, local, global);
        addComponent<core::GaussianSplatComp>(entity, resource);

        rrc_.convert<rrc::GaussianSplat::File, rrc::GaussianSplat::Cpu>(resource, core::SplatReaderOptions{ true });

        return entity;
    }
}
