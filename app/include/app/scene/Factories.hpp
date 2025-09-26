#pragma once

#include "rrc/Registry.hpp"
#include "ecs/Entity.hpp"
#include "ecs/Scene.hpp"

#include "app/scene/Components.hpp"

namespace app
{
    inline ecs::Entity createCamera(ecs::Scene& scene, rrc::Registry& rrc,
        uint32_t width, uint32_t height, glm::vec3 position = {0, 0, 0})
    {
        auto local = rrc.load<Transform>(position, glm::quat(1, 0, 0, 0), glm::vec3(1.0f));
        auto global = rrc.load<Transform>();

        auto camera = rrc.load<Camera>();

        float aspectRatio = static_cast<float>(width) / static_cast<float>(height);

        ecs::Entity entity = scene.createEntity();
        scene.addComponent<TransformComponent>(entity, local, global);
        scene.addComponent<CameraComponent>(entity, 57.3f, 0.1f, 1000.0f, glm::vec2(width, height), aspectRatio, camera);
        scene.addComponent<FlyCameraController>(entity);
        scene.addComponent<ActiveCamera>(entity);

        return entity;
    }

    inline ecs::Entity createPointCloud(ecs::Scene& scene, rrc::Registry& rrc, 
        std::filesystem::path path, glm::vec3 position = {0, 0, 0},
        glm::quat rotation = { 1, 0, 0, 0 }, glm::vec3 scale = { 1, 1, 1 })
    {
        auto local = rrc.load<Transform>(position, rotation, scale);
        auto global = rrc.load<Transform>();

        auto resource = rrc.load<PointCloud>(path);

        ecs::Entity entity = scene.createEntity();
        scene.addComponent<Renderable>(entity, resource);
        scene.addComponent<TransformComponent>(entity, local, global);
        scene.addComponent<PointCloudComp>(entity, resource);

        rrc.convert<PointCloud::File, PointCloud::Cpu>(resource, core::LasReaderOptions{ true });

        return entity;
    }

    inline ecs::Entity createGaussianSplat(ecs::Scene& scene, rrc::Registry& rrc,
        std::filesystem::path path, glm::vec3 position = { 0, 0, 0 },
        glm::quat rotation = { 1, 0, 0, 0 }, glm::vec3 scale = { 1, 1, 1 })
    {
        auto local = rrc.load<Transform>(position, rotation, scale);
        auto global = rrc.load<Transform>();

        auto resource = rrc.load<GaussianSplat>(path);

        ecs::Entity entity = scene.createEntity();
        scene.addComponent<Renderable>(entity, resource);
        scene.addComponent<TransformComponent>(entity, local, global);
        scene.addComponent<GaussianSplatComp>(entity, resource);

        rrc.convert<GaussianSplat::File, GaussianSplat::Cpu>(resource, core::SplatReaderOptions{ true });

        return entity;
    }
}