#pragma once

#include <vector>

#include <entt/entt.hpp>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "rrc/Registry.hpp"
#include "rc/r/CameraCpu.hpp"
#include "core/Components.hpp"
#include "core/InputState.hpp"
#include "core/InputCodes.hpp"
#include "core/FrameInput.hpp"

namespace core
{
    inline void transformSystem(entt::registry& ecs)
    {
        //// First: roots (no Hierarchy)
        //auto roots = ecs.view<core::Transform>(entt::exclude<core::Hierarchy>);
        //for (auto entity : roots)
        //{
        //    auto& transform = roots.get<core::Transform>(entity);
        //    transform.worldMatrix = transform.localMatrix();
        //}

        //// Then: entities with hierarchy
        //auto children = ecs.view<core::Transform, core::Hierarchy>();
        //for (auto entity : children)
        //{
        //    auto& transform = children.get<core::Transform>(entity);
        //    const auto& hierarchy = children.get<core::Hierarchy>(entity);

        //    if (hierarchy.parent == entt::null) {
        //        transform.worldMatrix = transform.localMatrix();
        //    }
        //    else {
        //        const auto& parentTransform = ecs.get<core::Transform>(hierarchy.parent);
        //        transform.worldMatrix = parentTransform.worldMatrix * transform.localMatrix();
        //    }
        //}
    }

    //inline void cameraSystem(entt::registry& ecs, rrc::Registry& registry)
    //{
    //    auto view = ecs.view<Transform, Camera, ActiveCamera>();

    //    for (auto entity : view)
    //    {
    //        //auto& transform = view.get<Transform>(entity);
    //        auto& camera = view.get<Camera>(entity);

    //        //glm::mat4 world = transform.worldMatrix;
    //        //glm::mat4 viewM = glm::inverse(world);

    //        //camera.view = viewM;
    //        //camera.proj = glm::perspective(glm::radians(camera.fov),
    //        //    camera.viewport.x / camera.viewport.y,
    //        //    camera.nearPlane, camera.farPlane);
    //        //camera.viewProj = camera.proj * camera.view;
    //        //camera.position = transform.position;

    //        // Upload into RRC
    //        registry.update<rc::CameraCpu>("camera",
    //            [&](rc::CameraCpu& representation)
    //            {
    //                representation.state.view = camera.view;
    //                representation.state.proj = camera.proj;
    //                representation.state.viewProjection = camera.viewProj;
    //                representation.state.viewport = camera.viewport;
    //                representation.state.focal = camera.focal;
    //                representation.state.position = camera.position;
    //            }
    //        );
    //    }
    //}

    inline void flyCameraSystem(entt::registry& ecs, const InputState& input, float dt)
    {
        //auto view = ecs.view<Transform, Camera, FlyCameraController>();

        //for (auto entity : view)
        //{
        //    auto& transform = view.get<Transform>(entity);
        //    auto& camera = view.get<Camera>(entity);
        //    auto& fly = view.get<FlyCameraController>(entity);

        //    // Movement 
        //    glm::vec3 forward = transform.rotation * glm::vec3(0.0f, 0.0f, -1.0f);
        //    glm::vec3 right = transform.rotation * glm::vec3(1.0f, 0.0f, 0.0f);
        //    glm::vec3 up = transform.rotation * glm::vec3(0.0f, 1.0f, 0.0f);


        //    if (input.isKeyPressed(Key::W))
        //    {
        //        transform.position += forward * fly.speed * dt;
        //    }
        //    if (input.isKeyPressed(Key::S))
        //    {
        //        transform.position -= forward * fly.speed * dt;
        //    }
        //    if (input.isKeyPressed(Key::A))
        //    {
        //        transform.position -= right * fly.speed * dt;
        //    }
        //    if (input.isKeyPressed(Key::D))
        //    {
        //        transform.position += right * fly.speed * dt;
        //    }
        //    if (input.isKeyPressed(Key::Space))
        //    {
        //        transform.position += up * fly.speed * dt;
        //    }
        //    if (input.isKeyPressed(Key::Shift))
        //    {
        //        transform.position -= up * fly.speed * dt;
        //    }

        //    // Pointer Look
        //    auto [px, py] = input.pointerPosition();
        //    if (input.isPointerButtonPressed(MouseButton::Left))
        //    {
        //        if (!fly.rotating)
        //        {
        //            // First frame of rotation, reset last pointer position
        //            fly.lastPointerX = px;
        //            fly.lastPointerY = py;
        //            fly.rotating = true;
        //        }

        //        float dx = static_cast<float>(px - fly.lastPointerX);
        //        float dy = static_cast<float>(py - fly.lastPointerY);

        //        fly.lastPointerX = px;
        //        fly.lastPointerY = py;

        //        // Rotation increments
        //        glm::quat qYaw = glm::angleAxis(-dx * fly.sensitivity, up);     // yaw around current up
        //        glm::quat qPitch = glm::angleAxis(-dy * fly.sensitivity, right);  // pitch around current right

        //        // Apply relative to current orientation
        //        transform.rotation = glm::normalize(qYaw * qPitch * transform.rotation);
        //    }
        //    else
        //    {
        //        fly.rotating = false;
        //    }

        //    glm::mat4 viewMatrix = glm::inverse(transform.localMatrix());
        //    glm::mat4 projMatrix = glm::perspective(
        //        glm::radians(camera.fov),
        //        camera.viewport.x / camera.viewport.y,
        //        camera.nearPlane,
        //        camera.farPlane
        //    );

        //    camera.view = viewMatrix;
        //    camera.proj = projMatrix;
        //    camera.viewProj = projMatrix * viewMatrix;
        //    camera.position = transform.position;
        //}
    }

    inline void collectVisible(rrc::Registry& registry, entt::registry& ecs, FrameInput& frameInput)
    {
  //      // Camera
  //      auto view = ecs.view<Transform, Camera, ActiveCamera>();
  //      for (auto entity : view)
  //      {
  //          auto& camera = view.get<Camera>(entity);

  //          auto cameraRes = registry.load<rrc::Camera>();

  //          auto cameraCpuRes = registry.get<rrc::Camera::Cpu>(cameraRes);

  //          cameraCpuRes.view = camera.view;
  //          cameraCpuRes.proj = camera.proj;
  //          cameraCpuRes.viewProjection = camera.viewProj;
  //          cameraCpuRes.focal = camera.focal;
  //          cameraCpuRes.position = camera.position;

  //          frameInput.camera = { cameraRes };

  //          break; // only one active camera
		//}

  //      // Point clouds
  //      auto pcView = ecs.view<PointCloud, Transform>();
  //      for (auto entity : pcView)
  //      {
  //          auto& pc = pcView.get<PointCloud>(entity);
  //          auto& transform = pcView.get<Transform>(entity);

  //          core::FrameRenderItem renderItem{ pc.resource.raw(), transform.resource };
  //          frameInput.renderItems.push_back(renderItem);
  //      }

  //      // Gaussian splats
  //      auto gsView = ecs.view<GaussianSplat, Transform>();
  //      for (auto entity : gsView)
  //      {
  //          auto& gs = gsView.get<GaussianSplat>(entity);
  //          auto& transform = pcView.get<Transform>(entity);

  //          core::FrameRenderItem renderItem{ gs.resource.raw(), transform.resource };
  //          frameInput.renderItems.push_back(renderItem);
  //      }
    }
}