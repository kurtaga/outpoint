#pragma once

#include <entt/entt.hpp>

#include "ecs/Scene.hpp"
#include "rrc/Registry.hpp"
#include "renderer/FrameInput.hpp"
#include "renderer/Allocator.hpp"

#include "app/scene/Components.hpp"

namespace app
{
    inline void uploadToGpuSystem(ecs::Scene& scene, rrc::Registry& rrc, renderer::Allocator& allocator)
    {
        // Transforms: Matrix -> Gpu
        {
            auto view1 = scene.ecs().view<TransformComponent>();
            for (auto entity : view1)
            {
                auto& transform = view1.get<TransformComponent>(entity);
                if (rrc.has<Transform::Gpu>(transform.global))
                {
                    continue; // In general this is not good
                }
                rrc.convert<Transform::Matrix, Transform::Gpu>(transform.global, allocator);
            }
        }

        // Cameras: Uniform -> Gpu (only active ones, or all if you prefer)
        {
            auto view2 = scene.ecs().view<CameraComponent>();
            for (auto entity : view2)
            {
                auto& camera = view2.get<CameraComponent>(entity);
                rrc.convert<Camera::Uniform, Camera::Gpu>(camera.resource, allocator);
            }
        }

        // Point clouds: Cpu -> Gpu
        {
            auto view3 = scene.ecs().view<Renderable, PointCloudComp>();
            for (auto entity : view3)
            {
                auto& pc = view3.get<PointCloudComp>(entity);
                if (rrc.has<PointCloud::Gpu>(pc.resource))
                {
                    continue;
                }
                rrc.convert<PointCloud::Cpu, PointCloud::Gpu>(pc.resource, allocator);
            }
        }

        // Gaussian splats: Cpu -> Gpu
  /*      {
            auto view4 = scene.ecs().view<core::GaussianSplatComp>();
            for (auto entity : view4)
            {
                auto& gs = view4.get<core::GaussianSplatComp>(entity);
                rrc.convert<rrc::GaussianSplat::Cpu, rrc::GaussianSplat::Gpu>(gs.resource, allocator);
            }
        }*/
    }

    inline void buildFrameInputSytem(ecs::Scene& scene, renderer::FrameInput& frameInput)
    {
        // Gather all renderables
        auto view1 = scene.ecs().view<Renderable, TransformComponent>();
        for (auto entity : view1)
        {
            auto& renderable = view1.get<Renderable>(entity);
            auto& transform = view1.get<TransformComponent>(entity);

            frameInput.renderables.push_back(
                renderer::FrameRenderable{ rrc::ResourceHandle<void>(renderable.resource), transform.global }
            );
        }

        // Find the active camera
        auto view2 = scene.ecs().view<CameraComponent, ActiveCamera>();
        for (auto entity : view2)
        {
            auto& camera = view2.get<CameraComponent>(entity);
            frameInput.camera = camera.resource;

            break; // assumes only one active camera
        }
    }
}