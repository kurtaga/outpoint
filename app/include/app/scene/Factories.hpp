#pragma once

#include <filesystem>

#include "rrc/Registry.hpp"
#include "ecs/Entity.hpp"
#include "ecs/Scene.hpp"

#include "app/scene/Components.hpp"
#include "app/resources/Resources.hpp"

namespace app
{
    inline ecs::Entity createCamera(ecs::Scene& scene, rrc::Registry& rrc,
        uint32_t width, uint32_t height, glm::vec3 position = {0, 0, 0})
    {
        auto world = rrc.load<Transform>();
        auto resource = rrc.load<Camera>();

        float aspectRatio = static_cast<float>(width) / static_cast<float>(height);

        ecs::Entity entity = scene.create();
        scene.addComponent<LocalTransform>(entity, position);
        scene.addComponent<WorldTransform>(entity, world);
        // TODO: fov is fixed to 57.3f, also viewport as vec2 - not great
        scene.addComponent<CameraComponent>(entity, 57.3f, 0.1f, 1000.0f,
            glm::vec2(width, height), aspectRatio, resource);
        scene.addComponent<FlyCameraController>(entity);
        scene.addComponent<ActiveCamera>(entity);

        return entity;
    }

    inline ecs::Entity createPointCloud(ecs::Scene& scene, rrc::Registry& rrc, 
        std::filesystem::path path, glm::vec3 position = {0, 0, 0},
        glm::quat rotation = { 1, 0, 0, 0 }, glm::vec3 scale = { 1, 1, 1 })
    {
        auto world = rrc.load<Transform>();
        auto resource = rrc.load<PointCloud>(path);

        ecs::Entity entity = scene.create();
        scene.addComponent<Renderable<PointCloud>>(entity, resource);
        scene.addComponent<LocalTransform>(entity, position, rotation, scale);
        scene.addComponent<WorldTransform>(entity, world);

        rrc.convert<File, Vector<Point>>(resource, core::LasReaderOptions{ true });

        return entity;
    }

    inline ecs::Entity createGaussianSplat(ecs::Scene& scene, rrc::Registry& rrc,
        std::filesystem::path path, glm::vec3 position = { 0, 0, 0 },
        glm::quat rotation = { 1, 0, 0, 0 }, glm::vec3 scale = { 1, 1, 1 })
    {
        auto world = rrc.load<Transform>();
        auto resource = rrc.load<GaussianSplat>(path);

        ecs::Entity entity = scene.create();
        scene.addComponent<Renderable<GaussianSplat>>(entity, resource);
        scene.addComponent<LocalTransform>(entity, position, rotation, scale);
        scene.addComponent<WorldTransform>(entity, world);

        rrc.convert<File, Vector<Gaussian>>(resource, core::SplatReaderOptions{ true });

        return entity;
    }
}