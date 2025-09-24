#pragma once

#include <entt/entt.hpp>

#include "core/Components.hpp"
#include "scene/Scene.hpp"
#include "renderer/FrameInput.hpp"
#include "renderer/Allocator.hpp"

namespace scene
{
    void uploadToGpuSystem(Scene& scene, rrc::Registry& rrc, renderer::Allocator& allocator)
    {
        // Transforms: Matrix -> Gpu
        {
            auto view1 = scene.ecs().view<core::Transform>();
            for (auto entity : view1)
            {
                auto& transform = view1.get<core::Transform>(entity);
                if (rrc.has<rrc::Transform::Gpu>(transform.global))
                {
                    continue; // In general this is not good
                }
                rrc.convert<rrc::Transform::Matrix, rrc::Transform::Gpu>(transform.global, allocator);
            }
        }

        // Cameras: Uniform -> Gpu (only active ones, or all if you prefer)
        {
            auto view2 = scene.ecs().view<core::Camera>();
            for (auto entity : view2)
            {
                auto& camera = view2.get<core::Camera>(entity);
                rrc.convert<rrc::Camera::Uniform, rrc::Camera::Gpu>(camera.resource, allocator);
            }
        }

        // Point clouds: Cpu -> Gpu
        {
            auto view3 = scene.ecs().view<core::Renderable, core::PointCloudComp>();
            for (auto entity : view3)
            {
                auto& pc = view3.get<core::PointCloudComp>(entity);
                if (rrc.has<rrc::PointCloud::Gpu>(pc.resource))
                {
                    continue;
                }
                rrc.convert<rrc::PointCloud::Cpu, rrc::PointCloud::Gpu>(pc.resource, allocator);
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

    inline void buildFrameInputSytem(scene::Scene& scene, renderer::FrameInput& frameInput)
    {
        // Gather all renderables
        auto view1 = scene.ecs().view<core::Renderable, core::Transform>();
        for (auto entity : view1)
        {
            auto& renderable = view1.get<core::Renderable>(entity);
            auto& transform = view1.get<core::Transform>(entity);

            frameInput.renderables.push_back(
                renderer::FrameRenderable{ rrc::ResourceHandle<void>(renderable.resource), transform.global }
            );
        }

        // Find the active camera
        auto view2 = scene.ecs().view<core::Camera, core::ActiveCamera>();
        for (auto entity : view2)
        {
            auto& camera = view2.get<core::Camera>(entity);
            frameInput.camera = { camera.resource };

            break; // assumes only one active camera
        }
    }
}