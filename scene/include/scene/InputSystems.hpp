#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "scene/Scene.hpp"
#include "core/InputCodes.hpp"
#include "core/InputState.hpp"
#include "core/Components.hpp"

namespace scene
{
    inline void flyCameraSystem(Scene& scene, const core::InputState& input, float dt)
    {
        auto view1 = scene.ecs().view<core::Transform, core::Camera, core::FlyCameraController>();

        for (auto entity : view1)
        {
            auto& transformEntity = view1.get<core::Transform>(entity);
            auto& cameraEntity = view1.get<core::Camera>(entity);
            auto& flyControllerEntity = view1.get<core::FlyCameraController>(entity);

            auto& transform = scene.rrc().get<rrc::Transform::Trs>(transformEntity.global);

            // Movement 
            glm::vec3 forward = transform.rotation * glm::vec3(0.0f, 0.0f, -1.0f);
            glm::vec3 right = transform.rotation * glm::vec3(1.0f, 0.0f, 0.0f);
            glm::vec3 up = transform.rotation * glm::vec3(0.0f, 1.0f, 0.0f);

            if (input.isKeyPressed(core::Key::W))
            {
                transform.translation += forward * flyControllerEntity.speed * dt;
            }
            if (input.isKeyPressed(core::Key::S))
            {
                transform.translation -= forward * flyControllerEntity.speed * dt;
            }
            if (input.isKeyPressed(core::Key::A))
            {
                transform.translation -= right * flyControllerEntity.speed * dt;
            }
            if (input.isKeyPressed(core::Key::D))
            {
                transform.translation += right * flyControllerEntity.speed * dt;
            }
            if (input.isKeyPressed(core::Key::Space))
            {
                transform.translation += up * flyControllerEntity.speed * dt;
            }
            if (input.isKeyPressed(core::Key::Shift))
            {
                transform.translation -= up * flyControllerEntity.speed * dt;
            }

            // Pointer Look
            auto [px, py] = input.pointerPosition();
            if (input.isPointerButtonPressed(core::MouseButton::Left))
            {
                if (!flyControllerEntity.rotating)
                {
                    // First frame of rotation, reset last pointer position
                    flyControllerEntity.lastPointerX = px;
                    flyControllerEntity.lastPointerY = py;
                    flyControllerEntity.rotating = true;
                }

                float dx = static_cast<float>(px - flyControllerEntity.lastPointerX);
                float dy = static_cast<float>(py - flyControllerEntity.lastPointerY);

                flyControllerEntity.lastPointerX = px;
                flyControllerEntity.lastPointerY = py;

                // Rotation increments
                glm::quat qYaw = glm::angleAxis(-dx * flyControllerEntity.sensitivity, up);     // yaw around current up
                glm::quat qPitch = glm::angleAxis(-dy * flyControllerEntity.sensitivity, right);  // pitch around current right

                // Apply relative to current orientation
                transform.rotation = glm::normalize(qYaw * qPitch * transform.rotation);
            }
            else
            {
                flyControllerEntity.rotating = false;
            }

            scene.rrc().convert<rrc::Transform::Trs, rrc::Transform::Matrix>(transformEntity.global);
            auto& transformTrs = scene.rrc().get<rrc::Transform::Trs>(transformEntity.global);

            auto& cameraUniform = scene.rrc().get<rrc::Camera::Uniform>(cameraEntity.resource);

            glm::mat4 world = glm::translate(glm::mat4(1.0f), transformTrs.translation) * glm::mat4_cast(transformTrs.rotation);
            glm::mat4 viewMat = glm::inverse(world);
            glm::mat4 projMat = glm::perspective(
                glm::radians(cameraEntity.fov),
                cameraEntity.aspectRatio,
                cameraEntity.nearPlane,
                cameraEntity.farPlane

            );

            cameraUniform.view = viewMat;
            cameraUniform.proj = projMat;
            cameraUniform.viewProjection = projMat * viewMat;
            cameraUniform.viewport = cameraEntity.viewport;
            cameraUniform.translation = transformTrs.translation;
            //cameraUniform.focal = cameraEntity.
           /* glm::mat4 viewMatrix = glm::inverse(transformMatrix);
            glm::mat4 projMatrix = glm::perspective(
                glm::radians(cameraState.fov),
                cameraState.viewport.x / cameraState.viewport.y,
                cameraState.nearPlane,
                cameraState.farPlane
            );*/

            //cameraUniform.view = viewMatrix;
            /*cameraState.target = transform.translation + forward;
            cameraState.translation = transform.translation;
            cameraState.up = up;*/
            /*     cameraState.translation = transform.translation;
                 cameraState.up = transform.rotation * glm::vec3(0, 1, 0);
                 cameraState.target = transform.translation + (transform.rotation * glm::vec3(0, 0, -1));*/

                 //cameraState.view = viewMatrix;
                 //cameraState.proj = projMatrix;
                 //cameraState.viewProj = projMatrix * viewMatrix;
                 //cameraState.position = transform.translation;
        }
    }
}