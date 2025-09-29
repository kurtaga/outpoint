#pragma once

#include <filesystem>

#include "rrc/Registry.hpp"
#include "ecs/Entity.hpp"
#include "ecs/Scene.hpp"

#include "app/scene/Components.hpp"
#include "app/resources/Resources.hpp"

namespace app
{
    inline ecs::Entity createCamera(ecs::Scene& scene, rrc::Registry& rrc, float fov,
        uint32_t width, uint32_t height, glm::vec3 position = {0, 0, 0})
    {
        auto worldTransform = rrc.load<Transform>();
        auto camera = rrc.load<Camera>();

        float aspectRatio = static_cast<float>(width) / static_cast<float>(height);

        ecs::Entity entity = scene.create();
        scene.addComponent<LocalTransform>(entity, position);
        scene.addComponent<WorldTransform>(entity, worldTransform);  
        scene.addComponent<ActiveCamera>(entity, camera);
        // TODO: fov is fixed to 57.3f, also viewport as vec2 - not great  
        scene.addComponent<CameraParams>(entity, fov, 0.1f, 500.0f,
            glm::vec2(width, height), aspectRatio);
        scene.addComponent<FlyCameraController>(entity);

        return entity;
    }

    inline ecs::Entity createPointCloud(ecs::Scene& scene, rrc::Registry& rrc, 
        std::filesystem::path path, glm::vec3 position = {0, 0, 0},
        glm::quat rotation = { 1, 0, 0, 0 }, glm::vec3 scale = { 1, 1, 1 })
    {
        auto worldTransform = rrc.load<Transform>();
        auto geometry = rrc.load<PointCloud>(File<Las>{ path });

        ecs::Entity entity = scene.create();
        scene.addComponent<Renderable<PointCloud>>(entity, geometry);
        scene.addComponent<LocalTransform>(entity, position, rotation, scale);
        scene.addComponent<WorldTransform>(entity, worldTransform);

        rrc.convert<File<Las>, Vector<Point>>(geometry, core::LasReaderOptions{ true });

        return entity;
    }

    inline ecs::Entity createGaussianSplat(ecs::Scene& scene, rrc::Registry& rrc,
        std::filesystem::path path, glm::vec3 position = { 0, 0, 0 },
        glm::quat rotation = { 1, 0, 0, 0 }, glm::vec3 scale = { 1, 1, 1 })
    {
        const auto extension = path.extension().string();

        auto worldTransform = rrc.load<Transform>();

        ecs::Entity entity = scene.create();

        if (extension == ".ply")
        {
            auto geometry = rrc.load<GaussianSplat>(File<Ply>{ path });

            scene.addComponent<Renderable<GaussianSplat>>(entity, geometry);
            scene.addComponent<LocalTransform>(entity, position, rotation, scale);
            scene.addComponent<WorldTransform>(entity, worldTransform);

            rrc.convert<File<Ply>, Vector<Gaussian>>(geometry, core::PlyReaderOptions{ true });
        }
        if (extension == ".splat")
        {
            auto geometry = rrc.load<GaussianSplat>(File<Splat>{ path });

            scene.addComponent<Renderable<GaussianSplat>>(entity, geometry);
            scene.addComponent<LocalTransform>(entity, position, rotation, scale);
            scene.addComponent<WorldTransform>(entity, worldTransform);

            rrc.convert<File<Splat>, Vector<Gaussian>>(geometry, core::SplatReaderOptions{ true });
        }
        return entity;
    }
}